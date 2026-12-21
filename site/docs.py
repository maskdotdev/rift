"""Turn the repository's Markdown into documentation pages for the showcase.

One parse (tools/docs.py) feeds two outputs, so the canvas and the HTML can
never disagree about structure:

- docs/<key>.bin: a compact page that site/reader/page.cpp validates before Rift
  draws it. Rift owns layout, scrolling, links and focus on the canvas.
- docs/<slug>/index.html: the same page as real HTML. It serves readers without
  JavaScript or WebGL, search engines and the accessibility tree, and every
  canvas control has an element with the same ID.

    python3 site/docs.py pages --out out/docs-pages
"""

from __future__ import annotations

import argparse
import html
import json
import re
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import docs as md  # noqa: E402

SITE = ROOT / "site"
ATLAS = SITE / "reader/atlas.hpp"
REPO = "https://github.com/maskdotdev/rift"

# Sidebar order. Documents missing from the tree are skipped, and documents
# not listed here are appended under "More" so a new guide still appears.
GROUPS = (
    ("Start", ("README.md", "docs/tutorial.md", "docs/project.md")),
    (
        "Reference",
        (
            "docs/api.md",
            "docs/design.md",
            "docs/targets.md",
            "docs/hot-reload.md",
            "docs/panels.md",
            "docs/accessibility.md",
            "docs/shaders.md",
            "docs/agents.md",
        ),
    ),
    (
        "Effects",
        ("docs/shader-fx.md", "docs/pixel-fx.md", "docs/combat-fx.md", "docs/fx-library.md", "docs/shore.md"),
    ),
    ("Evidence", ("docs/performance-lab.md", "docs/verification.md")),
    ("Contributing", ("CONTRIBUTING.md",)),
)
LABELS = {
    "README.md": "Overview",
    "docs/project.md": "Project guide",
    "docs/api.md": "API reference",
    "docs/panels.md": "Panels",
    "docs/agents.md": "Agent commands",
    "docs/combat-fx.md": "Combat FX",
    "docs/fx-library.md": "FX library",
    "CONTRIBUTING.md": "Contributing",
}

# Must match site/reader/page.hpp. The native reader test loads every page.
MAGIC, VERSION = b"RDOC", 1
HEADER = struct.Struct("<4sHHHHHHHHII4x")
NAV = struct.Struct("<IHBx")
BLOCK = struct.Struct("<BBHHH")
SPAN = struct.Struct("<IHHBB2x")
PAGE_BYTES = 192 * 1024
BLOCK_LIMIT, SPAN_LIMIT, LINK_LIMIT, NAV_LIMIT, SPAN_BYTES = 2048, 8192, 1024, 64, 2048
HEADING, PARAGRAPH, ITEM, CODE, TABLE, CELL, IMAGE, DEMO, LESSON, TRACE = range(1, 11)
# In reader::Demo order. The HTML has the same accessible controls, with IDs
# that do not depend on the selected effect or whether it is running.
EXAMPLES = {
    "index": (1, "Starfall", ()),
    "fx-library": (2, "Rift FX", ("prev", "next", "pause", "peak", "code", "pack", "copy")),
    "combat-fx": (3, "Combat FX", ("prev", "next", "pause", "peak", "code", "pack", "copy")),
    "tutorial": (4, "Waystone", ("harbor", "grove", "reef", "travel")),
    "accessibility": (5, "Control states", ("cast", "disable")),
}
# Deep links can open below a virtualized scene. Give its HTML controls the
# same initial names and selection before Rift first scrolls them into view.
DEMO_LABELS = {
    "prev": "Previous effect", "next": "Next effect", "pause": "Pause effect",
    "peak": "Freeze at peak", "code": "Show sample code", "pack": "Inferno. Next pack: Projectiles",
    "copy": "Copy C++ sample", "travel": "Travel to Harbor",
    "cast": "Shield", "disable": "Disable Shield",
}


