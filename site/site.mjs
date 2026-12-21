import createEngine from "./engine.mjs";
import { presenter } from "./draw.mjs";

const $ = (id) => document.getElementById(id);
const canvas = document.querySelector("canvas");
const routes = ["", "#orbit", "#vault", "#loom", "#pond", "#city", "#flare"];
const movement = matchMedia("(prefers-reduced-motion: reduce)");
const keys = ["ArrowLeft", "ArrowRight", "ArrowUp", "ArrowDown", "Tab", "", "Enter", "Escape"];
// A documentation page also pages with Page Up, Page Down, Home and End (8-11).
const pageKeys = [...keys, "PageUp", "PageDown", "Home", "End"];
const buttons = [6, 7, -1, -1, 5, 4, -1, -1, -1, -1, -1, -1, 2, 3, 0, 1];
// Documentation pages share this script. Their HTML is the page itself, for
// readers without WebGL and for assistive technology, and Rift draws it.
const reading = $("intro").classList.contains("reader");
const reader = reading ? await import("./reader.mjs") : null;
let phase = "loading";
let engine;
function inspect() {
    if (phase !== "ready") return null;
    const ptr = engine._inspect();
    if (!ptr) return null;
    const state = JSON.parse(engine.UTF8ToString(ptr));
    if (!reading) state.page = engine._current_page() ? "lab" : "home";
    if (state.page === "home") state.first_slot = state.last_slot = 0;
    state.boost = !!engine._boosting();
    state.wasm_bytes = engine.HEAPU8.byteLength;
    return state;
}
// A gesture may already have changed the model while the old frame is still on screen.
window.rift = Object.freeze({
    phase: () => phase,
    inspect: () => (engine?._pending_frame() ? null : inspect()),
});

function fail(error) {
    phase = "failed";
    engine?._cancel_input();
    $("notice").hidden = true;
    $("intro").hidden = false;
    $("intro").classList.remove("sr");
    $("accessible").hidden = true;
    $("status").textContent = reading
        ? "The interactive reader couldn’t start, so this is the plain page."
        : "The lab couldn’t start. Check WebGL 2 and WebAssembly, then reload.";
    $("status").hidden = false;
    if (reading) {
        $("article").hidden = $("chapters").hidden = $("lab").hidden = $("github").hidden = false;
        $("docs.menu").hidden = $("docs.search").hidden = $("docs.text").hidden = true;
        reader.hideExamples();
        for (const table of $("article").querySelectorAll(".table")) table.tabIndex = 0;
        for (const node of $("intro").querySelectorAll("button[id^='docs.copy.']")) node.hidden = true;
    }
    console.error(error);
}

// The page data URL comes from the page's own preload, which the build hashes.
function pageData(doc) {
    const link = doc.querySelector('link[rel="preload"][href$=".bin"]');
    if (!link) throw new Error("This page has no Rift page data");
    return new URL(link.getAttribute("href"), location.href);
}
async function bytes(url) {
    const response = await fetch(url, { credentials: "same-origin" });
    if (!response.ok) throw new Error(`HTTP ${response.status} for ${url.pathname}`);
    return new Uint8Array(await response.arrayBuffer());
}
// Heading ordinals count every heading in the article, in order, as the page data does.
function headingFor(hash, article) {
    if (!hash || hash === "#") return -1;
    let id;
    try {
        id = decodeURIComponent(hash.slice(1));
    } catch {
        return -1;
    }
    return [...article.querySelectorAll("h1, h2, h3, h4, h5, h6")].findIndex((h) => h.id === id);
}

async function texture(filename, priority = "auto") {
    const image = new Image();
    image.fetchPriority = priority;
    image.src = new URL(filename, import.meta.url);
    const timeout = setTimeout(() => image.removeAttribute("src"), 15000);
    try {
        await image.decode();
        return image;
    } finally {
        clearTimeout(timeout);
    }
}

