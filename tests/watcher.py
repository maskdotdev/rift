"""Exercise interrupted transfers and races without a compiler, device or window."""

import json
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from tools import build, hot


class Link(hot.LocalFiles):
    fault = ""

    def read(self, name):
        if name == "current" and self.fault == "unknown":
            raise OSError("no readback")
        return super().read(name)

    def publish(self, revision, version):
        if self.fault in ("partial", "unknown"):
            target = self.folder / revision.name
            target.mkdir()
            (target / "game.riftmod").write_bytes(b"partial")
            raise OSError("interrupted module transfer")
        super().publish(revision, version)
        status = {"active": version, "attempt": version, "reason": ""}
        hot.atomic(self.folder / "status.json", json.dumps(status))
        if self.fault == "lost_reply":
            raise OSError("lost publication acknowledgement")


def check(tmp):
    project = tmp / "project"
    session = tmp / "run-1234"
    remote = tmp / "device"
    for target in (project / "assets", tmp / "app", session, remote):
        target.mkdir(parents=True)
    module = tmp / "app/game.riftmod"
    module.write_bytes(b"one")
    texture = project / "assets/page.png"
    texture.write_bytes(b"one")
    files = Link(remote)
    host = SimpleNamespace(root=tmp, files=files)
    with patch.object(build, "PROJECT", project):
        stamp = hot.fingerprint(project)
        assert hot.prepare(host, session, 1, stamp)
        assert files.read("current") == b"1"
        texture.write_bytes(b"edited")
        assert not hot.prepare(host, session, 2, stamp)
        assert not (session / "rev-2").exists()
        assert not (remote / "rev-2").exists()
        stamp = hot.fingerprint(project)
        module.write_bytes(b"two")
        files.fault = "partial"
        try:
            hot.prepare(host, session, 2, stamp)
        except OSError as error:
            assert "interrupted" in str(error)
        else:
            raise AssertionError("a partial copy cannot publish")
        assert not (session / "rev-2").exists() and not (remote / "rev-2").exists()
        assert files.read("current") == b"1"
        assert files.read("rev-1/game.riftmod") == b"one"
        # A lost reply after the atomic rename must not delete an active library.
        files.fault = "lost_reply"
        assert hot.prepare(host, session, 2, stamp)
        assert files.read("current") == b"2"
        assert files.read("rev-2/game.riftmod") == b"two"
        assert files.read("rev-2/assets/page.png") == b"edited"
        assert files.read("rev-1/game.riftmod") == b"one"
        assert (session / "rev-2").is_dir()
    print("Concurrent save, interrupted transfer and lost acknowledgement passed")


def retries(tmp, recover):
    project = tmp / "game"
    session = tmp / "session"
    remote = tmp / "remote"
    for target in (project / "assets", tmp / "app", session, remote):
        target.mkdir(parents=True)
    (tmp / "app/game.riftmod").write_bytes(b"good")
    files = Link(remote)
    events = []
    ticks = iter(range(32))

    def running():
        return next(ticks, None) is not None and "reloaded" not in events

    def observe(event, **details):
        events.append(event)
        if event == "started":
            files.fault = "unknown"
            (project / "assets/icon.png").write_bytes(b"edit")
        if event == "transfer_failed":
            count = events.count(event)
            assert details["retry"] == (count <= 2)
            if count == 2 and recover:
                files.fault = ""

    host = SimpleNamespace(root=tmp, files=files, running=running)
    with (
        patch.object(build, "PROJECT", project),
        patch.object(hot, "emit", side_effect=observe),
        patch.object(hot.time, "sleep"),
        patch.object(hot.time, "monotonic", side_effect=range(400)),
    ):
        stamp = hot.fingerprint(project)
        assert hot.prepare(host, session, 1, stamp)
        hot.watch(host, session, 42, stamp)
        result = hot.sync(session, timeout=3)
        assert result["ok"] == recover
        assert result["event"] == events[-1]
        assert result["active"] == (4 if recover else 1)
        # A later edit cannot be confused with the previous successful frame.
        (project / "assets/icon.png").write_bytes(b"newer edit")
        stale = hot.sync(session, timeout=3)
        assert not stale["ok"] and stale["event"] == "timeout"
    if recover:
        assert events == ["started", "transfer_failed", "transfer_failed", "reloaded"]
        assert files.read("current") == b"4"
        assert files.read("rev-4/assets/icon.png") == b"edit"
        assert list(session.glob("rev-*")) == [session / "rev-4"]
        assert list(remote.glob("rev-*")) == [remote / "rev-4"]
    else:
        assert events == ["started", "transfer_failed", "transfer_failed", "transfer_failed"]
        assert files.read("rev-1/game.riftmod") == b"good"
    print("Bounded automatic transfer retries passed", recover)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run this check without Python -O")
    with tempfile.TemporaryDirectory(prefix="rift-watcher-") as work:
        check(Path(work))
        retries(Path(work) / "recover", True)
        retries(Path(work) / "permanent", False)
