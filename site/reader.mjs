// The reader has one Markdown article. The canvas paints it, and native
// links, headings, controls and text remain available to the browser.
export { ink } from "./ink.mjs";
const $ = (id) => document.getElementById(id);
const finder = $("finder");
const query = $("query");
const results = $("results");
const preferences = new URLSearchParams(location.search);
export const textOnly = preferences.get("view") === "text";

function plainURL(url, plain) {
    const link = new URL(url);
    if (plain) link.searchParams.set("view", "text");
    else link.searchParams.delete("view");
    return link;
}

// Fetch the section index only on demand. All query processing is local.
function search(open, pause) {
    let data, request;
    function filter() {
        if (!data) return;
        const terms = query.value.trim().toLowerCase().split(/\s+/).filter(Boolean);
        const matches = [];
        for (const [page, title, href, body] of data) {
            const name = (page + " " + title).toLowerCase();
            const text = body.toLowerCase();
            if (terms.length === 0 && href.includes("#")) continue;
            if (!terms.every((word) => name.includes(word) || text.includes(word))) continue;
            const score = terms.reduce((n, word) => n + (name.includes(word) ? 1 : 0), 0);
            matches.push({ page, title, href, body, score, at: text.indexOf(terms[0]) });
        }
        matches.sort((a, b) => b.score - a.score);
        results.replaceChildren();
        $("matches").textContent = !matches.length ? "No matches. Try a shorter search."
            : terms.length ? `Showing ${Math.min(20, matches.length)} of ${matches.length} matching sections`
            : "Browse guides";
        for (const { page, title, href, body, at } of matches.slice(0, 20)) {
            const li = document.createElement("li");
            const link = document.createElement("a");
            const example = document.createElement("span");
            link.href = plainURL(new URL(href, location.href), textOnly);
            link.textContent = page === title ? title : page + "  /  " + title;
            const from = Math.max(0, at - 45);
            example.textContent = (from ? "…" : "") + body.slice(from, from + 145) +
                (body.length > from + 145 ? "…" : "");
            link.append(example);
            li.append(link);
            results.append(li);
        }
        results.scrollTop = 0;
    }
    async function show() {
        if (finder.open) return;
        pause();
        query.value = "";
        $("matches").textContent = "Loading guides…";
        finder.returnValue = "";
        finder.showModal();
        query.focus();
        try {
            request ??= fetch(new URL("./docs/search.json", import.meta.url)).then((response) => {
                if (!response.ok) throw new Error("Missing search index");
                return response.json();
            });
            data = await request;
            filter();
        } catch {
            request = null;
            $("matches").textContent = "Search could not load. Close and reopen to retry.";
        }
    }
    finder.addEventListener("close", () => {
        if (finder.returnValue !== "follow" && !$("docs.search").hidden) $("docs.search").focus({ preventScroll: true });
        pause();
    });
    finder.addEventListener("keydown", (event) => {
        if (event.key === "Escape") {
            event.preventDefault();
            finder.close();
            return;
        }
        if (event.key === "Enter" && event.target === query) {
            event.preventDefault();
            results.querySelector("a")?.click();
        }
        if (event.key !== "ArrowUp" && event.key !== "ArrowDown") return;
        const links = [...results.querySelectorAll("a")];
        const at = links.indexOf(document.activeElement);
        const next = at + (event.key === "ArrowDown" ? 1 : -1);
        event.preventDefault();
        (next < 0 ? query : links[next])?.focus();
    });
    query.addEventListener("input", filter);
    results.addEventListener("click", (event) => {
        const link = event.target.closest("a");
        if (!link || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) return;
        event.preventDefault();
        finder.close("follow");
        open(new URL(link.href));
    });
    window.addEventListener("keydown", (event) => {
        if (event.defaultPrevented || event.altKey || finder.open || $("manual").open) return;
        if (((event.ctrlKey || event.metaKey) && event.key.toLowerCase() === "k") ||
            (event.key === "/" && !event.target.matches("input, textarea, [contenteditable]"))) {
            event.preventDefault();
            show();
        }
    });
    return show;
}