def demo_after(page, block):
    index = 0 if page.key == "index" else 1
    return page.key in EXAMPLES and len(page.doc.blocks) > index and block is page.doc.blocks[index]


# Put the live controls next to the explanation that uses them. A missing
# section is a build error, so a heading edit cannot silently lose a lesson.
LESSONS = {"index": "rift", "tutorial": "rewind-a-spell", "fx-library": "sample-a-spell"}

# Action numbers match reader::Action. Plain Markdown keeps the emphasized
# words. The interactive reader gives each one its own control in the sentence.
TRIP_WORDS = {"Reef": 1, "Travel": 2, "Rewind": 3, "halfway": 8}
SPELL_WORDS = {"Fire": 4, "Rewind": 5, "318 ms": 6, "601 ms": 7}


def actions(page, block):
    if page.key != "tutorial" or block.kind != "paragraph":
        return {}
    if demo_after(page, block):
        return TRIP_WORDS
    if lesson_after(page, block):
        return SPELL_WORDS
    return {}


def follows(page, block, heading, *, after_paragraph=False):
    if not heading:
        return False
    if after_paragraph:
        if block.kind != "paragraph":
            return False
        i = next(i for i, b in enumerate(page.doc.blocks) if b is block)
        if not i:
            return False
        block = page.doc.blocks[i - 1]
    return block.kind == "heading" and block.slug == heading


def lesson_after(page, block):
    return follows(page, block, LESSONS.get(page.key), after_paragraph=page.key == "tutorial")


def trace_after(page, block):
    return page.key == "tutorial" and block.source == "examples/starter/app.cpp" and (
        block.code == "constexpr uint32_t duration = 750;"
    )


def spell_controls(inline):
    parts = [
        '<div id="spells" role="group" aria-label="Cast a spell" aria-describedby="spell-help" hidden>',
        (
            '<p id="spell-help">Choose a spell, then tap any passage to cast again. '
            'With a spell focused, press Up to aim, the arrow keys to move, then Enter to cast '
            'or Escape to cancel. Rewind restores the words.</p>'
        ),
    ]
    for i, name in enumerate(("Fire", "Frost", "Bolt", "Void")):
        parts.append(f'<button type="button" data-spell="{i}" id="spell.{name.lower()}">{name}</button>')
    parts.append('</div>')
    if inline:
        parts.extend([
            '<div id="lesson" role="group" aria-label="Spell timeline" hidden>',
            '<p id="lesson.step" role="status"></p>',
            '<pre id="lesson.sample"></pre>',
            '<button type="button" data-lesson="0" id="lesson.copy">Copy spell code</button>',
            '<button type="button" data-lesson="1" id="lesson.play">Play spell</button>',
            (
                '<input data-lesson="2" id="lesson.time" type="range" aria-label="Spell time in milliseconds" '
                'min="0" max="1380" value="0" step="1">'
            ),
            '</div>',
        ])
    return "\n".join(parts)


CODE_STYLE, STRONG, LINK, PICTURE = 1, 2, 4, 8
ORDERED, FIRST, LAST, CONTINUED = 1, 2, 4, 8
GROUP_ENTRY, PAGE_ENTRY = 0, 1
LANGS = {"": 0, "sh": 1, "cpp": 2, "cmake": 3, "js": 4, "ts": 5, "json": 6}
ALIGN = {"start": 0, "center": 1, "end": 2}
NO_LINK = 0xFFFF


def glyphs() -> dict[str, set[int]]:
    """Scalars baked into each reader font. A missing one would draw as '?'."""
    fonts, current = {}, None
    for line in ATLAS.read_text().splitlines():
        m = re.match(r"inline constexpr rift::Glyph (\w+)_glyphs\[\]\{", line)
        if m:
            current = fonts.setdefault(m.group(1), set())
        elif current is not None and (m := re.match(r"\s*\{(\d+),", line)):
            current.add(int(m.group(1)))
        elif line.startswith("};"):
            current = None
    return fonts


