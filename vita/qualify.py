#!/usr/bin/env python3
"""Audit live GXM tours. Keep opening, movement, and display timing separate."""
import argparse
import csv
import json
import math
import re
import sys
import zipfile
from collections import Counter
from pathlib import Path

import measure


HZ = 59.94


def single(text, prefix):
    rows = [line for line in text.splitlines() if line.startswith(prefix)]
    if len(rows) != 1:
        raise ValueError(f"expected a single {prefix} record")
    return measure.fields(rows[0])


def cadence(counts, target):
    """Derive statistics from scanout intervals, never from rolling FPS."""
    if target not in (30, 60) or not counts or min(counts) <= 0:
        raise ValueError("invalid display series")
    period = 60 // target
    total = sum(counts)
    run = longest = 0
    for vb in counts:
        run = run + 1 if vb > period else 0
        longest = max(longest, run)
    return dict(n=len(counts), vblanks=total, fps=round(len(counts) * HZ / total, 4),
                early=sum(v < period for v in counts), on_time=counts.count(period),
                late=sum(v > period for v in counts), max_late_run=longest,
                over_2vb=sum(v > 2 for v in counts),
                p99_vb=measure.percentile(counts, .99), max_vb=max(counts))


def scene(path, text):
    base = measure.summarize_section(path, text, require_clocks=True)
    if not base.get("walk") or base["map"] == "unknown" or base["seconds"] < 19:
        raise ValueError(f"{path}: missing or incomplete input window")
    target = base["target"]
    opening = single(text, "OPENING: ")
    window = single(text, "WINDOW: ")
    late = [measure.fields(line)["vb"] for line in text.splitlines() if line.startswith("ENTRY: ")]
    period = 60 // target
    if (opening["frames"] != opening["intervals"] + 1 or opening["intervals"] < 1 or
            len(late) != opening["late"] or any(v <= period for v in late) or
            opening["late"] > opening["intervals"] or
            opening["cut"] > opening["intervals"] or
            not 1 <= opening["longest"] <= opening["vblanks"] or
            (max(late) != opening["longest"] if late else opening["longest"] > period) or
            not opening["intervals"] - len(late) <= opening["vblanks"] - sum(late)
            <= (opening["intervals"] - len(late)) * period):
        raise ValueError(f"{path}: inconsistent opening counters on {base['map']}")
    counts = [measure.fields(line)["vb"] for line in text.splitlines()
              if line.startswith("DEVICE: interval_us=")]
    if (len(counts) != window["samples"] or base["snapshots"] < 100 or
            any(window[k] > len(counts) for k in ("dead", "cut", "switched"))):
        raise ValueError(f"{path}: incomplete window on {base['map']}")
    samples = []
    for match in re.finditer(r"^MOTION: ms=(\d+) pos=([-0-9.,]+) view=\S+ health=(-?\d+)", text, re.M):
        if int(match[1]) >= window["start_ms"]:
            xyz = tuple(map(float, match[2].split(",")))
            if len(xyz) != 3 or not all(map(math.isfinite, xyz)):
                raise ValueError(f"{path}: invalid position")
            samples.append((int(match[1]), xyz, int(match[3])))
    if len(samples) < 18 or any(b[0] <= a[0] for a, b in zip(samples, samples[1:])):
        raise ValueError(f"{path}: missing input samples on {base['map']}")
    distance = sum(math.dist(a[1], b[1]) for a, b in zip(samples, samples[1:]))
    row = dict(run=path.parent.name, segment=base["segment"], map=base["map"], target=target,
               input="fight" if "INPUT: fight" in text else "walk", **cadence(counts, target),
               start_ms=window["start_ms"], cut=window["cut"], dead=window["dead"],
               switched=window["switched"], min_health=min(s[2] for s in samples),
               sampled_distance=round(distance, 1), snapshots=base["snapshots"],
               arm_bus_gpu_xbar=base["arm_bus_gpu_xbar"],
               **{"opening_" + k: v for k, v in opening.items()})
    return row, counts


def audit(paths, pack=None):
    rows = []
    for path in paths:
        for text in measure.sections(path):
            rows.append(scene(path, text))
    if pack:
        with zipfile.ZipFile(pack) as assets:
            names = {Path(p).stem for p in assets.namelist()
                     if re.fullmatch(r"maps/[a-z0-9_]+\.bsp", p)}
        if not names:
            raise ValueError("no level names in the supplied pack")
        for target in (30, 60):
            seen = Counter(r["map"] for r, _ in rows if r["target"] == target)
            if seen != Counter(names):
                raise ValueError(f"coverage at {target} differs from one scene per level: "
                                 f"missing={sorted(names - seen.keys())}, "
                                 f"extra={sorted((seen - Counter(names)).elements())}")
    return rows


def write_csv(rows, stream):
    output = csv.DictWriter(stream, list(rows[0][0]), lineterminator="\n")
    output.writeheader()
    output.writerows(r for r, vb in rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pack", type=Path, help="require one 30 and one 60 run per BSP in pak0.pk3")
    parser.add_argument("--samples", type=Path, help="write the underlying display intervals as JSON")
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    try:
        results = audit(args.logs, args.pack)
        if args.samples:
            with args.samples.open("x", encoding="utf-8") as stream:
                json.dump([dict(r, intervals=vb) for r, vb in results], stream, separators=(",", ":"))
        write_csv(results, sys.stdout)
    except (OSError, KeyError, ValueError, zipfile.BadZipFile) as error:
        parser.error(str(error))
