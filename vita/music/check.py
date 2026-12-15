#!/usr/bin/env python3
"""Verify the resampler on the user's own music and movie tracks."""
import os
from pathlib import Path
import subprocess
import tempfile
import zipfile


def main():
    here = Path(__file__).resolve().parent
    with tempfile.TemporaryDirectory() as temp:
        check = Path(temp) / "check"
        subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Wextra", "decode.c",
                        "check.c", "-o", check, "-lm"], check=True, cwd=here)
        total = 0
        for archive in ("pak2.pk3", "pak3.pk3"):
            with zipfile.ZipFile(Path(os.environ["ALICE_BASE"]) / archive) as pak:
                for name in sorted(pak.namelist()):
                    if name.lower().endswith(".mp3"):
                        result = subprocess.run([check], input=pak.read(name), stdout=subprocess.PIPE,
                                                check=True, timeout=60)
                        print(name, result.stdout.decode().strip(), flush=True)
                        total += 1
        if not total:
            raise SystemExit("No MP3 files found")
        print(f"PASS: {total} tracks, deterministic 48 kHz stereo output")


if __name__ == "__main__":
    main()
