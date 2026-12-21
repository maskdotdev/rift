"""Browser acceptance tests for the release site. Run with the web_smoke Playwright environment."""

import argparse
import os
import shlex
import subprocess
import sys
from contextlib import nullcontext
from pathlib import Path
from urllib.parse import urlsplit

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools.web_smoke import source


def check(page, url):
    errors = []
    requests = []
    page.on("request", lambda req: requests.append(req.url))
    page.add_init_script("window.open = url => window.lastLink = url")
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.set_default_timeout(16000)
    page.goto(url)

    def expect(condition):
        page.wait_for_function(
            "() => {const s = window.rift?.inspect(); return s?.ui.error === 'ok' && ("
            + condition
            + ");}"
        )

    def center(key):
        return page.evaluate(
            """key => {
            const [x,y,w,h] = rift.inspect().ui.controls.find(c => c.id === key && c.enabled).rect_px;
            const canvas = document.querySelector("canvas");
            const r = canvas.getBoundingClientRect();
            return [r.left+(x+w/2)*r.width/canvas.width, r.top+(y+h/2)*r.height/canvas.height];
        }""",
            key,
        )

    def tap(key):
        expect(f"s.ui.controls.some(c => c.id === '{key}' && c.actionable)")
        revision = page.evaluate("rift.inspect()?.ui.revision")
        page.touchscreen.tap(*center(key))
        expect(f"s.ui.revision > {revision} && !s.ui.capture")

    expect("s.page === 'home' && s.workload === 4096 && s.fps > 0")
    assert "Rift" in page.title() and page.url == url + "/"
    # Idle work starts after the first frame. The artwork is already on the GPU
    # when Vault opens, even after navigating between several other scenes.
    page.wait_for_function(
        "() => performance.getEntriesByName('rift-vault-ready').length === 1"
    )
    assert page.evaluate("""() => {
        const [first] = performance.getEntriesByName('rift-ready');
        const [art] = performance.getEntriesByType('resource').filter(r => r.name.endsWith('/items.webp'));
        return art.startTime >= first.startTime && rift.inspect()?.page === 'home' &&
            document.querySelector('#notice').hidden;
    }""")
    assert len(page.screenshot()) > 30000
    page.keyboard.press("Tab")
    expect("s.ui.focus === 'site.enter' && s.ui.navigation")
    tap("site.github")
    assert page.evaluate("window.lastLink") == "https://github.com/maskdotdev/rift"
    tap("site.boost")
    expect("s.boost && s.page === 'home'")
    page.mouse.move(*center("site.enter"))
    page.mouse.down()
    page.evaluate("window.dispatchEvent(new Event('blur'))")
    page.mouse.up()
    expect("!s.ui.capture && s.page === 'home'")
    tap("site.enter")
    expect("s.page === 'lab' && s.scene === 'Orbit' && location.hash === '#orbit'")
    tap("load.low")
    expect("s.workload === 256")
    page.keyboard.press("7")
    expect("s.scene === 'City' && location.hash === '#city'")
    tap("city.dawn")
    tap("load.high")
    expect(
        "s.workload === 196 && s.ui.controls.some(c => c.id === 'city.dawn' && c.selected)"
    )
    page.go_back()
    expect("s.page === 'home'")
    page.go_forward()
    expect("s.scene === 'City' && s.page === 'lab' && s.workload === 196")
    tap("site.home")
    expect("s.page === 'home'")
    page.set_viewport_size({"width": 390, "height": 844})
    expect("s.ui.bounds_px[2] < s.ui.bounds_px[3]")
    tap("scene.pond")
    expect("s.scene === 'Pond' && location.hash === '#pond'")
    tap("pond.feed")
    tap("motion.pause")
    expect("s.paused && s.ui.controls.some(c => c.id === 'pond.feed' && c.selected)")
    frozen = page.evaluate("rift.inspect()")
    page.wait_for_timeout(125)
    assert page.evaluate("rift.inspect()?.ui.revision") == frozen["ui"]["revision"]
    tap("motion.step")
    expect(f"s.paused && s.time_ms === {(frozen['time_ms'] + 16) % 120000}")
    assert sum("items.webp" in r for r in requests) == 1
    tap("scene.vault")
    assert sum("items.webp" in r for r in requests) == 1
    tap("vault.last")
    tap("slot.1000000")
    expect("s.selected_slot === 1000000")
    page.set_viewport_size({"width": 844, "height": 390})
    expect("s.ui.bounds_px[2] > s.ui.bounds_px[3] && s.selected_slot === 1000000")
    page.keyboard.press("Escape")
    expect("s.page === 'home'")
    page.goto(url + "/#loom")
    expect("s.page === 'lab' && s.scene === 'Loom'")
    tap("load.high")
    expect("s.ui.batches >= 512")
    page.reload()
    expect("s.page === 'lab' && s.scene === 'Loom'")
    tap("scene.flare")
    tap("flare.finale")
    expect(
        "s.scene === 'Flare' && s.ui.controls.some(c => c.id === 'flare.finale' && c.selected)"
    )
    assert not errors, errors
    assert all(r.startswith(url + "/") for r in requests), requests
    page.close()


