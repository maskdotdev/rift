"""Check movie frame count, real animation, trace assertions and failed publication."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def check(work):
    movie = work / "session replay.mp4"

    def record(steps, fps=24, size="390x844", *, success):
        cmd = [
            sys.executable,
            ROOT / "rift",
            "record",
            "-",
            movie,
            "--size",
            size,
            "--fps",
            str(fps),
        ]
        run = subprocess.run(
            cmd, input=steps, text=True, capture_output=True, check=False, timeout=180
        )
        if (run.returncode == 0) != success:
            raise AssertionError((run.returncode, run.stderr[-1200:]))
        return json.loads(run.stdout) if success else None

    trace = "key 2\nwait 125\nwait 125\nexpect remaining 500\nwait 225\n"
    report = record(trace, success=True)
    assert report["state"]["foe"] == 138 and report["state"]["remaining"] == 275
    assert report["frames"] == 12 and report["elapsed_ms"] == 475
    info = subprocess.check_output(
        [
            "ffprobe",
            "-v",
            "error",
            "-select_streams",
            "v:0",
            "-show_entries",
            "stream=width,height,nb_frames,avg_frame_rate",
            "-of",
            "json",
            movie,
        ]
    )
    video = json.loads(info)["streams"][0]
    assert video["width"] == 390 and video["height"] == 844
    assert video["nb_frames"] == "12" and video["avg_frame_rate"] == "24/1"
    data = subprocess.check_output(["ffmpeg", "-v", "error", "-i", movie, "-f", "framemd5", "-"])
    assert (
        len({line.split(b",")[-1] for line in data.splitlines() if not line.startswith(b"#")}) > 6
    )
    original = movie.read_bytes()
    for steps in ("key 2\n", "wait 300\nsize 1280x720\n", "wait 100\nexpect foe 1\n"):
        record(steps, success=False)
    record(trace, size="391x843", success=False)
    record(trace, fps=0, success=False)
    record(trace, fps=61, success=False)
    assert movie.read_bytes() == original
    print("Recording, frame count, animation and preservation of the last good file passed")


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    with tempfile.TemporaryDirectory(prefix="rift-video-") as tmp:
        check(Path(tmp))
