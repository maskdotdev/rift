"""Compare two Release profile JSON files, validate frame counts and print Markdown."""

import argparse
import json
from pathlib import Path


def percentiles(row, field, samples):
    values = row[field]
    assert values["n"] == samples
    us = [values[f"p{p}_us"] for p in (50, 95, 99)]
    assert 0 <= us[0] <= us[1] <= us[2] <= values["max_us"]
    return " / ".join(f"{v:.1f}" for v in us)


def report(cpu, gpu):
    for key in (
        "schema",
        "host",
        "compiler",
        "configuration",
        "width",
        "height",
        "seed",
        "step_ms",
        "fx_buffer_bytes",
        "mark_bytes",
    ):
        assert cpu[key] == gpu[key], key
    assert cpu["stage"] == "cpu" and gpu["stage"] == "offscreen"
    assert cpu["configuration"] == "Release"
    assert cpu["pass"] and gpu["pass"]
    assert cpu["samples"] % 150 == gpu["samples"] % 150 == 0, (
        "use entire 2400 ms cycles"
    )
    names = {
        "spell.fire": "Firebloom",
        "spell.storm": "Skybreak",
        "spell.gate": "Starfall",
    }
    print(
        "| Spell | Requested | Peak particles | Peak quads | SDL draws | Sample | Frame build | Submit | Through readback |"
    )
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|")
    pending = {(spell, count) for spell in names for count in (64, 2048, 16384)}
    for a, b in zip(cpu["workloads"], gpu["workloads"], strict=True):
        for k in (
            "spell",
            "ember_request",
            "particles",
            "fx_marks",
            "dropped",
            "quads",
            "batches",
        ):
            assert a[k] == b[k], (a["spell"], k)
        spell, count = a["spell"], a["ember_request"]
        pending.remove((spell, count))
        assert a["new_calls"] == 0 and a["batches"] == [1, 1]
        assert a["dropped"] == [max(0, count - 4096)] * 2
        assert a["particles"][0] == min(4096, count)
        assert a["quads"][1] <= 12288
        low, high = b["sdl_draws"]
        assert 0 < low <= high
        for profile, row in ((cpu, a), (gpu, b)):
            assert (
                sum(d["n"] for d in row["build_by_phase"].values() if d)
                == profile["samples"]
            )
        print(
            f"| {names[spell]} | {count:,} | {a['particles'][1]:,} | {a['quads'][1]:,} | {low}–{high} "
            f"| {percentiles(a, 'sample_only', cpu['samples'])} "
            f"| {percentiles(a, 'build', cpu['samples'])} "
            f"| {percentiles(b, 'submit', gpu['samples'])} "
            f"| {percentiles(b, 'renderer_including_readback', gpu['samples'])} |"
        )
    assert not pending


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("these checks require Python assertions")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cpu", type=Path)
    parser.add_argument("renderer", type=Path)
    args = parser.parse_args()
    report(
        json.loads(args.cpu.read_text(encoding="utf-8")),
        json.loads(args.renderer.read_text(encoding="utf-8")),
    )
