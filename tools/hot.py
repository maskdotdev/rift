"""Development-only compiler and client. Files stay on this machine. No listening sockets."""

from __future__ import annotations

import hashlib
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


def source_key(stamp):
    # Only compare the watcher's own identity and mtime metadata. This is
    # a correlation key, not the content digest of a distributable package.
    return hashlib.sha256(json.dumps(stamp).encode("ascii")).hexdigest()


def sync(session, timeout=60):
    """Wait for a terminal result matching the current inputs without blocking play."""
    deadline = time.monotonic() + timeout
    reader = LocalFiles(session)
    while time.monotonic() < deadline:
        if not session.is_dir():
            return {"ok": False, "event": "stopped", "reason": "session closed"}
        data = reader.read("result.json")
        if data:
            result = json.loads(data)
            if result["source"] == source_key(fingerprint(build.PROJECT)):
                return result
        time.sleep(0.075)
    return {"ok": False, "event": "timeout", "reason": "no result for the current inputs"}


class LocalFiles:
    """The same exchange directory can be local or in a simulator container."""

    def __init__(self, directory):
        self.folder = directory

    def publish(self, revision, version):
        if revision.parent != self.folder:
            shutil.copytree(revision, self.folder / revision.name)
        atomic(self.folder / "current", str(version))

    def retire(self, revision):
        other = self.folder / revision.name
        if revision.parent != self.folder and other.exists():
            shutil.rmtree(other)

    def read(self, name):
        try:
            return (self.folder / name).read_bytes()
        except FileNotFoundError:
            return None

    def send(self, text):
        queue = self.folder / "request"
        if queue.exists():
            raise ValueError("the live game is still processing a prior request")
        atomic(queue, text)


class Desktop:
    def __init__(self, session, hidden, headless):
        self.root = session.parent
        self.files = LocalFiles(session)
        self.hidden = hidden
        self.headless = headless
        self.child = None

    def setup(self):
        src = (
            build.sdl_source()
            if os.environ.get("RIFT_SDL_SOURCE") or not build.system_sdl()
            else ""
        )
        name = "live/headless" if self.headless else "live"
        build.configure(name, {"RIFT_SDL_SOURCE": src, "RIFT_LIVE": "ON"}, "rift_live")

    def compile(self):
        compile_game(self.root)

    def start(self):
        command = [build.example(self.root, "rift_live")]
        if self.headless:
            command.append("--headless")
        elif self.hidden:
            command.append("--hidden")
        self.child = subprocess.Popen(command, cwd=self.files.folder)
        return self.child.pid

    def running(self):
        code = self.child.poll()
        if code:
            raise subprocess.CalledProcessError(code, self.child.args)
        return code is None

    def close(self):
        if self.child and self.child.poll() is None:
            self.child.terminate()
            try:
                self.child.wait(3)
            except subprocess.TimeoutExpired:
                self.child.kill()
                self.child.wait()


