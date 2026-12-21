#!/usr/bin/env python3
"""Parse and check Rift's Markdown documentation.

The docs use a small, strict subset of GitHub Markdown. The same parser feeds
the checks here and the Rift-rendered pages on the site, so anything this
module cannot represent is an error instead of a silent rendering difference.

    python3 tools/docs.py check [--cxx c++] [--sysroot path]
"""

from __future__ import annotations

import argparse
import html
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import unicodedata
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SNIPPETS = ROOT / "tools/snippets"
API = "docs/api.md"
# Core headers the reference must cover symbol by symbol. Optional effect
# packs keep their own guides, which only need to name each header.
CORE = (
    "ui.hpp",
    "geometry.hpp",
    "text.hpp",
    "widgets.hpp",
    "client.hpp",
    "input.hpp",
    "shortcuts.hpp",
    "collection.hpp",
    "scene.hpp",
    "shader.hpp",
    "lighting.hpp",
    "water.hpp",
    "agent.hpp",
    "reload.hpp",
    "panel.hpp",
)
FENCES = {"", "sh", "cpp", "cmake", "js", "ts", "json"}


class DocError(Exception):
    pass


# ---------------------------------------------------------------------------
# Document model


@dataclass
class Span:
    text: str
    code: bool = False
    strong: bool = False
    link: str | None = None  # Raw target as written.
    image: str | None = None  # Source for an image; text holds its alt.


@dataclass
class Block:
    kind: str  # heading, paragraph, list, code, table, image
    line: int
    level: int = 0
    spans: list[Span] = field(default_factory=list)
    slug: str = ""
    ordered: bool = False
    start: int = 1
    items: list[list[list[Span]]] = field(default_factory=list)  # item -> paragraphs
    lang: str = ""
    code: str = ""
    snippet: str | None = None
    source: str | None = None  # Repository file this block quotes verbatim.
    header: list[list[Span]] = field(default_factory=list)
    align: list[str] = field(default_factory=list)
    rows: list[list[list[Span]]] = field(default_factory=list)


@dataclass
class Document:
    path: Path
    blocks: list[Block]
    anchors: dict[str, int]  # slug -> heading line

    @property
    def title(self) -> str:
        for b in self.blocks:
            if b.kind == "heading" and b.level == 1:
                return plain(b.spans)
        return self.path.stem

    def spans(self):
        """Every inline span with its source line, in reading order."""
        for b in self.blocks:
            groups = [b.spans] + b.header + [c for row in b.rows for c in row]
            groups += [p for item in b.items for p in item]
            for g in groups:
                for s in g:
                    yield b.line, s


def plain(spans: list[Span]) -> str:
    return "".join(s.text for s in spans)


def slugify(text: str) -> str:
    """GitHub's heading anchor: lowercase, drop punctuation, spaces to hyphens."""
    out = []
    for ch in text.lower():
        cat = unicodedata.category(ch)
        if ch in " -" or ch == "_" or cat[0] in "LN" or cat == "Mn":
            out.append("-" if ch == " " else ch)
    return "".join(out)


_PUNCT = set("!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~")
_IMG_TAG = re.compile(r"<img\s+([^>]*?)/?>")
_ATTR = re.compile(r'(\w+)="([^"]*)"')


