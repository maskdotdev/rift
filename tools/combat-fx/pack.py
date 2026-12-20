"""Build the standalone source kit locally from an explicit file list."""

from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from .web import build

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
KIT = "Rift-Combat-FX"


def sources():
    for path in [
        "LICENSE",
        "include/rift/fx/types.hpp",
        "include/rift/fx/motion.hpp",
        "include/rift/fx/combat.hpp",
        "include/rift/fx/combat/paint.hpp",
        "include/rift/fx/combat/types.hpp",
        "tests/allocations.cpp",
        "tests/allocations.hpp",
        "tests/pixel-fx/check.hpp",
        "tests/combat-fx/sampler.cpp",
        "tests/combat-fx/soak.cpp",
        "tests/combat-fx/parity.cpp",
        "tests/combat-fx/web.mjs",
        "tests/combat-fx/web-bench.mjs",
    ]:
        yield path, ROOT / path
    for name in ["README.md", "example.cpp", "CMakeLists.txt"]:
        yield name, HERE / "portable" / name
    for name in ["bridge.cpp", "build.py", *build.SUPPORT]:
        yield "web/" + name, HERE / "web" / name
    wasm = "rift-combat.wasm"
    yield "web/" + wasm, ROOT / "out" / "combat-fx" / "web" / wasm


def main():
    build.main()
    output = ROOT / ".work" / "combat-fx" / (KIT + ".zip")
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
