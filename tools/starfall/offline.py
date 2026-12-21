"""Package a verified web export and an actual game frame as one offline page."""

import subprocess
from pathlib import Path

from ..lab.standalone import bundle

ROOT = Path(__file__).resolve().parents[2]
GAME = ROOT / "examples" / "starfall"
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
    poster = DEST / "starfall-cover.png"
    rift(
        "capture",
        poster,
        "--size",
        "640x360",
        "--trace",
        "-",
        trace="tap fx.inferno\ntap time.peak\ntap view.toggle\n",
    )
    page = bundle(DEST / "packages" / "web", poster)
    output = DEST / "Starfall.html"
    output.write_text(page, encoding="utf-8")
    print(output, output.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
