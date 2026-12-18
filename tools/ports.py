"""Explicitly selected, trusted host programs own their platform build and packaging."""

from __future__ import annotations

import json
import sys
from pathlib import Path, PurePosixPath

from . import build


def packages(target, host):
    if target not in build.TARGETS:
        raise ValueError("unknown target")
    if target not in build.CONSOLES and target != "external":
        if host is not None:
            raise ValueError("--host applies to external and licensed platform targets")
        return build.PACKAGES
    if not host:
        qualifier = "a licensed private" if target in build.CONSOLES else "an external"
        raise build.Unavailable(f"{target} needs {qualifier} --host program. See docs/targets.md.")
    program = host.expanduser().resolve(strict=True)
    if not program.is_file():
        raise ValueError("--host must name a trusted executable or Python program")
    folder = (program.parent / "out/rift-packages").resolve()
    if target in build.CONSOLES and (
        folder.is_relative_to(build.ROOT) or program.is_relative_to(build.ROOT)
    ):
        raise ValueError("keep console hosts and generated packages in the private workspace")
    return folder


def entry(folder, relative):
    if not isinstance(relative, str) or not relative or "\\" in relative or ":" in relative:
        raise ValueError("expected a relative package entry using forward slashes")
    name = PurePosixPath(relative)
    if ".." in name.parts or name.is_absolute() or name.as_posix() != relative:
        raise ValueError("invalid package entry")
    path = folder / name
    if not path.exists() or path == folder / "rift-package.json":
        raise ValueError("missing package entry")
    return path


def stage(target, host: Path, folder):
    program = host.expanduser().resolve(strict=True)
    request = folder.parent / "request.json"
    receipt = folder.parent / "result.json"
    spec = {
        "schema": 1,
        "target": target,
        "runtime": str(build.ROOT),
        "project": str(build.PROJECT),
        "package": str(folder),
        "receipt": str(receipt),
    }
    request.write_text(json.dumps(spec), encoding="utf-8")
    command = [sys.executable, program] if program.suffix == ".py" else [program]
    build.run([*command, request], cwd=program.parent)
    if not receipt.is_file() or receipt.is_symlink() or receipt.stat().st_size > 4096:
        raise ValueError("missing or oversized host receipt")
    result = json.loads(receipt.read_text(encoding="utf-8"))
    if not isinstance(result, dict) or result.get("schema") != 1 or result.get("target") != target:
        raise ValueError("wrong host receipt schema or target")
    if folder.is_symlink() or not folder.is_dir() or (folder / "rift-package.json").exists():
        raise ValueError("invalid host staging directory")
    output = entry(folder, result.get("entry"))
    if not output.is_file() or output.stat().st_size == 0:
        raise ValueError("an external host must supply a nonempty package file")
    return output
