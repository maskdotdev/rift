"""Local native hot reload for explicitly named simulators and emulators.

The only transports are the Simulator data container and adb run-as on a debug
app. Neither host opens a port or consumes a remote build.
"""

from __future__ import annotations

import os
import platform
import re
import shlex
import shutil
import subprocess
import tarfile
import tempfile
import time
from pathlib import Path

from . import build, hot


def connect(target, device, session):
    if not re.fullmatch(r"run-[a-z0-9_]{1,48}", session.name):
        raise ValueError("invalid live session")
    app = build.manifest(build.PROJECT)["id"] + ".riftlive"
    if target == "ios-sim":
        if build.HOST != "macos" or not re.fullmatch(
            r"[0-9a-fA-F]{8}-(?:[0-9a-fA-F]{4}-){3}[0-9a-fA-F]{12}", device
        ):
            raise build.Unavailable("use macOS and a booted iOS Simulator UDID")
        return Simulator(device, app, session)
    if target == "android":
        if not re.fullmatch(r"emulator-[0-9]{1,5}", device) or not shutil.which("adb"):
            raise build.Unavailable("use adb and a local emulator serial such as emulator-5554")
        return Android(device, app, session)
    raise ValueError("invalid live target")


def run(cmd, *, data=None, stdin=None, check=True, timeout=30):
    return subprocess.run(
        cmd, stdin=stdin, input=data, stdout=subprocess.PIPE, timeout=timeout, check=check
    ).stdout


class Mobile:
    def __init__(self, device, app, session):
        self.device = device
        self.app = app
        self.session = session
        self.pid = None
        self.created = False

    def compile(self):
        # A native headless probe catches invalid boot frames away from the phone.
        build.run(
            ["cmake", "--build", self.root, "--parallel", build.jobs(), "--target", "rift_module"]
        )
        build.run(
            ["cmake", "--build", self.probe, "--parallel", build.jobs(), "--target", "rift_probe"]
        )
        subprocess.run(
            [build.example(self.probe, "rift_probe")],
            check=True,
            stdout=subprocess.DEVNULL,
            timeout=10,
        )

    def setup_probe(self):
        self.probe = build.native(
            "live/probe-" + self.session.parent.name, headless=True, target="rift_probe"
        )


class Simulator(Mobile):
    def simctl(self, command, *args, **options):
        return run(["xcrun", "simctl", command, self.device, *args], **options)

    @property
    def files(self):
        if not hasattr(self, "_files"):
            container = self.simctl("get_app_container", self.app, "data").decode().strip()
            if not Path(container).is_absolute():
                raise ValueError("missing Simulator data container")
            self._files = hot.LocalFiles(Path(container) / "Library/Caches" / self.session.name)
        return self._files

    def setup(self):
        self.simctl("bootstatus", timeout=15)
        self.root = build.configure(
            "live/ios",
            {
                "CMAKE_SYSTEM_NAME": "iOS",
                "CMAKE_OSX_ARCHITECTURES": platform.machine(),
                "CMAKE_OSX_SYSROOT": "iphonesimulator",
                "CMAKE_OSX_DEPLOYMENT_TARGET": "15.0",
                "RIFT_LIVE": "ON",
                "RIFT_SDL_SOURCE": build.sdl_source(),
            },
            "rift_live",
        )
        self.setup_probe()
        self.simctl("install", self.root / "app/Rift.app")
        folder = self.files.folder
        folder.mkdir(parents=True)
        self.created = True
        hot.atomic(folder.parent / "rift-session", self.session.name)

    def start(self):
        result = run(
            ["xcrun", "simctl", "launch", "--terminate-running-process", self.device, self.app]
        )
        self.pid = int(result.decode().rsplit(":", 1)[1].strip())
        return self.pid

    def running(self):
        try:
            os.kill(self.pid, 0)  # Existence check only. Stop by bundle ID via simctl.
            return True
        except ProcessLookupError:
            return False

    def close(self):
        if self.pid and self.running():
            self.simctl("terminate", self.app, check=False)
        if self.created:
            folder = self.files.folder
            marker = folder.parent / "rift-session"
            if marker.is_file() and marker.read_text() == self.session.name:
                marker.unlink()
            shutil.rmtree(folder)


