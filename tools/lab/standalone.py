"""Bundle the lab's normal WebAssembly build for offline file:// use."""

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
    WebAssembly.instantiate(unpack("%s"), imports)
      .then(({ instance, module }) => ready(instance, module))
      .catch(fail);
    return {};
  };
})();
</script>
<script>
%s
</script>"""


def bundle(folder: Path) -> str:
    page = (folder / "index.html").read_text(encoding="utf-8")
    glue = (folder / "Rift.js").read_text(encoding="utf-8")
    script = '<script async src="Rift.js" onerror="fail()"></script>'
    if page.count(script) != 1 or "</script" in glue.lower():
        raise ValueError("the web shell or script cannot be inlined")
    if "getPreloadedPackage" not in glue or "instantiateWasm" not in glue:
        raise ValueError("this Emscripten build lacks the offline module hooks")

    def encode(name):
        return base64.b64encode((folder / name).read_bytes()).decode("ascii")

    return page.replace(script, LOADER % (encode("Rift.data"), encode("Rift.wasm"), glue))


def write(path: Path):
    destination = path.expanduser().absolute()
    if destination.suffix.lower() != ".html" or destination.is_symlink() or destination.exists():
        raise ValueError("choose a new .html path for the offline lab")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        folder = build.stage("web", None, Path(temp))
        page = folder / "lab.html"
        page.write_text(bundle(folder), encoding="utf-8")
        destination.hardlink_to(page)
    return {"schema": 1, "path": str(destination), "bytes": destination.stat().st_size}
