"""Sample the Release page from a loopback server without changing the shipped code."""

import argparse
import itertools
import json
import math
import platform
from urllib.parse import urlsplit

from playwright.sync_api import sync_playwright

# Measure the host callback in a separate browser context. Avoid reading pixels,
# serializing the UI or crossing the Playwright bridge on each measured frame.
PROBE = """
const requestFrame = window.requestAnimationFrame.bind(window);
let samples = null;
window.requestAnimationFrame = fn => requestFrame(t => {
    if (!samples) return fn(t);
    const begin = performance.now();
    fn(t);
    const end = performance.now();
    samples.push([t, end - begin]);
});
window.sample = async count => {
    for (let i=0; i<120; ++i) await new Promise(requestFrame);
    samples = [];
    for (let i=0; i<=count; ++i) await new Promise(requestFrame);
    const result = samples;
    samples = null;
    return result;
};
"""


def percentiles(values):
    values.sort()
    return {
        f"p{p}_ms": round(values[math.ceil(len(values) * p / 100) - 1], 4)
        for p in (50, 95, 99)
    }


def measure(url, count, high):
    if urlsplit(url).hostname not in ("localhost", "127.0.0.1", "::1"):
        raise SystemExit("Serve out/site/public on loopback first")
    with sync_playwright() as runtime:
        browser = runtime.chromium.launch(channel="chrome", args=["--enable-gpu"])
        page = browser.new_page(
            viewport={"width": 1280, "height": 720},
            device_scale_factor=1,
            reduced_motion="no-preference",
        )
        page.add_init_script(PROBE)
        page.goto(url)
        page.wait_for_function("() => window.rift?.inspect()?.fps > 0")
        info = page.evaluate("""() => {
            const gl = document.querySelector('canvas').getContext('webgl2');
            const ext = gl.getExtension('WEBGL_debug_renderer_info');
            const required = performance.getEntriesByType('resource')
                .filter(r => !r.name.endsWith('/items.webp'));
            return {
                renderer: ext && gl.getParameter(ext.UNMASKED_RENDERER_WEBGL),
                isolated: crossOriginIsolated,
                wasm_bytes: rift.inspect().wasm_bytes,
                build: document.querySelector('script[type=module]').src.split('/').at(-2),
                viewport: [gl.drawingBufferWidth,gl.drawingBufferHeight],
                first_submission_ms: performance.getEntriesByName('rift-ready')[0].startTime,
                initial_bytes: performance.getEntriesByType('navigation')[0].decodedBodySize +
                    required.reduce((s,r)=>s+r.decodedBodySize,0),
            };
        }""")
        report = {
            "host": platform.platform(),
            "chrome": browser.version,
            **info,
            "preset": "high" if high else "default",
            "warmup": 120,
            "samples": count,
            "scenes": [],
            "scope": "rAF intervals and JS + Wasm through WebGL submit, excluding GPU completion, display, input and network",
        }
        for key in ("", "1", "2", "3", "6", "7", "8"):
            if key:
                page.keyboard.press(key)
                page.wait_for_function(
                    "key => location.hash === key",
                    arg={
                        "1": "#orbit",
                        "2": "#vault",
                        "3": "#loom",
                        "6": "#pond",
                        "7": "#city",
                        "8": "#flare",
                    }[key],
                )
                if high:
                    center = page.evaluate("""() => {
                        const c=rift.inspect().ui.controls.find(c=>c.id==="load.high");
                        const [x,y,w,h]=c.rect_px;
                        return [x+w/2,y+h/2];
                    }""")
                    page.mouse.click(*center)
                    page.wait_for_function("""() => window.rift?.inspect()?.ui.controls.some(
                        c=> c.id==='load.high' && c.selected)""")
            rows = page.evaluate("n => window.sample(n)", count)
            assert len(rows) == count + 1, len(rows)
            state = page.evaluate("rift.inspect()")
            intervals = [b[0] - a[0] for a, b in itertools.pairwise(rows)]
            assert state["ui"]["error"] == "ok" and not state["paused"]
            report["scenes"].append(
                {
                    "page": state["page"],
                    "scene": state["scene"],
                    "workload": state["workload"],
                    "fps": round(1000 * count / sum(intervals), 2),
                    "quads_last": state["ui"]["quads"],
                    "batches_last": state["ui"]["batches"],
                    "interval": percentiles(intervals),
                    "callback": percentiles([r[1] for r in rows[1:]]),
                }
            )
        report["vault_art"] = page.evaluate("""() => {
            const art = performance.getEntriesByType('resource').filter(r => r.name.endsWith('/items.webp'));
            return {requests: art.length, decoded_bytes: art.reduce((s,r)=>s+r.decodedBodySize,0),
                start_ms: art[0]?.startTime, ready_ms: performance.getEntriesByName('rift-vault-ready')[0]?.startTime};
        }""")
        browser.close()
        return report


