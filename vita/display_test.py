"""Measure only the private Xvfb display while the guest has active snapshots."""

import sys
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
    frames = set()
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
                    n = log.read_bytes().count(b"VITA: active snapshot ")
                    if n >= 4 and n != previous:
                        previous = n
                        colors, digest = sample(display, root)
                        if colors >= 8:
                            frames.add(digest)
                        print(f"Xvfb: snapshot={n} colors={colors}", flush=True)
    finally:
        x11.XCloseDisplay(display)


if __name__ == "__main__":
    sys.exit(main())