def inline(text: str, where: str) -> list[Span]:
    """Parse code, strong, links and images. Fail on anything ambiguous."""
    spans: list[Span] = []

    def add(s: Span):
        last = spans[-1] if spans else None
        if (
            last
            and not s.code
            and not last.code
            and not s.image
            and not last.image
            and (last.strong, last.link) == (s.strong, s.link)
        ):
            last.text += s.text
        else:
            spans.append(s)

    def scan(t: str, strong: bool, link: str | None):
        i = 0
        buf = []

        def flush():
            if buf:
                add(Span(html.unescape("".join(buf)), strong=strong, link=link))
                buf.clear()

        while i < len(t):
            c = t[i]
            if c == "\\" and i + 1 < len(t) and t[i + 1] in _PUNCT:
                buf.append(t[i + 1].replace("&", "&amp;"))
                i += 2
                continue
            if c == "`":
                n = len(t[i:]) - len(t[i:].lstrip("`"))
                close = t.find("`" * n, i + n)
                while close >= 0 and t[close + n : close + n + 1] == "`":
                    close = t.find("`" * n, close + n + 1)
                if close < 0:
                    raise DocError(f"{where}: unclosed code span")
                flush()
                body = t[i + n : close]
                if len(body) > 1 and body[0] == " " and body[-1] == " " and body.strip():
                    body = body[1:-1]
                spans.append(Span(body, code=True, strong=strong, link=link))
                i = close + n
                continue
            if t.startswith("**", i):
                if strong:
                    raise DocError(f"{where}: nested strong emphasis")
                close = t.find("**", i + 2)
                if close < 0:
                    raise DocError(f"{where}: unclosed **")
                flush()
                scan(t[i + 2 : close], True, link)
                i = close + 2
                continue
            if t.startswith("![", i) or (c == "[" and link is None):
                image = c == "!"
                start = i + (2 if image else 1)
                depth, j = 1, start
                while j < len(t) and depth:
                    if t[j] == "\\":
                        j += 1
                    elif t[j] == "[":
                        depth += 1
                    elif t[j] == "]":
                        depth -= 1
                    j += 1
                if depth or j >= len(t) or t[j] != "(":
                    if image:
                        raise DocError(f"{where}: malformed image")
                    buf.append(c)
                    i += 1
                    continue
                close = t.find(")", j)
                if close < 0:
                    raise DocError(f"{where}: unclosed link target")
                label, target = t[start : j - 1], t[j + 1 : close].strip()
                if not target or " " in target:
                    raise DocError(f"{where}: link target {target!r} needs no spaces or titles")
                flush()
                if image:
                    spans.append(Span(html.unescape(label), image=target, link=link))
                else:
                    scan(label, strong, target)
                i = close + 1
                continue
            if c == "<":
                tag = _IMG_TAG.match(t, i)
                if tag:
                    attrs = dict(_ATTR.findall(tag.group(1)))
                    if "src" not in attrs or "alt" not in attrs:
                        raise DocError(f"{where}: <img> needs alt and src")
                    flush()
                    spans.append(Span(attrs["alt"], image=attrs["src"], link=link))
                    i = tag.end()
                    continue
                auto = re.match(r"<(https?://[^>\s]+)>", t[i:])
                if auto:
                    flush()
                    add(Span(auto.group(1), strong=strong, link=auto.group(1)))
                    i += auto.end()
                    continue
                if re.match(r"</?[A-Za-z]", t[i:]):
                    raise DocError(f"{where}: raw HTML is not supported")
            buf.append(c)
            i += 1
        flush()

    scan(text, False, None)
    for s in spans:
        if not s.code and not s.image and ("**" in s.text):
            raise DocError(f"{where}: stray **")
    return spans


_HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*#*\s*$")
_FENCE = re.compile(r"^(\s*)(`{3,})([\w+-]*)\s*$")
_ITEM = re.compile(r"^([-*]|(\d+)[.)])\s+(.*)$")
_NESTED = re.compile(r"^\s{2,}([-*]|\d+[.)])\s+")
_RULE = re.compile(r"^\s*\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)*\|?\s*$")
_COMMENT = re.compile(r"^<!--(.*?)-->\s*$")


def cells(line: str) -> list[str]:
    body = line.strip()
    if body.startswith("|"):
        body = body[1:]
    if body.endswith("|") and not body.endswith("\\|"):
        body = body[:-1]
    out, cur, i = [], [], 0
    while i < len(body):
        if body[i] == "\\" and i + 1 < len(body) and body[i + 1] == "|":
            cur.append("|")
            i += 2
            continue
        if body[i] == "`":
            close = body.find("`", i + 1)
            if close > 0:
                cur.append(body[i : close + 1].replace("\\|", "|"))
                i = close + 1
                continue
        if body[i] == "|":
            out.append("".join(cur).strip())
            cur = []
        else:
            cur.append(body[i])
        i += 1
    out.append("".join(cur).strip())
    return out


