"""Each class of documentation fault must fail tools/docs.py before the real docs pass."""

import os
import shlex
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import docs  # noqa: E402

CXX = shlex.split(os.environ.get("CXX", "c++"))


def tree(files: dict[str, str]) -> Path:
    root = Path(tempfile.mkdtemp(prefix="rift-docs-"))
    for name, body in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(body)
    return root


def expect_parse_error(body: str, fragment: str):
    try:
        docs.parse(Path("docs/x.md"), body)
    except docs.DocError as e:
        assert fragment in str(e), (fragment, str(e))
        return
    raise AssertionError(f"expected {fragment!r} for {body!r}")


def links():
    root = tree(
        {
            "README.md": "# Rift\n\nSee [the guide](docs/guide.md#start) and [gone](docs/gone.md).\n",
            "CONTRIBUTING.md": "# Contributing\n\n[Bad anchor](docs/guide.md#nowhere)\n",
            "docs/guide.md": "# Guide\n\n## Start\n\n![Shot](missing.png)\n\n[Self](#start) [Up](../README.md#rift)\n",
        }
    )
    loaded, errors = docs.load(docs.sources(root))
    assert not errors, errors
    errors = docs.check_links(loaded, root)
    text = "\n".join(errors)
    assert "docs/gone.md does not exist" in text, text
    assert "#nowhere is not a heading" in text, text
    assert "image target missing.png does not exist" in text, text
    assert len(errors) == 3, errors


def anchors():
    doc = docs.parse(
        Path("docs/x.md"),
        "# Title\n\n## The `Ui::begin` call\n\n## Repeat\n\n## Repeat\n\n## Sprites, 2.5D & depth\n",
    )
    assert list(doc.anchors) == ["title", "the-uibegin-call", "repeat", "repeat-1", "sprites-25d--depth"]


def syntax():
    expect_parse_error("# T\n\n#### Deep\n", "three heading levels")
    expect_parse_error("# T\n\n- one\n  - nested\n", "nested lists")
    expect_parse_error("# T\n\n```\nopen\n", "unclosed code fence")
    expect_parse_error("# T\n\n```python\nx\n```\n", "unsupported code language")
    expect_parse_error("# T\n\nA `stray\n", "unclosed code span")
    expect_parse_error("# T\n\nSome **bold\n", "unclosed **")
    expect_parse_error("# T\n\n<div>raw</div>\n", "raw HTML")
    expect_parse_error("# T\n\n> quoted\n", "block quotes")
    expect_parse_error("# T\n\n| a | b |\n| --- |\n", "separator has 1 columns")
    expect_parse_error("# T\n\n<!-- snippet: ui -->\nNot code\n", "must precede a code fence")
    doc = docs.parse(
        Path("docs/x.md"),
        "# T\n\nA **bold `code`** and [a `link`](y.md#z) and \\*star\\*.\n\n"
        "- First line\n  continues\n- Second\n\n1. One\n2. Two\n\n"
        "| Name | Limit |\n| --- | ---: |\n| `a\\|b` | 1 |\n\n![Alt](i.png)\n",
    )
    kinds = [b.kind for b in doc.blocks]
    assert kinds == ["heading", "paragraph", "list", "list", "table", "image"], kinds
    para = doc.blocks[1].spans
    assert [(s.text, s.code, s.strong, s.link) for s in para] == [
        ("A ", False, False, None),
        ("bold ", False, True, None),
        ("code", True, True, None),
        (" and ", False, False, None),
        ("a ", False, False, "y.md#z"),
        ("link", True, False, "y.md#z"),
        (" and *star*.", False, False, None),
    ], para
    assert docs.plain(doc.blocks[2].items[0][0]) == "First line continues"
    assert doc.blocks[3].ordered and len(doc.blocks[3].items) == 2
    assert doc.blocks[4].align == ["start", "end"]
    assert doc.blocks[4].rows[0][0][0].text == "a|b"


def snippets():
    root = tree(
        {
            "README.md": "# Rift\n",
            "CONTRIBUTING.md": "# C\n",
            "docs/a.md": "# A\n\n```cpp\n#include <rift/ui.hpp>\nint x = rift::quad_limit;\n```\n\n"
            "```cpp\n#include <rift/ui.hpp>\nint y = rift::no_such_limit;\n```\n\n"
            "```cpp\nui.fill({}, {});\n```\n\n"
            "<!-- snippet: frame -->\n```cpp\nui.fill({0, 0, 1, 1}, rift::rgb(0xffffff));\n```\n\n"
            "<!-- snippet: nowhere -->\n```cpp\nint z;\n```\n\n"
            '```json\n{"broken": }\n```\n\n'
            "<!-- snippet: frame -->\n```cpp\n#include <rift/fx/draw.hpp>\n\n"
            "rift::fx::draw(ui, {}, {{0, 0}, 1, v.scale});\n```\n\n"
            "<!-- snippet: frame -->\n```cpp\n#include <rift/fx/draw.hpp>\n\nui.no_such_call();\n```\n",
        }
    )
    loaded, errors = docs.load(docs.sources(root))
    assert not errors, errors
    errors = docs.compile_snippets(loaded, CXX) + docs.check_fences(loaded)
    text = "\n".join(errors)
    assert "a.md:3:" not in text, text
    assert "a.md:8: C++ snippet does not compile" in text and "no_such_limit" in text, text
    assert "a.md:13: a C++ fragment needs" in text, text
    assert "a.md:17:" not in text, text  # The shared frame context compiles.
    assert "no snippet context tools/snippets/nowhere.cpp" in text, text
    assert "invalid JSON" in text, text
    assert "a.md:33:" not in text, text  # A leading include is hoisted to file scope.
    assert "a.md:39: C++ snippet does not compile" in text, text
    assert "docs/a.md:42:" in text or "docs/a.md(42)" in text, text  # GCC/Clang or MSVC.
    assert "no_such_call" in text, text
    assert len(errors) == 5, errors


