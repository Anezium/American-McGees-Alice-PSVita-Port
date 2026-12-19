"""Offline release and transactional installer tests. No Vita or SDK required."""
import hashlib
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib

ASSET = "AmericanMcGeesAlice.vpk"
SUMS = "SHA256SUMS.txt"
URL = "https://github.com/Anezium/American-McGees-Alice-PSVita-Port/releases/download/"
SELF = "eboot.bin"
SFO = "sce_sys/param.sfo"
UI = "base/pak9_vita_ui.pk3"
LIVE = "sce_sys/livearea/contents/"


def metadata(version, title="ALICE1001", attribute=12):
    keys, values, fields = bytearray(), bytearray(), bytearray()
    for name, value in [("APP_VER", version), ("TITLE_ID", title), ("ATTRIBUTE2", attribute)]:
        string = isinstance(value, str)
        raw = value.encode() + b"\0" if string else struct.pack("<I", value)
        capacity = (len(raw) + 3) & ~3
        fields.extend(struct.pack("<HHIII", len(keys), 0x204 if string else 0x404,
                                  len(raw), capacity, len(values)))
        keys.extend(name.encode() + b"\0")
        values.extend(raw.ljust(capacity, b"\0"))
    keys.extend(b"\0" * (-len(keys) % 4))
    return struct.pack("<4sIIII", b"\0PSF", 0x101, 68, 68+len(keys), 3) + fields + keys + values


def archive(files, link=None):
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as out:
        for i, (name, body) in enumerate(files.items()):
            info = zipfile.ZipInfo(name)
            info.external_attr = (0o120777 if link == name else 0o100644) << 16
            out.writestr(info, body, zipfile.ZIP_DEFLATED if i % 2 else zipfile.ZIP_STORED)
    return data.getvalue()


def png(w, h, shade):
    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress((b"\0" + shade*w)*h)) + chunk(b"IEND", b""))


def package(version):
    shade = version[-1:].encode()
    ui = {lang + "/controls2.urc": 'menu "controls" 640 480 NONE 0.5\nend.\n// ' + version
          for lang in ("INT", "DEU", "ESN", "FRA")}
    ui["scripts/vita_ui.shader"] = "ui/test { }"
    xml = (Path(__file__).parent / LIVE / "template.xml").read_bytes()
    return {SFO: metadata(version), SELF: b"SCE\0" + version.encode()*10000,
            UI: archive(ui), "COPYING.txt": version.encode(), "sce_sys/icon0.png": png(128, 128, shade),
            LIVE+"bg.png": png(840, 500, shade), LIVE+"startup.png": png(350, 166, shade),
            LIVE+"template.xml": xml + b"<!-- " + version.encode() + b" -->"}


def inventory(root):
    return {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob("*") if p.is_file()}


