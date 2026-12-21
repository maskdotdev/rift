"""Package a verified web export and an actual game frame as one offline page."""

import subprocess
from pathlib import Path

from ..lab.standalone import bundle

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "examples" / "combat-fx"
DEST = GAME / "out"


def rift(*args, trace=""):
    subprocess.run(
        [ROOT / "rift", *args, "--project", GAME],
        cwd=ROOT,
        check=True,
        input=trace,
        text=True,
    )


def main():
    rift("export", "web")
    rift("verify", "web")
    poster = DEST / "red-pass-cover.png"
    rift(
        "capture",
        poster,
        "--size",
        "640x360",
        "--trace",
        "-",
        trace="tap fx.critical\ntap view.toggle\nwait 438\n",
    )
    page = bundle(DEST / "packages" / "web", poster)
    output = DEST / "Red-Pass.html"
    output.write_text(page, encoding="utf-8")
    print(output, output.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