def parse(path: Path, text: str | None = None) -> Document:
    rel = rel_path(path)
    lines = (path.read_text(encoding="utf-8") if text is None else text).split("\n")
    blocks: list[Block] = []
    anchors: dict[str, int] = {}
    counts: dict[str, int] = {}
    snippet: str | None = None
    source: str | None = None
    i = 0

    def where(n: int) -> str:
        return f"{rel}:{n + 1}"

    def starts_block(line: str) -> bool:
        return bool(
            _HEADING.match(line)
            or _FENCE.match(line)
            or _ITEM.match(line)
            or line.startswith("|")
            or line.startswith("<!--")
        )

    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
            continue
        if "\t" in line:
            raise DocError(f"{where(i)}: use spaces, not tabs")
        comment = _COMMENT.match(line)
        if comment:
            body = comment.group(1).strip()
            if body.startswith("snippet:"):
                snippet = body.split(":", 1)[1].strip()
                if not re.fullmatch(r"[a-z0-9-]+", snippet):
                    raise DocError(f"{where(i)}: snippet context must be a lowercase name")
            elif body.startswith("from:"):
                source = body.split(":", 1)[1].strip()
            if snippet is not None and source is not None:
                raise DocError(f"{where(i)}: use one of snippet or from for a code block")
            i += 1
            continue
        if line.startswith("<!--"):
            raise DocError(f"{where(i)}: keep HTML comments on one line")
        fence = _FENCE.match(line)
        if fence:
            indent, ticks, lang = fence.groups()
            if lang not in FENCES:
                raise DocError(f"{where(i)}: unsupported code language {lang!r}")
            body, j = [], i + 1
            while j < len(lines) and lines[j].strip() != ticks:
                part = lines[j]
                if indent and part.startswith(indent):
                    part = part[len(indent) :]
                body.append(part)
                j += 1
            if j == len(lines):
                raise DocError(f"{where(i)}: unclosed code fence")
            blocks.append(
                Block("code", i + 1, lang=lang, code="\n".join(body), snippet=snippet, source=source)
            )
            snippet = source = None
            i = j + 1
            continue
        if snippet is not None or source is not None:
            raise DocError(f"{where(i)}: a snippet or from comment must precede a code fence")
        heading = _HEADING.match(line)
        if heading:
            level = len(heading.group(1))
            if level > 3:
                raise DocError(f"{where(i)}: use at most three heading levels")
            spans = inline(heading.group(2), where(i))
            if any(s.link or s.image for s in spans):
                raise DocError(f"{where(i)}: headings cannot contain links or images")
            base = slugify(plain(spans))
            n = counts.get(base, 0)
            counts[base] = n + 1
            slug = base if n == 0 else f"{base}-{n}"
            anchors[slug] = i + 1
            blocks.append(Block("heading", i + 1, level=level, spans=spans, slug=slug))
            i += 1
            continue
        if line.startswith("|"):
            if i + 1 >= len(lines) or not _RULE.match(lines[i + 1]):
                raise DocError(f"{where(i)}: a table needs a header separator")
            header = cells(line)
            rule = cells(lines[i + 1])
            if len(rule) != len(header):
                raise DocError(f"{where(i)}: separator has {len(rule)} columns, header has {len(header)}")
            align = [
                "center" if r.startswith(":") and r.endswith(":") else "end" if r.endswith(":") else "start"
                for r in rule
            ]
            block = Block("table", i + 1, align=align)
            block.header = [inline(c, where(i)) for c in header]
            j = i + 2
            while j < len(lines) and lines[j].startswith("|"):
                row = cells(lines[j])
                if len(row) != len(header):
                    raise DocError(f"{where(j)}: row has {len(row)} cells, header has {len(header)}")
                block.rows.append([inline(c, where(j)) for c in row])
                j += 1
            blocks.append(block)
            i = j
            continue
        item = _ITEM.match(line)
        if item:
            ordered = item.group(2) is not None
            block = Block("list", i + 1, ordered=ordered, start=int(item.group(2) or 1))
            j = i
            while j < len(lines):
                m = _ITEM.match(lines[j])
                if not m or (m.group(2) is not None) != ordered:
                    break
                paragraphs, current, start = [], [m.group(3)], j
                j += 1
                while j < len(lines):
                    nxt = lines[j]
                    if _NESTED.match(nxt):
                        raise DocError(f"{where(j)}: nested lists are not supported")
                    if nxt.startswith("  ") and nxt.strip():
                        if _FENCE.match(nxt):
                            raise DocError(f"{where(j)}: move code out of the list item")
                        current.append(nxt.strip())
                        j += 1
                    elif not nxt.strip() and j + 1 < len(lines) and lines[j + 1].startswith("  ") \
                            and lines[j + 1].strip() and not _NESTED.match(lines[j + 1]):
                        paragraphs.append(current)
                        current = []
                        j += 1
                    else:
                        break
                paragraphs.append(current)
                block.items.append([inline(" ".join(p), where(start)) for p in paragraphs if p])
                # A blank line between items keeps the same list.
                if j < len(lines) and not lines[j].strip() and j + 1 < len(lines):
                    m2 = _ITEM.match(lines[j + 1])
                    if m2 and (m2.group(2) is not None) == ordered:
                        j += 1
            blocks.append(block)
            i = j
            continue
        if line.startswith("    "):
            raise DocError(f"{where(i)}: use a fenced block instead of indented code")
        if line.lstrip().startswith(">"):
            raise DocError(f"{where(i)}: block quotes are not supported")
        if re.match(r"^\s*(-{3,}|\*{3,})\s*$", line):
            raise DocError(f"{where(i)}: horizontal rules are not supported")
        body, j = [line.strip()], i + 1
        while j < len(lines) and lines[j].strip() and not starts_block(lines[j]):
            if lines[j].startswith("    "):
                raise DocError(f"{where(j)}: unexpected indentation")
            body.append(lines[j].strip())
            j += 1
        spans = inline(" ".join(body), where(i))
        if len(spans) == 1 and spans[0].image and not spans[0].link:
            blocks.append(Block("image", i + 1, spans=spans))
        else:
            blocks.append(Block("paragraph", i + 1, spans=spans))
        i = j
    if snippet is not None or source is not None:
        raise DocError(f"{rel}: trailing snippet or from comment")
    return Document(path, blocks, anchors)


