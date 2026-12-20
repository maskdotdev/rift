"""Package a verified web export and an actual game frame as one offline page."""

import base64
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
    page = bundle(DEST / "packages" / "web")
    # Some attachment viewers display the HTML but suppress all scripts. Leave a
    # real pose there and explain how to play, even when the runtime never starts.
    status = '<div id="status" role="status">Opening Red Pass…</div>'
    if page.count(status) != 1:
        raise ValueError("unrecognized web shell")
    frame = base64.b64encode(poster.read_bytes()).decode("ascii")
    splash = f"""
<style>
  :root {{ background:#0f0c1e }}
  #status {{ box-sizing:border-box; padding:6vh 6vw;
    background:linear-gradient(transparent 47%,#0c081af5 93%) center/cover,
               url(data:image/png;base64,{frame}) center/contain no-repeat #0f0c1e;
    place-content:end center; font:600 clamp(14px,2.1vw,24px) system-ui,sans-serif;
    color:#fff4d0; letter-spacing:.02em; image-rendering:pixelated }}
</style>
<div id="status" role="status">Open this file in a browser to play Red Pass.</div>
<script>
  (() => {{
    const box = document.getElementById("status");
    box.textContent = "Starting Red Pass…";
    const help = () => {{
      if (!box.hidden) box.textContent =
        "Open the downloaded file in a WebGL-enabled browser to play Red Pass.";
    }};
    window.addEventListener("error", help, {{once:true}});
    window.addEventListener("unhandledrejection", help, {{once:true}});
    setTimeout(help, 8000);
  }})();
</script>"""
    output = DEST / "Red-Pass.html"
    output.write_text(page.replace(status, splash), encoding="utf-8")
    print(output, output.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
