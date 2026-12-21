"""Encode a deterministic trace or a live-timed Performance Lab tour with optional FFmpeg."""

import json
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

from . import build


def movie(trace, path, size, fps, gpu=False):
    if not 1 <= fps <= 60:
        raise ValueError("use a frame rate between 1 and 60")
    dims = re.fullmatch(r"([0-9]{3,4})x([0-9]{3,4})", size)
    if not dims:
        raise ValueError("use a fixed WIDTHxHEIGHT, for example 1280x720")
    width, height = map(int, dims.groups())
    if any(n % 2 or not 240 <= n <= 4096 for n in (width, height)) or max(width, height) > 4 * min(
        width, height
    ):
        raise ValueError("use even dimensions in 240..4096 and an aspect ratio at most 4:1")
    encoder = shutil.which("ffmpeg")
    if not encoder:
        raise build.Unavailable("record requires FFmpeg with libx264 on PATH")
    dest = path.expanduser().absolute()
    if dest.suffix.lower() != ".mp4" or dest.is_symlink():
        raise ValueError("use an MP4 output path without a symlink")
    if trace != "-" and Path(trace).resolve() == dest.resolve():
        raise ValueError("trace and video paths must differ")
    root = build.native("native", target="rift_probe")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".record-", dir=dest.parent) as tmp:
        video = Path(tmp) / "video.mp4"
        result = Path(tmp) / "result.json"
        # A separate report keeps binary pixels off the user-facing JSON stream.
        producer = [
            build.example(root, "rift_probe"),
            "--size",
            size,
            "--trace",
            trace,
            "--fps",
            str(fps),
            "--report",
            result,
        ]
        if gpu:
            producer.extend(["--renderer", "gpu"])
        encode_frames(producer, encoder, size, fps, video)
        report = json.loads(result.read_text(encoding="utf-8"))
        if not report["frames"] or video.stat().st_size == 0:
            raise ValueError("the encoder produced an empty recording")
        video.replace(dest)
        return {"schema": 1, "path": str(dest), "size": size, "fps": fps, **report}


def lab_tour(path: Path):
    dest = path.expanduser().absolute()
    if dest.suffix.lower() != ".mp4" or dest.exists() or dest.is_symlink():
        raise ValueError("choose a new .mp4 path for the lab recording")
    encoder = shutil.which("ffmpeg")
    if not encoder:
        raise build.Unavailable("record requires FFmpeg with libx264 on PATH")
    root = build.native("native", target="rift_lab_reel")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".record-", dir=dest.parent) as tmp:
        video = Path(tmp) / "tour.mp4"
        producer = [build.example(root, "rift_lab_reel")]
        encode_frames(producer, encoder, "1920x1080", 60, video)
        if not video.stat().st_size:
            raise ValueError("the encoder produced an empty recording")
        # Publish only after both processes exit successfully. Never replace an existing tour.
        dest.hardlink_to(video)
    return {"schema": 1, "path": str(dest), "size": "1920x1080", "fps": 60, "frames": 2160}


def encode_frames(producer, encoder, size, fps, video):
    encode = [
        encoder,
        "-nostdin",
        "-loglevel",
        "error",
        "-f",
        "rawvideo",
        "-pixel_format",
        "rgba",
        "-video_size",
        size,
        "-framerate",
        str(fps),
        "-i",
        "pipe:0",
        "-an",
        "-c:v",
        "libx264",
        "-threads",
        "4",
        "-preset",
        "fast",
        "-crf",
        "17",
        "-pix_fmt",
        "yuv420p",
        "-movflags",
        "+faststart",
        video,
    ]
    with subprocess.Popen(producer, stdout=subprocess.PIPE) as game:
        try:
            subprocess.run(encode, stdin=game.stdout, check=True)
        finally:
            game.stdout.close()
        if game.wait() != 0:
            raise ValueError("rendering stopped before the recording completed")