def idle_vault(browser, url):
    # Control the idle deadline and the response independently of frame cadence.
    def home(setup=""):
        page = browser.new_page(reduced_motion="reduce")
        page.set_default_timeout(10000)
        page.add_init_script(
            """window.idleJobs = [];
            window.requestIdleCallback = (fn, options) => {
                window.idleTimeout = options?.timeout;
                return idleJobs.push(fn);
            };
            window.runIdle = () => idleJobs.splice(0).forEach(fn => fn({timeRemaining:()=>20}));
            """
            + setup
        )
        requests = []
        page.on(
            "request",
            lambda r: requests.append(r.url) if r.url.endswith("/items.webp") else None,
        )
        page.goto(url)
        page.wait_for_function("() => window.rift?.inspect()?.paused")
        return page, requests

    page, requests = home()
    page.wait_for_function("() => idleJobs.length > 0")
    assert not requests and page.evaluate("idleTimeout > 0 && idleTimeout < 10000")
    pending = []
    page.route("**/items.webp", pending.append)
    with page.expect_request("**/items.webp"):
        page.evaluate("runIdle()")
    page.keyboard.press("7")
    page.wait_for_function("() => rift.inspect()?.scene === 'City'")
    assert not page.locator("#notice").is_visible()
    page.keyboard.press("2")
    page.wait_for_function("() => rift.phase() === 'waiting'")
    assert page.evaluate("!rift.inspect() && location.hash === '#city'")
    assert len(pending) == 1
    pending[0].continue_()
    page.wait_for_function("() => rift.inspect()?.scene === 'Vault'")
    assert len(requests) == 1 and not page.locator("#notice").is_visible()
    page.close()

    # A hidden tab waits for a visible idle period. Leaving Vault during that
    # request must not navigate back to Vault when the upload finishes.
    page, requests = home()
    page.wait_for_function("() => idleJobs.length > 0")
    page.evaluate("""() => {
        Object.defineProperty(document, 'hidden', {configurable: true, value: true});
        runIdle();
        delete document.hidden;
        document.dispatchEvent(new Event('visibilitychange'));
    }""")
    assert not requests and page.evaluate("idleJobs.length === 1")
    pending = []
    page.route("**/items.webp", pending.append)
    with page.expect_request("**/items.webp"):
        page.evaluate("runIdle()")
    page.keyboard.press("2")
    page.wait_for_function("() => rift.phase() === 'waiting'")
    page.keyboard.press("Escape")
    page.wait_for_function("() => rift.inspect()?.page === 'home'")
    revision = page.evaluate("rift.inspect().ui.revision")
    pending[0].continue_()
    page.wait_for_function(
        "() => performance.getEntriesByName('rift-vault-ready').length === 1"
    )
    assert page.evaluate("rift.inspect().ui.revision") == revision
    assert not page.locator("#notice").is_visible()
    page.keyboard.press("2")
    page.wait_for_function("() => rift.inspect()?.scene === 'Vault'")
    assert len(requests) == 1
    page.close()

    # A fast click wins the race against the queued idle callback.
    page, requests = home()
    page.wait_for_function("() => idleJobs.length > 0")
    page.keyboard.press("2")
    page.wait_for_function("() => rift.inspect()?.scene === 'Vault'")
    page.evaluate("runIdle()")
    page.keyboard.press("Escape")
    page.wait_for_function("() => rift.inspect()?.page === 'home'")
    assert len(requests) == 1
    page.close()

    # A speculative failure is silent and an explicit visit can retry.
    page, requests = home()
    page.wait_for_function("() => idleJobs.length > 0")
    page.route("**/items.webp", lambda r: r.abort(), times=1)
    with page.expect_event(
        "requestfailed", predicate=lambda r: r.url.endswith("/items.webp")
    ):
        page.evaluate("runIdle()")
    page.keyboard.press("7")
    page.wait_for_function("() => rift.inspect()?.scene === 'City'")
    assert not page.locator("#notice").is_visible()
    page.keyboard.press("2")
    page.wait_for_function("() => rift.inspect()?.scene === 'Vault'")
    assert len(requests) == 2
    page.close()

    page, requests = home(
        "Object.defineProperty(navigator,'connection',{value:{saveData:true}})"
    )
    page.evaluate("runIdle()")
    page.keyboard.press("7")
    page.wait_for_function("() => rift.inspect()?.scene === 'City'")
    assert not requests
    page.keyboard.press("2")
    page.wait_for_function("() => rift.inspect()?.scene === 'Vault'")
    assert len(requests) == 1
    page.close()

    page, requests = home("window.requestIdleCallback = undefined")
    page.wait_for_function(
        "() => performance.getEntriesByName('rift-vault-ready').length === 1"
    )
    assert len(requests) == 1 and page.evaluate("rift.inspect()?.page === 'home'")
    page.close()


