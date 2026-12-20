"""Build just the portable combat sampler for web renderers."""

import shutil
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
SUPPORT = ("rift-combat.mjs", "rift-combat.d.mts", "painter.mts")


def main():
    if __package__:
        from ... import build

        env, _ = build.web_env()
        root = HERE.parents[2]
        output = root / "out" / "combat-fx" / "web"
    else:
        # Inside the standalone source kit, em++ comes from the caller.
        env = None
        root = HERE.parent
        output = HERE
    output.mkdir(exist_ok=True, parents=True)
    subprocess.run(
        [
            "em++",
            HERE / "bridge.cpp",
            "-I",
            root / "include",
            "-std=c++20",
            "-O3",
            "-DNDEBUG",
            "-ffp-contract=off",
            "-fno-rtti",
            "-fno-exceptions",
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
            "-Wl,--export=combat_sample",
            "-Wl,--export=combat_variant",
            "-Wl,--export=combat_timing",
            "-o",
            output / "rift-combat.wasm",
        ],
        env=env,
        check=True,
    )
    if output != HERE:
        for name in SUPPORT:
            shutil.copyfile(HERE / name, output / name)
    print(output)


if __name__ == "__main__":
    main()
