"""Ordinary executable contracts, using the real compiler, native applications and pipes."""

import json, os, subprocess as sp, tempfile, unittest, select, struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APX = Path(os.environ.get("APX_TEST_COMPILER", ROOT / "bin/apodexis")).resolve()


class Native(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=ROOT / ".build")
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.exe = self.dir / "app"

    def build(self, src, ok=True):
        f = self.dir / "demo.apx"
        f.write_text(src)
        r = sp.run([APX, "build", f, "--cli", "-o", self.exe], capture_output=True, timeout=20)
        self.assertEqual(r.returncode, 0 if ok else 2, r.stderr + r.stdout[:500])
        self.assertEqual(self.exe.exists(), ok)

    def call(self, *args, wire=b"", status=0):
        r = sp.run(
            [self.exe, *args],
            cwd=self.dir,
            env={"PATH": "/nonexistent"},
            input=wire,
            capture_output=True,
            timeout=15,
        )
        self.assertEqual(r.returncode, status, r.stderr[:350])
        return r

    def test_args_and_status(self):
        self.build(
            'M greetings\nF main argv:[str]->i64\n  L p (cli_print (str_join argv ":"))\n  L e (cli_error "logged")\n  R 23\n'
        )
        r = self.call("hi there", "雪", "--", "--input", "after", "", status=23)
        self.assertEqual((r.stdout, r.stderr), ("hi there:雪:--input:after:".encode(), b"logged"))

    def test_bad_entry(self):
        self.build('M bad\nF main n:i64->str\n  R "bad"\n', False)

    def test_binary_streams_and_files(self):
        self.build((ROOT / "examples/filecopy.apx").read_text())
        p = sp.Popen([self.exe], stdin=sp.PIPE, stdout=sp.PIPE, stderr=sp.PIPE)
        try:
            p.stdin.write(b"\x00\xffhi")
            p.stdin.flush()
            self.assertTrue(select.select([p.stdout], [], [], 5)[0])
            self.assertEqual(p.stdout.read(4), b"\x00\xffhi")
            out, err = p.communicate(b"\x80", timeout=5)
            self.assertEqual((p.returncode, out, err), (0, b"\x80", b""))
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
        blob = bytes(range(256)) * 1301
        self.assertEqual(self.call(wire=blob).stdout, blob)
        (self.dir / "in").write_bytes(blob)
        self.assertEqual(self.call("--input", "in", "--output", "out").stdout, b"")
        self.assertEqual((self.dir / "out").read_bytes(), blob)
        self.call("--input", "missing", status=66)
        self.call("--output", "out", status=73)
        self.call("--bad", "--output", "partial", status=64)
        self.assertFalse((self.dir / "partial").exists())
        (self.dir / "link").symlink_to("in")
        self.call("--input", "link", status=66)
        self.assertEqual((self.dir / "in").read_bytes(), blob)

    def test_diagnostic_no_artifact(self):
        self.build('M fail\nF main argv:[str]->i64\n  L p (cli_print "partial")\n  Z "expected"\n')
        r = self.call("--output", "failed", status=70)
        self.assertIn(b"expected", r.stderr)
        self.assertFalse((self.dir / "failed").exists())
        self.assertEqual(r.stdout, b"")

    def test_bad_math_and_bounds(self):
        for expr in [
            "(sqrt -1.0)",
            "(vec_unit [0.0 0.0])",
            "(mat_inverse [[1.0 2.0] [2.0 4.0]])",
            "(mat_mul [[1.0]] [[1.0] [2.0]])",
            "(pack_u16_le 65536)",
            "(unpack_f32_le [0 0 0] 0)",
            "(unpack_u32_le [0 0 -1 0] 0)",
            "(unpack_f32_le [0 0 128 127] 0)",
            "(bytes_join [[256]])",
        ]:
            f = self.dir / "bad.apx"
            f.write_text(f"M neg\nF main->i64\n  L unused {expr}\n  R 1\n")
            result = sp.run([APX, "run", f, "--json"], capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 2, expr)
            self.assertEqual(json.loads(result.stdout)["diagnostic"]["phase"], "runtime", expr)

    def test_closed_standard_handles(self):
        self.build((ROOT / "examples/filecopy.apx").read_text())
        (self.dir / "data").write_bytes(b"\xff\x00APX")
        run = sp.run(
            [self.exe, "--input", "data", "--output", "result"],
            cwd=self.dir,
            preexec_fn=lambda: os.close(1),
            timeout=10,
            stderr=sp.PIPE,
        )
        self.assertEqual(run.returncode, 0, run.stderr)
        self.assertEqual((self.dir / "result").read_bytes(), b"\xff\x00APX")

    def test_bad_byte_cannot_publish_partial_file(self):
        self.build(
            'M app\nF main args:[str]->i64\n  L first (cli_print "bad")\n  L status (cli_write [999])\n  R 0\n'
        )
        self.call("--output", "invalid", status=74)
        self.assertFalse((self.dir / "invalid").exists())

    def test_nonzero_does_not_commit(self):
        self.build('M app\nF main args:[str]->i64\n  L first (cli_print "bad")\n  R 23\n')
        self.call("--output", "partial", status=23)
        self.assertFalse((self.dir / "partial").exists())

    def test_profile_is_opt_in(self):
        p = sp.run(
            [APX, "run", ROOT / "examples/filecopy.apx", "--input", "/dev/stdin", "--json"],
            input=b"[]",
            capture_output=True,
            timeout=10,
            check=True,
        )
        self.assertEqual(json.loads(p.stdout)["output"], 74)

    def test_serialization(self):
        for suffix, order in [("le", "<"), ("be", ">")]:
            for kind, fmt, sample in [
                ("i32", "i", -120013),
                ("u32", "I", 4294967295),
                ("i64", "q", -9223372036854775808),
                ("u16", "H", 65535),
                ("f32", "f", -1.125),
                ("f64", "d", 2.125),
            ]:
                name = f"{kind}_{suffix}"
                arg = f"[{sample}]" if kind.startswith("f") else str(sample)
                f = self.dir / "probe.apx"
                f.write_text(
                    f"M words\nF main->[i64]\n  L x (pack_{name} {arg})\n  A (= (unpack_{name} (array_cat [9] x) 1) {sample})\n  R x\n"
                )
                r = sp.run([APX, "run", f, "--json"], capture_output=True, check=True, timeout=10)
                self.assertEqual(
                    bytes(json.loads(r.stdout)["output"]), struct.pack(order + fmt, sample)
                )


if __name__ == "__main__":
    unittest.main(verbosity=2)
