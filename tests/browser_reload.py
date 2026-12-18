"""Exercise state transfer and rejection in an actual WebAssembly browser game."""

import json
import os
import shutil
import signal
import subprocess
import sys
import tempfile
from pathlib import Path

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]


def check_equipment_edit(page, header, original):
    # Keep the equipped item across a stat change. The new damage should
    # apply to the next turn without unequipping and re-equipping it.
    page.keyboard.press("b")
    page.wait_for_function("rift.inspect().page === 'pack'")
    x, y, w, h = page.evaluate(
        "rift.inspect().ui.controls.find(c => c.id === 'pack.use' && c.actionable).rect_px"
    )
    page.touchscreen.tap(x + w / 2, y + h / 2)
    page.wait_for_function("rift.inspect().equipped === 'gear.ring'")
    initial = page.evaluate("rift.inspect().foe")
    page.keyboard.press("Escape")
    page.wait_for_function("rift.inspect().page === 'field'")
    page.keyboard.press("1")
    page.wait_for_function("rift.inspect().foe === 91")  # 116 - (16 + 9)
    page.keyboard.press("b")
    page.wait_for_function("rift.inspect().page === 'pack'")
    before = page.evaluate("rift.inspect()")
    current = '"Oathkeeper", "+9 strike damage", 8, Group::gear, 9'
    updated = '"Riftkeeper", "+14 strike damage", 8, Group::gear, 14'
    assert original.count(current) == 1
    header.write_text(original.replace(current, updated), encoding="utf-8")
    outcome = page.evaluate("rift.sync()")
    assert outcome["ok"] and outcome["active"] == 8, outcome
    after = page.evaluate("rift.inspect()")
    for key in ("page", "hero", "foe", "energy", "turns", "equipped", "selected"):
        assert after[key] == before[key], key
    ring = next(item for item in after["ui"]["controls"] if item["id"] == "gear.ring")
    assert ring["label"] == "Riftkeeper"
    page.keyboard.press("Escape")
    page.wait_for_function("rift.inspect().page === 'field'")
    page.keyboard.press("1")
    page.wait_for_function("rift.inspect().foe === 61")  # 91 - (16 + 14)
    assert page.evaluate("window.sentinel === 'same document'")
    final = page.evaluate("rift.inspect().foe")
    return [initial - before["foe"], after["foe"] - final]


def check(work):
    project = work / "game"
    shutil.copytree(
        ROOT / "examples/ruins", project, ignore=shutil.ignore_patterns("out", "art", "fonts")
    )
    command = [sys.executable, str(ROOT / "rift"), "dev", "--web", "--project", str(project)]
    host = subprocess.Popen(command, stdout=subprocess.PIPE, text=True)
    try:
        info = json.loads(host.stdout.readline())
        assert info["event"] == "serving"
        with sync_playwright() as playwright:
            browser = playwright.chromium.launch(args=["--enable-unsafe-swiftshader"])
            page = browser.new_page(viewport={"width": 1280, "height": 720}, has_touch=True)
            errors = []
            page.on("pageerror", lambda error: errors.append(str(error)))
            page.goto(info["url"])
            page.wait_for_function("rift.status().active === 1", timeout=240000)
            page.evaluate("window.sentinel = 'same document'")
            page.keyboard.press("2")
            page.wait_for_function("rift.inspect()?.hero === 71")
            page.keyboard.press("b")
            page.wait_for_function("rift.inspect()?.page === 'pack'")
            header = project / "app.hpp"
            old = header.read_text(encoding="utf-8")
            header.write_text(old.replace("Oathkeeper", "Riftkeeper"), encoding="utf-8")
            outcome = page.evaluate("rift.sync()")
            assert outcome["ok"] and outcome["active"] == 2, outcome
            assert page.evaluate("""() => {
                const v = rift.inspect();
                return v.ui.controls.some(c => c.id === 'gear.ring' && c.label === 'Riftkeeper')
                  && v.hero === 71 && v.foe === 138 && v.page === 'pack' && v.ui.focus === 'gear.ring';
            }""")
            page.set_viewport_size({"width": 390, "height": 844})
            page.wait_for_function("rift.inspect()?.ui.bounds_px[2] === 390")
            header.write_text(old.replace("state_schema = 2", "state_schema = 3"), encoding="utf-8")
            outcome = page.evaluate("rift.sync()")
            assert not outcome["ok"] and outcome["attempted"] == 3 and outcome["error"], outcome
            assert page.evaluate("rift.status().active === 2 && rift.inspect().hero === 71")
            page.keyboard.press("Escape")
            page.wait_for_function("rift.inspect()?.page === 'field'")
            assert page.evaluate("rift.inspect().ui.focus === 'pack.open'")
            header.write_text(old, encoding="utf-8")
            page.wait_for_function("rift.status().active === 4")
            assert page.evaluate("""window.sentinel === 'same document' && rift.inspect().hero === 71
                && rift.inspect().page === 'field' && document.querySelectorAll('iframe').length === 1""")
            page.keyboard.press("1")
            page.wait_for_function("rift.inspect().foe === 116")
            # Compilation errors never publish. The active instance stays usable.
            header.write_text(old + "\n#error deliberate_web_reload_test\n", encoding="utf-8")
            outcome = page.evaluate("rift.sync()")
            assert not outcome["ok"] and outcome["build"] == "failed", outcome
            assert page.evaluate("rift.status().active === 4 && rift.inspect().foe === 116")
            page.keyboard.press("b")
            page.wait_for_function("rift.inspect().page === 'pack'")
            header.write_text(old, encoding="utf-8")
            page.wait_for_function("rift.status().active === 5")

            # An aborted child must not hide, steal focus from, or replace the game.
            asset = project / "assets/court.png"
            png = asset.read_bytes()
            asset.write_bytes(b"bad web texture")
            page.wait_for_function(
                "rift.status().attempted === 6 && rift.status().error.includes('opening frame')",
                timeout=12000,
            )
            assert page.evaluate("rift.status().active === 5 && rift.inspect().page === 'pack'")
            page.keyboard.press("Escape")
            page.wait_for_function("rift.inspect().page === 'field'")
            asset.write_bytes(png)
            page.wait_for_function("rift.status().active === 7")
            assert page.evaluate("""window.sentinel === 'same document' && rift.inspect().foe === 116
                && rift.inspect().page === 'field' && document.querySelectorAll('iframe').length === 1""")
            damage = check_equipment_edit(page, header, old)
            assert damage == [25, 30], damage
            assert not errors, errors
            print(
                json.dumps(
                    {
                        "same_document": True,
                        "active": page.evaluate("rift.status().active"),
                        "strike_damage": damage,
                        "rejection_recovered": True,
                        "foe": page.evaluate("rift.inspect().foe"),
                    }
                )
            )
            browser.close()
    finally:
        if host.poll() is None:
            if os.name == "nt":
                host.terminate()
            else:
                host.send_signal(signal.SIGINT)
            try:
                host.wait(5)
            except subprocess.TimeoutExpired:
                host.kill()
                host.wait()


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    (ROOT / ".work").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / ".work", prefix="web-test-") as folder:
        check(Path(folder))
