"""Check the lab CLI, including budgets and output safety, without timing assumptions."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CLI = [sys.executable, ROOT / "rift", "bench", "--lab"]


def invoke(*args):
    return subprocess.run([*CLI, *args], capture_output=True, text=True, check=False, timeout=300)


def check(budget):
    result = invoke("--samples", "500", "--budget-us", str(budget))
    if result.returncode not in (0, 1) or not result.stdout:
        raise RuntimeError(result.stderr[-1600:])
    report = json.loads(result.stdout)
    assert report["stage"] == "cpu_build_only" and report["configuration"] == "Release"
    assert report["samples"] == 500 and report["p99_budget_us"] == budget
    assert report["app_bytes"] >= report["ui_bytes"] + report["scene_bytes"]
    frames = report["frames"]
    assert len(frames) == 18
    assert [f["sprites"] for f in frames[:3]] == [256, 1024, 4096]
    assert [f["slots"] for f in frames[3:6]] == [1000, 100000, 1000000]
    assert [f["clips"] for f in frames[6:9]] == [1, 64, 512]
    assert [f["batches"] for f in frames[6:9]] == [4, 67, 515]
    assert [f["koi"] for f in frames[9:12]] == [8, 32, 96]
    assert [f["towers"] for f in frames[12:15]] == [36, 100, 196]
    assert [f["sparks"] for f in frames[15:]] == [256, 1024, 3072]
    assert len({tuple(f["controls"]) for f in frames[3:6]}) == 1
    for frame in frames:
        assert frame["new_calls"] == 0
        assert 0 < frame["quads"][0] <= frame["quads"][1] <= 12288
        times = frame["build"]
        assert 0 <= times["p50_us"] <= times["p95_us"] <= times["p99_us"] <= times["max_us"]
    passed = not budget or max(f["build"]["p99_us"] for f in frames) <= budget
    assert report["pass"] is passed and result.returncode == int(not passed)


def check_output_paths():
    # All failures must happen before a compiler, encoder or web SDK is required.
    with tempfile.TemporaryDirectory() as tmp:
        page = Path(tmp) / "offline lab.html"
        film = Path(tmp) / "tour.mp4"
        for dest in (page, film):
            dest.write_bytes(b"keep")
        for args in (
            ("--html", page),
            ("--record", film),
            ("--html", Path(tmp) / "bad.txt"),
            ("--html", Path(tmp) / "new.html", "--record", film),
        ):
            result = subprocess.run(
                [sys.executable, ROOT / "rift", "lab", *args],
                check=False,
                capture_output=True,
                timeout=10,
            )
            assert result.returncode == 2 and not result.stdout, result
            assert b"unrecognized arguments" not in result.stderr
        assert set(Path(tmp).iterdir()) == {page, film}
        assert page.read_bytes() == film.read_bytes() == b"keep"


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    check_output_paths()
    check(0)
    check(1)
    for value in ("99", "100001"):
        bad = invoke("--samples", value)
        assert bad.returncode == 2 and not bad.stdout
    print("Lab output safety, workloads, allocations, sample bounds and CPU budgets passed")