def rel_path(path: Path) -> str:
    try:
        return path.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        return path.as_posix()


# ---------------------------------------------------------------------------
# Corpus


def sources(root: Path = ROOT) -> list[Path]:
    """The documents published on the site, in sidebar order."""
    docs = sorted((root / "docs").glob("*.md"))
    return [root / "README.md", root / "CONTRIBUTING.md", *docs]


def load(paths: list[Path]) -> tuple[dict[Path, Document], list[str]]:
    docs, errors = {}, []
    for p in paths:
        try:
            docs[p.resolve()] = parse(p)
        except DocError as e:
            errors.append(str(e))
    return docs, errors


def resolve(doc: Path, target: str) -> tuple[Path | None, str]:
    """Split a relative link into a file and an anchor. External links return None."""
    if re.match(r"^[a-z][a-z0-9+.-]*:", target):
        return None, ""
    file, _, anchor = target.partition("#")
    path = doc.resolve() if not file else (doc.parent / file).resolve()
    return path, anchor


def check_links(docs: dict[Path, Document], root: Path = ROOT) -> list[str]:
    errors = []
    for path, doc in docs.items():
        rel = rel_path(path)
        for line, span in doc.spans():
            for target, kind in ((span.link, "link"), (span.image, "image")):
                if not target:
                    continue
                if target.startswith(("http://", "https://", "mailto:")):
                    if kind == "image":
                        errors.append(f"{rel}:{line}: images must be stored in the repository")
                    continue
                if re.match(r"^[a-z][a-z0-9+.-]*:", target):
                    errors.append(f"{rel}:{line}: unsupported link scheme in {target}")
                    continue
                file, anchor = resolve(path, target)
                if not file.exists():
                    errors.append(f"{rel}:{line}: {kind} target {target} does not exist")
                    continue
                try:
                    file.relative_to(root.resolve())
                except ValueError:
                    errors.append(f"{rel}:{line}: {target} leaves the repository")
                    continue
                if anchor:
                    target_doc = docs.get(file)
                    if target_doc is None and file.suffix == ".md":
                        try:
                            target_doc = parse(file)
                        except DocError as e:
                            errors.append(str(e))
                            continue
                    if target_doc is None:
                        if not re.fullmatch(r"L\d+(-L\d+)?", anchor):
                            errors.append(f"{rel}:{line}: {target} has an anchor but is not Markdown")
                    elif anchor not in target_doc.anchors:
                        errors.append(f"{rel}:{line}: #{anchor} is not a heading in {rel_path(file)}")
    return errors


