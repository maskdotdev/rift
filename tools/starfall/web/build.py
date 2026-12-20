"""Build renderer-independent Rift FX WebAssembly modules."""

import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PACKS = (
    "combat",
    "elemental",
    "projectiles",
    "environment",
    "status",
    "rewards",
    "all",
)
SUPPORT = (
    "rift-fx.mjs",
    "rift-fx.d.mts",
    "batch.mjs",
    "batch.d.mts",
    "clip.mjs",
    "clip.d.mts",
)


def filename(pack):
    return "rift-fx" + ("" if pack == "all" else "-" + pack) + ".wasm"


def main(packs=PACKS):
    if __package__:
        from ... import build

        env, _ = build.web_env()
        root = HERE.parents[2]
        output = root / "out" / "starfall" / "web"
    else:
        env = None
        root = HERE.parent
        output = HERE
    if any(pack not in PACKS for pack in packs):
        raise SystemExit("Choose from " + ", ".join(PACKS))
    output.mkdir(exist_ok=True, parents=True)
    for pack in packs:
        target = output / filename(pack)
        subprocess.run(
            [
                "em++",
                HERE / "bridge.cpp",
                "-I",
                root / "include",
                f"-DRIFT_FX_PACK={PACKS.index(pack)}",
                "-std=c++20",
                "-Oz",
                "-flto",
                "-DNDEBUG",
                "-ffp-contract=off",
                "-fno-exceptions",
                "-fno-rtti",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Wconversion",
                "-Werror",
                "--no-entry",
                "-sSTANDALONE_WASM=1",
                "-sFILESYSTEM=0",
                "-sINITIAL_MEMORY=65536",
                "-sSTACK_SIZE=16384",
                "-sALLOW_MEMORY_GROWTH=0",
                "-Wl,--export=fx_sample",
                "-Wl,--export=fx_info",
                "-Wl,--strip-all",
                "-o",
                target,
            ],
            env=env,
            check=True,
        )
        print(target.name, target.stat().st_size, flush=True)
    if output != HERE:
        for name in SUPPORT:
            shutil.copyfile(HERE / name, output / name)


if __name__ == "__main__":
    main(sys.argv[1:] or PACKS)
