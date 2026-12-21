"""Build a static release with no development loader, SDK files or credentials."""

import hashlib
import json
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import build

SITE = ROOT / "site"
LAB = ROOT / "examples/lab/assets"
READER = SITE / "reader"
OUT = ROOT / "out/site"


def main():
    env, toolchain = build.web_env()
    build.run(
        [
            "cmake",
            "-S",
            SITE,
            "-B",
            OUT / "build",
            "-G",
            "Ninja",
            "-DCMAKE_BUILD_TYPE=Release",
            f"-DCMAKE_TOOLCHAIN_FILE={toolchain}",
        ],
        env=env,
    )
    build.run(["cmake", "--build", OUT / "build", "--parallel", build.JOBS], env=env)
    # Documentation: a validated page per Markdown file for Rift to draw, and
    # the same page as HTML for readers without WebGL and for assistive tech.
    pages = OUT / "docs-pages"
    if pages.is_dir():
        shutil.rmtree(pages)
    build.run([sys.executable, SITE / "docs.py", "pages", "--out", pages])
    manifest = json.loads((pages / "manifest.json").read_text())
    # Same UVs and lossless pixels. Keep the inventory out of the initial download.
    atlas = LAB / "atlas.png"
    if not shutil.which("cwebp"):
        raise SystemExit("Install libwebp (cwebp) to encode the browser textures.")
    files = [
        OUT / "build/engine.mjs",
        OUT / "build/engine.wasm",
        SITE / "site.mjs",
        SITE / "draw.mjs",
        SITE / "site.css",
        SITE / "icon.svg",
    ]
    for name, box in (
        ("type", (0, 0, 2048, 256)),
        ("masks", (1024, 256, 1024, 256)),
        ("items", (0, 256, 1024, 256)),
    ):
        target = OUT / "build" / f"{name}.webp"
        build.run(
            [
                "cwebp",
                "-quiet",
                "-lossless",
                "-exact",
                "-z",
                6,
                "-crop",
                *box,
                atlas,
                "-o",
                target,
            ]
        )
        files.append(target)
    reader = OUT / "build/reader.webp"
    build.run(["cwebp", "-quiet", "-lossless", "-exact", "-z", 6, READER / "assets/atlas.png", "-o", reader])
    files.append(reader)
    # Published beside the shared assets under docs/: page data and images.
    docs = [(f"docs/{p['key']}.bin", pages / "docs" / f"{p['key']}.bin") for p in manifest["pages"]]
    docs += [(f"docs/{rel}", ROOT / rel) for rel in manifest["images"]]
    digest = hashlib.sha256()
    for path in files:
        digest.update(hashlib.sha256(path.read_bytes()).digest())
    for name, path in docs:
        digest.update(name.encode() + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    version = "assets/" + digest.hexdigest()[:16]
    public = OUT / "public"
    with tempfile.TemporaryDirectory(dir=OUT) as scratch:
        stage = Path(scratch)
        assets = stage / version
        assets.mkdir(parents=True)
        for path in files:
            shutil.copyfile(path, assets / path.name)
        for name, path in docs:
            (assets / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, assets / name)
        notices = [
            ROOT / "LICENSE",
            LAB / "alegreya-OFL.txt",
            LAB / "sourcesans3-OFL.txt",
            READER / "fonts/sourcecodepro-OFL.txt",
        ]
        (stage / "licenses.txt").write_text("\n\n".join(p.read_text() for p in notices))
        (stage / "index.html").write_text(
            (SITE / "index.html").read_text().replace("@ASSETS@", version)
        )
        for html in sorted((pages / "pages").rglob("index.html")):
            target = stage / html.relative_to(pages / "pages")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_text(html.read_text().replace("@ASSETS@", version))
        shutil.copyfile(SITE / "_headers", stage / "_headers")
        if public.is_dir():
            shutil.rmtree(public)
        stage.rename(public)
    print(f"Built {public}")
    for path in sorted(public.rglob("*")):
        if path.is_file():
            print(f"{path.stat().st_size:8}  {path.relative_to(public)}")


if __name__ == "__main__":
    main()
