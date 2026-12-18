"""Optional x86-64 Linux cross-build on a Mac, with no system installations."""

from __future__ import annotations

import hashlib
import os
import shutil
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from . import build


def sysroot():
    override = os.getenv("RIFT_LINUX_SYSROOT")
    if override:
        root = Path(override).expanduser().resolve()
        if not (root / "usr/include/X11/Xlib.h").is_file():
            raise build.Unavailable("RIFT_LINUX_SYSROOT must provide X11 headers")
        return root
    lock = (build.ROOT / "cmake/linux-x64.lock").read_bytes()
    cache = build.WORK / "linux"
    cache.mkdir(parents=True, exist_ok=True)
    root = cache / ("sysroot-" + hashlib.sha256(lock).hexdigest()[:16])
    if root.is_dir():
        return root
    tar = shutil.which("bsdtar")
    if not tar:
        raise build.Unavailable("install bsdtar or supply RIFT_LINUX_SYSROOT")
    entries = [
        line.split() for line in lock.decode().splitlines() if line and not line.startswith("#")
    ]

    def fetch(package):
        expected, name, archive = package
        deb = cache / (name + ".deb")
        with tempfile.TemporaryDirectory(dir=cache) as tmp:
            source = deb if deb.is_file() else Path(tmp) / "archive"
            if not source.is_file():
                build.run(
                    [
                        "curl",
                        "--fail",
                        "--location",
                        "--silent",
                        "--show-error",
                        "--retry",
                        2,
                        "--max-time",
                        120,
                        "-o",
                        source,
                        "https://deb.debian.org/debian/" + archive,
                    ]
                )
            if hashlib.sha256(source.read_bytes()).hexdigest() != expected:
                raise ValueError(f"checksum mismatch for {name}")
            if source != deb:
                source.replace(deb)
        return deb

    with tempfile.TemporaryDirectory(dir=cache) as temp, ThreadPoolExecutor(max_workers=4) as pool:
        tree = Path(temp) / "root"
        tree.mkdir()
        for deb in pool.map(fetch, entries):
            payload = subprocess.check_output([tar, "-xOf", deb, "data.tar.*"])
            subprocess.run([tar, "-xf", "-", "-C", tree], input=payload, check=True)
        if not root.exists():
            tree.rename(root)
    return root


def cross():
    zig = build.zig_path()
    root = sysroot()
    bindir = build.WORK / "linux/zig-tools"
    bindir.mkdir(parents=True, exist_ok=True)
    for name, args in {"cc": "cc", "cxx": "c++", "ar": "ar", "ranlib": "ranlib"}.items():
        if name in ("cc", "cxx"):
            args += ' -target x86_64-linux-gnu.2.28 -isystem "$RIFT_LINUX_SYSROOT/usr/include"'
        wrapper = bindir / name
        content = '#!/bin/sh\nexec "$RIFT_ZIG" ' + args + ' "$@"\n'
        if not wrapper.exists() or wrapper.read_text() != content:
            wrapper.write_text(content)
            wrapper.chmod(0o755)
    env = {
        **os.environ,
        "RIFT_ZIG": str(zig),
        "RIFT_LINUX_SYSROOT": str(root),
        "RIFT_LINUX_BIN": str(bindir),
        "ZIG_GLOBAL_CACHE_DIR": str(build.WORK / "zigcache"),
    }
    return env, build.ROOT / "cmake/zig-linux.cmake"
