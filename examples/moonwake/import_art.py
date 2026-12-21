"""Restore Moonwake's private artwork from a local Fractara checkout."""

import argparse
import hashlib
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent


def install(checkout):
    assets = HERE / "assets"
    public = checkout / "packages" / "client" / "public"
    credits = (assets / "credits.txt").read_text(encoding="utf-8")
    entries = re.findall(r"^([0-9a-f]{64})  ([\w./-]+\.png)$", credits, re.MULTILINE)
    if len(entries) != 13 or len({Path(name).name for _, name in entries}) != len(
        entries
    ):
        raise ValueError("expected 13 distinct Fractara PNGs in assets/credits.txt")

    # Verify the entire set first. Keep existing artwork and reject local edits.
    pending = []
    for digest, relative in entries:
        path = Path(relative)
        if path.anchor or ".." in path.parts:
            raise ValueError(f"invalid Fractara asset path: {relative}")
        target = assets / path.name
        if target.is_symlink():
            raise ValueError(f"refusing a symlink: {target}")
        source = target if target.exists() else public / path
        data = source.read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"{source} differs from assets/credits.txt")
        if source != target:
            pending.append((target, data))
    for target, data in pending:
        with target.open("xb") as file:
            file.write(data)
    print(f"Verified {len(entries)} Fractara images. Added {len(pending)} to {assets}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "checkout",
        type=Path,
        nargs="?",
        default=HERE.parents[2] / "games" / "fractara",
        help="path to Fractara (default: ../games/fractara beside the Rift checkout)",
    )
    try:
        install(parser.parse_args().checkout.expanduser())
    except (OSError, ValueError) as error:
        parser.error(str(error))