def reader_density(browser, url):
    # Resampling the whole canvas blurs every stem, even at an integer DPR.
    # Exercise a Retina laptop and a 3x phone, including the drawing buffer.
    for w, h, scale in [(1728, 1050, 2), (390, 844, 3)]:
        page = browser.new_page(viewport={"width": w, "height": h}, device_scale_factor=scale,
                                reduced_motion="reduce")
        page.goto(url + "/docs/project/")
        page.wait_for_function("() => window.rift?.inspect()?.page === 'docs'")
        dimensions = page.locator("canvas").evaluate("""canvas => {
            const gl = canvas.getContext('webgl2');
            return [gl.drawingBufferWidth, gl.drawingBufferHeight];
        }""")
        assert dimensions == [w * scale, h * scale], dimensions
        if scale == 2:
            session = page.context.new_cdp_session(page)
            for density, key in [(1, "End"), (2, "Home")]:
                session.send("Emulation.setDeviceMetricsOverride", {
                    "width": w, "height": h, "deviceScaleFactor": density, "mobile": False,
                })
                # CDP changes devicePixelRatio and resolution.matches silently,
                # without a media-query change or a CSS resize. Wake the idle
                # reader through ordinary input, leaving the viewport alone.
                page.keyboard.press(key)
                page.wait_for_function("""d => {
                    const c = document.querySelector("canvas"), gl = c.getContext("webgl2");
                    return devicePixelRatio === d && gl.drawingBufferWidth === c.clientWidth * d &&
                        gl.drawingBufferHeight === c.clientHeight * d && rift.inspect()?.ui.error === 'ok';
                }""", arg=density, timeout=5000)
            session.detach()
        page.close()


