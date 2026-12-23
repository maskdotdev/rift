"""Local build and export orchestration. Only standard-library modules are required."""

from __future__ import annotations

import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "examples/ruins"
OUT = ROOT / "out"
WORK = ROOT / ".work"
PACKAGES = OUT / "packages"
HOST = {"Darwin": "macos", "Linux": "linux", "Windows": "windows"}.get(platform.system(), "other")
CONSOLES = ("xbox", "ps5", "switch", "switch2")
TARGETS = (
    "sdk",
    "macos",
    "windows",
    "linux",
    "web",
    "ios",
    "ios-sim",
    "android",
    "external",
) + CONSOLES
SDL = "3.4.20"
SDL_SHA = "f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f"
MINGW_SHA = "d2d3bf3fb97a90b22e908a306d7362631ef1bab229d988fe6669595dc29cd9ed"
JOBS = min(os.cpu_count() or 2, 8)


def jobs(env=None) -> int:
    """Respect an explicit project or host limit, including incremental rebuilds."""
    environment = os.environ if env is None else env
    for key in ("RIFT_JOBS", "CMAKE_BUILD_PARALLEL_LEVEL"):
        value = environment.get(key)
        if value:
            if not re.fullmatch(r"[1-9][0-9]*", value):
                raise ValueError(f"{key} must be a positive integer")
            return int(value)
    return JOBS


class Unavailable(RuntimeError):
    """A missing platform dependency, never a successful export."""


def manifest(project):
    data = json.loads((project / "rift.json").read_text(encoding="utf-8"))
    if (
        not isinstance(data, dict)
        or not isinstance(data.get("id"), str)
        or not isinstance(data.get("title"), str)
        or not re.fullmatch(r"[a-z][a-z0-9]*(?:\.[a-z][a-z0-9]*)+", data["id"])
        or not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9 ._'-]*", data["title"])
    ):
        raise ValueError(f"check project id and title in {project / 'rift.json'}")
    version = data.setdefault("version", "0.1.0")
    build = data.setdefault("build", 1)
    if not isinstance(version, str) or not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("project version must contain three decimal numbers, for example 1.0.0")
    if type(build) is not int or not 1 <= build <= 2_100_000_000:
        raise ValueError("project build must be an integer in 1..2100000000")
    if not (project / "project.hpp").is_file() or not (project / "assets").is_dir():
        raise ValueError("a Rift project needs project.hpp and an assets directory")
    if not list(project.glob("*.cpp")):
        raise ValueError("a Rift project needs at least one .cpp file")
    return data


def select_project(directory):
    # One invocation builds exactly one project. Toolchain caches live in Rift.
    global PROJECT, OUT, PACKAGES
    path = directory.expanduser().resolve()
    manifest(path)
    if path != PROJECT:
        PROJECT = path
        OUT = path / "out"
        PACKAGES = OUT / "packages"


def run(argv, *, output=False, cwd=None, env=None):
    subprocess.run(
        [str(x) for x in argv], check=True, cwd=cwd, env=env, stdout=None if output else sys.stderr
    )


def program(directory, name):
    return directory / (name + ".exe" if HOST == "windows" else name)


def example(directory, name):
    return program(directory / "app", name)


def app_executable(directory):
    if HOST == "macos":
        return directory / "app/Rift.app/Contents/MacOS/Rift"
    return example(directory, "Rift")


def archive(name, checksum, destination):
    destination.mkdir(parents=True, exist_ok=True)
    target = destination / name
    if not target.is_file():
        url = f"https://github.com/libsdl-org/SDL/releases/download/release-{SDL}/{name}"
        with tempfile.TemporaryDirectory(dir=destination) as scratch:
            download = Path(scratch) / name
            run(
                [
                    "curl",
                    "--fail",
                    "--silent",
                    "--show-error",
                    "--location",
                    "--retry",
                    2,
                    "--max-time",
                    300,
                    "-o",
                    download,
                    url,
                ]
            )
            if hashlib.sha256(download.read_bytes()).hexdigest() != checksum:
                raise ValueError(f"download checksum mismatch for {name}")
            download.replace(target)
    if hashlib.sha256(target.read_bytes()).hexdigest() != checksum:
        raise ValueError(f"archive checksum mismatch for {target}")
    tree = destination / f"SDL3-{SDL}"
    if not tree.is_dir():
        with tempfile.TemporaryDirectory(dir=destination) as scratch:
            with tarfile.open(target) as bundle:
                if not hasattr(tarfile, "data_filter"):
                    raise Unavailable("Use Python 3.12+ to extract the SDL source archive safely")
                bundle.extractall(scratch, filter="data")
            (Path(scratch) / tree.name).replace(tree)
    return tree


