"""Generated native loops: resource scaling, escaping values and error paths."""
import json
import os
from pathlib import Path
import resource
import subprocess as sp
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
APX = Path(os.environ.get('APX_TEST_COMPILER', ROOT / 'bin/apodexis')).resolve()
MIB = 1024 * 1024


def small_process():
    # A test constraint on the executable alone, never on the compiler or host.
    soft, hard = resource.getrlimit(resource.RLIMIT_AS)
    cap = 64 * MIB
    resource.setrlimit(resource.RLIMIT_AS, tuple(cap if v == resource.RLIM_INFINITY else min(cap, v)
                                                for v in (soft, hard)))


class StreamMemory(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=ROOT / '.build')
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.exe = self.root / 'app'

    def build(self, source, cli=True):
        src = self.root / 'main.apx'
        src.write_text(source, encoding='utf-8')
        args = [APX, 'build', src] + (['--cli'] if cli else []) + ['-o', self.exe]
        p = sp.run(args, capture_output=True, timeout=20)
        self.assertEqual(p.returncode, 0, p.stderr + p.stdout[:800])

    def call(self, *args, data=b'', code=0):
        p = sp.run([self.exe, *args], input=data, capture_output=True, timeout=35,
                   cwd=self.root, preexec_fn=small_process)
        self.assertEqual(p.returncode, code, (p.stderr[:300], p.stdout[:500]))
        return p

    def test_binary_copy_larger_than_available_heap(self):
        self.build((ROOT / 'examples/filecopy.apx').read_text())
        # Distinguish dropped, reordered and repeated blocks. Compare without
        # charging two full copies of the input to the Python coordinator.
        block = bytes(range(256)) * 4096
        with (self.root / 'in').open('wb') as f:
            for i in range(64):
                f.write(bytes([i]) + block[1:])
        self.call('--input', 'in', '--output', 'out')
        with (self.root / 'out').open('rb') as f:
            for i in range(64):
                self.assertTrue(f.read(MIB) == bytes([i]) + block[1:], i)
            self.assertEqual(f.read(1), b'')

    def test_nested_returns_retained_alias_and_result(self):
        self.build(r"""M saved
F next n:i64->result [i64] str
  W true
    C (cli_read n)
      err why
        R (err why)
      ok chunk
        R (ok chunk)
  Z "unreachable"
F main args:[str]->i64
  L page (next 3)
  L saved:[i64] []
  L alias:[i64] []
  L total 0
  W true
    C page
      err why
        Z "stream error"
      ok bytes
        ? (= (# bytes) 0)
          ? (! (= saved alias))
            Z "broken alias"
          L sent (cli_write alias)
          R (cli_print (str_i64 total))
        ? (= total 0)
          S saved (unique bytes)
          S alias saved
        S total (+ total (# bytes))
    S page (next 8192)
  R 1
""")
        data = b'aba' + bytes(range(256)) * 65536
        self.assertEqual(self.call(data=data).stdout, b'ab' + str(len(data)).encode())

    def test_pure_helper_scales_and_honors_worker_fuel(self):
        self.build(r"""M frame
F feed carry:str chunk:str->str
  C (stream_lines carry chunk false)
    err why
      Z "stream error"
    ok rows
      R rows[0]
F main n:i64->str
  L carry "start"
  L chunk (cat (str_repeat "x" 32768) "\r\nend")
  L i 0
  W (< i n)
    S carry (feed carry chunk)
    S i (+ i 1)
  R carry
""", cli=False)
        flags = ['--bounded', '--fuel', '20000000']
        self.assertEqual(json.loads(self.call(*flags, data=b'0').stdout)['output'], 'start')
        small = json.loads(self.call(*flags, data=b'3').stdout)
        self.assertEqual(small['output'], 'end')
        used = small['fuel_used']
        bad = self.call('--bounded', '--fuel', str(used-1), data=b'3', code=2)
        self.assertEqual(json.loads(bad.stdout)['diagnostic']['code'], 'R201')
        self.assertEqual(json.loads(self.call(*flags, data=b'2600').stdout)['output'], 'end')

    def test_each_reuses_scratch_and_keeps_iterable(self):
        self.build(r"""M each
F main chunks:[str]->str
  L carry "first"
  L size 0
  E piece chunks
    S size (+ size 1)
    C (stream_csv_records carry (cat (str_repeat "x" 65536) piece) false)
      err why
        Z "bad CSV"
      ok records
        S carry records[0]
  R (cat carry (str_i64 size))
""", cli=False)
        data = json.dumps(['\n雪'] * 1024).encode()
        result = self.call('--bounded', '--fuel', '10000000', data=data)
        self.assertEqual(json.loads(result.stdout)['output'], '雪1024')

    def test_each_csv_split_snapshot_and_boxed_values(self):
        self.build(r"""M mixed
F main args:[str]->i64
  L sections ["a,\"snow 雪\r" "\nline\",x\r" "\nz,2\n"]
  L carry ""
  L last ["empty"]
  L numbers [2 1 2]
  L score 0.0
  E part sections
    S sections ["changed"]
    L seen (unique numbers)
    ? (! (= seen [2 1]))
      Z "cache"
    S score (+ score 0.5)
    C (stream_csv_records carry part false)
      err why
        Z "stream error"
      ok batch
        S carry batch[0]
        S last batch
  ? (! (= (unique numbers) [2 1]))
    Z "expired cache"
  ? (! (= score 1.5))
    Z "float"
  R (cli_print (str_join last "|"))
""")
        self.assertEqual(self.call().stdout, '|a,"snow 雪\r\nline",x|z,2'.encode())

    def test_builder_alias_and_early_exit(self):
        self.build(r"""M build
F main args:[str]->i64
  L b (buf [i64] 10)
  P b [65]
  L snapshot b
  W true
    C (cli_read 1)
      err why
        Z "stream error"
      ok item
        ? (= (# item) 0)
          L left (cli_write (bytes_join (finish snapshot)))
          R (cli_write (bytes_join (finish b)))
        P b item
  R 1
""")
        self.assertEqual(self.call(data=b'ABC').stdout, b'AAABC')

    def test_bad_final_byte_never_writes_a_prefix(self):
        self.build(r"""M invalid
F main args:[str]->i64
  L bytes (text_to_bytes (str_repeat "a" 65536))
  R (cli_write (array_cat bytes [256]))
""")
        self.assertEqual(self.call(code=65).stdout, b'')

    def test_granted_file_in_one_invocation_and_request_ceiling(self):
        data = self.root / 'data'
        data.mkdir(mode=0o700)
        line = ('a' * 1020 + '雪\n').encode()
        with (data / 'lines.txt').open('wb') as out:
            for _ in range(64):
                out.write(line * 1024)
        src = self.root / 'cursor.apx'
        src.write_text(r"""M cursor
T Request struct
  path:str
  offset:i64
  bytes:i64
F main->result i64 str
  L offset 0
  L carry ""
  L lines 0
  W true
    L page (Request path="lines.txt" offset=offset bytes=262143)
    C (fs_read_chunk (json_encode page))
      err why
        R (err why)
      ok chunk
        L eof (= (# chunk) 0)
        C (stream_lines carry chunk eof)
          err bad
            R (err bad)
          ok batch
            S lines (+ lines (- (# batch) 1))
            S carry batch[0]
        ? eof
          R (ok lines)
        S offset (+ offset (# chunk))
  Z "unreachable"
""")
        policy = self.root / 'policy.json'
        def count(requests):
            policy.write_text(json.dumps(dict(schema='apodexis.host_policy.v4', chunk_root=str(data),
                                              max_bytes=262143, max_requests=requests)))
            p = sp.run([APX, 'run', src, '--capabilities', policy, '--json', '--fuel', '20000000',
                        '--bounded'], input=b'null', capture_output=True, timeout=45)
            self.assertEqual(p.returncode, 0, (p.stderr[:200], p.stdout[:500]))
            return json.loads(p.stdout)['output']
        self.assertEqual(count(2), {'tag': 'err', 'error': 'host_request_limit'})
        self.assertEqual(count(260), {'tag': 'ok', 'value': 65536})

    def test_trap_in_nested_loop_does_not_publish(self):
        self.build(r"""M trap
F main args:[str]->i64
  E word ["one" "two"]
    W true
      L sent (cli_print word)
      Z "stop now"
  R 1
""")
        self.assertIn(b'stop now', self.call('--output', 'out', code=70).stderr)
        self.assertFalse((self.root / 'out').exists())


if __name__ == '__main__':
    unittest.main()
