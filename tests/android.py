"""Check both Android build variants, the native libraries and packaged assets."""

import argparse
import json
import re
import struct
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]


def elf(data, machine):
    # ELF64 little-endian. PT_LOAD segments must support 16 KiB pages.
    assert data[:6] == b"\x7fELF\x02\x01"
    assert struct.unpack_from("<H", data, 18)[0] == machine
    (base,) = struct.unpack_from("<Q", data, 32)
    size, count = struct.unpack_from("<HH", data, 54)
    assert size == 56 and 0 < count <= 256
    loads = 0
    for index in range(count):
        kind, _, off, addr, _, _, _, align = struct.unpack_from("<II6Q", data, base + size * index)
        if kind == 1:
            loads += 1
            assert align >= 16384 and (addr - off) % 16384 == 0
    assert loads > 0


def check(project, package):
    for name, prefix in (("Rift-debug.apk", ""), ("Rift-release.aab", "base/")):
        with ZipFile(package / name) as archive:
            assert archive.testzip() is None
            files = set(archive.namelist())
            if prefix:
                assert "BundleConfig.pb" in files and "base/manifest/AndroidManifest.xml" in files
                assert not any(
                    f.startswith("META-INF/") and f.endswith((".SF", ".RSA", ".EC", ".DSA"))
                    for f in files
                )
            else:
                assert "AndroidManifest.xml" in files
            # The exported SDL launch alias must have its concrete activity
            # packaged too. A debug APK can split application code across DEX files.
            assert any(
                b"Ldev/rift/host/RiftActivity;" in archive.read(entry)
                for entry in files
                if entry.endswith(".dex")
            ), "Missing Rift activity"
            assert archive.read(prefix + "assets/Rift-LICENSE.txt") == (ROOT / "LICENSE").read_bytes()
            for path in (project / "assets").rglob("*"):
                if path.is_file() and not path.name.startswith("."):
                    entry = prefix + "assets/" + path.relative_to(project).as_posix()
                    assert archive.read(entry) == path.read_bytes(), entry
            for abi, machine in (("arm64-v8a", 183), ("x86_64", 62)):
                for name_lib in ("libmain.so", "libSDL3.so"):
                    data = archive.read(f"{prefix}lib/{abi}/{name_lib}")
                    elf(data, machine)
                    assert b"game.riftmod" not in data and b"rift-session" not in data
            print(
                json.dumps(
                    {"package": name, "files": len(files), "abis": 2, "elf_alignment": 16384}
                )
            )


def accessibility(device):
    """Exercise the packaged Amber Gate through Android's accessibility service."""
    if not re.fullmatch(r"emulator-[0-9]+", device):
        raise SystemExit("Choose a local emulator serial, such as emulator-5554")
    sys.path.insert(0, str(ROOT))
    from tools import build

    env = build.android_env()
    sdk = Path(env.get("ANDROID_HOME") or env["ANDROID_SDK_ROOT"])
    adb = [str(sdk / "platform-tools" / "adb"), "-s", device]
    build.run([*adb, "get-state"])
    build.run(
        [
            build.android_gradle(),
            "-p",
            ROOT / "hosts/android",
            "--no-daemon",
            "--max-workers=4",
            f"-PsdlSource={build.sdl_source()}",
            f"-PriftOut={build.OUT}",
            "assembleDebugAndroidTest",
        ],
        env=env,
    )
    build.run([*adb, "install", "-r", build.PACKAGES / "android/Rift-debug.apk"])
    test = build.OUT / "android/outputs/apk/androidTest/debug/Rift-debug-androidTest.apk"
    build.run([*adb, "install", "-r", test])
    runner = "dev.rift.ambergate.test/dev.rift.host.RiftAccessTest"
    result = subprocess.run(
        [*adb, "shell", "am", "instrument", "-w", runner],
        check=True, capture_output=True, text=True, timeout=120,
    )
    print(result.stdout)
    assert "INSTRUMENTATION_CODE: -1" in result.stdout and "restart passed" in result.stdout


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path)
    parser.add_argument("--accessibility", metavar="SERIAL", help="Install and test on a local emulator")
    arg = parser.parse_args()
    if arg.project and arg.accessibility:
        parser.error("The accessibility scenario uses the default Amber Gate example")
    check(arg.project or ROOT / "examples/ruins", (arg.project or ROOT) / "out/packages/android")
    if arg.accessibility:
        accessibility(arg.accessibility)