@dataclass
class Page:
    source: Path
    rel: str
    slug: str  # "" for the overview.
    label: str
    doc: md.Document

    @property
    def key(self) -> str:
        return self.slug or "index"

    @property
    def url(self) -> str:
        return f"/docs/{self.slug}/" if self.slug else "/docs/"


@dataclass
class Out:
    """One page in both forms. Link and code numbering is shared."""

    page: Page
    pages: dict[Path, Page]
    nav: list[tuple[int, str, Page | None]]
    blocks: list[tuple] = field(default_factory=list)
    spans: list[tuple] = field(default_factory=list)
    text: bytearray = field(default_factory=bytearray)
    links: list[str] = field(default_factory=list)  # Final URLs by index.
    images: set[str] = field(default_factory=set)  # Repository paths to publish.
    headings: list[tuple[int, str, str]] = field(default_factory=list)
    codes: int = 0
    errors: list[str] = field(default_factory=list)
    fonts: dict[str, set[int]] = field(default_factory=dict)

    def error(self, line: int, message: str):
        self.errors.append(f"{self.page.rel}:{line}: {message}")

    def url(self, target: str, image: bool = False) -> str:
        """Map a link as written to the address the site serves."""
        if target.startswith(("http://", "https://", "mailto:")):
            return target
        path, anchor = md.resolve(self.page.source, target)
        if path is None:
            raise md.DocError(f"unsupported link {target}")
        rel = path.relative_to(ROOT).as_posix()
        if image:
            self.images.add(rel)
            return "/@ASSETS@/docs/" + rel
        suffix = "#" + anchor if anchor else ""
        if path == self.page.source.resolve():
            return suffix or self.page.url
        if path in self.pages:
            return self.pages[path].url + suffix
        kind = "tree" if path.is_dir() else "blob"
        return f"{REPO}/{kind}/main/{rel}{suffix}"

    def string(self, line: int, value: str, font: str) -> tuple[int, int]:
        missing = sorted({c for c in value if ord(c) not in self.fonts[font]})
        if missing:
            self.error(line, f"the {font} font has no glyph for {''.join(missing)!r}")
        if any(ord(c) < 32 or ord(c) == 127 for c in value):
            self.error(line, "control characters cannot be drawn")
        data = value.encode()
        if len(data) > SPAN_BYTES:
            self.error(line, f"a span of {len(data)} bytes exceeds {SPAN_BYTES}")
        offset = len(self.text)
        self.text += data
        return offset, len(data)

    def span(self, line: int, value: str, style: int, link: int, font: str, action: int = 0):
        offset, length = self.string(line, value, font)
        self.spans.append((offset, length, link, style, action))

    def inline(self, line: int, spans: list[md.Span], heading: int = 0, words=None) -> tuple[int, int]:
        """Encode a run of spans. Consecutive spans of one link share an index."""
        first = len(self.spans)
        previous = None
        for s in spans:
            style = (CODE_STYLE if s.code else 0) | (STRONG if s.strong else 0)
            link = NO_LINK
            target = s.image or s.link
            action = words.get(s.text, 0) if words and s.strong and not target else 0
            if action:
                style |= LINK
                link = len(self.links)
                self.links.append("")
            elif target:
                style |= LINK | (PICTURE if s.image else 0)
                if s.image or target != previous:
                    self.links.append(self.url(target, bool(s.image)))
                link = len(self.links) - 1
            previous = None if s.image else s.link
            font = ("display" if heading == 1 else "mono" if s.code else "heading" if heading == 2
                    else "strong" if heading or s.strong else "body")
            text = s.text if not s.image else "Image: " + s.text
            self.span(line, text, style, link, font, action)
        return first, len(self.spans) - first

    def block(self, kind: int, a: int, b: int, spans: tuple[int, int]):
        self.blocks.append((kind, a, b, spans[0], spans[1]))