# The API reference sleeps while idle. Drive one wheel step per display frame
# through the shipped page so each sampled callback builds and submits.
SCROLL = """async count => {
    const requestFrame = window.requestAnimationFrame.original;
    const canvas = document.querySelector('canvas'), r = canvas.getBoundingClientRect();
    const {max} = rift.inspect();
    const frames = 120 + count + 8, step = Math.min(60, (2 * max) / frames);
    let done = false, i = 0;
    const drive = () => {
        if (done) return;
        const down = i++ < frames / 2;
        canvas.dispatchEvent(new WheelEvent('wheel', {deltaY: down ? step : -step, deltaMode: 0,
            clientX: r.left + r.width * 0.6, clientY: r.top + r.height / 2, bubbles: true, cancelable: true}));
        requestFrame(drive);
    };
    drive();
    const rows = await window.sample(count);
    done = true;
    return {max, step, rows};
}"""

# Exercise the shipped buttons without reading back pixels or serializing
# snapshots during the sample. Start a new sequence when the last reversal
# re-enables the runes, so the overview can sleep between real inputs.
CAST = """async count => {
    const requestFrame = window.requestAnimationFrame.original;
    const spells = ["fire", "frost", "bolt", "void", "rewind"];
    let done = false, i = 0, actions = 0;
    const drive = () => {
        if (done) return;
        if (i > 80 && !document.getElementById("spell.fire").disabled) i = 0;
        if (i <= 80 && i % 20 === 0) {
            const rune = document.getElementById("spell." + spells[i / 20]);
            if (!rune.disabled) {
                rune.click();
                ++actions;
            }
        }
        ++i;
        requestFrame(drive);
    };
    drive();
    const rows = await window.sample(count);
    done = true;
    return {actions, rows};
}"""

# A second instance of the same release module, without WebGL. It times page
# validation and layout, then the frame build alone at each scroll position.
DIRECT = """async ({keys, sizes, count}) => {
    const base = document.querySelector('script[type=module]').src.replace(/[^/]*$/, '');
    const {default: create} = await import(base + 'engine.mjs');
    const e = await create();
    const time = (fn) => { const t = performance.now(); const r = fn(); return [performance.now() - t, r]; };
    const state = () => JSON.parse(e.UTF8ToString(e._inspect()));
    const pages = [];
    for (const key of keys) {
        const bytes = new Uint8Array(await (await fetch(base + 'docs/' + key + '.bin')).arrayBuffer());
        const open = [];
        for (let i = 0; i < 60; ++i) {
            e.HEAPU8.set(bytes, e._docs_buffer());
            const [ms, fault] = time(() => e._docs_open(bytes.length, -1));
            if (fault) throw new Error(key + ' fault ' + fault);
            open.push(ms);
        }
        const views = [];
        for (const [w, h, d] of sizes) {
            const W = Math.round(w * d), H = Math.round(h * d);
            e._docs_scroll(0);
            if (!e._build_frame(W, H, d, 0)) throw new Error('first frame rejected');
            e._submitted();
            const {max} = state();
            const frames = [];
            let quads = 0, controls = 0;
            for (let i = 0; i < count; ++i) {
                e._docs_scroll(max * i / (count - 1));
                const [ms, frame] = time(() => e._build_frame(W, H, d, 0));
                if (!frame) throw new Error('frame rejected');
                e._submitted();
                frames.push(ms);
                const s = state();
                quads = Math.max(quads, s.ui.quads);
                controls = Math.max(controls, s.ui.controls.length);
            }
            // Alternate between two widths with different columns: each frame lays out again.
            const narrow = Math.round((w - 24) * d), before = state().layouts, layout = [];
            for (let i = 0; i < 40; ++i) {
                const [ms, frame] = time(() => e._build_frame(i % 2 ? W : narrow, H, d, 0));
                if (!frame) throw new Error('relayout rejected');
                e._submitted();
                layout.push(ms);
            }
            views.push({size: [w, h, d], max_offset: max, frames, quads_max: quads, controls_max: controls,
                relayouts: state().layouts - before, layout});
        }
        pages.push({key, bytes: bytes.length, open, views});
    }
    return {wasm_bytes: e.HEAPU8.byteLength, pages};
}"""


