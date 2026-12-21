"""Check actual GPU readbacks. Run with the Rift root as working directory."""

import argparse
import hashlib
import json
import subprocess
from pathlib import Path


def rgb(path: Path):
    result = subprocess.check_output(["magick", str(path), "-depth", "8", "rgb:-"])
    assert len(result) == 1280 * 720 * 3
    return result


def region(frame, x, y, w, h):
    for row in range(y, y + h):
        start = (row * 1280 + x) * 3
        for i in range(start, start + w * 3, 3):
            yield tuple(frame[i : i + 3])


def artwork(frame):
    # Opaque RGB landscape, indexed cottage, RGBA companion. A missing alpha
    # channel, unexpanded palette or outline overdraw breaks one of these.
    moon = list(region(frame, 610, 90, 60, 45))
    assert (
        sum(r > 160 and g > 130 and b > 100 for r, g, b in moon) > len(moon) * 0.83
    ), "moon"
    cottage = list(region(frame, 128, 180, 176, 170))
    assert sum(r > 150 and g > 80 and b < 120 for r, g, b in cottage) > 260, (
        "lighthouse"
    )
    wolf = list(region(frame, 900, 213, 226, 210))
    assert sum(r > 144 and b > 160 for r, g, b in wolf) > 2700, "fur"
    assert len(set(wolf)) > 2000, "sprite detail"


def changed(a, b, box, threshold=16):
    return sum(
        max(abs(x - y) for x, y in zip(left, right)) >= threshold
        for left, right in zip(region(a, *box), region(b, *box))
    )


def exercise(probe, folder):
    folder.mkdir(parents=True, exist_ok=True)

    def frame(name, trace):
        dest = folder / f"{name}.png"
        report = subprocess.check_output(
            [
                probe,
                "--renderer",
                "gpu",
                "--size",
                "1280x720",
                "--trace",
                "-",
                "--capture",
                dest,
            ],
            input=trace.encode(),
        )
        ui = json.loads(report)["ui"]
        assert ui["error"] == "ok" and all(c["actionable"] for c in ui["controls"])
        assert ui.get("materials", 0) == (0 if name == "original" else 6)
        return rgb(dest)

    def wait(ms):
        return f"wait {ms}\n"

    now = wait(640)
    base = frame("default", now)
    artwork(base)
    assert base == frame("repeat", now)
    assert base == frame("paused", now + "key p\nwait 5000\nkey p\n")
    original = frame("original", now + "key c\n")
    dark = frame("unlit", now + "key 1\n")
    still = frame("still", now + "key 2\n")
    ember = frame("ember", now + "key 3\n")
    phase = frame("phase", now + "key 3\nkey 3\n")
    normal = frame("normal", now + "key 3\nkey 3\nkey 3\n")
    wake = frame("wake", "key f\n" + now)
    assert changed(base, original, (0, 104, 1280, 442)) > 150000
    assert changed(base, dark, (80, 145, 258, 243)) > 18000
    assert changed(base, still, (420, 375, 339, 171), 5) > 19000
    assert changed(base, still, (13, 124, 390, 228)) == 0
    actor = (918, 241, 208, 198)
    for a, b in ((base, ember), (ember, phase), (phase, normal), (normal, base)):
        assert changed(a, b, actor, 35) > 9000
    # Throw the same ripple with lighting off to isolate refraction and the
    # expanding ring from the moving point light and its particles.
    no_light = "key 1\n"
    wet = frame("ring", no_light + "key f\n" + now)
    assert changed(wet, dark, (439, 397, 218, 96), 40) > 800
    assert changed(wet, dark, (439, 245, 218, 94)) == 0
    assert changed(wake, wet, (510, 420, 80, 49)) > 1500
    # The lake stops moving independently of the sprite animation.
    disabled = "key 1\nkey 2\n"
    pool = (463, 381, 281, 142)
    assert (
        changed(
            frame("off", disabled + now),
            frame("off-later", disabled + wait(1500)),
            pool,
            1,
        )
        == 0
    )
    assert changed(dark, frame("later", no_light + wait(1500)), pool, 6) > 8500
    print("Shader pixel checks passed", hashlib.sha256(wake).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    exercise(args.probe.resolve(), args.output)