export function hideExamples() {
    for (const id of ["spells", "docs.spells", "spell.rewind", "example", "lesson", "lesson.dial", "trace"]) {
        if ($(id)) $(id).hidden = true;
    }
    for (const button of $("article").querySelectorAll("button[data-action]")) {
        const word = document.createElement("strong");
        word.textContent = button.textContent;
        button.replaceWith(word);
    }
}

export function plain(copy) {
    const root = $("intro");
    root.classList.remove("sr");
    document.querySelector("canvas").hidden = true;
    $("chapters").hidden = $("lab").hidden = $("github").hidden = false;
    $("docs.menu").hidden = true;
    hideExamples();
    const back = $("docs.text");
    back.hidden = false;
    back.textContent = "Interactive view";
    back.href = plainURL(location.href, false);
    const find = search((url) => location.assign(url), () => {});
    $("docs.search").hidden = false;
    $("docs.search").onclick = find;
    for (const link of root.querySelectorAll("a[href]")) {
        if (link !== back && link.origin === location.origin && link.pathname.startsWith("/docs/"))
            link.href = plainURL(link.href, true);
    }
    for (const button of root.querySelectorAll("button[id^='docs.copy.']")) {
        button.hidden = false;
        button.onclick = () => copy(Number(button.id.slice(10)));
    }
    const jump = () => {
        if (location.hash) focusArticle(location.hash).scrollIntoView();
    };
    jump();
    window.addEventListener("hashchange", () => {
        back.href = plainURL(location.href, false);
        jump();
    });
}

function setText(node, value) {
    if (node.textContent !== value) node.textContent = value;
}
function focusArticle(hash = "") {
    const article = $("article");
    let node = article;
    if (hash) {
        try {
            const h = $(decodeURIComponent(hash.slice(1)));
            if (h?.matches("h1,h2,h3,h4,h5,h6") && article.contains(h)) node = h;
        } catch {
            // Malformed fragments still have a usable article.
        }
    }
    node.tabIndex = -1;
    node.focus({ preventScroll: true });
    return node;
}

