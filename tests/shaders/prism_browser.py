"""Test Prism as an offline file with mouse, keyboard, touch and WebGL 2."""

import argparse
from itertools import combinations
from pathlib import Path

from browser import startup
from pixels import changed, rgb
from playwright.sync_api import sync_playwright


def exercise(browser, path, output, touch):
    width, height = (390, 844) if touch else (1280, 720)
    page = browser.new_page(
        viewport={"width": width, "height": height},
        device_scale_factor=2 if touch else 1,
        has_touch=touch,
        is_mobile=touch,
        offline=True,
    )
    errors = []
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on(
        "console", lambda msg: errors.append(msg.text) if msg.type == "error" else None
    )
    page.on(
        "request",
        lambda req: (
            errors.append(req.url) if req.url.startswith(("http:", "https:")) else None
        ),
    )
    page.goto(path.as_uri())
    page.wait_for_function("window.rift && rift.phase() !== 'loading'", timeout=30000)
    assert page.evaluate("rift.phase()") == "ready", errors

    def state():
        return page.evaluate("rift.inspect()")

    def until(condition):
        page.wait_for_function(
            f"()=>{{const s=rift.inspect(); return {condition};}}", timeout=8000
        )

    def tap(control):
        ui = state()["ui"]
        item = next(c for c in ui["controls"] if c["id"] == control)
        assert item["actionable"]
        x, y, w, h = item["rect_px"]
        tap_at = page.touchscreen.tap if touch else page.mouse.click
        tap_at(
            (x + w / 2) * width / ui["bounds_px"][2],
            (y + h / 2) * height / ui["bounds_px"][3],
        )

    until("s.time > 0 && s.ui.materials === 4")
    tap("pause")
    until("s.paused")
    frozen = state()
    assert len(frozen["ui"]["controls"]) == 16
    assert all(c["actionable"] for c in frozen["ui"]["controls"])
    if touch:
        page.touchscreen.tap(117, 460)
        until("s.casts===1")
        assert abs(state()["aim"][0] - 3000) < 50
        tap("next")
        tap("ember")
        tap("outline")
        until("s.subject==='guardian' && s.color==='ember' && s.effect==='outline'")
        page.screenshot(path=output / "touch.png")
        width, height = height, width
        page.set_viewport_size({"width": width, "height": height})
        until("s.ui.bounds_px[2] > s.ui.bounds_px[3]")
        assert all(c["actionable"] for c in state()["ui"]["controls"])
        tap("previous")
        tap("orchid")
        tap("duotone")
        until("s.subject==='ranger' && s.color==='orchid' && s.effect==='duotone'")
        page.screenshot(path=output / "rotated.png")
    else:
        page.mouse.move(300, 250)
        page.mouse.down()
        page.mouse.move(720, 409, steps=4)
        until("s.ui.capture==='cast'")
        assert state()["casts"] == 0
        page.mouse.up()
        until("s.casts===1 && s.ui.capture===''")
        assert abs(state()["aim"][0] - 5625) < 10
        frames = []
        for index, effect in enumerate(
            ("aura", "outline", "shine", "flash", "dissolve", "duotone"), 1
        ):
            page.keyboard.press(str(index))
            until(f"s.effect==='{effect}'")
            path = output / f"{effect}.png"
            page.screenshot(path=path)
            frames.append((effect, rgb(path)))
        # Compare only the actor, away from the controls and the level's light.
        for (x, a), (y, b) in combinations(frames, 2):
            assert changed(a, b, (515, 146, 250, 229)) > 800, (x, y)
    for control in ("water", "lights"):
        tap(control)
        until(f"!s.{control}")
    tap("compare")
    until("s.original && !s.ui.materials")
    tap("compare")
    until("!s.original && s.ui.materials===1")
    assert state()["time"] == frozen["time"]
    tap("pause")
    until(f"!s.paused && s.time!={frozen['time']}")
    assert not errors, errors
    page.close()
    print(
        "Prism offline",
        "touch and rotation"
        if touch
        else "mouse, keyboard and six distinct sprite readbacks",
        "OK",
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("html", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--channel", help="Installed Chromium channel, e.g. chrome")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with sync_playwright() as p:
        browser = p.chromium.launch(channel=args.channel)
        startup(browser, args.html.resolve(), args.output)
        for touch in (False, True):
            exercise(browser, args.html.resolve(), args.output, touch)
        browser.close()


if __name__ == "__main__":
    main()