def compile_game(root):
    build.run(
        [
            "cmake",
            "--build",
            root,
            "--parallel",
            build.jobs(),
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


def prepare(host, session, version, stamp):
    path = session / f"rev-{version}"
    with tempfile.TemporaryDirectory(dir=session) as temp:
        staging = Path(temp)
        shutil.copy2(host.root / "app/game.riftmod", staging / "game.riftmod")
        shutil.copytree(build.PROJECT / "assets", staging / "assets")
        if fingerprint(build.PROJECT) != stamp:
            return False
        staging.replace(path)
    try:
        host.files.publish(path, version)
    except (subprocess.SubprocessError, OSError):
        # A failed transport can mean either a short copy or a lost reply.
        # Read the commit marker before deleting anything the host might use.
        if host.files.read("current") == str(version).encode("ascii"):
            return True
        host.files.retire(path)
        shutil.rmtree(path)
        raise
    return True


def emit(event, **detail):
    print(json.dumps({"event": event, **detail}), flush=True)


def settle(session, stamp, event, **detail):
    result = {
        "ok": event in ("started", "reloaded"),
        "source": source_key(stamp),
        "event": event,
        **detail,
    }
    atomic(session / "result.json", json.dumps(result))
    emit(event, **detail)


def watch(host, session, pid, original):
    last = original
    compiled = original[0]
    current = 1
    attempted = 1
    candidate = 2
    retries = 0
    previous = 0
    changed_at = time.monotonic()
    dirty = False
    submitted = original
    started_at = changed_at
    while host.running() and not (session / "quit").exists():
        time.sleep(0.075)
        status = host.files.read("status.json") if previous != attempted else None
        if status:
            state = json.loads(status)
            if state["attempt"] == attempted:
                previous = state["attempt"]
                current = state["active"]
                result = (
                    "started"
                    if previous == 1
                    else "reloaded"
                    if previous == current
                    else "rejected"
                )
                settle(
                    session,
                    submitted,
                    result,
                    pid=pid,
                    active=current,
                    attempt=previous,
                    reason=state["reason"],
                    elapsed_ms=round((time.monotonic() - started_at) * 1000),
                )
                # Unload acknowledgement comes before cleanup. Never remove a
                # library still in use, or one the host has yet to examine.
                for path in session.glob("rev-*"):
                    if path.name != f"rev-{current}" and int(path.name[4:]) <= previous:
                        try:
                            host.files.retire(path)
                            shutil.rmtree(path)
                        except (OSError, subprocess.SubprocessError) as error:
                            # Try again on the next acknowledgement. Keep the game running.
                            emit("cleanup_failed", active=current, reason=str(error))
        stamp = fingerprint(build.PROJECT)
        if stamp != last:
            last = stamp
            changed_at = time.monotonic()
            dirty = True
            retries = 0
        if not dirty or previous != attempted or time.monotonic() - changed_at < 0.12:
            continue
        dirty = False
        if compiled != stamp[0]:
            try:
                host.compile()
            except (subprocess.SubprocessError, OSError) as error:
                settle(session, stamp, "build_failed", active=current, reason=str(error))
                continue
            compiled = stamp[0]
        try:
            if not prepare(host, session, candidate, stamp):
                continue  # another edit arrived during compilation
        except (subprocess.SubprocessError, OSError) as error:
            # If readback also failed the previous attempt is ambiguous.
            # Never reuse or remove its files before a later acknowledged swap.
            if (session / f"rev-{candidate}").exists():
                candidate += 1
            retries += 1
            dirty = retries <= 2
            changed_at = time.monotonic() + retries * 0.25
            if dirty:
                emit("transfer_failed", active=current, retry=True, reason=str(error))
            else:
                settle(
                    session,
                    stamp,
                    "transfer_failed",
                    active=current,
                    retry=False,
                    reason=str(error),
                )
            continue
        attempted = candidate
        candidate += 1
        # The files can change while the host is validating this revision.
        # Correlate its acknowledgement with the sent stamp, never the latest one.
        submitted = stamp
        started_at = changed_at
    if not previous:
        raise ValueError("the development host stopped before its first frame")


def session_root(target):
    base = build.OUT / "live"
    return base if target == "desktop" else base / target


def develop(hidden=False, *, target="desktop", device=None):
    root = session_root(target)
    root.mkdir(parents=True, exist_ok=True)
    with (
        locked(root / "watcher.lock"),
        tempfile.TemporaryDirectory(prefix="run-", dir=root) as work,
    ):
        session = Path(work)
        if target in ("desktop", "headless"):
            host = Desktop(session, hidden, target == "headless")
        else:
            from . import mobile

            host = mobile.connect(target, device, session)
        link = root / "session.json"
        link.unlink(missing_ok=True)
        try:
            host.setup()
            # Build from a stable input set. There is no old revision to retain
            # on startup, so fail clearly if these inputs cannot compile.
            for _ in range(8):
                stamp = fingerprint(build.PROJECT)
                host.compile()
                if prepare(host, session, 1, stamp):
                    break
            else:
                raise ValueError("project kept changing during initial compilation")
            pid = host.start()
            info = {"directory": session.name, "pid": pid, "target": target, "device": device}
            atomic(link, json.dumps(info))
            watch(host, session, pid, stamp)
        except KeyboardInterrupt:
            pass
        finally:
            link.unlink(missing_ok=True)
            # A client can still be collecting the quit acknowledgement.
            if (session / "quitting").exists():
                until = time.monotonic() + 2
                while not (session / "quit").exists() and time.monotonic() < until:
                    time.sleep(0.02)
            host.close()


def sessions(selected):
    for target in ("desktop", "headless", "ios-sim", "android"):
        if selected and selected != target:
            continue
        root = session_root(target)
        link = root / "session.json"
        if not link.is_file():
            continue
        try:
            with locked(root / "watcher.lock"):
                continue  # A hard kill can leave an old session pointer.
        except ValueError:
            pass
        try:
            header = json.loads(link.read_text(encoding="utf-8"))
        except FileNotFoundError:
            continue
        if header.get("target") != target:
            raise ValueError("invalid live target")
        yield header


def request(op, value=None, target=None, rows=None):
    if op == "wheel":
        if rows is None or rows == 0 or abs(rows) > 4096:
            raise ValueError("wheel requires a signed row count in ±1..4096")
    elif rows is not None:
        raise ValueError("only wheel accepts a row count")
    active = list(sessions(target))
    if op == "sessions":
        if value:
            raise ValueError("sessions takes no argument")
        listing = [{k: item[k] for k in ("target", "pid", "device")} for item in active]
        return {"ok": True, "sessions": listing}
    if not active:
        raise ValueError("no matching live session, start ./rift dev first")
    if len(active) != 1:
        raise ValueError("multiple sessions are running, select one with --target")
    header = active[0]
    root = session_root(header["target"])
    if not re.fullmatch(r"run-[a-z0-9_]+", header["directory"]):
        raise ValueError("invalid session directory")
    folder = root / header["directory"]
    if op == "sync":
        if value:
            raise ValueError("sync takes no argument")
        return {**sync(folder), "pid": header["pid"], "target": header["target"]}
    arg = ""
    if op in ("wait", "size"):
        if header["target"] != "headless":
            raise ValueError("live wait and size require a --headless session")
        if not value or not re.fullmatch(r"[0-9x]{1,15}", value):
            raise ValueError("supply milliseconds for wait or WIDTHxHEIGHT for size")
        arg = value
    elif op in ("tap", "key", "down", "move", "up", "wheel"):
        if not value or not re.fullmatch(r"[a-zA-Z0-9_.-]{1,47}", value):
            raise ValueError("supply a valid control id or key")
        arg = value if rows is None else f"{value} {rows}"
    elif op == "capture":
        if not value:
            raise ValueError("supply a PNG output path")
    elif value:
        raise ValueError(f"{op} takes no argument")
    nonce = uuid.uuid4().hex
    with locked(folder / "client.lock"):
        if header["target"] in ("desktop", "headless"):
            files = LocalFiles(folder)
        else:
            from . import mobile

            files = mobile.connect(header["target"], header["device"], folder).files
        if op == "quit":
            (folder / "quitting").touch()
        files.send(f"{nonce} {op} {arg}")
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            time.sleep(0.02)
            response = files.read("reply.json")
            if not response:
                continue
            reply = json.loads(response)
            if reply.get("request") != nonce:
                continue
            del reply["request"]
            reply["pid"] = header["pid"]
            reply["target"] = header["target"]
            if op == "capture" and reply["ok"]:
                output = Path(value)
                output.parent.mkdir(parents=True, exist_ok=True)
                data = files.read("capture.png")
                if not data or not data.startswith(b"\x89PNG\r\n\x1a\n"):
                    raise ValueError("the host did not provide a valid screenshot")
                output.write_bytes(data)
                reply["image"] = str(output)
            if op == "quit":
                (folder / "quit").touch()
            return reply
        raise ValueError("live request timed out, inspect the running game before retrying")
