"""Exercise real module swaps in a disposable copy. No live project edits."""

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "examples/pixel-fx"
CLI = [sys.executable, str(ROOT / "rift")]


def verify(folder: Path):
    game = folder / "test project"
    shutil.copytree(SOURCE, game, ignore=shutil.ignore_patterns("out"))
    args = ["--project", str(game)]
    log = folder / "host.jsonl"
    with log.open("w", encoding="utf-8") as stream:
        host = subprocess.Popen([*CLI, "dev", "--headless", *args], stdout=stream)
    pid = None
    synced = []

    def live(*command, success=True):
        response = subprocess.run(
            [*CLI, "live", *command, *args, "--target", "headless"],
            capture_output=True,
            timeout=90,
            check=False,
        )
        assert response.returncode == (0 if success else 1), (
            response.stdout,
            response.stderr,
        )
        reply = json.loads(response.stdout)
        assert reply["ok"] == success and reply["pid"] == pid, reply
        return reply

    def edit(path, contents, event, reason=None):
        path.write_text(contents, encoding="utf-8")
        result = live("sync", success=event == "reloaded")
        assert result["event"] == event and result["active"] >= 1, result
        if reason:
            assert result["reason"] == reason, result
        synced.append({k: result[k] for k in ("event", "attempt", "active", "reason")})

    def capture(name):
        path = folder / (name + ".png")
        state = live("capture", str(path))["state"]
        assert state["ui"]["error"] == "ok"
        return state, path.read_bytes()

    def fields(state):
        return {key: value for key, value in state.items() if key != "ui"}

    try:
        deadline = time.monotonic() + 240
        while host.poll() is None and time.monotonic() < deadline:
            events = log.read_text(encoding="utf-8").splitlines()
            if events:
                start = json.loads(events[0])
                assert start["event"] == "started", start
                pid = start["pid"]
                break
            time.sleep(0.05)
        assert pid, "the headless host did not start"
        actions = [
            "size 390x844",
            "tap spell.storm",
            "wait 636",
            "tap palette.next",
            "tap seed.next",
            "tap load.next",
            "tap load.next",
            "key 4",
            "key 5",
        ]
        for line in actions:
            live(*line.split())
        initial, frame = capture("initial")
        assert (
            initial["time_ms"] == 652
            and initial["paused"]
            and initial["dropped"] == 12288
        )
        assert initial["ui"]["navigation"] and initial["ui"]["focus"] == "time.step"
        replay = folder / "replay.png"
        subprocess.run(
            [*CLI, "capture", replay, *args, "--trace", "-"],
            input=("\n".join(actions) + "\n").encode(),
            stdout=subprocess.PIPE,
            timeout=180,
            check=True,
        )
        assert replay.read_bytes() == frame
        header = game / "project.hpp"
        source = header.read_text(encoding="utf-8")
        changed = source.replace("fx::jade", "fx::electric")
        assert changed != source
        edit(header, changed, "reloaded")
        new, changed_frame = capture("edited")
        assert fields(new) == fields(initial) and changed_frame != frame
        assert new["ui"]["navigation"] and new["ui"]["focus"] == "time.step"
        invalid = changed.replace("state_schema = 1", "state_schema = 2")
        assert invalid != changed
        edit(header, invalid, "rejected", "state")
        old, retained = capture("retained")
        assert retained == changed_frame and fields(old) == fields(initial)
        edit(header, source, "reloaded")
        restored, again = capture("restored")
        assert again == frame and fields(restored) == fields(initial)
        assert live("down", "spell.gate")["state"]["ui"]["capture"] == "spell.gate"
        edit(header, changed, "reloaded")
        state = live("up", "spell.gate")["state"]
        assert not state["ui"]["capture"] and state["spell"] == "spell.storm"
        assert live("key", "5")["state"]["time_ms"] == 668
        live("quit")
        assert host.wait(timeout=10) == 0
        return {
            "schema": 1,
            "host": "headless",
            "same_process": True,
            "trace": actions,
            "held": fields(initial),
            "replay_and_restored_sha256": hashlib.sha256(frame).hexdigest(),
            "edited_and_retained_sha256": hashlib.sha256(changed_frame).hexdigest(),
            "focus_preserved": True,
            "capture_cancelled": True,
            "events": synced,
        }
    finally:
        if host.poll() is None:
            try:
                live("quit")
                host.wait(timeout=5)
            except (subprocess.SubprocessError, OSError, ValueError, AssertionError):
                host.terminate()
                host.wait(timeout=5)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("these checks require Python assertions")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", type=Path, default=SOURCE / "out")
    work = parser.parse_args().work
    work.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="test-reload-", dir=work) as scratch:
        print(json.dumps(verify(Path(scratch)), indent=2))
