"""One C++ edit, five independent live sessions. Requires local QA simulators."""

import argparse
import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
RIFT = [sys.executable, str(ROOT / "rift")]


def check(work, args):
    project = work / "shared game"
    shutil.copytree(
        ROOT / "examples/ruins", project, ignore=shutil.ignore_patterns("art", "out", "fonts")
    )
    # A separate development app keeps this test independent of normal previews.
    config = project / "rift.json"
    config.write_text(json.dumps({"id": "dev.rift.qa.multiple", "title": "Rift QA"}))
    options = ["--project", str(project)]
    commands = {
        "desktop": ["--hidden"],
        "headless": ["--headless"],
        "ios-sim": ["--ios-sim", args.ios_sim],
        "android": ["--android", args.android],
        "web": ["--web"],
    }
    watchers = {}

    def wait(target, event, timeout=420):
        log = work / (target + ".jsonl")
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline and watchers[target].poll() is None:
            for line in log.read_text().splitlines():
                item = json.loads(line)
                if item["event"] == event:
                    return item
                if item["event"] in ("build_failed", "rejected"):
                    raise AssertionError(item)
            time.sleep(0.1)
        raise RuntimeError(f"waiting for {event} on {target}, exit {watchers[target].poll()}")

    def live(target, *command):
        return json.loads(
            subprocess.check_output(
                [*RIFT, "live", *command, "--target", target, *options],
                timeout=75 if command[0] == "sync" else 15,
            )
        )

    def model(state):
        return tuple(state[k] for k in ("page", "hero", "foe", "turns", "energy", "ward"))

    def assert_changed(state, before):
        assert model(state) == before
        ring = next(item for item in state["ui"]["controls"] if item["id"] == "gear.ring")
        assert ring["label"] == "Riftkeeper" and ring["actionable"]

    try:
        for target, switches in commands.items():
            with (work / (target + ".jsonl")).open("w") as log:
                watchers[target] = subprocess.Popen(
                    [*RIFT, "dev", *switches, *options], stdout=log, cwd=ROOT
                )
        url = wait("web", "serving")["url"]
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(args=["--enable-unsafe-swiftshader"])
            page = browser.new_page(viewport={"width": 1024, "height": 768})
            page.goto(url)
            page.wait_for_function("rift.status().active === 1", timeout=420000)
            page.evaluate("window.sentinel = true")
            page.keyboard.press("4")
            page.wait_for_function("rift.inspect().ward")
            page.keyboard.press("b")
            page.wait_for_function("rift.inspect().page === 'pack'")
            states = {"web": model(page.evaluate("rift.inspect()"))}
            pids = {}
            for target, slot in (
                ("desktop", None),
                ("headless", "act.frost"),
                ("ios-sim", "act.ember"),
                ("android", "act.strike"),
            ):
                pids[target] = wait(target, "started")["pid"]
                if slot:
                    live(target, "tap", slot)
                if target == "headless":
                    live(target, "size", "844x390")
                    live(target, "wait", "125")
                states[target] = model(live(target, "key", "menu")["state"])
            assert len(set(states.values())) == len(commands), states
            listing = json.loads(subprocess.check_output([*RIFT, "live", "sessions", *options]))
            assert {v["target"]: v["pid"] for v in listing["sessions"]} == pids
            # An ambiguous command cannot silently hit the wrong player.
            ambiguous = subprocess.run(
                [*RIFT, "live", "tap", "pack.close", *options], check=False, capture_output=True
            )
            assert ambiguous.returncode != 0 and b"--target" in ambiguous.stderr
            header = project / "app.hpp"
            header.write_text(header.read_text().replace("Oathkeeper", "Riftkeeper"))
            times = {}
            for target, pid in pids.items():
                outcome = live(target, "sync")
                assert outcome["ok"] and outcome["active"] == 2 and outcome["pid"] == pid
                event = wait(target, "reloaded", 90)
                assert event["pid"] == pid and event["active"] == 2
                times[target] = event["elapsed_ms"]
                result = live(target, "inspect")
                assert result["pid"] == pid and result["target"] == target
                assert_changed(result["state"], states[target])
                if target == "headless":
                    assert result["state"]["remaining"] == 625
                if args.evidence:
                    live(target, "capture", str(args.evidence / (target + ".png")))
            outcome = page.evaluate("rift.sync()")
            assert outcome["ok"] and outcome["active"] == 2, outcome
            assert page.evaluate("window.sentinel")
            assert_changed(page.evaluate("rift.inspect()"), states["web"])
            if args.evidence:
                page.screenshot(path=args.evidence / "web.png")
            browser.close()
            print(
                json.dumps({"schema": 1, "states": states, "native_elapsed_ms": times, "ok": True})
            )
    finally:
        for target, process in watchers.items():
            if process.poll() is not None:
                continue
            if os.name == "nt":
                process.terminate()
            else:
                process.send_signal(signal.SIGINT)
        for process in watchers.values():
            try:
                process.wait(15)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ios-sim", required=True, help="booted local Simulator UDID")
    parser.add_argument("--android", required=True, help="local emulator serial")
    parser.add_argument("--evidence", type=Path)
    args = parser.parse_args()
    (ROOT / ".work").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="multi-live-", dir=ROOT / ".work") as folder:
        check(Path(folder), args)