def reader(browser, url, axe=None):
    # Layout, scrolling, focus and every link kind are covered natively by
    # tests/reader.cpp. This covers the browser glue: routes, history, the
    # accessible page, the clipboard and the fallbacks.
    context = browser.new_context(viewport={"width": 1280, "height": 720}, has_touch=True)
    context.grant_permissions(["clipboard-read", "clipboard-write"])
    page = context.new_page()
    errors, requests = [], []
    page.on("request", lambda r: requests.append(r.url))
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.add_init_script("window.open = url => window.lastLink = url")
    page.set_default_timeout(16000)

    def audit(label):
        if not axe:
            return
        if not page.evaluate("!!window.axe"):
            page.add_script_tag(path=axe)
        problems = page.evaluate("""async () => {
            const report = await axe.run(document, {
                runOnly: {type: "tag", values: ["wcag2a","wcag2aa","wcag21a","wcag21aa","wcag22aa"]},
            });
            return report.violations.map(v => [v.id, v.nodes.slice(0,3).map(n => [n.target, n.failureSummary])]);
        }""")
        assert not problems, (label, problems)
        print(f"axe: {label} passed")

    def expect(condition):
        page.wait_for_function(
            "() => {const s = window.rift?.inspect(); return s?.page === 'docs' && s.ui.error === 'ok' && ("
            + condition
            + ");}"
        )

    # The center of the first actionable control that passes test, in CSS pixels.
    def control(test):
        return page.wait_for_function(
            "() => { const c = rift.inspect()?.ui.controls.find(c => c.actionable && ("
            + test
            + """));
            if (!c) return null;
            const canvas = document.querySelector("canvas"), r = canvas.getBoundingClientRect();
            const [x, y, w, h] = c.rect_px;
            return [c.id, r.left + (x + w / 2) * r.width / canvas.width, r.top + (y + h / 2) * r.height / canvas.height];
        }"""
        ).json_value()

    def click(test):
        name, x, y = control(test)
        page.mouse.click(x, y)
        return name

    # The home page's Quick start opens the tutorial in the same tab.
    page.goto(url)
    page.wait_for_function("() => window.rift?.inspect()?.page === 'home'")
    page.mouse.click(*control("c.id === 'site.start'")[1:])
    page.wait_for_url(url + "/docs/tutorial/")
    expect("s.current >= 0 && !s.phone")
    assert page.title().startswith("Build your first game")
    assert page.get_by_role("button", name="Rewind spell", exact=True).count() == 1
    assert page.get_by_role("button", name="Cast Fire", exact=True).count() == 1
    assert page.evaluate("document.querySelector('#intro').classList.contains('sr')")
    assert page.get_by_role("heading", name="Draw one frame").count() == 1
    travel = page.get_by_role("button", name="Travel to Harbor")
    travel.focus()
    expect("s.ui.focus === 'demo.travel'")
    page.keyboard.press("Enter")
    expect("s.demo === 'Traveling' && s.running")
    assert page.evaluate("document.activeElement.id") == "demo.status"
    expect("s.demo === 'Harbor' && !s.running && s.ui.focus === 'demo.harbor'")
    assert page.evaluate("document.activeElement.id") == "demo.harbor"
    assert page.get_by_role("button", name="Arrived at Harbor").is_disabled()
    click("c.id === 'spell.rewind'")
    expect("s.trip_rewinding && s.trip > 0")
    expect("s.demo === 'Grove' && !s.running")
    click("c.label === 'Choose Reef'")
    click("c.label === 'Travel'")
    expect("s.demo === 'Reef' && s.trip === 1")
    click("c.label === 'Pause halfway'")
    expect("s.demo.startsWith('Halfway') && s.trip === .5 && s.paused && !s.running")
    assert "375 ms" in page.locator('[id="demo.status"]').inner_text()
    assert page.get_by_role("button", name="Continue to Reef").is_enabled()
    click("c.id === 'demo.travel'")
    expect("s.demo === 'Reef' && !s.paused")
    click("c.label === 'Rewind trip'")
    expect("s.demo === 'Grove' && !s.running")
    audit("interactive guide")

    # The map is virtualized. Arriving offscreen must still re-enable the
    # waypoints in the article's Tab order and update the travel label.
    click("c.label === 'Travel'")
    expect("s.demo === 'Traveling' && s.running")
    page.locator("canvas").focus()
    page.keyboard.press("End")
    expect("s.offset === s.max && s.demo === 'Reef' && !s.running")
    assert page.locator('[id="demo.grove"]').is_enabled()
    assert page.get_by_role("button", name="Arrived at Reef").is_disabled()
    click("c.id === 'spell.rewind'")
    expect("s.offset === s.max && s.demo === 'Grove' && !s.running")
    assert page.get_by_role("button", name="Travel to Reef").is_enabled()
    page.locator('[id="demo.grove"]').focus()
    expect("s.ui.focus === 'demo.grove'")
    page.locator("canvas").focus()
    page.keyboard.press("Home")
    expect("s.offset === 0")

    # Wheel over the page, then follow a sidebar entry without reloading.
    page.evaluate("window.kept = true")
    page.mouse.move(800, 400)
    page.mouse.wheel(0, 600)
    expect("s.offset >= 500")
    offset = page.evaluate("rift.inspect().offset")
    click("c.id.startsWith('docs.nav.') && c.label === 'Project guide'")
    page.wait_for_url(url + "/docs/project/")
    expect("s.offset === 0")
    assert page.evaluate("window.kept") and page.title().startswith("Build a Rift project")
    assert page.locator("#article h1").text_content() == "Build a Rift project"

    # An external link opens a new tab. Back returns to the same place.
    link = click(
        "c.id.startsWith('docs.link.') && "
        "document.getElementById(c.id.replace(/(\\.\\d+)\\.\\d+$/, '$1'))?.origin !== location.origin"
    )
    href = page.evaluate(f"document.getElementById('{link}'.replace(/(\\.\\d+)\\.\\d+$/, '$1')).href")
    page.wait_for_function("href => window.lastLink === href", arg=href)
    assert page.url == url + "/docs/project/"
    page.go_back()
    page.wait_for_url(url + "/docs/tutorial/")
    expect(f"Math.abs(s.offset - {offset}) < 1")
    assert page.evaluate("window.kept")

    assert page.evaluate("document.activeElement.id") == "article"
    page.locator("canvas").focus()
    # Tab from the canvas enters the page's own Tab order, which moves Rift's
    # focus. A copy button follows its code block and uses the clipboard.
    page.keyboard.press("Tab")
    expect("s.ui.focus === 'site.home' && s.ui.navigation")
    page.keyboard.press("Tab")
    expect("s.ui.focus === 'site.lab'")
    copy = page.locator("#intro button[id^='docs.copy.']").nth(1)
    copy.focus()
    expect("s.ui.focus === 'docs.copy.1'")
    page.keyboard.press("Enter")
    code = page.locator('[id="docs.code.1"]').text_content()
    page.wait_for_function("code => navigator.clipboard.readText().then(t => t === code)", arg=code)
    assert copy.text_content() == "Copied" and page.evaluate("document.activeElement.id") == "docs.copy.1"

    # A heading link stays on the page and scrolls to the section.
    page.goto(url + "/docs/tutorial/#check-before-you-share")
    expect("s.offset > 0")
    page.set_viewport_size({"width": 390, "height": 844})
    expect("s.phone && !s.menu")
    click("c.id === 'docs.menu'")
    expect("s.menu")
    click("c.id.startsWith('docs.nav.') && c.label === 'Agent commands'")
    page.wait_for_url(url + "/docs/agents/")
    expect("!s.menu && s.phone")
    # The menu and its expanded state exist in the accessibility tree too.
    menu = page.get_by_role("button", name="Open the documentation menu")
    assert menu.count() == 1 and page.get_by_role("navigation", name="Documentation").count() == 0
    menu.focus()
    page.keyboard.press("Enter")
    expect("s.menu")
    assert page.locator('[id="docs.menu"]').get_attribute("aria-expanded") == "true"
    audit("phone menu")
    page.locator("#skip").focus()
    page.keyboard.press("Enter")
    expect("!s.menu && s.offset === 0")
    assert page.evaluate("document.activeElement.id") == "article"
    menu.focus()
    page.keyboard.press("Enter")
    expect("s.menu")
    page.keyboard.press("Escape")
    expect("!s.menu")
    assert page.evaluate("document.activeElement.id") == "docs.menu"

    def compiled(code):
        compiler = shlex.split(os.environ.get("CXX", "c++"))
        subprocess.run(
            [*compiler, "-std=c++20", "-I", ROOT / "include", "-x", "c++", "-fsyntax-only", "-"],
            input=code, text=True, check=True,
        )

    page.set_viewport_size({"width": 1280, "height": 800})
    page.goto(url + "/docs/tutorial/#rewind-a-spell")
    expect("s.offset > 0 && !s.hits && !s.running")
    assert page.get_by_role("button", name="Rewind trip", exact=True).count() == 1
    assert page.get_by_role("button", name="Pause halfway", exact=True).count() == 1
    page.emulate_media(media="print")
    assert "Choose Reef and press Travel" in page.locator("#article > p").first.inner_text()
    assert "Cast Fire at this heading" in page.locator("#article").inner_text()
    assert page.locator("#lesson").is_hidden() and page.locator("#trace").is_hidden()
    page.emulate_media(media="screen")
    expect("!s.phone")
    title = {"x": 398, "y": 175, "width": 331, "height": 117}
    page.mouse.move(1, 1)
    intact = page.screenshot(clip=title)
    click("c.label === 'Cast Fire'")
    expect("s.spell_running && s.hits === 1 && s.spell_ms > 450")
    click("c.label === 'Show flames at 601 ms'")
    expect("s.spell_ms === 601 && !s.spell_running && s.hits === 1")
    peak = page.screenshot(clip=title)
    assert peak != intact
    click("c.label === 'Show impact at 318 ms'")
    expect("s.spell_ms === 318 && !s.running")
    slider = page.get_by_role("slider", name="Spell time in milliseconds")
    assert slider.input_value() == "318"
    slider.fill("601")
    expect("s.spell_ms === 601 && s.spell_age === 601")
    assert page.screenshot(clip=title) == peak
    slider.focus()
    page.keyboard.press("ArrowLeft")
    expect("s.spell_ms === 600")
    _, x, y = control("c.id === 'lesson.dial'")
    page.mouse.move(x + 57, y)
    page.mouse.down()
    page.mouse.move(x, y - 57)
    page.mouse.up()
    expect("!s.running && Math.abs(s.spell_ms - 150) < 4")
    slider.focus()
    page.keyboard.press("End")
    expect("s.spell_ms === 1380 && s.spell_end === 1380")
    _, x, y = control("c.id === 'lesson.time'")
    page.mouse.move(x, y)
    page.mouse.down()
    expect("Math.abs(s.spell_ms - 690) < 3")
    page.mouse.move(x - 90, y)
    expect("s.spell_ms < 550 && s.spell_ms > 400")
    page.mouse.up()
    slider.fill("601")
    expect("s.spell_ms === 601 && !s.running")
    click("c.id === 'lesson.copy'")
    page.wait_for_function("() => navigator.clipboard.readText().then(t => t.includes('age_ms = 601'))")
    snippet = page.evaluate("navigator.clipboard.readText()")
    assert "lib::Kind::inferno" in snippet and "elemental::sample" in snippet and "lib::full_marks" in snippet
    compiled(snippet)
    click("c.id === 'lesson.play'")
    expect("s.spell_running && s.spell_ms > 660")
    click("c.id === 'lesson.play'")
    expect("!s.running && s.spell_ms > 660")
    # The second strike lands in the very paragraph giving the instruction.
    page.mouse.click(771, control("c.label === 'Cast Fire'")[2])
    expect("s.hits === 2 && s.spell_age > 460 && s.spell_ms > s.spell_age")
    audit("tutorial, two casts")
    click("c.label === 'Rewind spell'")
    expect("s.rewinding && s.spell_ms > 0")
    expect("!s.running && !s.hits && s.spell_ms === 0 && s.step.includes('restored')")
    assert page.screenshot(clip=title) == intact
    assert "Tap another word in this paragraph" in page.locator("#article").inner_text()
    page.emulate_media(reduced_motion="reduce")
    click("c.label === 'Cast Fire'")
    expect("s.hits === 1 && !s.running && s.spell_ms === s.spell_end")
    click("c.label === 'Show flames at 601 ms'")
    expect("s.spell_ms === 601 && !s.running")
    assert page.screenshot(clip=title) == peak
    click("c.label === 'Rewind spell'")
    expect("!s.running && !s.hits && s.spell_ms === 0")
    assert page.screenshot(clip=title) == intact
    # The glyph material survives the last particle. Each spell has a
    # distinct result and seeking back to its peak reproduces the same ink.
    finishes = set()
    for name, age in [("fire", 601), ("frost", 621), ("bolt", 407), ("void", 782)]:
        click(f"c.id === 'spell.{name}'")
        expect("s.hits === 1 && !s.running && s.spell_ms === s.spell_end")
        end = page.screenshot(clip=title)
        assert end != intact and end not in finishes
        finishes.add(end)
        slider.fill(str(age))
        expect(f"s.spell_age === {age} && !s.running")
        sample = page.screenshot(clip=title)
        assert sample not in (intact, end)
        slider.fill("0")
        expect("s.spell_age === 0")
        assert page.screenshot(clip=title) == intact
        slider.fill(str(age))
        expect(f"s.spell_age === {age}")
        assert page.screenshot(clip=title) == sample
        click("c.id === 'spell.rewind'")
        expect("!s.running && !s.hits")
        assert page.screenshot(clip=title) == intact
    page.emulate_media(reduced_motion="no-preference")
    # Selecting a named frame inspects that cast even when a newer
    # spell overlaps it. The copied function must match the live code.
    click("c.label === 'Show impact at 318 ms'")
    expect("s.spell_ms === 318 && !s.running")
    click("c.id === 'spell.bolt'")
    expect("s.hits === 2 && s.spell_effect === 'thunder'")
    click("c.label === 'Show flames at 601 ms'")
    expect("s.hits === 2 && s.spell_age === 601 && s.spell_effect === 'inferno'")
    page.evaluate("navigator.clipboard.writeText('')")
    click("c.id === 'lesson.copy'")
    page.wait_for_function("s => navigator.clipboard.readText().then(t => t === s)", arg=snippet)
    click("c.id === 'spell.rewind'")
    expect("!s.running && !s.hits")
    page.locator('[id="trace.duration"]').focus()
    expect("s.ui.focus === 'trace.duration'")
    page.keyboard.press("Enter")
    click("c.id === 'trace.run'")
    expect("s.check.startsWith('Failed')")
    click("c.id === 'trace.wait'")
    click("c.id === 'trace.run'")
    expect("s.check.startsWith('Passed')")
    assert "Passed" in page.locator('[id="trace.outcome"]').text_content()
    audit("travel time check")

    page.goto(url + "/docs/")
    expect("!s.running && !s.hits")
    assert page.get_by_role("button", name="Rewind", exact=True).count() == 1
    page.mouse.move(1, 1)
    title = {"x": 414, "y": 151, "width": 200, "height": 111}
    before = page.screenshot(clip=title)
    layouts = page.evaluate("rift.inspect().layouts")
    source_text = page.locator("#article h1").text_content()
    click("c.id === 'spell.fire'")
    expect("s.hits === 1 && s.running")
    page.wait_for_function("() => document.getElementById('summary').textContent.includes('1 of 8')")
    expect("s.spell_ms > 830")
    click("c.id === 'spell.rewind'")
    expect("s.rewinding")
    expect("!s.running && !s.hits")
    assert "restored" in page.locator("#summary").text_content()
    assert page.locator('[id="spell.fire"]').is_enabled()
    click("c.id === 'spell.bolt'")
    expect("s.hits === 1 && !s.running")
    assert page.screenshot(clip=title) != before
    assert source_text == page.locator("#article h1").text_content()
    page.mouse.click(649, 623)
    expect("s.hits === 2 && s.spell_age > 420")
    click("c.id === 'spell.rewind'")
    expect("s.rewinding")
    page.mouse.move(1, 1)
    expect(f"!s.rewinding && !s.running && s.hits === 0 && s.offset === 0 && s.layouts === {layouts}")
    assert page.screenshot(clip=title) == before
    page.emulate_media(reduced_motion="reduce")
    page.goto(url + "/docs/")
    expect("!s.running && !s.hits")
    page.locator('[id="spell.fire"]').focus()
    expect("s.ui.focus === 'spell.fire'")
    page.keyboard.press("ArrowRight")
    expect("s.ui.focus === 'spell.frost'")
    assert page.evaluate("document.activeElement.id") == "spell.frost"
    for key in ("ArrowUp", "ArrowRight", "ArrowDown", "Escape"):
        page.keyboard.press(key)
    expect("!s.hits && s.ui.focus === 'spell.frost'")
    page.locator('[id="spell.frost"]').focus()
    page.keyboard.press("Space")
    expect("s.hits === 1 && !s.running && s.spell_effect === 'glacier'")
    page.locator('[id="spell.rewind"]').focus()
    page.keyboard.press("Enter")
    expect("!s.hits && !s.running")
    # Aim at real body text, with the heading outside the blast radius.
    page.locator('[id="spell.frost"]').focus()
    expect("s.ui.focus === 'spell.frost'")
    paragraph = {"x": 535, "y": 600, "width": 425, "height": 88}
    intact = page.screenshot(clip=paragraph)
    heading = page.screenshot(clip=title)
    for key in ["ArrowUp"] + ["ArrowDown"] * 7 + ["Enter"]:
        page.keyboard.press(key)
    expect("s.hits === 1 && !s.running")
    assert page.screenshot(clip=paragraph) != intact
    assert page.screenshot(clip=title) == heading
    click("c.id === 'spell.rewind'")
    expect("!s.hits && !s.running")
    assert page.screenshot(clip=paragraph) == intact
    page.set_viewport_size({"width": 320, "height": 568})
    expect("s.phone")
    page.touchscreen.tap(*control("c.id === 'spell.fire'")[1:])
    expect("s.hits === 1")
    page.touchscreen.tap(89, 111)
    expect("s.hits === 2")
    fire = page.locator('[id="spell.fire"]')
    fire.focus()
    for n in range(3, 9):
        page.keyboard.press("Enter")
        expect(f"s.hits === {n}")
    assert fire.is_disabled() and page.evaluate("document.activeElement.id") == "spell.rewind"
    page.keyboard.press("Space")
    expect("!s.hits && !s.running")
    assert fire.is_enabled()
    page.goto(url + "/docs/project/")
    expect("s.phone && !s.book && !s.menu")
    book = page.locator('[id="docs.spells"]')
    book.focus()
    page.keyboard.press("Enter")
    expect("s.book && s.ui.focus === 'spell.fire'")
    assert page.evaluate("document.activeElement.id") == "spell.fire"
    page.keyboard.press("Escape")
    expect("!s.book && s.ui.focus === 'docs.spells'")
    click("c.id === 'docs.spells'")
    click("c.id === 'spell.void'")
    expect("s.hits === 1 && !s.book && !s.running")
    click("c.id === 'spell.rewind'")
    expect("!s.hits")

    page.set_viewport_size({"width": 1280, "height": 800})
    page.emulate_media(reduced_motion="no-preference")
    page.goto(url + "/docs/fx-library/")
    expect("s.running && !s.paused && s.demo === 'Inferno'")
    page.locator('[id="demo.peak"]').focus()
    expect("s.ui.focus === 'demo.peak'")
    click("c.id === 'demo.peak'")
    expect("!s.running && s.paused && s.time_ms === 601")
    click("c.id === 'demo.next'")
    expect("s.demo === 'Thunder' && s.time_ms === 407")
    click("c.id === 'demo.code'")
    expect("s.code")
    snippet = page.locator('[id="demo.sample"]').text_content()
    assert "Kind::thunder" in snippet and "407, 42" in snippet
    compiled(snippet)
    click("c.id === 'demo.copy'")
    page.wait_for_function("code => navigator.clipboard.readText().then(t => t === code)", arg=snippet)
    click("c.id === 'demo.code'")
    expect("!s.code")
    assert page.locator('[id="demo.copy"]').is_hidden()
    page.set_viewport_size({"width": 320, "height": 568})
    page.locator('[id="demo.pack"]').focus()
    expect("s.phone && s.ui.focus === 'demo.pack'")
    click("c.id === 'demo.pack'")
    expect("s.effect === 'arrow' && s.paused")
    click("c.id === 'demo.code'")
    expect("s.code")
    audit("phone spellbook and source")
    context.clear_permissions()
    page.evaluate("""Object.defineProperty(navigator, "clipboard", {value:undefined,configurable:true})""")
    click("c.id === 'demo.copy'")
    page.get_by_role("dialog", name="Copy selected code").wait_for()
    assert "Kind::arrow" in page.locator("#source").input_value()
    page.keyboard.press("Escape")
    page.locator("#manual").wait_for(state="hidden")
    page.evaluate("delete navigator.clipboard")
    page.set_viewport_size({"width": 1280, "height": 800})
    expect("!s.phone")
    click("c.id === 'docs.search'")
    query = page.get_by_role("searchbox")
    query.fill("shortcut_digits")
    page.locator("#results a").first.wait_for()
    audit("search results")
    page.keyboard.press("Escape")
    page.get_by_role("dialog").wait_for(state="hidden")
    page.wait_for_function("""() => document.activeElement.id === "docs.search" """)
    page.keyboard.press("Control+k")
    query.fill("shortcut_digits")
    page.locator("#results a").first.wait_for()
    page.keyboard.press("Enter")
    page.wait_for_url("**/docs/api/#*")
    expect("s.offset > 0 && !s.menu")
    assert page.evaluate("document.activeElement.id === location.hash.slice(1)")
    click("c.id === 'docs.text'")
    page.locator("#intro.reader:not(.sr)").wait_for()
    assert page.get_by_role("heading", name="API reference").first.is_visible()
    assert page.locator("canvas").is_hidden()
    assert page.get_by_role("link", name="Interactive view").is_visible()
    audit("plain article")
    page.get_by_role("link", name="Interactive view").click()
    expect("s.offset > 0")
    page.goto(url + "/docs/accessibility/#verify-a-screen")
    expect("s.offset > 0")
    shield = page.get_by_role("button", name="Shield", exact=True)
    shield.focus()
    expect("s.ui.focus === 'demo.cast'")
    page.keyboard.press("Space")
    expect("s.demo === 'Shield raised'")
    assert shield.get_attribute("aria-pressed") == "true"
    page.keyboard.press("Tab")
    page.keyboard.press("Enter")
    expect("s.demo === 'Disabled'")
    assert shield.is_disabled() and shield.get_attribute("aria-pressed") == "true"
    audit("disabled shield")
    page.keyboard.press("Enter")
    expect("s.demo === 'Shield raised'")
    assert shield.is_enabled()
    page.keyboard.press("Shift+Tab")
    page.keyboard.press("Space")
    expect("s.demo === 'Ready'")
    assert shield.get_attribute("aria-pressed") == "false"
    assert not errors, errors
    assert all(r.startswith(url + "/") for r in requests), requests
    context.close()

    # Without WebGL or JavaScript the same page is plain HTML.
    page = browser.new_page()
    page.add_init_script("HTMLCanvasElement.prototype.getContext = () => null")
    page.goto(url + "/docs/tutorial/")
    page.wait_for_function("() => window.rift?.phase() === 'failed'")
    assert "plain page" in page.locator("#status").text_content()
    assert page.get_by_role("heading", name="Script a player").is_visible()
    audit("WebGL fallback")
    page.close()
    page = browser.new_page(java_script_enabled=False)
    page.goto(url + "/docs/")
    assert page.get_by_role("link", name="Build your first game").first.is_visible()
    page.close()


