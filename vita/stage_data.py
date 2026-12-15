#!/usr/bin/env python3
"""Prepare private game data from the owner's PC base directory."""

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import sys
import tempfile


PACKS = (
    "pak0.pk3", "pak1_large.pk3", "pak2.pk3", "pak3.pk3",
    "pak4_english.pk3", "pak5_mod.pk3",
)
LOOSE = (
    "bind_pc.scr", "controls_pc_int.urc", "default_pc.cfg",
    "border1_left.tga", "controls_pc.tga", "highlight.tga", "loadbg.tga",
    "notification_dialog.tga", "quitbg.tga", "title_bg.tga",
    *(f"Zone{i}.tga" for i in range(9)),
    "INT/audio_video.tga", "INT/controls2.urc", "INT/credits2.urc",
    "INT/legalplate.tga", "INT/loadsave2.urc", "INT/main2.urc",
    "INT/newgame2.urc", "INT/quit2.urc", "INT/title.urc",
)


def digest(path):
    sha = hashlib.sha256()
    with path.open("rb") as stream:
        for data in iter(lambda: stream.read(1024 * 1024), b""):
            sha.update(data)
    return sha.hexdigest()


def find(base, relative):
    """Keep canonical target case even on a case-sensitive host."""
    for part in relative.split("/"):
        matches = [p for p in base.iterdir() if p.name.casefold() == part.casefold()]
        if len(matches) != 1:
            raise ValueError(f"Missing or ambiguous source file: {relative}")
        base = matches[0]
        if base.is_symlink() or getattr(base, "is_junction", lambda: False)():
            raise ValueError(f"Refusing a linked input: {base}")
    if not base.is_file() or not base.stat().st_size:
        raise ValueError(f"Expected a non-empty file: {base}")
    return base


def stage(base, out, reuse_packs=False):
    """Commit a complete new folder without opening the owner's saves for writing."""
    if os.path.lexists(out):
        raise FileExistsError(f"Choose a new output directory: {out}")
    base = base.resolve(strict=True)
    if base in out.resolve().parents:
        raise ValueError("Choose an output outside the PC installation")
    files = {name: find(base, name) for name in LOOSE + (() if reuse_packs else PACKS)}
    out.parent.mkdir(parents=True, exist_ok=True)
    hashes = {}
    with tempfile.TemporaryDirectory(dir=out.parent, prefix=".alice-stage-") as tmp:
        data = Path(tmp) / "base"
        (data / "INT").mkdir(parents=True)
        for name, src in files.items():
            dst = data / name
            shutil.copyfile(src, dst)
            hashes[name] = digest(dst)
            if digest(src) != hashes[name]:
                raise OSError(f"Copy mismatch: {name}")
        # Exclusive mkdir also rejects a concurrent run or a dangling link.
        out.mkdir()
        try:
            data.rename(out / "base")
        except OSError:
            out.rmdir()
            raise
    return hashes


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path, help="PC base directory with English UI files")
    parser.add_argument("output", type=Path, help="New folder to copy to ux0:data/alice-decomp")
    parser.add_argument("--reuse-packs", action="store_true",
                        help="Omit the six archives already present under ux0:data/alice/base")
    args = parser.parse_args()
    try:
        checksums = stage(args.base, args.output, args.reuse_packs)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    for relative, sha in sorted(checksums.items()):
        print(f"{sha}  base/{relative}")
    print(f"Verified {len(checksums)} files. Keep this data private.", file=sys.stderr)