def encode(out: Out) -> bytes:
    page = out.page
    pictures = 0
    for b in page.doc.blocks:
        if b.kind == "heading":
            out.headings.append((b.level, b.slug, md.plain(b.spans)))
            out.block(HEADING, b.level, len(out.headings) - 1, out.inline(b.line, b.spans, b.level))
        elif b.kind == "paragraph":
            out.block(PARAGRAPH, 0, 0, out.inline(b.line, b.spans, words=actions(page, b)))
        elif b.kind == "list":
            for n, item in enumerate(b.items):
                for p, para in enumerate(item):
                    flags = (ORDERED if b.ordered else 0) | (CONTINUED if p else 0)
                    flags |= FIRST if n == 0 and p == 0 else 0
                    flags |= LAST if n == len(b.items) - 1 and p == len(item) - 1 else 0
                    out.block(ITEM, flags, b.start + n, out.inline(b.line, para))
        elif b.kind == "code":
            first = len(out.spans)
            for n, text in enumerate(b.code.split("\n")):
                out.span(b.line + 1 + n, text, CODE_STYLE, NO_LINK, "mono")
            out.block(CODE, LANGS[b.lang], out.codes, (first, len(out.spans) - first))
            out.codes += 1
        elif b.kind == "table":
            columns = len(b.header)
            out.block(TABLE, columns, len(b.rows) + 1, (len(out.spans), 0))
            for r, row in enumerate([b.header, *b.rows]):
                for c, cell in enumerate(row):
                    flags = ALIGN[b.align[c]] | (0x80 if r == 0 else 0)
                    out.block(CELL, flags, c, out.inline(b.line, cell))
        elif b.kind == "image":
            image = b.spans[0]
            out.links.append(out.url(image.image, True))
            first = len(out.spans)
            out.span(b.line, image.text or "Image", LINK | PICTURE, len(out.links) - 1, "body")
            out.block(IMAGE, pictures, len(out.links) - 1, (first, 1))
            pictures += 1
            if pictures > 8:
                out.error(b.line, "more than eight article illustrations")
        else:
            out.error(b.line, f"no page encoding for {b.kind} blocks")
        if demo_after(page, b):
            out.block(DEMO, EXAMPLES[page.key][0], 0, (len(out.spans), 0))
        if lesson_after(page, b):
            out.block(LESSON, 0, 0, (len(out.spans), 0))
        if trace_after(page, b):
            out.block(TRACE, 0, 0, (len(out.spans), 0))
    if page.key in LESSONS and sum(b[0] == LESSON for b in out.blocks) != 1:
        out.error(1, "missing or duplicate spell lesson")
    if page.key == "tutorial" and sum(b[0] == TRACE for b in out.blocks) != 1:
        out.error(1, "missing or duplicate interactive travel check")
    if page.key == "tutorial" and sorted(s[4] for s in out.spans if s[4]) != list(range(1, 9)):
        out.error(1, "missing or duplicate interactive words in tutorial")
    nav_text = []
    for kind, label, target in out.nav:
        offset, length = out.string(0, label, "strong" if kind == GROUP_ENTRY else "body")
        nav_text.append((offset, length, kind))
    current = next(i for i, (_, _, p) in enumerate(out.nav) if p is page)
    counts = {
        "blocks": (len(out.blocks), BLOCK_LIMIT),
        "spans": (len(out.spans), SPAN_LIMIT),
        "links": (len(out.links), LINK_LIMIT),
        "navigation entries": (len(out.nav), NAV_LIMIT),
    }
    for name, (n, limit) in counts.items():
        if n > limit:
            out.error(0, f"{n} {name} exceed the reader limit of {limit}")
    body = bytearray()
    for entry in nav_text:
        body += NAV.pack(*entry)
    for block in out.blocks:
        body += BLOCK.pack(*block)
    for span in out.spans:
        body += SPAN.pack(*span)
    body += out.text
    total = HEADER.size + len(body)
    header = HEADER.pack(
        MAGIC,
        VERSION,
        current,
        len(out.nav),
        len(out.blocks),
        len(out.spans),
        len(out.links),
        out.codes,
        len(out.headings),
        len(out.text),
        total,
    )
    if total > PAGE_BYTES:
        out.error(0, f"the encoded page takes {total} bytes, over the {PAGE_BYTES} byte reader buffer")
    return header + bytes(body)