def exercise(test, root):
    old, new = package("02.00"), package("02.01")
    app, data = root/"app/ALICE1001", root/"data/Alice1"
    old_vpk, candidate = root/"02.00.vpk", root/ASSET
    old_vpk.write_bytes(archive(old))
    with zipfile.ZipFile(old_vpk) as z:
        z.extractall(app)
    extras = {"sce_sys/package/head.bin": b"credentials", "other.bin": b"unchanged"}
    for name, payload in extras.items():
        (app/name).parent.mkdir(exist_ok=True, parents=True)
        (app/name).write_bytes(payload)
    sentinels = {s: s.encode() for s in ("base/config.cfg", "base/pak0.pk3", "save/slot", "private/file")}
    for name, payload in sentinels.items():
        (data/name).parent.mkdir(exist_ok=True, parents=True)
        (data/name).write_bytes(payload)
    candidate.write_bytes(archive(new))

    def row(tag="v2.0.1", **changes):
        asset = dict(name=ASSET, size=candidate.stat().st_size, state="uploaded",
                     digest="sha256:" + hashlib.sha256(candidate.read_bytes()).hexdigest(),
                     browser_download_url=URL + tag + "/" + ASSET)
        asset.update(changes)
        return dict(tag_name=tag, draft=False, prerelease=False, assets=[asset])

    checks = 0

    def run(mode, feed=None, expected=201, fail=0):
        nonlocal checks
        if feed is None:
            feed = [row()]
        if not isinstance(feed, bytes):
            feed = json.dumps(feed).encode()
        (root/"feed").write_bytes(feed)
        result = subprocess.run([test, mode, str(expected), str(fail)], cwd=root,
                                stdout=subprocess.PIPE, check=True)
        if mode != "recover":
            assert inventory(app) == (new if mode == "success" else old) | extras, (mode, fail)
            assert inventory(data) == sentinels
            for scratch in ("updater_tmp", "updater_bak"):
                if mode != scratch:
                    assert not (data/scratch).exists()
        assert not (root/"evil").exists()
        checks += 1
        return result.stdout.decode("utf-8")

    higher = dict(row("v2.1-beta"), prerelease=True, body="## News\n- Fixes 🐇\n- Mises à jour")
    assert run("feed", [row("v2.0"), higher, dict(row("v9.1"), draft=True), row()], 210) == (
        "Fixes 🐇\nMises à jour")
    raw = json.dumps([dict(row(), body="é"*90 + "🌍"*18)], ensure_ascii=False).encode()
    assert len(run("feed", raw).encode()) == 192
    for bad in [raw[:-2], raw.replace("é".encode(), b"\xc3"), b"[]" + b" " * 524288,
                b"[] trailing", b"["*40 + b"]"*40, [row("v2.0")], [row("v1.9")],
                [dict(row(), draft=True)], [dict(row(), assets=[])], [row(name="other.vpk")],
                [row(digest=None)], [row(digest="sha256:"+"g"*64)], [row(size=33 << 20)],
                [row(size=-1)], [row(state="new")], [row(browser_download_url="https://github.com/x")],
                [dict(row(), assets=row()["assets"]*2)]]:
        run("feed", bad, 0)
    run("hash", [row(digest="sha256:"+"0"*64)])
    run("offline")
    run("busy")
    for scratch in ("updater_tmp", "updater_bak"):
        folder = data/scratch
        folder.mkdir()
        (folder/"existing").write_bytes(b"keep")
        sentinels[scratch+"/existing"] = b"keep"
        run(scratch)
        del sentinels[scratch+"/existing"]
        (folder/"existing").unlink()
        folder.rmdir()
    run("invalid", [row(size=candidate.stat().st_size-1)])
    run("invalid", [row(size=candidate.stat().st_size+1)])
    raw_zip = candidate.read_bytes()
    # Corrupted stored payload with a valid outer SHA but an invalid ZIP CRC.
    candidate.write_bytes(raw_zip.replace(b"ALICE1001", b"ALICE1002", 1))
    run("invalid")
    # Both local and central sizes must respect the uncompressed limit.
    inflated = bytearray(raw_zip)
    struct.pack_into("<I", inflated, 22, (64 << 20) + 1)
    struct.pack_into("<I", inflated, raw_zip.index(b"PK\1\2")+24, (64 << 20) + 1)
    candidate.write_bytes(inflated)
    run("invalid")
    candidate.write_bytes(raw_zip[:-1])
    run("invalid")
    for patch in [{"../evil": b"x"}, {"/evil": b"x"}, {"base/config.cfg": b"x"},
                  {SFO: metadata("02.01", "BADID0001")}, {SFO: metadata("02.01", attribute=1)},
                  {SFO: metadata("02.00")}, {SFO: b"\0PSF"},
                  {SELF: b"bad"}, {SELF: old[SELF]}, {UI: b"PK\x03\x04"},
                  {LIVE+"bg.png": b"bad"}, {LIVE+"template.xml": b"<livearea/>"}]:
        candidate.write_bytes(archive(new | patch))
        run("invalid")
    candidate.write_bytes(archive({k: v for k, v in new.items() if k != SELF}))
    run("invalid")
    for path in ("../evil", "/evil", "ux0:data/Alice1/config.cfg", "base\\evil"):
        candidate.write_bytes(archive({path if k == SELF else k: v for k, v in new.items()}))
        run("invalid")
    candidate.write_bytes(archive(new, link=SELF))
    run("invalid")
    candidate.write_bytes(archive(new).replace(b"eboot.bin", b"../xx.bin", 1))
    run("invalid")
    candidate.write_bytes(archive(new))
    for fail in range(1, 17):
        run("rollback", fail=fail)
    run("flush")
    run("corrupt")
    fallback = row(digest=None)
    fallback["assets"].append(dict(name=SUMS, browser_download_url=URL+"v2.0.1/"+SUMS))
    (root/SUMS).write_text(hashlib.sha256(candidate.read_bytes()).hexdigest()+" *"+ASSET+"\n",
                           encoding="utf-8")
    run("success", [fallback])
    for name, payload in old.items():
        (app/name).write_bytes(payload)
    # Verify real pack_vita_ui.py output (including bundled vita_bundled/pak5_italiano.pk3)
    # passes the strict 8-file / <=128-member auto-updater transaction from 02.00 -> 02.01.
    real_ui = root/"pak9_vita_ui.pk3"
    subprocess.run([sys.executable, str(Path(__file__).parent / "ui" / "pack_vita_ui.py"), "-o", str(real_ui)],
                   stdout=subprocess.PIPE, check=True)
    ita_root = Path(__file__).parent / "loc" / "pak5_italiano"
    expected_tlks = [
        line.strip().lower()
        for line in (ita_root / "manifest.txt").read_text(encoding="ascii").splitlines()
        if line.strip()
    ]
    assert len(expected_tlks) == 43
    with zipfile.ZipFile(real_ui) as zui:
        assert "vita_bundled/pak5_italiano.pk3" in zui.namelist()
        assert len(zui.namelist()) <= 128
        outer_info = zui.getinfo("vita_bundled/pak5_italiano.pk3")
        assert outer_info.compress_type == zipfile.ZIP_STORED
        assert outer_info.create_system == 3
        with zipfile.ZipFile(io.BytesIO(zui.read("vita_bundled/pak5_italiano.pk3"))) as zita:
            assert zita.namelist() == [f"dialog/{n}" for n in expected_tlks]
            assert zita.testzip() is None
            for n in expected_tlks:
                info = zita.getinfo(f"dialog/{n}")
                assert info.compress_type == zipfile.ZIP_DEFLATED
                assert info.create_system == 3
                assert zita.read(f"dialog/{n}") == (ita_root / "dialog" / n).read_bytes()
    real_ui_new = new | {UI: real_ui.read_bytes()}
    new_saved = new
    new = real_ui_new
    candidate.write_bytes(archive(real_ui_new))
    run("success")
    new = new_saved
    candidate.write_bytes(archive(new))
    for name, payload in old.items():
        (app/name).write_bytes(payload)
    run("recover", fail=16)
    assert (data/"updater_bak/7").read_bytes() == old[SELF]
    print(f"PASS: {checks} offline checks including all 16 rename failures, readback, recovery and 02.00 → 02.01")


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve()
    subprocess.run([executable], check=True)
    with tempfile.TemporaryDirectory() as work:
        exercise(executable, Path(work))