def check_headers(root: Path = ROOT) -> list[str]:
    """Header comments that point into the docs must resolve too."""
    errors = []
    pattern = re.compile(r"docs/([\w.-]+\.md)(?:#([\w-]+))?")
    cache: dict[Path, Document] = {}
    for header in sorted((root / "include/rift").rglob("*.hpp")):
        for n, line in enumerate(header.read_text().split("\n"), 1):
            if "//" not in line:
                continue
            for m in pattern.finditer(line[line.index("//") :]):
                target = root / "docs" / m.group(1)
                where = f"{rel_path(header)}:{n}"
                if not target.exists():
                    errors.append(f"{where}: docs/{m.group(1)} does not exist")
                    continue
                if m.group(2):
                    doc = cache.get(target) or cache.setdefault(target, parse(target))
                    if m.group(2) not in doc.anchors:
                        errors.append(f"{where}: #{m.group(2)} is not a heading in docs/{m.group(1)}")
    return errors


def check_fences(docs: dict[Path, Document]) -> list[str]:
    errors = []
    for path, doc in docs.items():
        for b in doc.blocks:
            if b.kind != "code":
                continue
            where = f"{rel_path(path)}:{b.line}"
            if b.lang == "json":
                try:
                    json.loads(b.code)
                except ValueError as e:
                    errors.append(f"{where}: invalid JSON ({e})")
            if b.snippet and b.lang != "cpp":
                errors.append(f"{where}: only C++ blocks take a snippet context")
    return errors


def check_excerpts(docs: dict[Path, Document], root: Path = ROOT) -> list[str]:
    """A block after <!-- from: path --> must be whole lines copied from that file."""
    errors = []
    base = root.resolve()
    for path, doc in docs.items():
        for b in doc.blocks:
            if b.kind != "code" or b.source is None:
                continue
            where = f"{rel_path(path)}:{b.line}"
            file = (root / b.source).resolve()
            if not file.is_relative_to(base):
                errors.append(f"{where}: {b.source} is outside the repository")
                continue
            if not file.is_file():
                errors.append(f"{where}: no file {b.source}")
                continue
            if not excerpt(b.code.split("\n"), file.read_text(encoding="utf-8").split("\n")):
                errors.append(f"{where}: code no longer matches {b.source}")
    return errors


def excerpt(block: list[str], lines: list[str]) -> bool:
    """True when block is consecutive whole lines of the file, less one shared indent."""
    def indent(line: str) -> int:
        return len(line) - len(line.lstrip(" "))

    first = block[0]
    for start in range(len(lines) - len(block) + 1):
        shift = indent(lines[start]) - indent(first)
        if shift < 0 or lines[start][shift:] != first:
            continue
        pad = " " * shift
        if all(
            (not want and not got.strip()) or (got.startswith(pad) and got[shift:] == want)
            for want, got in zip(block[1:], lines[start + 1 :])
        ):
            return True
    return False


# ---------------------------------------------------------------------------
# C++ snippets


def snippet_source(block: Block, where: str) -> str:
    code = block.code
    name = block.snippet
    file = where.rsplit(":", 1)[0]  # Preserve Windows drive letters.
    if name == "skip" or block.source is not None:
        return ""
    if name is None:
        if re.search(r"^\s*#include\s+<rift/", code, re.M):
            return f'#line {block.line + 1} "{file}"\n{code}\n'
        raise DocError(
            f"{where}: a C++ fragment needs <!-- snippet: name --> naming a context in tools/snippets"
        )
    context = SNIPPETS / f"{name}.cpp"
    if not context.is_file():
        raise DocError(f"{where}: no snippet context tools/snippets/{name}.cpp")
    text = context.read_text()
    if text.count("// @snippet\n") != 1:
        raise DocError(f"{where}: tools/snippets/{name}.cpp needs one '// @snippet' line")
    # A fragment may open with the includes it teaches. Those belong at file
    # scope, ahead of the context, while the body still reports its own lines.
    lines = code.split("\n")
    head = 0
    while head < len(lines) and (lines[head].startswith("#include") or not lines[head].strip()):
        head += 1
    includes = "\n".join(lines[:head])
    body = "\n".join(lines[head:])
    prefix = f'#line {block.line + 1} "{file}"\n{includes}\n#line 1 "tools/snippets/{name}.cpp"\n'
    return prefix + text.replace("// @snippet\n", f'#line {block.line + 1 + head} "{file}"\n{body}\n')


