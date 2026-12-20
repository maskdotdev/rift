"""Make a deterministic local archive without the host or example art."""

from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from .web import build

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KIT = "Rift-FX-Library"


def sources():
    for name in (
        "LICENSE",
        "tests/allocations.cpp",
        "tests/allocations.hpp",
        "tests/pixel-fx/check.hpp",
        "tests/fx-library/sampler.cpp",
        "tests/fx-library/soak.cpp",
        "tests/fx-library/reference.cpp",
        "tests/fx-library/web.mjs",
        "tests/fx-library/cache.mjs",
        "tests/fx-library/cache-bench.mjs",
        "tests/fx-library/web-bench.mjs",
    ):
        yield name, ROOT / name
    for name in (
        "types",
        "motion",
        "combat",
        "combat/paint",
        "combat/types",
        "library",
        "library/brush",
        "library/catalog",
        "library/combat",
        "library/motifs",
        "library/surface",
        *build.PACKS[1:-1],
    ):
        path = f"include/rift/fx/{name}.hpp"
        yield path, ROOT / path
    for name in ("README.md", "example.cpp", "CMakeLists.txt"):
        yield name, HERE / "portable" / name
    for name in ("browser.html", "clips.html"):
        yield name, ROOT / "tests" / "fx-library" / name
    for name in ("bridge.cpp", "build.py", *build.SUPPORT):
        yield "web/" + name, HERE / "web" / name
    for pack in build.PACKS:
        wasm = build.filename(pack)
        yield "web/" + wasm, ROOT / "out" / "starfall" / "web" / wasm


def main():
    build.main()
    output = ROOT / ".work" / "starfall" / (KIT + ".zip")
    output.parent.mkdir(parents=True, exist_ok=True)
    tmp = output.with_suffix(".tmp")
    with ZipFile(tmp, "w") as archive:
        for name, path in sources():
            info = ZipInfo(KIT + "/" + name)
            info.external_attr = 0o100644 << 16
            archive.writestr(
                info, path.read_bytes(), compress_type=ZIP_DEFLATED, compresslevel=9
            )
    tmp.replace(output)
    print(output)


if __name__ == "__main__":
    main()