// Mirror the published frame. The offscreen part of the article stays in
// reading order. Focusing a virtualized target asks Rift to reveal it first.
export function connect({ engine, gpu, inspect, schedule, interrupt, semantic, open, copy, update }) {
    const root = $("intro");
    const showSearch = search(open, interrupt);
    let previousHits = 0;
    let bookOpen = false;
    let pending = null;
    let mirroring = false;
    let slider;
    function clock() {
        // Read just two scalars. Do not serialize the whole frame, rewrite
        // the sample or speak a status on each tick of the animation.
        if (!slider) return;
        const end = engine._docs_end();
        const now = engine._docs_time();
        if (Number(slider.max) !== end) slider.max = end;
        if (slider.valueAsNumber !== now) slider.valueAsNumber = now;
    }
    function reveal() {
        root.classList.add("sr");
        pending = null;
        slider = $("lesson.time");
        bookOpen = false;
        previousHits = 0;
        $("summary").textContent = "";
        for (const word of $("article").querySelectorAll("strong[data-action]")) {
            const button = document.createElement("button");
            button.type = "button";
            button.id = word.id;
            button.dataset.action = "";
            button.textContent = word.textContent;
            // Both paragraphs say "Rewind". Name their actions even before
            // they first enter the viewport, including on a deep link.
            const link = Number(word.id.slice("docs.link.".length));
            button.setAttribute("aria-label", engine.UTF8ToString(engine._docs_action_label(link)));
            word.replaceWith(button);
        }
        for (const button of root.querySelectorAll("button[id^='docs.copy.']")) button.hidden = false;
        for (const table of root.querySelectorAll(".table")) table.removeAttribute("tabindex");
        $("docs.search").hidden = $("docs.text").hidden = false;
        gpu.clearPictures();
        for (const [i, img] of root.querySelectorAll("#article figure img").entries()) {
            img.loading = "eager";
            img.decode().then(() => {
                // A late decode from a different article cannot replace this texture.
                if (!root.contains(img)) return;
                gpu.page(i + 4, img);
                engine._docs_picture(i, img.naturalWidth / img.naturalHeight);
                schedule();
            }).catch(() => {
                // A missing thumbnail leaves the original link usable.
            });
        }
    }
    function sync(s, followFocus) {
        const active = document.activeElement;
        const menu = $("docs.menu");
        menu.hidden = !s.phone;
        menu.setAttribute("aria-expanded", s.menu);
        setText(menu, s.menu ? "Close the documentation menu" : "Open the documentation menu");
        $("chapters").hidden = $("lab").hidden = $("github").hidden = s.phone && !s.menu;
        $("article").hidden = $("spell.rewind").hidden = s.menu;
        for (const id of ["example", "lesson", "lesson.dial", "trace"]) {
            if ($(id)) $(id).hidden = s.menu;
        }
        const book = $("docs.spells");
        book.hidden = !s.ui.controls.some((c) => c.id === book.id);
        book.setAttribute("aria-expanded", s.book);
        $("spells").hidden = s.menu || (!slider && !s.book);
        if (slider) {
            setText($("lesson.step"), s.step);
            setText($("lesson.sample"), engine.UTF8ToString(engine._docs_spell_source()));
        }
        if ($("trace.outcome")) setText($("trace.outcome"), s.check);
        for (const node of root.querySelectorAll("#spells [data-spell]")) {
            node.disabled = s.hits === 8 || s.rewinding;
        }
        // The map can leave the viewport during a trip. Keep its HTML
        // controls usable even when the canvas has no visible waypoints.
        if (s.destination) {
            for (const stop of $("example").querySelectorAll("[data-demo][aria-pressed]")) {
                stop.disabled = s.traveling;
                stop.setAttribute("aria-pressed", stop.id === s.destination);
            }
            $("demo.travel").disabled = !s.can_travel;
            setText($("demo.travel"), s.travel_label);
        }
        for (const c of s.ui.controls) {
            if (c.id.startsWith("docs.link.")) {
                const word = $(c.id);
                if (word?.hasAttribute("data-action")) {
                    word.disabled = !c.enabled;
                }
            }
            if (!/^(spell|demo|lesson|trace)\./.test(c.id)) continue;
            const node = $(c.id);
            if (!node) continue;
            node.disabled = !c.enabled;
            if (c.role === "item" || c.role === "toggle") node.setAttribute("aria-pressed", c.selected);
            if (node !== slider) setText(node, c.label);
        }
        if (active?.hasAttribute("data-spell") && active.disabled && !s.menu) {
            $("spell.rewind").focus({ preventScroll: true });
        } else if (s.book && !bookOpen && active === book) {
            const first = $("spells").querySelector("button[aria-pressed=true]:enabled") ??
                $("spells").querySelector("button:enabled");
            (first || $("spell.rewind")).focus({ preventScroll: true });
        } else if (!s.book && bookOpen && active?.closest("#spells") && !book.hidden) {
            book.focus({ preventScroll: true });
        }
        bookOpen = s.book;
        if ($("demo.status")) {
            setText($("demo.status"), s.effect ? s.demo + (s.paused ? " paused" : " playing") : s.demo);
            if (s.effect) setText($("demo.pause"), s.paused ? "Play effect" : "Pause effect");
            if ($("demo.sample")) {
                $("demo.sample").hidden = $("demo.copy").hidden = !s.code;
                if (s.code) setText($("demo.sample"), engine.UTF8ToString(engine._docs_source()));
            }
            if ((active?.id === "demo.travel" && active.disabled) || active?.id === "demo.status") {
                const selected = s.ui.controls.find((c) => c.id.startsWith("demo.") && c.selected && c.enabled);
                const next = selected ? $(selected.id) : $("demo.status");
                next.tabIndex = selected ? 0 : -1;
                next.focus({ preventScroll: true });
            }
        }
        if (previousHits !== s.hits) {
            const which = s.ui.controls.find((c) => c.id.startsWith("spell.") && c.selected);
            setText($("summary"), s.hits ? `${which?.label || "Spell"} cast. ${s.hits} of 8. Rewind to restore the text.`
                                         : "Rewound. The text is restored.");
            previousHits = s.hits;
        }
        if (pending) {
            const node = pending;
            pending = null;
            if (node.isConnected && !node.disabled && s.ui.focus === node.id) semantic(node.id, true);
        }
        // Arrows and controller navigation originate in Rift. Keep the
        // browser's next Enter and Tab on the same control, without feeding
        // a second focus request back into the reader.
        if (followFocus && s.ui.navigation) {
            const id = s.ui.focus.replace(/^site\./, "").replace(/^(docs\.link\.\d+)\.\d+$/, "$1");
            const next = $(id) ?? document.querySelector("canvas");
            mirroring = true;
            next.focus({ preventScroll: true });
            mirroring = false;
        }
    }
    function toText() {
        const url = plainURL(location.href, true);
        const headings = $("article").querySelectorAll("h1,h2,h3,h4,h5,h6");
        const h = headings[engine._docs_heading()];
        url.hash = h?.id || "";
        location.assign(url);
    }
    // Indices match reader::Target. These names never depend on a translated label.
    const kinds = { link: 0, nav: 1, toc: 2, copy: 3 };
    const header = { home: 4, lab: 5, github: 6, "docs.menu": 7, "docs.search": 8, "docs.text": 9,
        "docs.spells": 12 };
    function focus(node) {
        const id = node.id;
        const match = /^docs\.(link|nav|toc|copy)\.(\d+)$/.exec(id);
        if (match) engine._docs_focus(kinds[match[1]], Number(match[2]));
        else if (Object.hasOwn(header, id)) engine._docs_focus(header[id], 0);
        else if (node.hasAttribute("data-spell")) engine._docs_focus(10, Number(node.dataset.spell));
        else if (node.hasAttribute("data-demo")) engine._docs_focus(11, Number(node.dataset.demo));
        else if (node.hasAttribute("data-lesson")) engine._docs_focus(13, Number(node.dataset.lesson));
        else if (node.hasAttribute("data-trace")) engine._docs_focus(14, Number(node.dataset.trace));
        else return;
        update();
    }
    root.addEventListener("focusin", (event) => {
        if (!root.classList.contains("sr") || mirroring) return;
        pending = null;
        focus(event.target);
    });
    root.addEventListener("input", (event) => {
        if (event.target !== slider || !root.classList.contains("sr")) return;
        engine._docs_seek(slider.valueAsNumber);
        update();
    });
    $("skip").addEventListener("click", (event) => {
        if (!root.classList.contains("sr")) return;
        event.preventDefault();
        engine._docs_anchor(-1);
        $("article").hidden = false;
        focusArticle();
        update();
    });
    root.addEventListener("click", (event) => {
        if (!root.classList.contains("sr") || event.button || event.metaKey || event.ctrlKey ||
            event.shiftKey || event.altKey) return;
        const node = event.target.closest("a[href],button");
        if (!node) return;
        event.preventDefault();
        const id = node.id;
        if (id === "docs.search") return showSearch();
        if (id === "docs.text") return toText();
        if (id.startsWith("docs.copy.")) return copy(Number(id.slice(10)));
        if (node.href) return open(new URL(node.href));
        if (inspect()?.ui.controls.some((c) => c.id === id && c.actionable)) {
            semantic(id, true);
        } else if (!node.disabled) {
            focus(node);
            pending = node;
        }
    });
    return { sync, reveal, showSearch, toText, focusArticle, clock };
}
