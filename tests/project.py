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
    # A project can outlive a checkout of the SDK. Reuse its generated
    # output path without confusing the CMake source with the game.
    if "--fresh" in subprocess.check_output(["cmake", "--help"], text=True):
        prior = work / "Other SDK"
        prior.mkdir()
        cache = game / "out/cpu"
        prior.joinpath("CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 3.22)\nproject(Rift NONE)\n"
            'set(RIFT_PROJECT_DIR "${RIFT_PROJECT_DIR}" CACHE PATH "game")\n'
        )
        def old_build(project):
            run("cmake", "-S", prior, "-B", cache, "-G", "Ninja",
                f"-DRIFT_PROJECT_DIR:PATH={project}", valid=True)
        old_build(work / "Some other game")
        marker = cache / "CMakeFiles/previous"
        marker.write_text("untouched")
        run(*rift, "inspect", "--project", game, valid=False)
        assert marker.read_text() == "untouched"
        old_build(game)
        evidence = cache / "keep.txt"
        evidence.write_text("not a CMake file")
        run(*rift, "inspect", "--project", game, valid=True)
        assert evidence.read_text() == "not a CMake file" and not marker.exists()
        assert f"CMAKE_HOME_DIRECTORY:INTERNAL={ROOT.as_posix()}" in (cache / "CMakeCache.txt").read_text()
        marker.write_text("incremental")
        run(*rift, "inspect", "--project", game, valid=True)
        assert marker.read_text() == "incremental"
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
