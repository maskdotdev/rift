"""Export a real client through the host protocol, then exercise failed transactions."""

import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def rift(*args, status=0):
    result = subprocess.run(
        [sys.executable, ROOT / "rift", *args],
        capture_output=True,
        check=False,
        timeout=120,
    )
    if result.returncode != status:
        sys.stderr.buffer.write(result.stderr)
        raise AssertionError((args, result.returncode, status))
    return json.loads(result.stdout) if status == 0 else result.stderr


def check(work):
    host = work / "private host"
    shutil.copytree(ROOT / "tests/external_host", host, ignore=shutil.ignore_patterns("out"))
    program = host / "export.py"
    args = ["external", "--host", program]
    entry = Path(rift("export", *args)["path"])
    assert entry.parent == host / "out/rift-packages/external"
    report = json.loads(subprocess.check_output([entry], timeout=10))
    assert report["host"] == "headless" and report["quads"] and report["controls"]
    print(json.dumps(report))
    before = rift("verify", *args)
    assert before["verified"] and before["files"] == 1
    expected = json.loads((ROOT / "examples/ruins/rift.json").read_text(encoding="utf-8"))
    assert before["app"] == expected
    other = ROOT / "examples/starter"
    assert b"project ID" in rift("verify", *args, "--project", other, status=2)
    # The command can supply output only if it also supplies a valid entry,
    # target and schema. No partial result can displace the previous package.
    start = """
import json, sys
from pathlib import Path
request = json.loads(Path(sys.argv[1]).read_text())
receipt = Path(request['receipt'])
out = Path(request['package'])
(out/'new').write_bytes(b'partial')
"""
    for body, status in (
        ("sys.exit(17)", 17),
        ("pass", 2),
        ("receipt.write_text('x' * 4097)", 2),
        ("receipt.write_text('not json')", 2),
        ("receipt.write_text(json.dumps(dict(schema=1, target='other', entry='new')))", 2),
        (
            "receipt.write_text(json.dumps(dict(schema=1, target='external', entry='../request.json')))",
            2,
        ),
        ("receipt.write_text(json.dumps(dict(schema=1, target='external', entry='absent')))", 2),
        ("receipt.write_text(json.dumps(dict(schema=1, target='external', entry='.')))", 2),
    ):
        program.write_text(start + body, encoding="utf-8")
        rift("export", *args, status=status)
        assert rift("verify", *args) == before
    for console in ("xbox", "ps5", "switch", "switch2"):
        assert b"licensed" in rift("export", console, status=3)
        assert b"licensed" in rift("verify", console, status=3)
        # An adapter must opt into that specific target in its own receipt.
        assert b"wrong host receipt" in rift("export", console, "--host", program, status=2)
        assert not (entry.parent.parent / console).exists()
    extra = entry.parent / "extra"
    extra.write_text("not in the inventory")
    assert b"extra" in rift("verify", *args, status=2)
    extra.unlink()
    manifest = entry.parent / "rift-package.json"
    manifest.unlink()
    assert b"unrecognized" in rift("export", *args, status=2)
    assert entry.is_file()
    print("Host package and rollback tests passed")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    with tempfile.TemporaryDirectory(prefix="rift-export-") as tmp:
        check(Path(tmp).resolve())