# ---------------------------------------------------------------------------
# HTML


def esc(text: str) -> str:
    return html.escape(text, quote=True)


def external(url: str) -> bool:
    return url.startswith(("http://", "https://", "mailto:"))


def anchor(url: str, inner: str, ident: str) -> str:
    rel = ' rel="noopener noreferrer"' if external(url) else ""
    return f'<a id="{ident}" href="{esc(url)}"{rel}>{inner}</a>'


class Html:
    """Mirror encode() link numbering while rendering the same blocks."""

    def __init__(self, out: Out):
        self.out = out
        self.link = 0
        self.code = 0

    def inline(self, spans: list[md.Span], words=None) -> str:
        parts, i = [], 0
        while i < len(spans):
            s = spans[i]
            if words and s.strong and not (s.image or s.link) and s.text in words:
                parts.append(f'<strong data-action id="docs.link.{self.link}">{esc(s.text)}</strong>')
                self.link += 1
                i += 1
                continue
            if s.image:
                url = self.out.links[self.link]
                img = f'<img src="{esc(url)}.preview.webp" alt="{esc(s.text)}" loading="lazy">'
                parts.append(anchor(url, img, f"docs.link.{self.link}"))
                self.link += 1
                i += 1
                continue
            if s.link:
                j = i
                while j < len(spans) and spans[j].link == s.link and not spans[j].image:
                    j += 1
                inner = "".join(self.text(t) for t in spans[i:j])
                parts.append(anchor(self.out.links[self.link], inner, f"docs.link.{self.link}"))
                self.link += 1
                i = j
                continue
            parts.append(self.text(s))
            i += 1
        return "".join(parts)

    @staticmethod
    def text(s: md.Span) -> str:
        t = esc(s.text)
        if s.code:
            t = f"<code>{t}</code>"
        if s.strong:
            t = f"<strong>{t}</strong>"
        return t

    def article(self) -> str:
        parts = [] if self.out.page.key in LESSONS else [spell_controls(False)]
        for b in self.out.page.doc.blocks:
            if b.kind == "heading":
                parts.append(f'<h{b.level} id="{esc(b.slug)}">{self.inline(b.spans)}</h{b.level}>')
                if self.out.page.key == "tutorial" and b.slug == LESSONS["tutorial"]:
                    parts.append('<button type="button" id="lesson.dial" data-lesson="3" hidden>'
                                 'Start the clock with Fire</button>')
            elif b.kind == "paragraph":
                parts.append(f"<p>{self.inline(b.spans, actions(self.out.page, b))}</p>")
            elif b.kind == "list":
                tag = "ol" if b.ordered else "ul"
                start = f' start="{b.start}"' if b.ordered and b.start != 1 else ""
                items = "".join(
                    "<li>" + "".join(f"<p>{self.inline(p)}</p>" for p in item) + "</li>"
                    if len(item) > 1
                    else f"<li>{self.inline(item[0])}</li>"
                    for item in b.items
                )
                parts.append(f"<{tag}{start}>{items}</{tag}>")
            elif b.kind == "code":
                lang = f' class="language-{b.lang}"' if b.lang else ""
                parts.append(f'<pre id="docs.code.{self.code}"><code{lang}>{esc(b.code)}</code></pre>')
                # Shown once the reader runs, in the page's own Tab order.
                parts.append(f'<button type="button" id="docs.copy.{self.code}" hidden>Copy code</button>')
                self.code += 1
            elif b.kind == "table":
                cls = lambda c: f' class="{b.align[c]}"' if b.align[c] != "start" else ""  # noqa: E731
                head = "".join(f"<th{cls(c)}>{self.inline(cell)}</th>" for c, cell in enumerate(b.header))
                rows = "".join(
                    "<tr>" + "".join(f"<td{cls(c)}>{self.inline(cell)}</td>" for c, cell in enumerate(row)) + "</tr>"
                    for row in b.rows
                )
                parts.append(f'<div class="table" tabindex="0"><table><thead><tr>{head}</tr></thead><tbody>{rows}</tbody></table></div>')
            elif b.kind == "image":
                s = b.spans[0]
                url = self.out.links[self.link]
                img = f'<img src="{esc(url)}.preview.webp" alt="{esc(s.text)}" loading="lazy">'
                parts.append(f"<figure>{anchor(url, img, f'docs.link.{self.link}')}</figure>")
                self.link += 1
            if demo_after(self.out.page, b) and self.out.page.key != "index":
                _, title, controls = EXAMPLES[self.out.page.key]
                parts.append(f'<section id="example" aria-label="{title} example" hidden>')
                parts.append('<p id="demo.status" role="status"></p>')
                for i, name in enumerate(controls):
                    if name == "pack" and self.out.page.key == "combat-fx":
                        continue
                    state = ""
                    if name in ("code", "cast", "harbor", "grove", "reef"):
                        state = f' aria-pressed="{str(name == "harbor").lower()}"'
                    label = DEMO_LABELS.get(name, name.title())
                    parts.append(f'<button type="button" data-demo="{i}" id="demo.{name}"{state}>{label}</button>')
                if "copy" in controls:
                    parts.append('<pre id="demo.sample" hidden></pre>')
                parts.append("</section>")
            if lesson_after(self.out.page, b):
                parts.append(spell_controls(True))
            if trace_after(self.out.page, b):
                parts.append('<section id="trace" aria-label="Try a new travel time" hidden>')
                parts.append('<p id="trace.outcome" role="status"></p>')
                for i, (name, label) in enumerate((
                    ("duration", "Duration 750 ms. Set to 400 ms"), ("wait", "Wait 749 ms. Set to 399 ms"),
                    ("run", "Run travel check"),
                )):
                    parts.append(f'<button type="button" data-trace="{i}" id="trace.{name}">{label}</button>')
                parts.append('</section>')
        assert self.link == len(self.out.links) and self.code == self.out.codes
        return "\n".join(parts)

    def nav(self) -> str:
        parts, open_list = [], False
        page = self.out.page
        for n, (kind, label, target) in enumerate(self.out.nav):
            if kind == GROUP_ENTRY:
                if open_list:
                    parts.append("</ul>")
                parts.append(f"<h2>{esc(label)}</h2><ul>")
                open_list = True
                continue
            current = ' aria-current="page"' if target is page else ""
            item = f'<li><a id="docs.nav.{n}" href="{target.url}"{current}>{esc(label)}</a>'
            if target is page:
                toc = [
                    f'<li><a id="docs.toc.{k}" href="#{esc(slug)}">{esc(text)}</a></li>'
                    for k, (level, slug, text) in enumerate(self.out.headings)
                    if level == 2
                ]
                if toc:
                    item += '<ul class="toc">' + "".join(toc) + "</ul>"
            parts.append(item + "</li>")
        parts.append("</ul>")
        return "\n".join(parts)


