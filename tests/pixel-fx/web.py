"""Run the single-file Spellwell build offline with touch, keyboard and resize."""

import argparse
import json
from pathlib import Path

from playwright.sync_api import sync_playwright


def run(path: Path, shots: Path):
    shots.mkdir(exist_ok=True, parents=True)
    uri = path.resolve().as_uri()
    errors = []
    frames = []
    with sync_playwright() as runtime:
        browser = runtime.chromium.launch(args=["--enable-unsafe-swiftshader"])
        page = None
        try:
            page = browser.new_page(
                viewport={"width": 1280, "height": 720}, has_touch=True, offline=True
            )
            page.set_default_timeout(15000)
            page.on("pageerror", lambda err: errors.append(str(err)))
            page.on(
                "request",
                lambda req: errors.append(req.url[:80]) if req.url != uri else None,
            )
            page.goto(uri, wait_until="load")
            page.wait_for_selector("#status", state="hidden")

            def expect(predicate):
                page.wait_for_function(
                    "() => {const s = window.rift?.inspect();"
                    "return s && s.ui.error === 'ok' && (" + predicate + ");}"
                )

            def tap(key):
                rect = page.evaluate(
                    """key => window.rift.inspect().ui.controls.find(
                    c => c.id === key && c.actionable)?.rect_px""",
                    key,
                )
                assert rect, key
                x, y, w, h = rect
                rev = page.evaluate("window.rift.inspect().ui.revision")
                page.touchscreen.tap(x + w / 2, y + h / 2)
                expect(f"s.ui.revision > {rev} && !s.ui.capture")

            def save(name):
                page.screenshot(path=shots / (name + ".png"))
                state = page.evaluate("window.rift.inspect()")
                frames.append({k: v for k, v in state.items() if k != "ui"})

            expect("s.spell === 'spell.fire' && !s.paused && s.ui.batches === 1")
            initial = page.evaluate("window.rift.inspect().time_ms")
            expect(f"s.time_ms !== {initial}")
            page.keyboard.press("2")
            expect("s.spell === 'spell.storm'")
            tap("jump.impact")
            expect("s.paused && s.time_ms === 480")
            page.keyboard.press("5")
            expect("s.time_ms === 496 && s.ui.focus === 'time.step'")
            save("web-storm")
            tap("palette.next")
            expect("s.palette === 'JADE'")
            tap("seed.next")
            expect("s.seed === 42")
            tap("load.next")
            expect("s.ember_request === 2048")
            tap("load.next")
            expect(
                "s.dropped === 12288 && s.seed === 42 && s.palette === 'JADE' && !s.omitted"
            )
            page.set_viewport_size({"width": 390, "height": 844})
            expect("s.ui.bounds_px[2] === 390 && s.time_ms === 496")
            tap("spell.gate")
            expect("s.spell === 'spell.gate' && s.paused && s.time_ms === 0")
            tap("jump.decay")
            expect("s.time_ms === 1770 && s.phase === 'decay'")
            save("web-gate")
            tap("view.toggle")
            expect("s.cinema && s.ui.controls.length === 1")
            tap("view.toggle")
            expect("!s.cinema && s.ui.controls.length === 13")
            page.set_viewport_size({"width": 844, "height": 390})
            expect("s.ui.bounds_px[2] === 844 && s.ui.bounds_px[3] === 390")
            tap("load.next")
            expect("s.ember_request === 64")
            tap("spell.fire")
            expect("s.spell === 'spell.fire' && s.time_ms === 0")
            tap("jump.impact")
            expect("s.dropped === 0 && s.time_ms === 420 && s.paused")
            tap("time.pause")
            expect("!s.paused && s.time_ms !== 420")
            assert not errors, errors
            print(
                json.dumps(
                    {"offline": True, "browser": browser.version, "frames": frames},
                    indent=2,
                )
            )
        except Exception:
            if page and not page.is_closed():
                print(page.evaluate("window.rift?.inspect()"))
                page.screenshot(path=shots / "web-failure.png")
            raise
        finally:
            browser.close()


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("these checks require Python assertions")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html", type=Path)
    parser.add_argument("shots", type=Path)
    args = parser.parse_args()
    run(args.html, args.shots)