let copyRequest = 0;
let clearCopy;
async function copyCode(k, copied) {
    const request = ++copyRequest;
    const example = k === -2 ? "demo" : k === -3 ? "lesson" : "";
    const code = $(example ? example + ".sample" : "docs.code." + k);
    const button = $(example ? example + ".copy" : "docs.copy." + k);
    if (!code || !button) return;
    clearCopy?.();
    const source = code.textContent;
    try {
        await navigator.clipboard.writeText(source);
    } catch {
        if (!button.isConnected || request !== copyRequest) return;
        const dialog = $("manual");
        const field = $("source");
        field.value = source;
        dialog.showModal();
        field.focus();
        field.select();
        return;
    }
    if (!button.isConnected || request !== copyRequest || source !== code.textContent) return;
    button.textContent = "Copied";
    $("summary").textContent = "Code copied.";
    copied?.(k);
    const timer = setTimeout(() => clearCopy?.(), 1600);
    clearCopy = () => {
        clearTimeout(timer);
        clearCopy = undefined;
        if (!button.isConnected) return;
        button.textContent = k === -3 ? "Copy spell code" : example ? "Copy C++ sample" : "Copy code";
        copied?.(-1);
    };
}

async function start() {
    if (reader?.textOnly) {
        reader.plain(copyCode);
        phase = "text";
        return;
    }
    if (!reading) $("status").textContent = "Opening the lab…";
    const gl = canvas.getContext("webgl2", {
        alpha: false,
        antialias: false,
        depth: false,
        stencil: false,
        powerPreference: "low-power",
    });
    if (!gl) throw new Error("WebGL 2 unavailable");
    canvas.addEventListener("webglcontextlost", (event) => {
        event.preventDefault();
        fail("WebGL context lost");
    });
    canvas.addEventListener("webglcontextrestored", () => location.reload());
    const [module, uploads, first, art] = await Promise.all([
        createEngine(),
        reading
            ? texture("reader.webp", "high").then((image) => [[image, 0, 0, 2048, 1536]])
            : Promise.all([texture("type.webp"), texture("masks.webp")]).then(([type, masks]) => [
                  [type, 0, 0, 2048, 256],
                  [masks, 1024, 256, 1024, 256],
              ]),
        reading ? bytes(pageData(document)) : null,
        reading ? texture("starfall.webp", "high") : null,
    ]);
    engine = module;
    if (phase === "failed") return;
    const gpu = presenter(gl, engine, uploads, reader?.ink);
    if (art) gpu.page(3, art, true);
    let items = "cold",
        dismiss = 0;
    const inVault = () => routes[engine._current_page()] === "#vault";

    // A visit during preload joins the same decode and upload. Only an explicit
    // visit can block a frame, show a failure or retry a failed download.
    async function loadItems(priority) {
        if (items === "loading" || items === "ready") return;
        items = "loading";
        try {
            const image = await texture("items.webp", priority);
            if (phase === "failed") return;
            gpu.items(image);
            items = "ready";
            performance.mark("rift-vault-ready");
        } catch {
            items = "failed";
        }
        if (phase !== "waiting" || !inVault()) return;
        if (items === "ready") {
            $("notice").hidden = true;
        } else {
            engine._route(0, movement.matches);
            $("notice").textContent = "Vault items couldn’t load. Select Vault to retry.";
            dismiss = setTimeout(() => {
                $("notice").hidden = true;
            }, 3000);
        }
        refresh = true;
        schedule();
    }
    function queuePreload() {
        if (reading) return;
        function preload() {
            if (phase !== "ready" || items !== "cold" || inVault() || navigator.connection?.saveData)
                return;
            if (document.hidden) {
                document.addEventListener("visibilitychange", queuePreload, { once: true });
                return;
            }
            loadItems("low");
        }
        // A software WebGL renderer can occupy every idle deadline.
        if (window.requestIdleCallback) window.requestIdleCallback(preload, { timeout: 2500 });
        else setTimeout(preload, 500);
    }
    // Keep the previous frame and URL until the inventory is ready to draw.
    function openVault() {
        if (phase === "waiting") return;
        phase = "waiting";
        interrupt();
        clearTimeout(dismiss);
        $("notice").textContent = "Loading Vault…";
        $("notice").hidden = false;
        loadItems("high");
    }
    let pending = 0,
        last = 0,
        displayScale = 0,
        density = 1,
        resize = true,
        refresh = true;
    let resolution;
    let page = 0,
        pad = null,
        held = -1;
    let activePointer = null;
    let followFocus = false;
    const limits = gl.getParameter(gl.MAX_VIEWPORT_DIMS);
    const docs = reader?.connect({ engine, gpu, inspect, schedule, interrupt, semantic, open, copy,
        update: () => { refresh = true; schedule(); } });

    function schedule() {
        if (!pending && !document.hidden && phase !== "failed") pending = requestAnimationFrame(tick);
    }
    function interrupt() {
        engine._cancel_input();
        last = 0;
        held = -1;
        activePointer = null;
        schedule();
    }
    function measure() {
        const w = canvas.clientWidth,
            h = canvas.clientHeight;
        if (!w || !h) return false;
        displayScale = devicePixelRatio;
        if (reading) {
            // A move between monitors can leave the CSS dimensions unchanged.
            resolution?.removeEventListener("change", resized);
            resolution = matchMedia(`(resolution: ${displayScale}dppx)`);
            resolution.addEventListener("change", resized);
        }
        // The reader should draw each stem at display resolution, including
        // on a 5K monitor or 3x phone. The lab keeps its original fill budget.
        density = Math.min(
            displayScale,
            reading ? 3 : 2,
            limits[0] / w,
            limits[1] / h,
            Math.sqrt((reading ? 16777216 : 4194304) / (w * h)),
        );
        canvas.width = Math.max(1, Math.round(w * density));
        canvas.height = Math.max(1, Math.round(h * density));
        resize = false;
        return true;
    }
    function navigate() {
        interrupt();
        page = Math.max(0, routes.indexOf(location.hash.toLowerCase()));
        engine._route(page, movement.matches);
        if (!inVault()) $("notice").hidden = true;
        refresh = true;
    }
    function reflectRoute() {
        if (reading) return;
        const next = engine._current_page();
        if (page === next) return;
        if (next) $("notice").hidden = true;
        const method = !page && next ? "pushState" : "replaceState";
        history[method](null, "", location.pathname + location.search + routes[next]);
        page = next;
        refresh = true;
    }

    // Native Tab order and accessible names follow the published targets. A
    // scrolling Vault only exposes individual items once motion stops.
    const targets = new Map();
    function semantic(id, press) {
        const index = inspect()?.ui.controls.findIndex((c) => c.id === id && c.actionable);
        if (index >= 0) {
            engine._semantic(index, press);
            inputDone();
        }
    }
    function synchronize() {
        const s = inspect();
        refresh = false;
        if (reading) {
            docs.sync(s, followFocus);
            followFocus = false;
            return;
        }
        const title = s.page === "home"
              ? "Rift — Game UI in C++20"
              : s.scene + " — Rift Performance Lab";
        if (document.title !== title) document.title = title;
        const summary = title + (page ? ". Workload " + s.workload : "") + (s.paused ? ". Paused" : "");
        if ($("summary").textContent !== summary) $("summary").textContent = summary;
        const current = new Set();
        let previous = null;
        for (const c of s.ui.controls) {
            if (!s.paused && c.role === "item") continue;
            const id = c.id;
            current.add(id);
            let node = targets.get(id);
            if (!node) {
                node = document.createElement("button");
                node.onfocus = () => semantic(id, false);
                node.onclick = () => semantic(id, true);
                targets.set(id, node);
            }
            if (node.textContent !== c.label) node.textContent = c.label;
            node.disabled = !c.enabled;
            if (c.role === "tab" || c.role === "toggle" || c.role === "item")
                node.setAttribute("aria-pressed", c.selected);
            if (node.parentNode !== $("controls") || node.previousElementSibling !== previous)
                $("controls").insertBefore(
                    node,
                    previous ? previous.nextSibling : $("controls").firstChild,
                );
            previous = node;
        }
        for (const [id, node] of targets) {
            if (!current.has(id)) {
                node.remove();
                targets.delete(id);
            }
        }
        refresh = false;
    }

    function samplePad(now) {
        if (pad === null || !document.hasFocus()) return;
        const device = navigator.getGamepads()[pad];
        if (!device || device.mapping !== "standard") return;
        let down = 0;
        for (let i = 0; i < buttons.length; ++i) {
            if (device.buttons[i]?.pressed) down |= 1 << i;
        }
        const pressed = down & ~held;
        held = down;
        if (pressed) {
            for (let i = 0; i < buttons.length; ++i) {
                if (pressed & (1 << i) && buttons[i] >= 0) {
                    followFocus = buttons[i] < 6;
                    engine._key_input(buttons[i]);
                    inputDone();
                    return;
                }
            }
        }
        if (engine._axes(Math.round(device.axes[0] * 32767), Math.round(device.axes[1] * 32767), now))
            followFocus = refresh = true;
    }
    function tick(now) {
        pending = 0;
        if (phase === "failed" || document.hidden || $("finder")?.open || $("manual")?.open) return;
        try {
            // Also catch a silent change on the next wake-up. No polling is
            // needed while the reader is still.
            if (reading && !resize && displayScale !== devicePixelRatio) {
                resized();
                return;
            }
            if (resize && !measure()) return;
            if (phase === "ready") samplePad(now);
            if (inVault() && items !== "ready") {
                openVault();
                return;
            }
            if (engine._redraw()) {
                const wasRunning = engine._running();
                const transitions = reading && engine._docs_transitions();
                const frame = engine._build_frame(
                    canvas.width,
                    canvas.height,
                    density,
                    last ? Math.max(0, Math.round(now) - Math.round(last)) : 0,
                );
                if (!frame) throw new Error("Rift rejected the frame");
                gpu.draw(frame, canvas.width, canvas.height);
                engine._submitted();
                last = engine._running() ? now : 0;
                if (phase !== "ready") {
                    phase = "ready";
                    if (reading) docs.reveal();
                    else $("intro").hidden = true;
                    $("accessible").hidden = false;
                    if (!performance.getEntriesByName("rift-ready").length) {
                        performance.mark("rift-ready");
                        if (items === "cold") queuePreload();
                    }
                }
                if (reading) docs.clock();
                reflectRoute();
                if (refresh || wasRunning !== engine._running() ||
                    (reading && transitions !== engine._docs_transitions())) synchronize();
                const cursor = reading && engine._docs_aiming() ? "crosshair" :
                    engine._hovering() ? "pointer" : "default";
                if (canvas.style.cursor !== cursor) canvas.style.cursor = cursor;
            }
            if (engine._running() || (pad !== null && document.hasFocus())) schedule();
        } catch (error) {
            fail(error);
        }
    }
    function inputDone() {
        const ptr = engine._take_link();
        if (ptr) follow(engine.UTF8ToString(ptr));
        refresh = true;
        schedule();
    }
    // Every control that leaves a link names the element that holds its URL:
    // site.github is #github, docs.link.12.2 is the second line of #docs.link.12.
    function follow(name) {
        if (name === "docs.search") return docs.showSearch();
        if (name === "docs.text") return docs.toText();
        if (name === "demo.copy") return copy(-2);
        if (name === "lesson.copy") {
            $("lesson.sample").textContent = engine.UTF8ToString(engine._docs_spell_source());
            return copy(-3);
        }
        if (name.startsWith("docs.copy.")) return copy(Number(name.slice(10)));
        const id = name.startsWith("site.") ? name.slice(5) : name.replace(/^(docs\.link\.\d+)\.\d+$/, "$1");
        const element = $(id);
        if (element?.href) open(new URL(element.href));
    }
    function open(url) {
        if (url.origin !== location.origin) {
            window.open(url.href, "_blank", "noopener,noreferrer");
        } else if (reading && url.pathname.startsWith("/docs/")) {
            remember();
            if (url.pathname === location.pathname) {
                history.pushState({ offset: -1 }, "", url.pathname + url.hash);
                engine._docs_anchor(headingFor(url.hash, $("article")));
                $("article").hidden = false;
                docs.focusArticle(url.hash);
                refresh = true;
                schedule();
            } else {
                visit(url, true);
            }
        } else {
            location.assign(url.href);
        }
    }
    // Back and Forward return to the same place on a page.
    // Focus the page element after (or before) the control Rift has focused.
    function resume(back) {
        const order = [...$("intro").querySelectorAll("a[href], button:enabled, input:enabled")]
            .filter((node) => !node.closest("[hidden]"));
        const state = inspect();
        const focus = state?.ui.navigation ? state.ui.focus : "";
        const id = focus.startsWith("site.") ? focus.slice(5) : focus.replace(/^(docs\.link\.\d+)\.\d+$/, "$1");
        const at = order.findIndex((element) => element.id === id);
        const next = at < 0 ? (back ? order.length - 1 : 0) : at + (back ? -1 : 1);
        order[Math.max(0, Math.min(order.length - 1, next))]?.focus();
    }
    function remember() {
        history.replaceState({ offset: engine._docs_offset() }, "");
    }
    let visiting = 0,
        shown = location.pathname;
    async function visit(url, push) {
        const ticket = ++visiting;
        interrupt();
        try {
            const response = await fetch(url.pathname, { credentials: "same-origin" });
            if (!response.ok) throw new Error(`HTTP ${response.status}`);
            const doc = new DOMParser().parseFromString(await response.text(), "text/html");
            const data = await bytes(pageData(doc));
            if (ticket !== visiting || phase !== "ready") return;
            const article = doc.getElementById("article");
            if (!article || !doc.getElementById("intro")) throw new Error("Not a documentation page");
            const fault = openPage(data, headingFor(url.hash, article));
            if (fault) throw new Error(`Rift rejected the page (${fault})`);
            $("intro").replaceChildren(...doc.getElementById("intro").childNodes);
            docs.reveal();
            docs.focusArticle(url.hash);
            document.title = doc.title;
            const description = doc.querySelector('meta[name="description"]')?.content;
            if (description) document.querySelector('meta[name="description"]').content = description;
            shown = url.pathname;
            if (push) history.pushState({ offset: 0 }, "", url.pathname + url.hash);
            else if (!url.hash && history.state?.offset >= 0) engine._docs_scroll(history.state.offset);
            refresh = true;
            schedule();
        } catch (error) {
            // A full load still shows the page, as HTML if Rift cannot draw it.
            console.error(error);
            if (ticket === visiting) location[push ? "assign" : "replace"](url.href);
        }
    }
    function openPage(data, heading) {
        if (data.length > engine._docs_capacity()) return 1;
        engine.HEAPU8.set(data, engine._docs_buffer());
        return engine._docs_open(data.length, heading);
    }
    function copy(k) {
        return copyCode(k, (value) => {
            engine._docs_copied(value);
            schedule();
        });
    }
    function pointer(event, kind, wheel = 0) {
        if (phase !== "ready" || resize) return;
        const r = canvas.getBoundingClientRect();
        engine._pointer_input(
            kind,
            ((event.clientX - r.left) * canvas.width) / r.width,
            ((event.clientY - r.top) * canvas.height) / r.height,
            event.pointerId || 0,
            event.pointerType === "touch",
            wheel,
        );
        if (kind) inputDone();
        else if (engine._redraw()) schedule();
    }
    canvas.onpointerdown = (e) => {
        if (phase !== "ready" || resize || !e.isPrimary || e.button || activePointer !== null) return;
        canvas.focus({ preventScroll: true });
        canvas.setPointerCapture(e.pointerId);
        activePointer = e.pointerId;
        pointer(e, 1);
    };
    canvas.onpointermove = (e) => {
        if (e.isPrimary) pointer(e, 0);
    };
    canvas.onpointerup = (e) => {
        if (activePointer !== e.pointerId) return;
        activePointer = null;
        pointer(e, 2);
    };
    canvas.onpointercancel = canvas.onlostpointercapture = (e) => {
        if (activePointer === e.pointerId) interrupt();
    };
    canvas.onpointerleave = (e) => {
        if (e.pointerType !== "touch" && activePointer === null) interrupt();
    };
    // The lab scrolls whole rows. The reader's rows are 100 units, so a pixel
    // delta moves the page by the same distance.
    const lines = reading ? [0.01, 0.4, 8] : [0.01, 1, 5];
    canvas.addEventListener(
        "wheel",
        (e) => {
            if (e.ctrlKey) return;
            e.preventDefault();
            pointer(e, 3, e.deltaY * (lines[e.deltaMode] ?? 0));
        },
        { passive: false },
    );
    window.addEventListener("keydown", (e) => {
        if (e.defaultPrevented || $("finder")?.open || $("manual")?.open || (reading && phase === "failed")) return;
        if (phase === "waiting" && e.key === "Escape") {
            engine._route(0, movement.matches);
            $("notice").hidden = true;
            schedule();
            return;
        }
        if (reading && e.key === "Tab" && phase === "ready" && e.target === canvas) {
            e.preventDefault();
            resume(e.shiftKey);
            return;
        }
        if (e.metaKey || e.ctrlKey || e.altKey || phase !== "ready" || e.key === "Tab") return;
        if (reading && e.target.id === "lesson.time" && e.key !== "Escape") return;
        if (e.target.tagName === "BUTTON" && [" ", "Enter"].includes(e.key)) return;
        // A focused link in the page follows itself through the click handler below.
        if (reading && e.key === "Enter" && e.target.closest?.("a[href]")) return;
        if (reading && e.key === "Escape" && !$("chapters").hidden && !$("docs.menu").hidden) {
            $("docs.menu").focus({ preventScroll: true });
        }
        const key = reading
            ? e.key === " "
                ? e.shiftKey
                    ? 8
                    : 9
                : pageKeys.indexOf(e.key)
            : e.key === " "
              ? 6
              : /^[0-9]$/.test(e.key)
                ? e.key.charCodeAt(0)
                : keys.indexOf(e.key);
        if (key < 0) return;
        e.preventDefault();
        // A held key keeps scrolling a page. Elsewhere it acts once.
        if (e.repeat && !(reading && key !== 6 && key !== 7)) return;
        // Paging keeps the reader's place in the page's own Tab order.
        if (!reading || !e.target.closest?.("#intro")) canvas.focus({ preventScroll: true });
        followFocus = key < 4;
        engine._key_input(key);
        inputDone();
    });
    window.addEventListener("gamepadconnected", (e) => {
        if (e.gamepad.mapping === "standard") {
            pad = e.gamepad.index;
            interrupt();
        }
    });
    window.addEventListener("gamepaddisconnected", (e) => {
        if (pad === e.gamepad.index) {
            pad = null;
            interrupt();
        }
    });
    window.addEventListener("blur", interrupt);
    window.addEventListener("focus", interrupt);
    document.addEventListener("visibilitychange", interrupt);
    if (reading) {
        $("manual").addEventListener("close", interrupt);
        window.addEventListener("popstate", () => {
            if (!location.pathname.startsWith("/docs/")) return location.reload();
            const article = $("article");
            if (article && location.pathname === shown) {
                engine._docs_anchor(headingFor(location.hash, article));
                if (!location.hash && history.state?.offset >= 0) engine._docs_scroll(history.state.offset);
                article.hidden = false;
                docs.focusArticle(location.hash);
                refresh = true;
                schedule();
            } else {
                visit(new URL(location.href), false);
            }
        });
    } else {
        window.addEventListener("hashchange", navigate);
    }
    movement.addEventListener("change", () => {
        if (reading) {
            engine._docs_motion(movement.matches);
            refresh = true;
            interrupt();
        } else if (movement.matches && engine._running()) {
            interrupt();
            engine._key_input("4".charCodeAt(0));
            inputDone();
        }
    });
    const resized = () => {
        resize = refresh = true;
        interrupt();
    };
    new ResizeObserver(resized).observe(canvas);
    window.addEventListener("resize", resized);
    if (reading) {
        engine._docs_motion(movement.matches);
        const fault = openPage(first, headingFor(location.hash, $("article")));
        if (fault) throw new Error(`Rift rejected the page (${fault})`);
        if (!location.hash && history.state?.offset >= 0) engine._docs_scroll(history.state.offset);
        interrupt();
    } else {
        navigate();
    }
}

start().catch(fail);