def recovery(browser, url):
    # A missing quadrant cannot produce a playable partial grid. Retrying is local
    # to Vault and must not require a reload of the rest of the page.
    page = browser.new_page(
        reduced_motion="reduce",
        device_scale_factor=2,
        viewport={"width": 390, "height": 844},
    )
    page.set_default_timeout(12000)
    page.route("**/items.webp", lambda route: route.abort(), times=1)
    page.goto(url + "/#vault")
    page.wait_for_function(
        "() => window.rift?.inspect()?.page === 'home' && location.hash === ''"
    )
    assert "retry" in page.locator("#notice").text_content()
    state = page.evaluate("rift.inspect()")
    assert state["paused"] and state["ui"]["bounds_px"][2:] == [780, 1688]
    assert all(not c["id"].startswith("slot.") for c in state["ui"]["controls"])
    page.keyboard.press("2")
    page.wait_for_function(
        "() => window.rift?.inspect()?.scene === 'Vault' && location.hash === '#vault'"
    )
    assert page.get_by_role("button", name="Jump to Last").count() == 1
    assert not page.locator("#notice").is_visible()
    page.reload()
    page.wait_for_function(
        "() => window.rift?.inspect()?.scene === 'Vault' && rift.inspect().paused"
    )
    page.keyboard.press("4")
    page.wait_for_function("() => window.rift?.inspect()?.fps > 0")
    page.close()

    page = browser.new_page()
    page.add_init_script("HTMLCanvasElement.prototype.getContext = () => null")
    page.goto(url)
    page.wait_for_function("() => window.rift?.phase() === 'failed'")
    assert page.get_by_role("link", name="Quick start").is_visible()
    assert "WebGL" in page.locator("#status").text_content()
    page.close()

    page = browser.new_page(java_script_enabled=False)
    page.goto(url)
    assert page.get_by_role("link", name="GitHub").is_visible()
    assert page.get_by_role("heading", name="Rift").is_visible()
    page.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--url", help="Existing loopback Worker preview, otherwise serve a fresh build"
    )
    parser.add_argument(
        "--chrome",
        action="store_true",
        help="Use installed Chrome instead of SwiftShader",
    )
    parser.add_argument("--axe", type=Path, help="Optional local axe.min.js for WCAG checks")
    options = parser.parse_args()
    if options.url and urlsplit(options.url).hostname not in (
        "localhost",
        "127.0.0.1",
        "::1",
    ):
        parser.error("Tests run on loopback only")
    root = (
        nullcontext((options.url.rstrip("/"), False))
        if options.url
        else source(ROOT / "out/site/public")
    )
    with root as (url, _), sync_playwright() as runtime:
        browser = (
            runtime.chromium.launch(channel="chrome", args=["--enable-gpu"])
            if options.chrome
            else runtime.chromium.launch(args=["--enable-unsafe-swiftshader"])
        )
        check(
            browser.new_page(viewport={"width": 1280, "height": 720}, has_touch=True),
            url,
        )
        idle_vault(browser, url)
        reader_density(browser, url)
        reader(browser, url, options.axe)
        recovery(browser, url)
        browser.close()
        print(
            "Site navigation, lab, docs reader, controls, focus loss, pause, reduced motion and fallbacks passed"
        )
