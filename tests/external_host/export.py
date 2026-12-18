"""Example host protocol. Build a real, portable headless client outside Rift."""

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

request = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
if request["schema"] != 1 or request["target"] != "external":
    sys.exit("This example builds only the native headless client")

host = Path(__file__).resolve().parent
binary = host / "out/build"
package = Path(request["package"])
subprocess.run(
    [
        "cmake",
        "-S",
        host,
        "-B",
        binary,
        "-G",
        "Ninja",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DRIFT_STRICT=ON",
        "-DRIFT_RUNTIME=" + request["runtime"],
        "-DRIFT_PROJECT_DIR=" + request["project"],
    ],
    check=True,
)
subprocess.run(["cmake", "--build", binary, "--parallel", "4"], check=True)
subprocess.run(["ctest", "--test-dir", binary, "--output-on-failure"], check=True)
name = "external_host.exe" if os.name == "nt" else "external_host"
shutil.copy2(binary / name, package)
receipt = {"schema": 1, "target": "external", "entry": name}
Path(request["receipt"]).write_text(json.dumps(receipt), encoding="utf-8")
