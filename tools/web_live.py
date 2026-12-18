"""Publish locally built WebAssembly revisions only on IPv4 loopback."""

from __future__ import annotations

import json
import re
import shutil
import subprocess
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from . import build, hot

FILES = {
    "index.html": "text/html; charset=utf-8",
    "Rift.js": "text/javascript",
    "Rift.wasm": "application/wasm",
    "Rift.data": "application/octet-stream",
}


def handler(directory):
    class Assets(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_GET(self):
            if self.headers.get("Host") != f"127.0.0.1:{self.server.server_port}":
                self.send_error(403)
                return
            if self.path == "/":
                path, mime = build.ROOT / "tools/live/browser.html", FILES["index.html"]
            elif self.path in ("/latest", "/sync"):
                path, mime = directory / "latest", "application/json"
            else:
                match = re.fullmatch(r"/(rev-[0-9]+)/([a-zA-Z0-9.]+)", self.path)
                if not match or match[2] not in FILES:
                    self.send_error(404)
                    return
                path, mime = directory / match[1] / match[2], FILES[match[2]]
            try:
                data = path.read_bytes()
                if self.path == "/sync":
                    revision = json.loads(data)
                    revision["current"] = revision["source"] == hot.source_key(
                        hot.fingerprint(build.PROJECT)
                    )
                    data = json.dumps(revision).encode()
            except FileNotFoundError:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Frame-Options", "SAMEORIGIN")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.end_headers()
            try:
                self.wfile.write(data)
            except (ConnectionResetError, BrokenPipeError):
                pass

    return Assets


def run(port):
    if not 0 <= port <= 65535:
        raise ValueError("use a port between 0 and 65535")
    env, toolchain = build.web_env()
    root = build.OUT / "web-live"
    root.mkdir(parents=True, exist_ok=True)
    with hot.locked(root / "watcher.lock"), tempfile.TemporaryDirectory(dir=root) as work:
        directory = Path(work)
        opts = {
            "CMAKE_TOOLCHAIN_FILE": toolchain,
            "RIFT_SDL_SOURCE": build.sdl_source(),
            "RIFT_WEB_LIVE": "ON",
        }
        with ThreadingHTTPServer(("127.0.0.1", port), handler(directory)) as server:
            version = 0

            def report(message, state="compiling", inputs=None):
                hot.atomic(
                    directory / "latest",
                    json.dumps(
                        {
                            "version": version,
                            "message": message,
                            "build": state,
                            "source": hot.source_key(inputs) if inputs is not None else None,
                        }
                    ),
                )

            report("Compiling the first frame…")
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            hot.emit("serving", url=f"http://127.0.0.1:{server.server_port}/")
            try:
                last = None
                while True:
                    stamp = hot.fingerprint(build.PROJECT)
                    if stamp == last:
                        time.sleep(0.12)
                        continue
                    time.sleep(0.14)
                    if stamp != hot.fingerprint(build.PROJECT):
                        continue
                    last = stamp
                    report("Compiling…")
                    try:
                        started = time.monotonic()
                        build.configure("web-live", opts, "rift_demo", env)
                        if stamp != hot.fingerprint(build.PROJECT):
                            continue
                        stage = directory / f"rev-{version + 1}"
                        stage.mkdir(exist_ok=True)
                        for name in FILES:
                            shutil.copy2(root / "app" / name, stage / name)
                    except (subprocess.CalledProcessError, ValueError, OSError) as error:
                        hot.emit("build_failed", version=version, reason=str(error))
                        report(
                            "Build failed. See the compiler output in your terminal.",
                            "failed",
                            stamp,
                        )
                        continue
                    version += 1
                    report("", "published", stamp)
                    hot.emit(
                        "published",
                        version=version,
                        elapsed_ms=round((time.monotonic() - started) * 1000),
                    )
                    if version > 3:
                        shutil.rmtree(directory / f"rev-{version - 3}")
            except KeyboardInterrupt:
                pass
            finally:
                server.shutdown()
                thread.join()
