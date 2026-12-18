"""Development-only compiler and client. Files stay on this machine. No listening sockets."""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import tempfile
import time
import uuid
from contextlib import contextmanager
from pathlib import Path

from . import build


def atomic(path: Path, value: str):
    temp = path.with_suffix(".writing")
    temp.write_text(value, encoding="utf-8")
    temp.replace(path)


@contextmanager
def locked(path: Path):
    # Kernel locks expire even if the compiler or terminal is killed.
    with path.open("a+b") as file:
        file.seek(0)
        try:
            if os.name == "nt":
                import msvcrt

                msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl

                fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            raise ValueError(f"Rift is already using {path.name} for this project") from error
        yield


def fingerprint(folder: Path):
    # Look only at project inputs. Never traverse compiler outputs or VCS files.
    sources, assets = [], []
    for root, dirs, names in os.walk(folder):
        dirs[:] = sorted(name for name in dirs if not name.startswith(".") and name != "out")
        for name in sorted(names):
            path = Path(root) / name
            relative = path.relative_to(folder)
            if name.startswith(".") or name.endswith(("~", ".swp", ".tmp")):
                continue
            asset = relative.parts[0] == "assets"
            if not asset and path.suffix not in (".cpp", ".hpp", ".h", ".inl", ".inc"):
                continue
            try:
                info = path.stat()
            except FileNotFoundError:
                continue
            (assets if asset else sources).append(
                (str(relative), info.st_size, info.st_mtime_ns, info.st_ino)
            )
    return tuple(sources), tuple(assets)


def compile_game(root):
    build.run(
        [
            "cmake",
            "--build",
            root,
            "--parallel",
            build.JOBS,
            "--target",
            "rift_module",
            "rift_probe",
        ]
    )
    # Catch invalid startup layouts, assertions and initialization crashes away
    # from the active process. State-specific checks happen inside the host.
    subprocess.run(
        [build.example(root, "rift_probe")], check=True, stdout=subprocess.DEVNULL, timeout=10
    )


def prepare(root, session, version, stamp):
    path = session / f"rev-{version}"
    with tempfile.TemporaryDirectory(dir=session) as temp:
        staging = Path(temp)
        shutil.copy2(root / "app/game.riftmod", staging / "game.riftmod")
        shutil.copytree(build.PROJECT / "assets", staging / "assets")
        if fingerprint(build.PROJECT) != stamp:
            return False
        staging.replace(path)
    atomic(session / "current", str(version))
    return True


def emit(event, **detail):
    print(json.dumps({"event": event, **detail}), flush=True)


def watch(root, session, child, original):
    last = original
    compiled = original[0]
    current = 1
    attempted = 1
    previous = 0
    changed_at = time.monotonic()
    dirty = False
    timings = {1: changed_at}
    while child.poll() is None:
        time.sleep(0.075)
        status = session / "status.json"
        if status.is_file():
            state = json.loads(status.read_text(encoding="utf-8"))
            if state["attempt"] > previous:
                previous = state["attempt"]
                current = state["active"]
                start = timings.pop(previous, time.monotonic())
                result = (
                    "started"
                    if previous == 1
                    else "reloaded"
                    if previous == current
                    else "rejected"
                )
                emit(
                    result,
                    pid=child.pid,
                    active=current,
                    attempt=previous,
                    elapsed_ms=round((time.monotonic() - start) * 1000),
                )
                # Unload acknowledgement comes before cleanup. Never remove a
                # library still in use, or one the host has yet to examine.
                for path in session.glob("rev-*"):
                    if path.name != f"rev-{current}" and int(path.name[4:]) <= previous:
                        shutil.rmtree(path)
        stamp = fingerprint(build.PROJECT)
        if stamp != last:
            last = stamp
            changed_at = time.monotonic()
            dirty = True
        if not dirty or previous != attempted or time.monotonic() - changed_at < 0.12:
            continue
        dirty = False
        try:
            if compiled != stamp[0]:
                compile_game(root)
                compiled = stamp[0]
            if not prepare(root, session, attempted + 1, stamp):
                continue  # another edit arrived during compilation
            attempted += 1
            timings[attempted] = changed_at
        except (subprocess.SubprocessError, OSError) as error:
            emit("build_failed", active=current, reason=str(error))
    if child.returncode:
        raise subprocess.CalledProcessError(child.returncode, child.args)


def develop(hidden=False):
    root = build.OUT / "live"
    root.mkdir(parents=True, exist_ok=True)
    with (
        locked(root / "watcher.lock"),
        tempfile.TemporaryDirectory(prefix="run-", dir=root) as work,
    ):
        session = Path(work)
        src = (
            build.sdl_source()
            if os.environ.get("RIFT_SDL_SOURCE") or not build.system_sdl()
            else ""
        )
        build.configure("live", {"RIFT_SDL_SOURCE": src, "RIFT_LIVE": "ON"}, "rift_live")
        # Build from a stable input set. If the first build fails there is no
        # old instance to retain, so report it and exit.
        for _ in range(8):
            stamp = fingerprint(build.PROJECT)
            compile_game(root)
            if prepare(root, session, 1, stamp):
                break
        else:
            raise ValueError("project kept changing during initial compilation")
        command = [build.example(root, "rift_live")]
        if hidden:
            command.append("--hidden")
        child = subprocess.Popen(command, cwd=session)
        link = root / "session.json"
        try:
            atomic(link, json.dumps({"directory": session.name, "pid": child.pid}))
            watch(root, session, child, stamp)
        except KeyboardInterrupt:
            pass
        finally:
            link.unlink(missing_ok=True)
            if child.poll() is None:
                child.terminate()
                try:
                    child.wait(3)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait()


def request(op, value=None):
    root = build.OUT / "live"
    link = root / "session.json"
    if not link.is_file():
        raise ValueError("no live session, start ./rift dev first")
    header = json.loads(link.read_text(encoding="utf-8"))
    if not re.fullmatch(r"run-[a-z0-9_]+", header["directory"]):
        raise ValueError("invalid session directory")
    folder = root / header["directory"]
    arg = ""
    if op in ("tap", "key"):
        if not value or not re.fullmatch(r"[a-zA-Z0-9_.-]{1,47}", value):
            raise ValueError("supply a valid control id or key")
        arg = value
    elif op == "capture":
        if not value:
            raise ValueError("supply a PNG output path")
    elif value:
        raise ValueError(f"{op} takes no argument")
    nonce = uuid.uuid4().hex
    with locked(folder / "client.lock"):
        queue = folder / "request"
        if queue.exists():
            raise ValueError("the live game is still processing a prior request")
        atomic(queue, f"{nonce} {op} {arg}")
        response = folder / "reply.json"
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            time.sleep(0.02)
            if not response.is_file():
                continue
            reply = json.loads(response.read_text(encoding="utf-8"))
            if reply.get("request") != nonce:
                continue
            del reply["request"]
            reply["pid"] = header["pid"]
            if op == "capture" and reply["ok"]:
                output = Path(value)
                output.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(folder / "capture.png", output)
                reply["image"] = str(output)
            return reply
        raise ValueError("live request timed out, inspect the running game before retrying")
