"""Independent glTF and motion verifier. No pose or key generation here."""

from pathlib import Path
import hashlib, struct, sys, math, subprocess, json, os


def parse(path):
    raw = path.read_bytes()
    magic, v, n, size, label = struct.unpack_from("<4sIII4s", raw)
    assert (magic, v, n, label) == (b"glTF", 2, len(raw), b"JSON") and size % 4 == 0
    header = json.loads(raw[20 : 20 + size])
    count, tag = struct.unpack_from("<I4s", raw, 20 + size)
    buf = raw[28 + size :]
    assert tag == b"BIN\0" and count == len(buf) and count % 4 == 0
    assert 0 <= count - header["buffers"][0]["byteLength"] <= 3
    for view in header["bufferViews"]:
        assert view.get("byteOffset", 0) + view["byteLength"] <= count and view["buffer"] == 0
    return header, buf


def channel(g, b, k):
    a = g["accessors"][k]
    v = g["bufferViews"][a["bufferView"]]
    start = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    assert a["componentType"] == 5126 and start % 4 == 0
    size = {"VEC3": 3, "VEC4": 4, "SCALAR": 1}[a["type"]]
    assert v["byteLength"] == size * 4 * a["count"]
    data = list(struct.iter_unpack("<" + "f" * size, b[start : start + v["byteLength"]]))
    assert all(math.isfinite(x) for row in data for x in row)
    if "max" in a:
        for k, values in enumerate(zip(*data)):
            assert math.isclose(max(values), a["max"][k], abs_tol=1e-6)
            assert math.isclose(min(values), a["min"][k], abs_tol=1e-6)
    return data


def verify(src, bare, dst):
    source, orig = parse(src)
    clean, static = parse(bare)
    g, b = parse(dst)
    assert "animations" not in clean
    first = min(
        s[key] for a in source["animations"] for s in a["samplers"] for key in ["input", "output"]
    )
    assert clean["accessors"] == source["accessors"][:first]
    assert static == orig[: len(static)] and b[: len(static)] == static
    assert len(static) == max(v.get("byteOffset", 0) + v["byteLength"] for v in clean["bufferViews"])
    for key in ("nodes", "scenes", "scene", "skins", "meshes", "textures", "images", "materials"):
        assert source.get(key) == clean.get(key) == g.get(key), key
    for key in ("bufferViews", "accessors"):
        assert clean[key] == g[key][: len(clean[key])]
    assert [a["name"] for a in g["animations"]] == ["Walk", "Jog", "Sprint"]
    tracks = None
    for a in g["animations"]:
        seen = set()
        times = None
        changes = 0
        for c in a["channels"]:
            t = c["target"]
            name = g["nodes"][t["node"]]["name"]
            prop = t["path"]
            assert t["node"] in g["skins"][0]["joints"] and (name, prop) not in seen
            seen.add((name, prop))
            s = a["samplers"][c["sampler"]]
            assert min(s["input"], s["output"]) >= first
            ts = [r[0] for r in channel(g, b, s["input"])]
            keys = channel(g, b, s["output"])
            assert len(keys) == len(ts) >= 25 and ts[0] == 0 and all(a < b for a, b in zip(ts, ts[1:]))
            if times is None:
                times = ts
            assert times == ts and math.dist(keys[0], keys[-1]) < 1e-5
            if prop == "rotation":
                assert max(abs(math.hypot(*q) - 1) for q in keys) < 2e-6
                assert min(sum(x * y for x, y in zip(p, q)) for p, q in zip(keys, keys[1:])) > 0.96
            else:
                assert prop == "translation" and name == "Hips"
            if max(math.dist(keys[0], p) for p in keys) > 0.01:
                changes += 1
        assert changes >= 18 and ("Hips", "translation") in seen
        if tracks is None:
            tracks = seen
        assert tracks == seen
        print(
            a["name"],
            len(seen),
            "channels",
            changes,
            "moving",
            len(times),
            "samples",
            round(times[-1], 4),
            "s",
        )
    print(
        "Skin, static payload and loops verified",
        len(g["skins"][0]["joints"]),
        "joints",
        hashlib.sha256(dst.read_bytes()).hexdigest(),
    )


def main():
    exe, src, folder = map(lambda x: Path(x).resolve(), sys.argv[1:])
    folder.mkdir(exist_ok=True, parents=True)

    def command(*argv, fail=False):
        p = subprocess.run([exe, *argv], env={"PATH": "/nonexistent"}, capture_output=True, timeout=65)
        assert (p.returncode != 0) == fail, (argv, p.returncode, p.stderr[:300])
        return p.stdout

    def export(name, *args):
        file = folder / name
        assert not file.exists(), file
        command(*args, "--output", file)
        return file

    print("original", command("inspect", "--input", src).decode().strip())
    bare = export("Rest.glb", "strip", "--input", src)
    print("rest", command("inspect", "--input", bare).decode().strip())
    dst = export("Locomotion.glb", "author", "--input", bare)
    verify(src, bare, dst)
    assert command("author", "--input", bare) == dst.read_bytes()
    assert command("author", "--input", src) == dst.read_bytes()
    print(command("validate", "--input", dst).decode().strip())
    altered = command(
        "author",
        "--input",
        bare,
        "--clip",
        "Walk",
        "--tempo",
        "1.2",
        "--stride",
        "0.96",
        "--arms",
        "0.8",
    )
    assert altered != dst.read_bytes() and altered[:4] == b"glTF"
    count = struct.unpack_from("<I", altered, 12)[0]
    (one,) = json.loads(altered[20 : 20 + count])["animations"]
    assert one["name"] == "Walk" and math.isclose(
        one["extras"]["cycleSeconds"], 1.067 / 1.2, abs_tol=1e-6
    )
    assert math.isclose(one["extras"]["strideMetres"], 1.42 * 0.96, abs_tol=1e-6)
    assert command("author", "--input", bare, "--clip", "Walk", "--arms", "0.8") != command(
        "author", "--input", bare, "--clip", "Walk"
    )
    bad = folder / "invalid.glb"
    bad.write_bytes(bare.read_bytes()[:-1])
    for args in [
        ("author", "--input", bad),
        ("author", "--input", bare, "--tempo", "0"),
        ("author", "--input", bare, "--clip", "Missing"),
        ("validate", "--input", bare),
    ]:
        dest = folder / "never.glb"
        command(*args, "--output", dest, fail=True)
        assert not dest.exists()
    # Mutate an actual authored document and keep its binary payload intact.
    for edit in [
        lambda x: x["animations"][0].update(name="unknown"),
        lambda x: x["animations"][0]["samplers"][0].update(output=0),
        lambda x: x["animations"][0]["extras"].update(cycleSeconds=-1),
        lambda x: x["animations"][0]["samplers"][2].update(
            output=x["animations"][0]["samplers"][3]["output"]
        ),
        lambda x: x["meshes"][0]["primitives"][0].update(indices=999999),
        lambda x: x["nodes"][x["skins"][0]["skeleton"]]["children"].append(x["skins"][0]["skeleton"]),
    ]:
        doc, buf = parse(dst)
        edit(doc)
        body = json.dumps(doc, separators=(",", ":")).encode()
        body += b" " * (-len(body) % 4)
        bad.write_bytes(
            struct.pack("<4sIII4s", b"glTF", 2, len(body) + len(buf) + 28, len(body), b"JSON")
            + body
            + struct.pack("<I4s", len(buf), b"BIN\x00")
            + buf
        )
        command("validate", "--input", bad, fail=True)
    bad.unlink()
    print("repeatability, tuning, no donor dependency and refusal cases passed")


if __name__ == "__main__":
    main()
