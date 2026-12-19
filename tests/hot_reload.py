"""Exercise live SDL hosts with edits confined to a disposable project."""

import argparse
import json
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RIFT = [sys.executable, str(ROOT / "rift")]


def lab_session(folder, project, manual, request, wait):
    if manual:
        request("size", "390x844")
        request("wait", "1337")
        state = request("capture", str(folder / "live.png"))
        assert state["samples"] == 0 and state["build_p95_ns"] is None
        assert state["fps"] is None
        subprocess.run(
            [*RIFT, "capture", folder / "replay.png", "--project", project, "--trace", "-"],
            input=b"size 390x844\nwait 1337\n",
            stdout=subprocess.PIPE,
            timeout=300,
            check=True,
        )
        assert (folder / "live.png").read_bytes() == (folder / "replay.png").read_bytes()
    else:
        deadline = time.monotonic() + 12
        while (state := request("inspect"))["fps"] is None and time.monotonic() < deadline:
            time.sleep(0.1)
        assert state["samples"] > 0 and state["fps"] is not None and state["fps"] > 0, state

    request("key", "2")
    request("tap", "vault.last")
    request("tap", "slot.1000000")
    request("key", "up")
    request("key", "down")
    request("key", "accept")

    def check_selection():
        state = request("inspect")
        assert state["paused"] and state["selected_slot"] == 1000000
        assert state["fps"] is None
        assert state["ui"]["navigation"] and state["ui"]["focus"] == "slot.1000000"
        assert any(c["selected"] and c["id"] == "slot.1000000" for c in state["ui"]["controls"])

    check_selection()
    code = project / "vault.cpp"
    original = code.read_text(encoding="utf-8")
    assert "0x79a9dc" in original
    code.write_text(original.replace("0x79a9dc", "0x71eedf"), encoding="utf-8")
    wait("reloaded")
    check_selection()
    assert request("inspect")["samples"] == 0
    request("key", "4")
    if manual:
        state = request("wait", "16")
        assert state["samples"] == 0 and state["fps"] is None
        # A fresh module must reconstruct a half-finished transition at the
        # same pose with no wall clock, even in a different orientation.
        request("key", "7")
        request("tap", "load.high")
        request("tap", "city.dawn")
        request("wait", "600")
        request("size", "844x390")
        before = request("capture", str(folder / "sunrise.png"))
        assert before["scene"] == "City" and before["time_ms"] == 600
        assert before["workload"] == 196 and before["fps"] is None
        code.write_text(original, encoding="utf-8")
        wait("reloaded")
        after = request("capture", str(folder / "restored.png"))
        assert after["time_ms"] == 600 and after["fps"] is None
        assert (folder / "sunrise.png").read_bytes() == (folder / "restored.png").read_bytes()
        request("wait", "600")
        request("capture", str(folder / "daylight.png"))
        assert (folder / "sunrise.png").read_bytes() != (folder / "daylight.png").read_bytes()
    else:
        assert request("inspect")["samples"] > 0