class Android(Mobile):
    def adb(self, *args, **options):
        return run(["adb", "-s", self.device, *args], **options)

    def private(self, command, **options):
        # All names are generated locally or validated by connect(). Command
        # arguments and files go over stdin, never through shell interpolation.
        return self.adb(
            "shell", "-T", f"run-as {self.app} sh -c {shlex.quote('set -e; ' + command)}", **options
        )

    def in_session(self, command, **options):
        return self.private(f"cd files/{self.session.name}; {command}", **options)

    @property
    def files(self):
        return self

    def setup(self):
        if self.adb("shell", "getprop", "ro.kernel.qemu").strip() != b"1":
            raise build.Unavailable("native live sessions require a local Android emulator")
        abi = self.adb("shell", "getprop", "ro.product.cpu.abi").decode().strip()
        if abi not in ("x86_64", "arm64-v8a"):
            raise build.Unavailable("use an arm64-v8a or x86_64 Android emulator")
        env = build.android_env()
        sdk = Path(env.get("ANDROID_HOME") or env["ANDROID_SDK_ROOT"])
        self.root = build.configure(
            f"live/android-{abi}",
            {
                "CMAKE_TOOLCHAIN_FILE": sdk
                / "ndk/29.0.14206865/build/cmake/android.toolchain.cmake",
                "ANDROID_ABI": abi,
                "ANDROID_PLATFORM": "android-26",
                "ANDROID_STL": "c++_static",
                "RIFT_SDL": "OFF",
                "RIFT_LIVE": "ON",
            },
            "rift_module",
        )
        self.setup_probe()
        outputs = build.android_build(live_abi=abi)
        self.adb("install", "-r", outputs / "apk/debug/Rift-debug.apk", timeout=120)
        self.private(
            f"mkdir -p files; cd files; mkdir {self.session.name}; cat >rift-session",
            data=self.session.name.encode(),
        )
        self.created = True

    def publish(self, revision, version):
        name = f"rev-{version}"
        # Stage in private app storage. Mark the module read-only before writing
        # its bytes through the already open descriptor. Publish the pointer last.
        self.in_session(
            f"mkdir {name}; cd {name}; exec 3>game.riftmod; chmod 400 game.riftmod; cat >&3",
            data=(revision / "game.riftmod").read_bytes(),
        )
        with tempfile.TemporaryFile() as stream:
            with tarfile.open(fileobj=stream, mode="w", format=tarfile.GNU_FORMAT) as archive:
                archive.add(revision / "assets", arcname="assets")
            stream.seek(0)
            self.in_session(
                f"tar -xf - -C {name}; printf {version} >current.tmp; mv current.tmp current",
                stdin=stream,
            )

    def retire(self, revision):
        version = int(revision.name.removeprefix("rev-"))
        self.in_session(f"if test -d rev-{version}; then rm -r rev-{version}; fi")

    def read(self, name):
        if name not in {"current", "status.json", "reply.json", "capture.png"}:
            raise ValueError("unknown live file")
        return self.in_session(f"if test -f {name}; then cat {name}; fi")

    def send(self, text):
        self.in_session(
            "test ! -e request; cat >request.tmp; mv request.tmp request", data=text.encode()
        )

    def current_pid(self):
        result = self.adb("shell", "pidof", self.app, check=False).strip()
        return int(result) if result.isdigit() else None

    def start(self):
        self.adb("shell", "am", "start", "-W", "-n", self.app + "/org.libsdl.app.SDLActivity")
        self.pid = self.current_pid()
        if not self.pid:
            raise ValueError("live app failed to launch, check adb logcat")
        self.next_check = 0
        return self.pid

    def running(self):
        now = time.monotonic()
        if now < self.next_check:
            return True
        self.next_check = now + 1
        return self.current_pid() == self.pid

    def close(self):
        if self.pid and self.current_pid() == self.pid:
            self.adb("shell", "am", "force-stop", self.app)
        if self.created:
            name = self.session.name
            self.private(
                f'cd files; if test "$(cat rift-session)" = {name}; then rm rift-session; fi; rm -r {name}'
            )