def sdl_source():
    path = os.environ.get("RIFT_SDL_SOURCE")
    if path:
        source = Path(path).expanduser().resolve()
        if not (source / "include/SDL3/SDL.h").is_file():
            raise Unavailable(f"invalid RIFT_SDL_SOURCE: {source}")
        return source
    return archive(f"SDL3-{SDL}.tar.gz", SDL_SHA, WORK / "vendor")


def system_sdl():
    if os.environ.get("SDL3_DIR") or os.environ.get("RIFT_SYSTEM_SDL"):
        return True
    return bool(
        shutil.which("pkg-config")
        and subprocess.run(
            ["pkg-config", "--atleast-version=3.4.0", "sdl3"], check=False
        ).returncode
        == 0
    )


def cache_values(cache: Path) -> dict[str, str]:
    values = {}
    for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
        key, separator, value = line.partition("=")
        if separator and not key.startswith(("#", "//")):
            values[key.partition(":")[0]] = value
    return values


def changed_sdk(root: Path) -> bool:
    """Only refresh a Ninja cache for this game's own Rift build."""
    cache = root / "CMakeCache.txt"
    if (not cache.is_file() or cache.is_symlink() or (root / "CMakeFiles").is_symlink()
            or root.resolve() != root or not root.is_relative_to(PROJECT / "out")):
        return False
    values = cache_values(cache)
    old = values.get("CMAKE_HOME_DIRECTORY")
    return bool(
        old and Path(old).is_absolute() and Path(old) != ROOT
        and values.get("CMAKE_PROJECT_NAME") == "Rift"
        and values.get("CMAKE_GENERATOR") == "Ninja"
        and Path(values.get("CMAKE_CACHEFILE_DIR", "")) == root
        and Path(values.get("RIFT_PROJECT_DIR", "")) == PROJECT
    )


def configure(name, settings, target=None, env=None):
    root = OUT / name
    if not shutil.which("cmake") or not shutil.which("ninja"):
        raise Unavailable("CMake 3.22+ and Ninja are required")
    options = {
        "CMAKE_BUILD_TYPE": "Release",
        "RIFT_STRICT": "ON",
        "RIFT_EXAMPLES": "ON",
        "RIFT_TESTS": "OFF",
        "RIFT_SDL": "ON",
    }
    options.update(settings)
    if options["RIFT_SDL"] == "ON" and not settings.get("CMAKE_TOOLCHAIN_FILE"):
        options.setdefault("RIFT_SHADERC", os.environ.get("RIFT_SHADERC", "OFF"))
    options["RIFT_PROJECT_DIR"] = ""
    if options["RIFT_EXAMPLES"] == "ON":
        manifest(PROJECT)
        options["RIFT_PROJECT_DIR"] = PROJECT
    cmd = ["cmake", "-S", ROOT, "-B", root, "-G", "Ninja"]
    if changed_sdk(root):
        # CMake binds a build to its source checkout. Regenerate only the
        # CMake metadata, keeping project data, exports and captures intact.
        if "--fresh" not in subprocess.check_output(["cmake", "--help"], env=env, text=True):
            raise Unavailable(f"Switching Rift checkouts in {root} requires CMake 3.24+ or a fresh build tree")
        print(f"Rift checkout changed. Refreshing the CMake cache in {root}", file=sys.stderr)
        cmd.append("--fresh")
    cmd.extend(f"-D{key}={value}" for key, value in options.items())
    run(cmd, env=env)
    cmd = ["cmake", "--build", root, "--parallel", jobs(env)]
    if target:
        cmd += ["--target", target]
    run(cmd, env=env)
    return root