def measure_docs(url, count):
    if urlsplit(url).hostname not in ("localhost", "127.0.0.1", "::1"):
        raise SystemExit("Serve out/site/public on loopback first")
    with sync_playwright() as runtime:
        browser = runtime.chromium.launch(channel="chrome", args=["--enable-gpu"])
        page = browser.new_page(
            viewport={"width": 1280, "height": 720}, device_scale_factor=1, reduced_motion="no-preference"
        )
        page.add_init_script(
            PROBE + "window.requestAnimationFrame.original = requestFrame;"
        )
        page.goto(url + "/docs/api/")
        page.wait_for_function("() => window.rift?.inspect()?.page === 'docs'")
        info = page.evaluate("""() => {
            const gl = document.querySelector('canvas').getContext('webgl2');
            const ext = gl.getExtension('WEBGL_debug_renderer_info');
            return {
                renderer: ext && gl.getParameter(ext.UNMASKED_RENDERER_WEBGL),
                isolated: crossOriginIsolated,
                wasm_bytes: rift.inspect().wasm_bytes,
                build: document.querySelector('script[type=module]').src.split('/').at(-2),
                first_submission_ms: performance.getEntriesByName('rift-ready')[0].startTime,
                initial_bytes: performance.getEntriesByType('navigation')[0].decodedBodySize +
                    performance.getEntriesByType('resource').reduce((s, r) => s + r.decodedBodySize, 0),
            };
        }""")
        drive = page.evaluate(SCROLL, count)
        def summarize(rows, workload):
            assert len(rows) == count + 1
            intervals = [b[0] - a[0] for a, b in itertools.pairwise(rows)]
            state = page.wait_for_function("() => window.rift.inspect()").json_value()
            assert state["ui"]["error"] == "ok"
            return {
                "page": workload,
                "frames": len(rows),
                "fps": round(1000 * count / sum(intervals), 2),
                "quads_last": state["ui"]["quads"],
                "batches_last": state["ui"]["batches"],
                "interval": percentiles(intervals),
                "callback": percentiles([r[1] for r in rows[1:]]),
            }

        scroll = summarize(drive["rows"], "docs/api, wheel through the shipped page")
        scroll["step_px"] = round(drive["step"], 2)
        version = browser.version
        direct = page.evaluate(
            DIRECT,
            {"keys": ["api", "tutorial", "project"], "sizes": [[1280, 720, 1], [390, 844, 3], [900, 700, 2]], "count": count},
        )
        page.goto(url + "/docs/fx-library/")
        page.wait_for_function("() => window.rift?.inspect()?.running && rift.inspect().effect === 'inferno'")
        scene = summarize(page.evaluate("n => window.sample(n)", count), "docs/fx-library, animated Starfall scene")

        def cast_sequence(path, workload):
            page.goto(url + path)
            page.wait_for_function(
                "() => window.rift?.inspect()?.ui.controls.some(c => c.id === 'spell.fire' && c.actionable)"
            )
            cast = page.evaluate(CAST, count)
            result = summarize(cast["rows"], workload)
            result["inputs_including_warmup"] = cast["actions"]
            assert cast["actions"] >= 5
            return result

        spells = cast_sequence("/docs/", "docs, four spells and Rewind on the overview")
        tutorial = cast_sequence(
            "/docs/tutorial/#rewind-a-spell", "docs/tutorial, four spells and Rewind with the live timeline"
        )
        browser.close()
    for p in direct["pages"]:
        p["open"] = percentiles(p["open"])
        for v in p["views"]:
            v["frames"] = percentiles(v["frames"])
            v["layout"] = percentiles(v["layout"])
    return {
        "host": platform.platform(),
        "chrome": version,
        **info,
        "viewport": [1280, 720, 1],
        "warmup": 120,
        "scroll": scroll,
        "scene": scene,
        "spells": spells,
        "tutorial": tutorial,
        "direct": direct,
        "scope": "Callback includes JS + Wasm layout, frame build and WebGL submit. "
        "Excludes the input driver, GPU completion, display, input latency and network. "
        "Direct: Wasm open (validation and two dry layouts) and frame build only, without WebGL. "
        "performance.now() is coarsened without cross-origin isolation.",
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("url")
    parser.add_argument("--samples", type=int, default=360)
    parser.add_argument(
        "--high", action="store_true", help="Select the largest load in each experiment"
    )
    parser.add_argument(
        "--docs", action="store_true", help="Measure the documentation reader instead of the lab"
    )
    args = parser.parse_args()
    if not 100 <= args.samples <= 5000:
        parser.error("Use 100 to 5000 samples per scene")
    if args.docs:
        print(json.dumps(measure_docs(args.url.rstrip("/"), args.samples), indent=2))
    else:
        print(json.dumps(measure(args.url, args.samples, args.high), indent=2))