def compile_snippets(docs: dict[Path, Document], cxx: list[str], jobs: int = 8) -> list[str]:
    errors, units = [], []
    for path, doc in docs.items():
        for b in doc.blocks:
            if b.kind != "code" or b.lang != "cpp":
                continue
            where = f"{rel_path(path)}:{b.line}"
            try:
                source = snippet_source(b, where)
            except DocError as e:
                errors.append(str(e))
                continue
            if source:
                units.append((where, source))
    if not units:
        return errors

    compiler = Path(cxx[0])
    msvc = compiler.stem.lower() in {"cl", "clang-cl"}
    if msvc:
        flags = ["/nologo", "/Zs", "/std:c++20", "/permissive-", "/utf-8"]
    else:
        flags = ["-std=c++20", "-fsyntax-only", "-Wall", "-Wno-unused"]
    env = None
    if msvc and sys.platform == "win32" and not os.environ.get("INCLUDE"):
        # Visual Studio's CMake generator finds cl.exe even outside a
        # developer shell. Obtain its matching SDK include path once.
        for parent in compiler.parents:
            if parent.name.lower() != "vc":
                continue
            setup = parent / "Auxiliary/Build/vcvars64.bat"
            if setup.is_file():
                output = subprocess.check_output(
                    ["cmd.exe", "/d", "/c", "call", str(setup), ">nul", "&&", "set", "INCLUDE"],
                    text=True,
                )
                include = next(
                    s.split("=", 1)[1] for s in output.splitlines() if s.upper().startswith("INCLUDE=")
                )
                env = dict(os.environ, INCLUDE=include)
                break

    def build(unit):
        where, source = unit
        with tempfile.NamedTemporaryFile("w", encoding="utf-8", suffix=".cpp", delete=False) as f:
            f.write(source)
            name = f.name
        try:
            result = subprocess.run(
                [*cxx, *flags, f"-I{ROOT / 'include'}", f"-I{SNIPPETS}", name],
                env=env,
                capture_output=True,
                text=True,
                check=False,
                timeout=120,
            )
        finally:
            os.unlink(name)
        if result.returncode:
            detail = "\n".join((result.stderr + result.stdout).strip().splitlines()[:12])
            return f"{where}: C++ snippet does not compile\n{detail}"
        return None

    with ThreadPoolExecutor(jobs) as pool:
        errors += [e for e in pool.map(build, units) if e]
    return errors


# ---------------------------------------------------------------------------
# API coverage


@dataclass(frozen=True)
class Symbol:
    header: str
    owner: str  # Enclosing type or namespace-qualified owner, "" at namespace scope.
    name: str
    kind: str  # type, function, constant, member, enumerator
    line: int

    @property
    def qualified(self) -> str:
        return f"{self.owner}::{self.name}" if self.owner else self.name


def _strip(text: str) -> str:
    """Blank comments, strings and preprocessor lines, keeping line numbers."""
    out, i, n = [], 0, len(text)
    while i < n:
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2) + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif text.startswith('R"(', i):
            j = text.find(')"', i) + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif text[i] == "'" and i and text[i - 1].isalnum() and text[i + 1 : i + 2].isalnum():
            out.append(text[i])  # Digit separator, as in 12'288.
            i += 1
        elif text[i] in "\"'":
            q, j = text[i], i + 1
            while j < n and text[j] != q:
                j += 2 if text[j] == "\\" else 1
            out.append(" " * (j + 1 - i))
            i = j + 1
        else:
            out.append(text[i])
            i += 1
    stripped = "".join(out)
    return "\n".join("" if l.lstrip().startswith("#") else l for l in stripped.split("\n"))


_TYPE = re.compile(r"\b(?:enum\s+class|enum|struct|class)\s+(\w+)(?:\s+final)?\s*(?::[^;{]*)?\{")
_USING = re.compile(r"^\s*using\s+(\w+)\s*=")
_CONST = re.compile(r"\b(?:inline\s+)?(?:static\s+)?constexpr\s+[\w:<>,\s]+?\b(\w+)\s*(?:=|\{)")
_FUNC = re.compile(r"(?:^|[\s*&>])(\w+)\s*\($")
_SKIP_NAMES = {"operator", "if", "for", "while", "switch", "return", "sizeof", "static_assert",
               "requires", "decltype", "alignas", "noexcept"}