def native(name, *, core=False, headless=False, sanitize=False, tools=False, target=None):
    if sanitize and HOST == "windows":
        raise Unavailable("the ASan+UBSan profile requires a Unix Clang or GCC toolchain")
    needs_sdl = not (core or headless)
    src = ""
    if needs_sdl and (os.environ.get("RIFT_SDL_SOURCE") or not system_sdl()):
        src = sdl_source()
    return configure(
        name,
        {
            "CMAKE_BUILD_TYPE": "Debug" if sanitize else "Release",
            "RIFT_TESTS": "OFF" if tools else "ON",
            "RIFT_TOOLS": "ON" if tools else "OFF",
            "RIFT_EXAMPLES": "OFF" if core or tools else "ON",
            "RIFT_SDL": "ON" if needs_sdl and not tools else "OFF",
            "RIFT_SDL_SOURCE": src,
            "RIFT_SANITIZE": "ON" if sanitize else "OFF",
        },
        target,
    )


def web_env():
    env = os.environ.copy()
    if not shutil.which("emcc"):
        root = Path(env.get("EMSDK", WORK / "tools/emsdk"))
        base = root / "upstream/emscripten"
        if not base.is_dir():
            raise Unavailable("Activate Emscripten first. See docs/targets.md.")
        node = next((root / "node").glob("*/bin"), None)
        paths = [str(base), str(root)]
        if node:
            paths.append(str(node))
        env["PATH"] = os.pathsep.join(paths + [env["PATH"]])
        env["EMSDK"] = str(root)
        env["EM_CONFIG"] = str(root / ".emscripten")
    emcc = shutil.which("emcc", path=env["PATH"])
    if not emcc:
        raise Unavailable("emcc was not found")
    return env, Path(emcc).resolve().parent / "cmake/Modules/Platform/Emscripten.cmake"


def android_env():
    env = os.environ.copy()
    if HOST == "macos":
        jbr = "/Applications/Android Studio.app/Contents/jbr/Contents/Home"
        if Path(jbr).is_dir():
            env.setdefault("JAVA_HOME", jbr)
        env.setdefault("ANDROID_HOME", str(Path.home() / "Library/Android/sdk"))
    if not (env.get("ANDROID_HOME") or env.get("ANDROID_SDK_ROOT")):
        raise Unavailable("set ANDROID_HOME to the Android SDK directory")
    return env


def android_gradle():
    gradle = os.environ.get("RIFT_GRADLE")
    if not gradle:
        glob = "gradle-8.14.3-bin/*/gradle-8.14.3/bin/gradle" + (
            ".bat" if HOST == "windows" else ""
        )
        cached = next((Path.home() / ".gradle/wrapper/dists").glob(glob), None)
        gradle = cached or shutil.which("gradle")
    if not gradle:
        raise Unavailable("set RIFT_GRADLE to Gradle 8.14.3")
    return str(gradle)


def android_build(*, live_abi=None):
    env = android_env()
    folder = OUT / "live/android-host" if live_abi else OUT
    run(
        [
            android_gradle(),
            "-p",
            ROOT / "hosts/android",
            "--no-daemon",
            "--max-workers=4",
            "-PsdlSource=" + str(sdl_source()),
            "-PriftProject=" + str(PROJECT),
            "-PriftOut=" + str(folder),
            *(["-PriftLive=true", "-PriftAbi=" + live_abi] if live_abi else []),
            "assembleDebug",
            *([] if live_abi else ["bundleRelease"]),
        ],
        env=env,
    )
    return folder / "android/outputs"


def zig_path():
    zig = os.environ.get("RIFT_ZIG") or shutil.which("zig")
    if not zig:
        zig = next((WORK / "qa/lib").glob("python*/site-packages/ziglang/zig"), None)
    if not zig:
        raise Unavailable("use Zig 0.14.1, set RIFT_ZIG, or supply a CMake toolchain")
    return Path(zig).resolve()