def description(doc: md.Document) -> str:
    for b in doc.blocks:
        if b.kind == "paragraph":
            text = re.sub(r"\s+", " ", md.plain(b.spans)).strip()
            return text if len(text) <= 160 else text[:157].rsplit(" ", 1)[0] + "…"
    return "Rift documentation."


def render(out: Out, template: str) -> str:
    h = Html(out)
    article = h.article()
    title = out.page.doc.title
    title = "Rift documentation" if out.page.rel == "README.md" else f"{title} — Rift"
    return (
        template.replace("@TITLE@", esc(title))
        .replace("@DESCRIPTION@", esc(description(out.page.doc)))
        .replace("@NAV@", h.nav())
        .replace("@ARTICLE@", article)
        .replace("@KEY@", out.page.key)
    )


# ---------------------------------------------------------------------------


def site_pages(root: Path = ROOT) -> tuple[dict[Path, Page], list[tuple[int, str, Page | None]], list[str]]:
    loaded, errors = md.load(md.sources(root))
    pages: dict[Path, Page] = {}
    for path, doc in loaded.items():
        rel = path.relative_to(root).as_posix()
        slug = "" if rel == "README.md" else "contributing" if rel == "CONTRIBUTING.md" else path.stem
        pages[path.resolve()] = Page(path, rel, slug, LABELS.get(rel, doc.title), doc)
    by_rel = {p.rel: p for p in pages.values()}
    nav, placed = [], set()
    for group, members in GROUPS:
        present = [by_rel[m] for m in members if m in by_rel]
        if present:
            nav.append((GROUP_ENTRY, group, None))
            nav += [(PAGE_ENTRY, p.label, p) for p in present]
            placed |= {p.rel for p in present}
    rest = [p for p in pages.values() if p.rel not in placed]
    if rest:
        nav.append((GROUP_ENTRY, "More", None))
        nav += [(PAGE_ENTRY, p.label, p) for p in rest]
    return pages, nav, errors


