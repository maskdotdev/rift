"""Check a real shader edit, failure, recovery and state transfer on a desktop GPU."""

import json
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RIFT = [sys.executable, str(ROOT / "rift")]


def exercise(folder: Path):
    project = folder / "project"
    shutil.copytree(
        ROOT / "examples/moonwake", project, ignore=shutil.ignore_patterns("out")
    )
    args = ["--project", str(project)]
    log = folder / "events.jsonl"
    with log.open("w") as events:
        host = subprocess.Popen([*RIFT, "dev", "--hidden", *args], stdout=events)

    def live(*command, ok=True):
        reply = subprocess.run(
            [*RIFT, "live", *command, *args],
            capture_output=True,
            timeout=120,
            check=False,
        )
        assert reply.returncode == (0 if ok else 1), (command, reply)
        item = json.loads(reply.stdout)
        assert item["pid"] == initial["pid"], item
        return item

    def capture(name):
        path = folder / f"{name}.png"
        state = live("capture", str(path))["state"]
        assert state["paused"] and state["aura"] == "ember" and state["time"] == frozen
        return path.read_bytes()

    def change(code, ok=True):
        source.write_text(code, encoding="utf-8")
        item = live("sync", ok=ok)
        assert item["event"] == ("reloaded" if ok else "rejected"), item
        if not ok:
            assert item["reason"] == "shader", item
        print(item["event"], item.get("active"), item["reason"], flush=True)

    try:
        deadline = time.monotonic() + 180
        while time.monotonic() < deadline and host.poll() is None:
            if "\n" in log.read_text():
                break
            time.sleep(0.05)
        initial = json.loads(log.read_text().splitlines()[0])
        assert initial["event"] == "started", initial
        frozen = live("key", "p")["state"]["time"]
        live("key", "3")
        reference = capture("before")
        source = project / "shaders.cpp"
        original = source.read_text()
        pixel = "return vec4(lit*tint.rgb,ink.a*tint.a);"
        assert original.count(pixel) == 1
        change(original.replace(pixel, "not_valid_source"), ok=False)
        assert capture("rejected") == reference
        for channel in ("1.0,0.0,0.0", "0.0,1.0,0.0"):
            change(original.replace(pixel, f"return vec4({channel},1.0);"))
            assert capture("changed") != reference
            change(original)
            assert capture("restored") == reference
        live("quit")
        assert host.wait(timeout=15) == 0
    finally:
        if host.poll() is None:
            host.terminate()
            host.wait(timeout=15)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="shader-reload-", dir=ROOT / "out") as temp:
        exercise(Path(temp))