def windows_cross(dest):
    zig = zig_path()
    dev = archive(f"SDL3-devel-{SDL}-mingw.tar.gz", MINGW_SHA, WORK / "mingw")
    sdk = dev / "x86_64-w64-mingw32"
    config = manifest(PROJECT)
    sources = [
        ROOT / "src" / (f + ".cpp")
        for f in ("geometry", "input", "lighting", "scene", "text", "ui", "water")
    ]
    sources += [
        ROOT / "hosts/sdl" / (f + ".cpp") for f in ("presenter", "input", "inbox", "shaders")
    ]
    sources += [ROOT / "hosts/sdl/main.cpp", *sorted(PROJECT.glob("*.cpp"))]
    work = OUT / "win64"
    work.mkdir(parents=True, exist_ok=True)
    env = {**os.environ, "ZIG_GLOBAL_CACHE_DIR": str(WORK / "zigcache")}
    run(
        [
            zig,
            "c++",
            "-target",
            "x86_64-windows-gnu",
            "-std=c++20",
            "-O2",
            "-fno-exceptions",
            "-fno-rtti",
            "-ffp-contract=off",
            "-I",
            ROOT / "include",
            "-I",
            ROOT / "hosts/sdl/include",
            "-I",
            PROJECT,
            '-DRIFT_TITLE="' + config["title"] + '"',
            '-DRIFT_APP_ID="' + config["id"] + '"',
            '-DRIFT_APP_VERSION="' + config["version"] + '"',
            "-isystem",
            sdk / "include",
            *sources,
            sdk / "lib/libSDL3.dll.a",
            "-Wl,--subsystem,windows",
            "-o",
            work / "Rift.exe",
        ],
        env=env,
    )
    shutil.copy2(work / "Rift.exe", dest)
    shutil.copy2(sdk / "bin/SDL3.dll", dest)
    shutil.copytree(PROJECT / "assets", dest / "assets", dirs_exist_ok=True)
    return dest


def stage(target, toolchain, out):
    if target == "sdk":
        root = configure("sdk", {"RIFT_SDL": "OFF", "RIFT_EXAMPLES": "OFF"})
        run(["cmake", "--install", root, "--prefix", out])
        return out
    if target in ("windows", "linux"):
        shutil.copyfile(ROOT / "LICENSE", out / "Rift-LICENSE.txt")
    if target == "android":
        outputs = android_build()
        shutil.copy2(outputs / "bundle/release/Rift-release.aab", out)
        return Path(shutil.copy2(outputs / "apk/debug/Rift-debug.apk", out))
    if target == "windows" and HOST != "windows" and not toolchain:
        return windows_cross(out)
    opts, env = {}, None
    name = target
    if target == "linux" and HOST == "macos" and not toolchain:
        from . import linux

        env, toolchain = linux.cross()
        name = "linux-zig"
    elif target == "web":
        env, toolchain = web_env()
    elif target in ("macos", "ios", "ios-sim"):
        if HOST != "macos":
            raise Unavailable("Apple builds require macOS and Xcode")
        if target == "macos":
            opts["CMAKE_OSX_DEPLOYMENT_TARGET"] = "13.0"
            opts["CMAKE_OSX_ARCHITECTURES"] = "arm64;x86_64"
        else:
            opts.update(
                CMAKE_SYSTEM_NAME="iOS",
                CMAKE_OSX_ARCHITECTURES=platform.machine() if target == "ios-sim" else "arm64",
                CMAKE_OSX_DEPLOYMENT_TARGET="15.0",
                CMAKE_OSX_SYSROOT="iphoneos" if target == "ios" else "iphonesimulator",
            )
    elif target != HOST and not toolchain:
        raise Unavailable(
            f"Use a {target} host or pass --toolchain with a configured CMake toolchain."
        )
    if toolchain:
        if not toolchain.is_file():
            raise Unavailable(f"missing toolchain: {toolchain}")
        opts["CMAKE_TOOLCHAIN_FILE"] = toolchain.resolve()
    opts["RIFT_SDL_SOURCE"] = sdl_source()
    root = configure(name, opts, "rift_demo", env)
    source = root / "app"
    if target in ("macos", "ios-sim", "ios"):
        bundle = shutil.copytree(source / "Rift.app", out / "Rift.app")
        # Only current assets may ship, even if an incremental bundle retained an old file.
        assets = bundle / ("Contents/Resources/assets" if target == "macos" else "assets")
        if assets.is_dir():
            shutil.rmtree(assets)
        shutil.copytree(PROJECT / "assets", assets)
        if target == "macos":
            # Local ad-hoc signing binds the actual Info.plist and resource envelope.
            # Never select a signing identity or submit anything to a service.
            run(["codesign", "--force", "--sign", "-", "--timestamp=none", bundle])
            run(["codesign", "--verify", "--deep", "--strict", bundle])
        return bundle
    if target == "web":
        for name in ("Rift.wasm", "Rift.js", "Rift.data", "index.html"):
            shutil.copy2(source / name, out)
    else:
        shutil.copy2(source / ("Rift.exe" if target == "windows" else "Rift"), out)
        shutil.copytree(PROJECT / "assets", out / "assets")
    return out


