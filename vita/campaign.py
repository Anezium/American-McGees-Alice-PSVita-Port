#!/usr/bin/env python3
"""Cold-start each retail BSP in a private Vita3K profile, without touching saves."""
import argparse
import csv
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import zipfile
from concurrent.futures import ThreadPoolExecutor


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--jobs", type=int, default=1, choices=range(1, 5))
    parser.add_argument("--out", type=Path, required=True, help="a new private working directory")
    parser.add_argument("--vpk", type=Path, default=Path(__file__).parent / "build/gxm.vpk")
    parser.add_argument("maps", nargs="*", help="subset of BSP basenames (default: all)")
    args = parser.parse_args()
    with zipfile.ZipFile(Path(os.environ["ALICE_BASE"]) / "pak0.pk3") as assets:
        names = sorted({Path(n).stem for n in assets.namelist()
                        if re.fullmatch(r"maps/[a-z0-9_]+\.bsp", n)})
    if not names or set(args.maps) - set(names) or len(set(args.maps)) != len(args.maps):
        parser.error("expected unique map names from pak0.pk3")
    maps = args.maps or names
    work = args.out.resolve()
    work.mkdir(parents=True, exist_ok=False)
    vpk = work / "gxm.vpk"
    shutil.copyfile(args.vpk, vpk)
    digest = hashlib.sha256(vpk.read_bytes()).hexdigest()
    (work / "sha256.txt").write_text(f"{digest}  gxm.vpk\n", encoding="ascii")
    script = Path(__file__).resolve().with_name("smoke.sh")

    def run(name):
        env = dict(os.environ, BUILD=str(work), BOOT_MAP=name)
        env.setdefault("BOOT_TIMEOUT", "210")
        env.setdefault("LP_NUM_THREADS", "4")
        env.setdefault("CAPTURE_AT", "40")
        out = work / (name + ".log")
        with out.open("wb") as stream:
            proc = subprocess.run(["bash", str(script), "gxm"], env=env, stdout=stream,
                                  stderr=subprocess.STDOUT, check=False)
        log = out.read_text(encoding="utf-8", errors="replace")
        folder = re.search(r"^Isolated run: (.+)$", log, re.M)
        counts = re.search(r"VITA: (\d+) frames complete, (\d+) presents, (\d+) snapshots", log)
        ok = proc.returncode == 0 and counts and "PASS: gxm init" in log
        row = [name, "PASS" if ok else "FAIL", *(counts.groups() if counts else [""] * 3),
               Path(folder[1]).name if folder else ""]
        print(*row, flush=True)
        return row

    # Only the first invocation populates the shared, read-only archive cache.
    results = [run(maps[0])]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        results.extend(pool.map(run, maps[1:]))
    with (work / "maps.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(["map", "result", "frames", "presents", "snapshots", "profile"])
        writer.writerows(results)
    return int(any(row[1] != "PASS" for row in results))


if __name__ == "__main__":
    raise SystemExit(main())
