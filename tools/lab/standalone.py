"""Bundle a Rift project's normal WebAssembly build for offline file:// use."""

from __future__ import annotations

import base64
import tempfile
from pathlib import Path

from .. import build

# Use the module hooks exposed by Emscripten. The compiled glue stays intact.
LOADER = """<script>
(() => {
  function unpack(encoded) {
    const raw = atob(encoded);
    const bytes = new Uint8Array(raw.length);
    for (let i = 0; i < raw.length; ++i) bytes[i] = raw.charCodeAt(i);
    return bytes;
  }
  Module.getPreloadedPackage = () => unpack("%s").buffer;
  Module.instantiateWasm = (imports, ready) => {
    if (typeof WebAssembly === 'undefined') return {};
    WebAssembly.instantiate(unpack("%s"), imports)
      .then(({ instance, module }) => ready(instance, module))
      .catch(() => fail('The WebAssembly game could not load.'));
    return {};
  };
})();
</script>
<script>
%s
</script>"""


def bundle(folder: Path, poster: Path | None = None) -> str:
    page = (folder / "index.html").read_text(encoding="utf-8")
    glue = (folder / "Rift.js").read_text(encoding="utf-8")
    script = '<script async src="Rift.js" onerror="fail()"></script>'
    if page.count(script) != 1 or "</script" in glue.lower():
        raise ValueError("the web shell or script cannot be inlined")
    if "getPreloadedPackage" not in glue or "instantiateWasm" not in glue:
        raise ValueError("this Emscripten build lacks the offline module hooks")

    # Keep a real frame visible even in a preview that suppresses all scripts.
    if poster is not None:
        image = poster.read_bytes()
        if not image.startswith(b"\x89PNG\r\n\x1a\n"):
            raise ValueError("the offline poster must be a PNG")
        frame = base64.b64encode(image).decode("ascii")
        style = f"""
  #status {{ place-content:end center;
    background:linear-gradient(transparent 47%,#070a24f5 93%),
               url(data:image/png;base64,{frame}) center/contain no-repeat #080c20 }}
"""
        page = page.replace("</style>", style + "</style>", 1)

    def encode(name):
        return base64.b64encode((folder / name).read_bytes()).decode("ascii")

    return page.replace(script, LOADER % (encode("Rift.data"), encode("Rift.wasm"), glue))


def write(path: Path, poster: Path | None = None):
    destination = path.expanduser().absolute()
    if destination.suffix.lower() != ".html" or destination.is_symlink() or destination.exists():
        raise ValueError("choose a new .html path for the offline game")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        folder = build.stage("web", None, Path(temp))
        page = folder / "lab.html"
        page.write_text(bundle(folder, poster), encoding="utf-8")
        destination.hardlink_to(page)
    return {"schema": 1, "path": str(destination), "bytes": destination.stat().st_size}