def coverage():
    header = (
        "#pragma once\n#include <array>\nnamespace rift {\n"
        "inline constexpr int limit = 12'288;\n"
        "inline constexpr int shortcut_digits = int(10);\n"
        "struct State {};\n"
        "enum class Error : unsigned char { ok, phase };\n"
        "struct Box {\n    int w = 0;\n    int area() const { return w; }\n};\n"
        "class Ui final {\n  public:\n    Ui();\n    [[nodiscard]] Error begin(int bounds = {});\n"
        "    void fill(int x);\n  private:\n    void hidden();\n};\n"
        "inline void Ui::fill(int x) { (void)x; }\n"
        "void label(Ui& ui, const char* text = \"a;b{\");\n"
        "}\n"
    )
    api = (
        "# API\n\n## Ui\n\n`Ui::begin` starts a frame and `fill` paints.\n\n"
        "| Error | Meaning |\n| --- | --- |\n| `Error::ok` | Fine |\n\n`limit` and `Box`.\n"
    )
    root = tree(
        {
            "README.md": "# Rift\n\nSee `rift/ui.hpp` and `rift/reload.hpp`.\n",
            "CONTRIBUTING.md": "# C\n",
            "docs/api.md": api + "\n`State` describes the control.\n",
            "include/rift/ui.hpp": header,
            "include/rift/reload.hpp": "namespace rift::reload { struct State {}; }\n",
            "include/rift/extra.hpp": "#pragma once\n",
        }
    )
    found = {s.qualified: s.kind for s in docs.symbols(root / "include/rift/ui.hpp", "ui.hpp")}
    assert found == {
        "limit": "constant",
        "shortcut_digits": "constant",
        "State": "type",
        "Error": "type",
        "Error::ok": "enumerator",
        "Error::phase": "enumerator",
        "Box": "type",
        "Box::area": "member",
        "Ui": "type",
        "Ui::begin": "member",
        "Ui::fill": "member",
        "label": "function",
    }, found
    loaded, errors = docs.load(docs.sources(root))
    assert not errors, errors
    errors = docs.check_api(loaded, root)
    text = "\n".join(errors)
    for missing in ("Error::phase", "Box::area", "function label", "rift/extra.hpp",
                    "constant shortcut_digits", "type reload::State"):
        assert missing in text, (missing, text)
    for present in ("Ui::begin", "Ui::fill", "Error::ok", "constant limit", "type Box "):
        assert present not in text, (present, text)
    assert len(errors) == 6, errors
    (root / "docs/api.md").write_text(api + "\n`State`, `rift::reload::State` and `shortcut_digits`.\n")
    loaded, errors = docs.load(docs.sources(root))
    assert not errors and len(docs.check_api(loaded, root)) == 4


def headers():
    root = tree(
        {
            "docs/api.md": "# API\n\n## Ui\n",
            "include/rift/ui.hpp": "// See docs/api.md#ui and docs/api.md#gone and docs/none.md.\n",
        }
    )
    errors = docs.check_headers(root)
    assert len(errors) == 2 and "#gone" in errors[0] and "docs/none.md" in errors[1], errors


def excerpts():
    # A quoted block must stay a verbatim, whole-line excerpt of the file it names.
    expect_parse_error("# T\n\n<!-- from: a.cpp -->\nNot code\n", "must precede a code fence")
    expect_parse_error("# T\n\n<!-- from: a.cpp -->\n<!-- snippet: frame -->\n```cpp\nx\n```\n", "one of")
    root = tree(
        {
            "src/a.cpp": "int one = 1;\nint two = 2;\nint three = 3;\n",
            "src/b.cpp": "void f() {\n    if (x) {\n        y();\n\n    }\n}\n",
            "docs/a.md": (
                "# A\n\n"
                "<!-- from: src/a.cpp -->\n```cpp\nint two = 2;\nint three = 3;\n```\n\n"
                "<!-- from: src/a.cpp -->\n```cpp\nint two = 3;\n```\n\n"
                "<!-- from: src/a.cpp -->\n```cpp\nt two = 2;\n```\n\n"
                "<!-- from: src/gone.cpp -->\n```\nx\n```\n\n"
                "<!-- from: ../outside.txt -->\n```\nx\n```\n\n"
                # A shared indent may be dropped. Relative indentation may not.
                "<!-- from: src/b.cpp -->\n```cpp\nif (x) {\n    y();\n\n}\n```\n\n"
                "<!-- from: src/b.cpp -->\n```cpp\nif (x) {\ny();\n```\n"
            ),
        }
    )
    loaded, errors = docs.load([root / "docs/a.md"])
    assert not errors, errors
    errors = docs.check_excerpts(loaded, root)
    text = "\n".join(errors)
    assert len(errors) == 5, text
    assert "a.md:10: code no longer matches src/a.cpp" in text, text
    assert "a.md:15: code no longer matches src/a.cpp" in text, text
    assert "a.md:20: no file src/gone.cpp" in text, text
    assert "a.md:25: ../outside.txt is outside the repository" in text, text
    assert "a.md:38: code no longer matches src/b.cpp" in text, text
    # An excerpt is checked against its file, so it is not compiled again.
    assert docs.snippet_source(next(iter(loaded.values())).blocks[1], "docs/a.md:4") == ""


if __name__ == "__main__":
    for test in (anchors, syntax, links, snippets, excerpts, coverage, headers):
        test()
    print("Docs checker rejects broken links, anchors, snippets, excerpts, syntax and API gaps")