def file_index(folder):
    files = {}
    for path in sorted(folder.rglob("*")):
        if path.is_symlink():
            raise ValueError(f"unexpected symlink in package: {path}")
        if not path.is_file() and not path.is_dir():
            raise ValueError(f"unexpected file type in package: {path}")
        if path.is_file() and path != folder / "rift-package.json":
            digest = hashlib.sha256()
            with path.open("rb") as stream:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    digest.update(block)
            files[path.relative_to(folder).as_posix()] = {
                "bytes": path.stat().st_size,
                "sha256": digest.hexdigest(),
            }
    return files


def verify(target, host=None):
    from . import ports

    root = ports.packages(target, host) / target
    if root.is_symlink() or (root / "rift-package.json").is_symlink():
        raise ValueError("unexpected link in package")
    info = json.loads((root / "rift-package.json").read_text(encoding="utf-8"))
    if (
        not isinstance(info, dict)
        or info.get("schema") != 1
        or info.get("target") != target
        or not isinstance(info.get("files"), dict)
        or not info["files"]
    ):
        raise ValueError(f"invalid package manifest for {target}")
    if target != "sdk":
        app = info.get("app")
        if not isinstance(app, dict) or app.get("id") != manifest(PROJECT)["id"]:
            raise ValueError("package project ID differs from the selected project")
    ports.entry(root, info.get("entry"))
    expected = info["files"]
    actual = file_index(root)
    if actual != expected:
        changes = [
            name
            for name in sorted(actual.keys() | expected.keys())
            if actual.get(name) != expected.get(name)
        ]
        raise ValueError("package mismatch: " + ", ".join(changes[:8]))
    if target == "macos" and HOST == "macos":
        run(["codesign", "--verify", "--deep", "--strict", root / "Rift.app"])
    return {
        "schema": 1,
        "target": target,
        "files": len(actual),
        "bytes": sum(f["bytes"] for f in actual.values()),
        "verified": True,
        **({"app": info["app"]} if target != "sdk" else {}),
    }


def export(target, toolchain=None, host=None):
    from . import ports

    packages = ports.packages(target, host)
    project = None if target == "sdk" else manifest(PROJECT)
    if toolchain and target not in ("windows", "linux"):
        raise ValueError("custom toolchains are supported for Linux and Windows")
    packages.mkdir(parents=True, exist_ok=True)
    dest = packages / target
    if dest.is_symlink() or (dest.exists() and not dest.is_dir()):
        raise ValueError(f"unexpected package path: {dest}")
    if dest.exists() and any(dest.iterdir()):
        marker = dest / "rift-package.json"
        if marker.is_symlink() or not marker.is_file():
            raise ValueError(f"refusing to replace an unrecognized output directory: {dest}")
        previous_info = json.loads(marker.read_text(encoding="utf-8"))
        if not isinstance(previous_info, dict) or previous_info.get("target") != target:
            raise ValueError(f"refusing to replace a different target: {dest}")
    with tempfile.TemporaryDirectory(prefix=f".{target}-", dir=packages) as temp:
        staging = Path(temp) / "next"
        staging.mkdir()
        entry = ports.stage(target, host, staging) if host else stage(target, toolchain, staging)
        relative = entry.relative_to(staging)
        files = file_index(staging)
        if not files or not entry.exists():
            raise ValueError(f"incomplete {target} build")
        info = {"schema": 1, "target": target, "entry": relative.as_posix(), "files": files}
        if project:
            info["app"] = {key: project[key] for key in ("id", "title", "version", "build")}
        (staging / "rift-package.json").write_text(
            json.dumps(info, indent=2) + "\n", encoding="utf-8"
        )
        previous = Path(temp) / "previous"
        if dest.exists():
            dest.rename(previous)
        try:
            staging.rename(dest)
        except OSError:
            if previous.exists():
                previous.rename(dest)
            raise
    return dest / relative


