"""Measure only the private Xvfb display while the guest has active snapshots."""

import os
import struct
import sys
import zlib
from ctypes import CDLL, c_int, c_uint, c_ulong, c_void_p
from pathlib import Path
from subprocess import Popen, TimeoutExpired


x11 = CDLL("libX11.so.6")
x11.XOpenDisplay.restype = c_void_p
x11.XDefaultRootWindow.argtypes = [c_void_p]
x11.XDefaultRootWindow.restype = c_ulong
x11.XGetImage.argtypes = [c_void_p, c_ulong, c_int, c_int, c_uint, c_uint, c_ulong, c_int]
x11.XGetImage.restype = c_void_p
x11.XGetPixel.argtypes = [c_void_p, c_int, c_int]
x11.XGetPixel.restype = c_ulong
x11.XDestroyImage.argtypes = [c_void_p]
x11.XCloseDisplay.argtypes = [c_void_p]


def capture(display, root):
    """Optional private diagnostic, never part of a package or acceptance."""
    image = x11.XGetImage(display, root, 0, 0, 960, 544, 0xFFFFFF, 2)
    if not image:
        raise RuntimeError("Cannot capture Xvfb display")
    try:
        rows = bytearray()
        for y in range(544):
            rows.append(0)
            for x in range(960):
                rows.extend((x11.XGetPixel(image, x, y) & 0xFFFFFF).to_bytes(3, "big"))
    finally:
        x11.XDestroyImage(image)

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    header = struct.pack(">2I5B", 960, 544, 8, 2, 0, 0, 0)
    Path("display.png").write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                                    + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def sample(display, root):
    # Crop out window edges. Only report quantized color counts, never image data.
    image = x11.XGetImage(display, root, 160, 96, 640, 352, 0xFFFFFF, 2)
    if not image:
        raise RuntimeError("Cannot read Xvfb framebuffer")
    try:
        pixels = tuple(x11.XGetPixel(image, x, y) & 0xF0F0F0
                       for y in range(0, 352, 8) for x in range(0, 640, 8))
        return len(set(pixels)), hash(pixels)
    finally:
        x11.XDestroyImage(image)


def main():
    log = Path(sys.argv[1])
    display = x11.XOpenDisplay(None)
    if not display:
        raise RuntimeError("Xvfb display unavailable")
    root = x11.XDefaultRootWindow(display)
    previous = 0
    capture_at = int(os.getenv("CAPTURE_AT", "0"))
    capture_selector = os.getenv("BOOT_MAP", "").startswith("leveltest_")
    capture_main = capture_selector
    frames = set()
    timed = os.getenv("BOOT_TRIAL", "").startswith(("trace-", "tour-"))
    try:
        with Popen(sys.argv[2:]) as guest:
            while True:
                try:
                    result = guest.wait(timeout=0.12)
                    if len(frames) >= 2:
                        print("PASS: varied host frames")
                    return result
                except TimeoutExpired:
                    if not log.is_file():
                        continue
                    data = log.read_bytes()
                    if capture_main and b"VITA: first Com_Frame returned" in data:
                        capture(display, root)
                        Path("display.png").rename("main.png")
                        capture_main = False
                    if capture_selector and b"VITA: selector ready " in data:
                        capture(display, root)
                        Path("display.png").rename("selector.png")
                        capture_selector = False
                    n = data.count(b"VITA: active snapshot ")
                    if (n >= 4 and n != previous) or (timed and n and len(frames) < 2):
                        previous = n
                        colors, digest = sample(display, root)
                        if colors >= 8:
                            frames.add(digest)
                            if capture_at and n >= capture_at:
                                capture(display, root)
                                capture_at = 0
                        print(f"Xvfb: snapshot={n} colors={colors}", flush=True)
    finally:
        x11.XCloseDisplay(display)


if __name__ == "__main__":
    sys.exit(main())
