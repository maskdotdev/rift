"""Browser acceptance tests for the release site. Run with the web_smoke Playwright environment."""

import argparse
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
            window.requestIdleCallback = fn => idleJobs.push(fn);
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
    assert not requests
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


def reader(browser, url):
    # Layout, scrolling, focus and every link kind are covered natively by
    # tests/reader.cpp. This covers the browser glue: routes, history, the
    # accessible page, the clipboard and the fallbacks.
    context = browser.new_context(viewport={"width": 1280, "height": 720})
    context.grant_permissions(["clipboard-read", "clipboard-write"])
    page = context.new_page()
    errors, requests = [], []
    page.on("request", lambda r: requests.append(r.url))
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("console", lambda m: errors.append(m.text) if m.type == "error" else None)
    page.add_init_script("window.open = url => window.lastLink = url")
    page.set_default_timeout(16000)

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
    assert page.evaluate("document.querySelector('#intro').classList.contains('sr')")
    assert page.get_by_role("heading", name="Draw one frame").count() == 1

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
    code = page.locator("#intro pre").nth(1).text_content()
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
        reader(browser, url)
        recovery(browser, url)
        browser.close()
        print(
            "Site navigation, lab, docs reader, controls, focus loss, pause, reduced motion and fallbacks passed"
        )