def doctor():
    tools = ("cmake", "ninja", "clang++", "g++", "xcodebuild", "adb", "ffmpeg", "ffprobe")
    programs = {key: shutil.which(key) for key in tools}

    # Use the exporter's own discovery rules, including local SDK and wrapper caches.
    def emcc():
        env, _ = web_env()
        return shutil.which("emcc", path=env["PATH"])

    for name, find in (("zig", zig_path), ("gradle", android_gradle), ("emcc", emcc)):
        try:
            programs[name] = shutil.which(str(find()))
        except Unavailable:
            programs[name] = None
    return {
        "host": HOST,
        "architecture": platform.machine(),
        "programs": programs,
        "system_sdl": system_sdl(),
        "sdl_source_version": SDL,
        "local_emsdk": (WORK / "tools/emsdk/upstream/emscripten/emcc").is_file(),
        "targets": list(TARGETS),
        "licensed_external_hosts_only": list(CONSOLES),
    }


def new_project(destination: Path, app_id: str | None):
    destination = destination.expanduser().absolute()
    if destination.exists() or destination.is_symlink():
        raise ValueError(f"refusing to overwrite {destination}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        stage = Path(temp) / "project"
        shutil.copytree(
            ROOT / "examples/starter",
            stage,
            ignore=shutil.ignore_patterns("out", ".DS_Store", ".cache"),
        )
        config = manifest(stage)
        slug = re.sub("[^a-z0-9]", "", destination.name.lower())[:40] or "starter"
        if slug[0].isdigit():
            slug = "game" + slug
        config["id"] = app_id or "dev.rift." + slug
        (stage / "rift.json").write_text(json.dumps(config, indent=2) + "\n", encoding="utf-8")
        manifest(stage)
        stage.rename(destination)
    return destination


def bake_font(source: Path, output: Path):
    source = source.expanduser().resolve(strict=True)
    output = output.expanduser().absolute()
    if output.exists() or output.is_symlink():
        raise ValueError(f"choose an unused output directory, {output} already exists")
    root = native("tools", tools=True, target="rift_bake")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        folder = Path(temp) / "atlas"
        (folder / "assets").mkdir(parents=True)
        run([program(root, "rift_bake"), "--font", source], cwd=folder)
        folder.rename(output)
    return output


def check_install(root):
    """Compile a separate CMake project against a clean SDK installation."""
    with tempfile.TemporaryDirectory(prefix="consumer-", dir=root) as tmp:
        dest = Path(tmp) / "sdk"
        target = Path(tmp) / "build"
        run(["cmake", "--install", root, "--prefix", dest])
        notice = dest / "share/licenses/Rift/LICENSE"
        if not notice.is_file() or notice.read_bytes() != (ROOT / "LICENSE").read_bytes():
            raise ValueError("installed SDK is missing the Rift license or has a different copy")
        for name in ("tools/panel.ts", "docs/panels.md"):
            asset = dest / "share/Rift" / name
            if not asset.is_file() or asset.read_bytes() != (ROOT / name).read_bytes():
                raise ValueError(f"installed SDK is missing {name} or has a different copy")
        # Match the library's cached minimum even when the invoking shell
        # has changed since its build. This affects only the test consumer.
        platform_flags = []
        if HOST == "macos":
            minimum = cache_values(root / "CMakeCache.txt").get("CMAKE_OSX_DEPLOYMENT_TARGET")
            if minimum:
                platform_flags.append(f"-DCMAKE_OSX_DEPLOYMENT_TARGET={minimum}")
        run(
            [
                "cmake",
                "-S",
                ROOT / "tests/consumer",
                "-B",
                target,
                "-G",
                "Ninja",
                "-DCMAKE_BUILD_TYPE=Release",
                f"-DCMAKE_PREFIX_PATH={dest}",
                *platform_flags,
            ]
        )
        run(["cmake", "--build", target, "--parallel", jobs()])
        run(["ctest", "--test-dir", target, "--output-on-failure"], output=True)

    run([sys.executable, ROOT / "tests/build_cache.py"], output=True)
    run([sys.executable, ROOT / "tests/project.py"], output=True)
    run([sys.executable, ROOT / "tests/watcher.py"], output=True)
    run([sys.executable, ROOT / "tests/ports.py"], output=True)