def symbols(header: Path, name: str) -> list[Symbol]:
    """Public declarations in one header. A light scanner tuned to Rift's style."""
    text = _strip(header.read_text())
    found: list[Symbol] = []
    # Frames: (kind, owner, public). Kinds: namespace, type, enum, block.
    stack: list[tuple[str, str, bool]] = [("namespace", "", True)]
    stmt_start = 0
    paren = 0

    def line_of(pos: int) -> int:
        return text.count("\n", 0, pos) + 1

    for i, c in enumerate(text):
        frame = stack[-1]
        if c == "(":
            paren += 1
            continue
        if c == ")":
            paren -= 1
            continue
        if paren:
            continue
        scope = frame[0] in ("namespace", "type") and frame[2]
        if c == "{":
            head = text[stmt_start:i]
            kind, owner, public = "block", frame[1], False
            t = _TYPE.search(text, stmt_start, i + 1)
            if ns := re.search(r"\bnamespace\s+([\w:]+)\s*$", head):
                kind, public = "namespace", True
                owner = "::".join(filter(None, (frame[1], ns.group(1).removeprefix("rift::"))))
                if owner == "rift":
                    owner = ""
            elif scope and t and t.end() == i + 1 and not re.search(r"[=(]", text[stmt_start : t.start()]):
                tname = t.group(1)
                kind = "enum" if t.group(0).startswith("enum") else "type"
                public = kind == "enum" or t.group(0).startswith("struct")
                owner = f"{frame[1]}::{tname}" if frame[1] else tname
                found.append(Symbol(name, frame[1], tname, "type", line_of(t.start(1))))
            elif scope:
                declare(found, name, frame, head, line_of(stmt_start + len(head) - len(head.lstrip())),
                        body=True)
            stack.append((kind, owner, public))
            stmt_start = i + 1
        elif c == "}":
            closing = stack.pop()
            if closing[0] == "enum":
                for m in re.finditer(r"(?:^|,)\s*(\w+)", text[stmt_start:i]):
                    found.append(Symbol(name, closing[1], m.group(1), "enumerator",
                                        line_of(stmt_start + m.start(1))))
            stmt_start = i + 1
        elif c == ";" and frame[0] != "enum":
            if scope:
                stmt = text[stmt_start:i]
                declare(found, name, frame, stmt, line_of(stmt_start + len(stmt) - len(stmt.lstrip())))
            stmt_start = i + 1
        elif c == ":" and frame[0] == "type" and text[i + 1 : i + 2] != ":" and text[i - 1] != ":":
            access = re.search(r"\b(public|private|protected)\s*$", text[stmt_start:i])
            if access:
                stack[-1] = (frame[0], frame[1], access.group(1) == "public")
                stmt_start = i + 1
    return [s for s in found if s.name not in _SKIP_NAMES and not s.name.startswith("_")]


def declare(found, header, frame, stmt, line, body=False):
    s = " ".join(stmt.split())
    s = re.sub(r"^template\s*<[^>]*>\s*", "", s)
    s = re.sub(r"\[\[[^\]]*\]\]\s*", "", s)
    s = re.sub(r"^(RIFT_\w+\s+)+", "", s)
    if not s or s.startswith(("friend ", "static_assert", "namespace ", "return ", "using namespace")):
        return
    using = _USING.match(s)
    if using:
        found.append(Symbol(header, frame[1], using.group(1), "type", line))
        return
    if re.match(r"^(class|struct)\s+\w+$", s):
        return  # Forward declaration.
    # A constant's initializer may itself call a function or use a cast.
    if "(" not in s.partition("=")[0]:
        if re.search(r"\bconstexpr\b", s):
            # inline constexpr T a = 1, b = 2;
            decl = re.sub(r"\{[^{}]*\}", "", s)
            head, *rest = decl.split(",")
            names = [re.search(r"(\w+)\s*(?:=.*)?$", head)] + [re.match(r"\s*(\w+)\s*=", r) for r in rest]
            for m in names:
                if m:
                    found.append(Symbol(header, frame[1], m.group(1), "constant", line))
        return
    call = re.search(r"(?:^|[\s*&>:])(~?\w+)\s*\(", s)
    if not call or "=" in s[: call.start()]:
        return
    prefix = s[: call.start(1)]
    fname = call.group(1)
    if prefix.endswith("::") or prefix.rstrip().endswith("operator") or fname == "operator":
        return  # Out-of-class definitions and operators.
    if re.search(r"=\s*(delete|default)$", s) or fname.startswith("~"):
        return
    if frame[0] == "type" and fname == frame[1].split("::")[-1]:
        return  # Constructors are documented with their type.
    if fname in _SKIP_NAMES:
        return
    kind = "member" if frame[0] == "type" else "function"
    found.append(Symbol(header, frame[1], fname, kind, line))


