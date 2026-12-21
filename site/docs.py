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
SPAN = struct.Struct("<IHHB3x")
PAGE_BYTES = 192 * 1024
BLOCK_LIMIT, SPAN_LIMIT, LINK_LIMIT, NAV_LIMIT, SPAN_BYTES = 2048, 8192, 1024, 64, 2048
HEADING, PARAGRAPH, ITEM, CODE, TABLE, CELL, IMAGE = 1, 2, 3, 4, 5, 6, 7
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

    def span(self, line: int, value: str, style: int, link: int, font: str):
        offset, length = self.string(line, value, font)
        self.spans.append((offset, length, link, style))

    def inline(self, line: int, spans: list[md.Span], heading: bool = False) -> tuple[int, int]:
        """Encode a run of spans. Consecutive spans of one link share an index."""
        first = len(self.spans)
        previous = None
        for s in spans:
            style = (CODE_STYLE if s.code else 0) | (STRONG if s.strong else 0)
            link = NO_LINK
            target = s.image or s.link
            if target:
                style |= LINK | (PICTURE if s.image else 0)
                if s.image or target != previous:
                    self.links.append(self.url(target, bool(s.image)))
                link = len(self.links) - 1
            previous = None if s.image else s.link
            font = "heading" if heading else "mono" if s.code else "strong" if s.strong else "body"
            text = s.text if not s.image else "Image: " + s.text
            self.span(line, text, style, link, font)
        return first, len(self.spans) - first

    def block(self, kind: int, a: int, b: int, spans: tuple[int, int]):
        self.blocks.append((kind, a, b, spans[0], spans[1]))


def encode(out: Out) -> bytes:
    page = out.page
    for b in page.doc.blocks:
        if b.kind == "heading":
            out.headings.append((b.level, b.slug, md.plain(b.spans)))
            out.block(HEADING, b.level, len(out.headings) - 1, out.inline(b.line, b.spans, True))
        elif b.kind == "paragraph":
            out.block(PARAGRAPH, 0, 0, out.inline(b.line, b.spans))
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
            out.block(IMAGE, 0, len(out.links) - 1, (first, 1))
        else:
            out.error(b.line, f"no page encoding for {b.kind} blocks")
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
    for offset, length, link, style in out.spans:
        body += SPAN.pack(offset, length, link, style)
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

    def inline(self, spans: list[md.Span]) -> str:
        parts, i = [], 0
        while i < len(spans):
            s = spans[i]
            if s.image:
                url = self.out.links[self.link]
                img = f'<img src="{esc(url)}" alt="{esc(s.text)}" loading="lazy">'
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
        parts = []
        for b in self.out.page.doc.blocks:
            if b.kind == "heading":
                parts.append(f'<h{b.level} id="{esc(b.slug)}">{self.inline(b.spans)}</h{b.level}>')
            elif b.kind == "paragraph":
                parts.append(f"<p>{self.inline(b.spans)}</p>")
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
                parts.append(f'<div class="table"><table><thead><tr>{head}</tr></thead><tbody>{rows}</tbody></table></div>')
            elif b.kind == "image":
                s = b.spans[0]
                url = self.out.links[self.link]
                img = f'<img src="{esc(url)}" alt="{esc(s.text)}" loading="lazy">'
                parts.append(f"<figure>{anchor(url, img, f'docs.link.{self.link}')}</figure>")
                self.link += 1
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
