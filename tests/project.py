"""Validate project creation and the manifest through both entry points, offline."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def check(work):
    game = work / "New game 2"

    def run(*args, valid):
        cmd = subprocess.run(args, cwd=work, check=False, capture_output=True, timeout=60)
        if (cmd.returncode == 0) != valid:
            raise AssertionError((args, cmd.returncode, cmd.stderr.decode(errors="replace")))

    rift = (sys.executable, ROOT / "rift")
    run(*rift, "new", game, "--id", "dev.example.bad_id", valid=False)
    assert not game.exists()
    run(*rift, "new", game, valid=True)
    path = game / "rift.json"
    original = path.read_bytes()
    config = json.loads(original)
    assert config["id"] == "dev.rift.newgame2"
    assert config["version"] == "0.1.0" and config["build"] == 1
    assert (game / "assets/atlas.png").is_file() and not (game / "out").exists()
    run(*rift, "new", game, valid=False)
    assert path.read_bytes() == original

    def validate(data, valid):
        path.write_text(json.dumps(data), encoding="utf-8")
        run(*rift, "live", "sessions", "--project", game, valid=valid)
        run(
            "cmake",
            "-S",
            ROOT,
            "-B",
            work / "build",
            "-G",
            "Ninja",
            "-DRIFT_TESTS=OFF",
            f"-DRIFT_PROJECT_DIR={game}",
            valid=valid,
        )

    validate({"id": config["id"], "title": config["title"]}, True)
    validate(dict(config, version="2.3.7", build=374), True)
    for patch in (
        {"id": "com.example.my_game"},
        {"id": "com.example.42"},
        {"title": "bad\nline"},
        {"version": "1"},
        {"version": 1},
        {"version": "1.0.3-dev"},
        {"build": True},
        {"build": "1"},
        {"build": -1},
        {"build": 0},
        {"build": 2100000001},
    ):
        validate(dict(config, **patch), False)
    print("Project creation, existing files, portable IDs and version validation passed")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    with tempfile.TemporaryDirectory(prefix="rift-manifest-") as tmp:
        check(Path(tmp).resolve())