def search_entries(page: Page):
    """Index Markdown sections, including symbols in code and tables."""
    entries = []
    for b in page.doc.blocks:
        if b.kind == "heading":
            url = page.url + (f"#{b.slug}" if b.level > 1 else "")
            entries.append([page.label, md.plain(b.spans), url, []])
        elif entries:
            body = entries[-1][-1]
            if b.kind == "code":
                body.append(b.code)
            elif b.kind == "table":
                body.extend(md.plain(cell) for row in [b.header, *b.rows] for cell in row)
            elif b.kind == "list":
                body.extend(md.plain(p) for item in b.items for p in item)
            else:
                body.append(md.plain(b.spans))
    return [(label, title, url, " ".join(" ".join(body).split())) for label, title, url, body in entries]


def build(out_dir: Path, root: Path = ROOT) -> dict:
    """Write docs/*.bin and the HTML pages. Return what the site must publish."""
    pages, nav, errors = site_pages(root)
    fonts = glyphs()
    template = (SITE / "docs.html").read_text()
    for kind, label, _ in nav:
        if kind == PAGE_ENTRY and len(label.encode()) > 127:
            errors.append(f"sidebar label {label!r} exceeds the 127 byte control label limit")
    images, manifest = set(), []
    results = []
    for page in pages.values():
        out = Out(page, pages, nav, fonts=fonts)
        try:
            data = encode(out)
            page_html = render(out, template)
        except md.DocError as e:
            errors.append(f"{page.rel}: {e}")
            continue
        errors += out.errors
        results.append((page, data, page_html))
        images |= out.images
        manifest.append({"key": page.key, "url": page.url, "title": page.doc.title, "bytes": len(data)})
    if errors:
        raise SystemExit("docs pages:\n" + "\n".join(errors))
    (out_dir / "docs").mkdir(parents=True, exist_ok=True)
    for page, data, page_html in results:
        (out_dir / "docs" / f"{page.key}.bin").write_bytes(data)
        target = out_dir / "pages" / "docs" / page.slug / "index.html"
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(page_html)
    index = [entry for page in pages.values() for entry in search_entries(page)]
    (out_dir / "docs/search.json").write_text(json.dumps(index, ensure_ascii=False, separators=(",", ":")))
    report = {"pages": manifest, "images": sorted(images)}
    (out_dir / "manifest.json").write_text(json.dumps(report, indent=2) + "\n")
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("pages", help="write page binaries, HTML and a manifest")
    p.add_argument("--out", type=Path, required=True)
    option = parser.parse_args(argv)
    report = build(option.out.absolute())
    total = sum(p["bytes"] for p in report["pages"])
    print(f"{len(report['pages'])} pages, {total} bytes, {len(report['images'])} images")


if __name__ == "__main__":
    main()
