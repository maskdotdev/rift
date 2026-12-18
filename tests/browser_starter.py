"""Create a project and compare real browser keyboard, wheel and touch paths."""

import json
import os
import signal
import subprocess
import sys
import tempfile
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
RIFT = [sys.executable, ROOT / "rift"]


def test(work):
    project = work / "Waystone QA"
    subprocess.run([*RIFT, "new", project], check=True)
    server = subprocess.Popen(
        [*RIFT, "dev", "--web", "--project", project], stdout=subprocess.PIPE, text=True
    )
    try:
        url = json.loads(server.stdout.readline())["url"]
        with sync_playwright() as runtime:
            browser = runtime.chromium.launch(args=["--enable-unsafe-swiftshader"])
            page = browser.new_page(viewport={"width": 390, "height": 844}, has_touch=True)
            errors = []
            page.on("pageerror", lambda e: errors.append(str(e)))
            page.goto(url)
            page.wait_for_function("rift.status().active === 1", timeout=240000)

            def center(control):
                return page.evaluate(
                    """id => {
                        const b = rift.inspect().controls.find(c => c.id === id).rect_px;
                        return [b[0] + b[2] / 2, b[1] + b[3] / 2];
                    }""",
                    control,
                )

            def until(expression):
                page.wait_for_function(
                    "() => {const v = rift.inspect();return v && " + expression + "}"
                )

            # A touch drag starting on a destination must not select it.
            x, start = center("waypoint.5")
            _, end = center("waypoint.2")
            touch = page.context.new_cdp_session(page)
            for kind, y in (("touchStart", start), ("touchMove", end), ("touchMove", end - 25)):
                touch.send(
                    "Input.dispatchTouchEvent",
                    {"type": kind, "touchPoints": [{"x": x, "y": y, "id": 7}]},
                )
            touch.send("Input.dispatchTouchEvent", {"type": "touchEnd", "touchPoints": []})
            until("v.controls.some(c => c.id === 'waypoint.8')")
            until("v.controls.some(c => c.id === 'travel' && c.label === 'Travel to Harbor')")
            page.mouse.move(*center("waypoint.8"))
            page.mouse.wheel(0, -1000)
            until("v.controls.some(c => c.id === 'waypoint.1')")
            page.touchscreen.tap(*center("waypoint.2"))
            until("v.controls.some(c => c.id === 'waypoint.2' && c.selected)")
            for index in [5, 8, 11]:
                page.keyboard.press("ArrowDown")
                until(f"v.focus === 'waypoint.{index}'")
            page.keyboard.press("Enter")
            until("v.controls.some(c => c.id === 'waypoint.11' && c.selected)")
            page.set_viewport_size({"width": 960, "height": 640})
            until("v.bounds_px[2] === 960 && v.focus === 'waypoint.11'")

            source = project / "app.cpp"
            source.write_text(source.read_text().replace('"Beacon"', '"Lantern"'))
            page.wait_for_function("rift.status().active === 2")
            until(
                "v.focus === 'waypoint.11' && v.controls.some(c => c.id === 'waypoint.11'"
                " && c.label === 'Lantern' && c.selected)"
            )
            page.touchscreen.tap(*center("travel"))
            until("v.controls.some(c => c.id === 'travel' && c.label === 'Arrived at Lantern')")
            assert not errors, errors
            browser.close()
            print("Verified browser touch drag, wheel, focus reveal, resize, reload and travel")
    finally:
        if server.poll() is None:
            if os.name == "nt":
                server.terminate()
            else:
                server.send_signal(signal.SIGINT)
            try:
                server.wait(timeout=10)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()


if __name__ == "__main__":
    (ROOT / ".work").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / ".work", prefix="waystone-") as folder:
        test(Path(folder))
