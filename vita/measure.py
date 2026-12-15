#!/usr/bin/env python3
"""Summarize bounded GXM device logs without inferring GPU time from a fence."""
import argparse
import csv
import math
import re
import statistics
import sys
from pathlib import Path


def percentile(samples, p):
    return sorted(samples)[math.ceil(len(samples) * p) - 1]


def fields(line):
    return dict((key, int(value)) for key, value in re.findall(r"(\w+)=(-?\d+)", line))


def sections(path):
    text = path.read_text(encoding="utf-8", errors="replace")
    if "VITA FATAL" in text or not text.rstrip().endswith("VITA EXIT"):
        raise ValueError(f"{path}: incomplete or failed guest")
    parts = re.split(r"(?m)(?=^SEGMENT: )", text)
    if len(parts) == 1:
        return [text]
    for i, part in enumerate(parts[1:], 1):
        if not part.startswith(f"SEGMENT: id={i} ") or part.count(" frames complete, ") != 1:
            raise ValueError(f"{path}: incomplete segment {i}")
    # The process, clock setup and initial GXM context are shared.
    return [parts[0] + part for part in parts[1:]]


def summarize(path, require_clocks=False):
    results = sections(path)
    if len(results) != 1:
        raise ValueError(f"{path}: expected a single scene")
    return summarize_section(path, results[0], require_clocks)


def summarize_section(path, text, require_clocks=False):
    match = re.search(r"VITA: (\d+) frames complete, (\d+) presents, (\d+) snapshots", text)
    if not match or int(match[3]) < 30 or "native GXM ready 960x544" not in text:
        raise ValueError(f"{path}: no live native scene")
    rows = [fields(line) for line in text.splitlines() if line.startswith("DEVICE: interval_us=")]
    times = [r["interval_us"] / 1000 for r in rows]
    if not times or min(times) <= 0 or len(times) > int(match[2]):
        raise ValueError(f"{path}: invalid interval list")
    actual = re.findall(r"^CLOCKS: phase=(\w+) arm=(\d+) bus=(\d+) gpu=(\d+) xbar=(\d+)", text, re.M)
    if require_clocks and (actual != [(k, "444", "222", "222", "166") for k in ("startup", "active", "end")]
                           or "CLOCKS: set_rc=0,0,0,0" not in text):
        raise ValueError(f"{path}: unconfirmed clock profile {actual!r}")
    legacy = re.search(r"DEVICE: ARM=(\d+) GPU=(\d+) bus=(\d+)", text)
    name = re.search(r"VITA: starting map (\w+)", text)
    result = {
        "run": path.parent.name, "map": name[1] if name else "unknown",
        "arm_bus_gpu_xbar": "/".join(actual[-1][1:]) if actual else
            f"{legacy[1]}/{legacy[3]}/{legacy[2]}/?" if legacy else "?",
        "snapshots": int(match[3]), "n": len(times), "seconds": sum(times) / 1000,
        "fps": 1000 / statistics.mean(times), "mean_ms": statistics.mean(times),
        "p50_ms": statistics.median(times), "p95_ms": percentile(times, .95),
        "p99_ms": percentile(times, .99), "max_ms": max(times),
        "over35": sum(x > 35 for x in times), "over50": sum(x > 50 for x in times),
    }
    segment = re.search(r"^SEGMENT: id=(\d+) target=(30|60) walk=([01])$", text, re.M)
    if segment:
        result.update(segment=int(segment[1]), target=int(segment[2]), walk=int(segment[3]))
    for key in ("scene_us", "finish_us", "queue_us", "idle_us", "server_us", "front_us",
                "backend_us", "pcm_us", "pack_us", "draw_us", "scan_us", "submit_us", "ready_us"):
        if all(key in r for r in rows):
            result[key[:-3] + "_ms"] = statistics.mean(r[key] for r in rows) / 1000
    if any("ready_us" in r or "submit_us" in r for r in rows):
        if not all(0 < r.get("submit_us", 0) <= r.get("ready_us", 0) <= r.get("scan_us", 0) for r in rows):
            raise ValueError(f"{path}: incomplete or unordered display timestamps")
        # Includes previous work in flight and scheduler delays before the callback.
        tail = [r["ready_us"] - r["submit_us"] for r in rows]
        result.update(callback_tail_ms=statistics.mean(tail) / 1000,
                      p95_ready_ms=percentile([r["ready_us"] for r in rows], .95) / 1000)
    counts = [r["vb"] for r in rows if "vb" in r]
    if counts:
        if len(counts) != len(rows) or min(counts) <= 0:
            raise ValueError(f"{path}: incomplete scanout counters")
        result.update(vblank_fps=59.94 / statistics.mean(counts),
                      vb1=counts.count(1), vb2=counts.count(2),
                      vb3plus=sum(x > 2 for x in counts), vb_max=max(counts))
    return {k: round(v, 3) if isinstance(v, float) else v for k, v in result.items()}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--require-clocks", action="store_true")
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    data = [summarize_section(path, part, args.require_clocks)
            for path in args.logs for part in sections(path)]
    writer = csv.DictWriter(sys.stdout, list(dict.fromkeys(k for row in data for k in row)))
    writer.writeheader()
    writer.writerows(data)