def verify(folder, target, lab=False):
    project = folder / "test game"
    source = ROOT / "examples" / ("lab" if lab else "ruins")
    shutil.copytree(source, project, ignore=shutil.ignore_patterns("out", "art", "fonts"))
    args = ["--project", str(project)]
    log = folder / "events.jsonl"
    with log.open("w") as output:
        process = subprocess.Popen([*RIFT, "dev", *target, *args], stdout=output)
    first = None
    seen = []

    def wait(event, timeout=30):
        nonlocal first
        if first:
            # Query immediately after saving. No guessed compile delay or
            # dependence on the terminal's JSON stream is needed by a client.
            result = subprocess.run(
                [*RIFT, "live", "sync", *args], capture_output=True, timeout=90, check=False
            )
            assert result.returncode == (0 if event == "reloaded" else 1), result
            settled = json.loads(result.stdout)
            assert settled["event"] == event and settled["pid"] == first, settled
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and process.poll() is None:
            lines = log.read_text(encoding="utf-8").splitlines()
            if len(lines) > len(seen):
                item = json.loads(lines[len(seen)])
                seen.append(item)
                assert item["event"] == event, item
                if first is None:
                    first = item["pid"]
                else:
                    assert settled["active"] == item["active"]
                    assert settled["reason"] == item["reason"]
                assert item.get("pid", first) == first
                return item
            time.sleep(0.05)
        raise RuntimeError(f"waiting for {event}, host exited with {process.poll()}")

    def request(*command, success=True):
        reply = subprocess.run(
            [*RIFT, "live", *command, *args], check=False, stdout=subprocess.PIPE, timeout=10
        )
        assert reply.returncode == (0 if success else 1), command
        item = json.loads(reply.stdout)
        assert item["pid"] == first and item["ok"] == success, item
        return item["state"]

    def ring_label():
        state = request("inspect")
        assert (state["page"], state["equipped"], state["hero"], state["foe"], state["turns"]) == (
            "pack",
            "gear.ring",
            71,
            138,
            1,
        )
        return next(x["label"] for x in state["ui"]["controls"] if x["id"] == "gear.ring")

    try:
        wait("started", timeout=420)
        if lab:
            lab_session(folder, project, target == ["--headless"], request, wait)
            request("quit")
            assert process.wait(timeout=10) == 0
            print(json.dumps({"schema": 1, "project": "lab", "target": target[0], "events": seen}))
            return
        if target == ["--headless"]:
            assert request("size", "390x844")["ui"]["bounds_px"] == [0, 0, 390, 844]
            request("size", "4096x241", success=False)
            request("wait", "60001", success=False)
            request("key", "2")
            request("wait", "250")
            live = request("capture", str(folder / "before.png"))
            # Independent replay must produce the same input targets and pixels.
            trace = subprocess.check_output(
                [*RIFT, "capture", folder / "replay.png", "--trace", "-", *args],
                input=b"size 390x844\nkey 2\nwait 250\n",
                timeout=300,
            )
            replay = json.loads(trace)
            for snapshot in (live, replay):
                del snapshot["ui"]["revision"]  # Each host repaints at its own cadence.
            assert live == replay
            assert (folder / "before.png").read_bytes() == (folder / "replay.png").read_bytes()
            time.sleep(0.8)  # More than an entire effect duration.
            request("capture", str(folder / "frozen.png"))
            assert (folder / "before.png").read_bytes() == (folder / "frozen.png").read_bytes()
            request("wait", "500")
            request("capture", str(folder / "after.png"))
            assert (folder / "before.png").read_bytes() != (folder / "after.png").read_bytes()
        else:
            request("tap", "act.ember")
        request("key", "menu")
        request("key", "accept")
        request("tap", "pack.use")
        request("tap", "pack.use", success=False)
        request("key", "next")
        focus = request("inspect")["ui"]["focus"]
        assert ring_label() == "Oathkeeper"
        header = project / "app.hpp"
        original = header.read_text(encoding="utf-8")
        header.write_text(original.replace("Oathkeeper", "Riftkeeper"), encoding="utf-8")
        wait("reloaded")
        assert ring_label() == "Riftkeeper"
        assert request("inspect")["ui"]["focus"] == focus
        assert request("key", "back")["ui"]["focus"] == "pack.open"
        assert request("key", "menu")["page"] == "pack"
        image = folder / "reloaded.png"
        request("capture", str(image))
        assert image.read_bytes().startswith(b"\x89PNG\r\n\x1a\n")
        if target == ["--headless"]:
            assert request("inspect")["ui"]["bounds_px"] == [0, 0, 390, 844]

        # A failed compile does not get a revision. The live session must still
        # accept input while edits are being repaired.
        header.write_text(original + "\n#error deliberate_reload_test\n", encoding="utf-8")
        wait("build_failed")
        request("key", "previous")
        assert ring_label() == "Riftkeeper"

        header.write_text(
            original.replace("state_schema = 2", "state_schema = 3"), encoding="utf-8"
        )
        assert wait("rejected")["reason"] == "state"
        assert ring_label() == "Riftkeeper"
        assert request("down", "pack.close")["ui"]["capture"] == "pack.close"
        header.write_text(original, encoding="utf-8")
        wait("reloaded")
        assert request("inspect")["ui"]["capture"] == ""
        assert request("up", "pack.close")["page"] == "pack"
        assert ring_label() == "Oathkeeper"

        # The standalone boot probe can draw this module. The actual session
        # must reject it because the saved page is the inventory.
        code = project / "app.cpp"
        old = code.read_text(encoding="utf-8")
        code.write_text(
            old.replace(
                "paint(*this, v);",
                "if (model.page == Page::pack) ui.reject(Error::layout); else paint(*this, v);",
            ),
            encoding="utf-8",
        )
        assert wait("rejected")["reason"] == "frame"
        assert ring_label() == "Oathkeeper"
        code.write_text(old, encoding="utf-8")
        wait("reloaded")

        asset = project / "assets/court.png"
        png = asset.read_bytes()
        asset.write_bytes(b"corrupt")
        assert wait("rejected")["reason"] == "texture"
        assert ring_label() == "Oathkeeper"
        asset.write_bytes(png)
        wait("reloaded")
        assert request("tap", "pack.close")["page"] == "field"
        assert request("tap", "act.strike")["foe"] == 113
        if target == ["--headless"]:
            # An explicit migration may accept the same transition previously
            # refused by the game. Test it in the middle of an animation.
            assert request("wait", "100")["remaining"] == 650
            # Hover belongs to the physical layout. Compare frames with no
            # pointer in either one, as the new module starts without one.
            assert request("key", "cancel")["ui"]["hover"] == ""
            request("capture", str(folder / "strike.png"))
            header.write_text(
                original.replace("state_schema = 2", "state_schema = 3"), encoding="utf-8"
            )
            assert wait("rejected")["reason"] == "state"
            source = project / "state.cpp"
            source.write_text(
                source.read_text().replace(
                    "return schema == 1 &&",
                    "if (schema == 2) { return restore(in); }\n    return schema == 1 &&",
                )
            )
            wait("reloaded")
            after = request("capture", str(folder / "migrated.png"))
            assert after["remaining"] == 650 and after["foe"] == 113
            assert (folder / "strike.png").read_bytes() == (folder / "migrated.png").read_bytes()
        request("quit")
        assert process.wait(timeout=10) == 0
        if target == ["--hidden"]:
            # A broken first texture must never advertise a ready session.
            asset.write_bytes(b"corrupt")
            invalid = subprocess.run(
                [*RIFT, "dev", *target, *args], capture_output=True, timeout=30, check=False
            )
            assert invalid.returncode != 0 and b"started" not in invalid.stdout, invalid.stdout
        print(json.dumps({"schema": 1, "target": target[0], "same_process": True, "events": seen}))
    finally:
        if process.poll() is None:
            try:
                request("quit")
                process.wait(timeout=5)
            except (subprocess.SubprocessError, OSError, ValueError, AssertionError):
                process.terminate()
                process.wait(timeout=5)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--lab", action="store_true", help="check lab timing, selection and focus")
    devices = cli.add_mutually_exclusive_group()
    devices.add_argument("--headless", action="store_true")
    devices.add_argument("--ios-sim")
    devices.add_argument("--android")
    args = cli.parse_args()
    target = ["--headless" if args.headless else "--hidden"]
    if args.android:
        target = ["--android", args.android]
    if args.ios_sim:
        target = ["--ios-sim", args.ios_sim]
    (ROOT / ".work").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="test-live-", dir=ROOT / ".work") as work:
        verify(Path(work), target, args.lab)
