#!/usr/bin/env python3
"""Package vita/ui/ into a deterministic Quake3/FAKK2 pak9_vita_ui.pk3 archive.

Because FS_AddGameDirectory() pushes pak*.pk3 in alphabetical order onto the head
of fs_searchpaths AFTER the loose base/ directory, placing pak9_vita_ui.pk3 in
ux0:data/alice-decomp/base/ cleanly overrides both pak0..pak5_mod.pk3 and the
vanilla loose INT/*.urc files without modifying owner PC assets.
"""
import argparse
import pathlib
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent
INCLUDE_DIRS = ("INT", "scripts", "ui")


def pack(out_path: pathlib.Path) -> list[str]:
    entries: list[tuple[str, pathlib.Path]] = []
    for sub in INCLUDE_DIRS:
        base = ROOT / sub
        if not base.exists():
            continue
        for p in sorted(base.rglob("*")):
            if p.is_file():
                arcname = p.relative_to(ROOT).as_posix()
                entries.append((arcname, p))

    out_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for arcname, src in entries:
            zi = zipfile.ZipInfo(arcname, date_time=(2026, 1, 1, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            z.writestr(zi, src.read_bytes())
    return [a for a, _ in entries]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "-o",
        "--output",
        type=pathlib.Path,
        default=ROOT / "pak9_vita_ui.pk3",
        help="Output .pk3 path (default: vita/ui/pak9_vita_ui.pk3)",
    )
    args = parser.parse_args()
    archived = pack(args.output)
    print(f"Packed {len(archived)} files into {args.output} ({args.output.stat().st_size:,} bytes)")
    for name in archived:
        print(f"  {name}")


if __name__ == "__main__":
    main()