def required(root: Path = ROOT) -> list[Symbol]:
    out: list[Symbol] = []
    for name in CORE:
        path = root / "include/rift" / name
        if path.exists():
            out += symbols(path, name)
    seen, unique = set(), []
    for s in out:
        key = (s.owner, s.name)
        if key not in seen:
            seen.add(key)
            unique.append(s)
    return unique


def check_api(docs: dict[Path, Document], root: Path = ROOT) -> list[str]:
    errors = []
    api_path = (root / API).resolve()
    api = docs.get(api_path)
    if api is None:
        return [f"{API}: missing API reference"]
    # A member counts when its section heading names the owner, or when written
    # with its owner, such as `Ui::begin`. Everything else must appear in code.
    words: set[str] = set()
    sections: dict[str, set[str]] = {}
    heading = ""
    for b in api.blocks:
        if b.kind == "heading":
            heading = plain(b.spans)
        groups = [b.spans] + b.header + [c for row in b.rows for c in row]
        groups += [p for item in b.items for p in item]
        for g in groups:
            for s in g:
                if s.code:
                    tokens = set(re.findall(r"[A-Za-z_]\w*(?:::\w+)*", s.text))
                    words |= tokens
                    for t in tokens:
                        words |= set(t.split("::"))
                        parts = t.split("::")
                        for k in range(len(parts) - 1):
                            words.add("::".join(parts[k:]))
                    sections.setdefault(heading, set()).update(
                        p for t in tokens for p in t.split("::"))
        if b.kind == "code":
            words |= set(re.findall(r"[A-Za-z_]\w*", b.code))
    symbols = required(root)
    type_names = [s.name for s in symbols if s.kind == "type"]
    for sym in symbols:
        short_owner = sym.owner.split("::")[-1] if sym.owner else ""
        if sym.kind in ("member", "enumerator"):
            qualified = f"{short_owner}::{sym.name}"
            ok = qualified in words or any(
                re.search(rf"\b{re.escape(short_owner)}\b", h) and sym.name in names
                for h, names in sections.items()
            )
        elif sym.kind == "type" and sym.owner and type_names.count(sym.name) > 1:
            # For example, documenting the control State cannot also cover reload::State.
            ok = sym.qualified in words
        else:
            ok = sym.name in words
        if not ok:
            label = f"{short_owner}::{sym.name}" if short_owner else sym.name
            errors.append(f"include/rift/{sym.header}:{sym.line}: {sym.kind} {label} is missing from {API}")
    # Every public header is named somewhere a reader can find it.
    corpus = "\n".join(p.read_text() for p in docs)
    for header in sorted((root / "include/rift").rglob("*.hpp")):
        rel = header.relative_to(root / "include").as_posix()
        if rel not in corpus:
            errors.append(f"include/{rel}: header is not named in any document")
    return errors


# ---------------------------------------------------------------------------


def check(root: Path = ROOT, cxx: list[str] | None = None) -> list[str]:
    docs, errors = load(sources(root))
    errors += check_links(docs, root)
    errors += check_fences(docs)
    errors += check_excerpts(docs, root)
    errors += check_headers(root)
    errors += check_api(docs, root)
    if cxx:
        errors += compile_snippets(docs, cxx)
    return errors


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    c = sub.add_parser("check", help="links, anchors, snippets and API coverage")
    c.add_argument("--cxx", default=os.environ.get("CXX", "c++"), help="C++ compiler for snippets")
    c.add_argument("--sysroot", default="", help="macOS SDK path for the snippet compiler")
    c.add_argument("--no-compile", action="store_true", help="skip compiling the C++ snippets")
    sub.add_parser("symbols", help="list the API symbols the reference must cover")
    option = parser.parse_args(argv)
    if option.command == "symbols":
        for s in required():
            print(f"{s.header}:{s.line}\t{s.kind}\t{s.qualified}")
        return 0
    cxx = None if option.no_compile else shlex.split(option.cxx)
    if cxx and option.sysroot:
        cxx += ["-isysroot", option.sysroot]
    errors = check(ROOT, cxx)
    for e in errors:
        print(e, file=sys.stderr)
    if errors:
        print(f"docs: {len(errors)} problem(s)", file=sys.stderr)
        return 1
    print("docs: links, anchors, code blocks and API coverage passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
