#!/usr/bin/env python3
"""Measures when a document is on the screen, on Linux, from the X display.

    bash tests/usage/run-linux.sh python3 tests/perf/on_screen.py \
        --before BUILD --after BUILD [--rounds 12]

The `rendered` timing line is written when every page is in place, before the
frame that draws them, so it is not when a person sees the text. This reads
the pixels of the display instead, about every 10 ms, from the launch on.
Nothing in it asks the app.

    first text   half of the final picture's dark pixels are there
    settled      after this the picture does not change

Every round starts the 3-page and the 300-page report once per build, and the
build before a second time, which gives the noise. The order turns and flips.
"""

from __future__ import annotations

import argparse
import ctypes
import os
import re
import statistics
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tests" / "usage"), str(ROOT / "tests" / "perf")]

import make_report  # noqa: E402
from leandoc_driver import Build  # noqa: E402

DARK = bytes(1 if value < 160 else 0 for value in range(256))


class XImage(ctypes.Structure):
    _fields_ = [("width", ctypes.c_int), ("height", ctypes.c_int), ("xoffset", ctypes.c_int),
                ("format", ctypes.c_int), ("data", ctypes.c_void_p), ("byte_order", ctypes.c_int),
                ("bitmap_unit", ctypes.c_int), ("bitmap_bit_order", ctypes.c_int), ("bitmap_pad", ctypes.c_int),
                ("depth", ctypes.c_int), ("bytes_per_line", ctypes.c_int), ("bits_per_pixel", ctypes.c_int)]


class Screen:
    """The part of the display where the first page's text is, in green."""

    def __init__(self, x, y, width, height):
        self.x11 = ctypes.CDLL("libX11.so.6")
        self.x11.XOpenDisplay.restype = ctypes.c_void_p
        self.x11.XDefaultRootWindow.restype = ctypes.c_ulong
        self.x11.XDefaultRootWindow.argtypes = [ctypes.c_void_p]
        self.x11.XGetImage.restype = ctypes.POINTER(XImage)
        self.x11.XGetImage.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
                                       ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_int]
        self.x11.XDestroyImage.argtypes = [ctypes.POINTER(XImage)]
        self.display = self.x11.XOpenDisplay(None)
        self.root = self.x11.XDefaultRootWindow(self.display)
        self.part = (x, y, width, height)

    def look(self):
        image = self.x11.XGetImage(self.display, self.root, *self.part, 0xFFFFFFFF, 2)
        size = image.contents.bytes_per_line * image.contents.height
        shade = ctypes.string_at(image.contents.data, size)[1::4]
        self.x11.XDestroyImage(image)
        return shade


def order(names, turn):
    """The builds in round `turn` (from 0): turned every second round, flipped every other."""
    shift = turn // 2 % len(names)
    turned = names[shift:] + names[:shift]
    return turned[::-1] if turn % 2 else turned


def read(captures):
    """(first text, settled) from [(ms, shades)]."""
    final = captures[-1][1]
    text = int.from_bytes(final.translate(DARK), "big")
    if text.bit_count() < 300:
        raise ValueError("the last picture has no text")
    first = settled = None
    for at, shade in captures:
        ink = int.from_bytes(shade.translate(DARK), "big")
        if first is None and (ink & text).bit_count() * 2 >= text.bit_count() and ink.bit_count() <= 2 * text.bit_count():
            first = at
        if shade != final:
            settled = None
        elif settled is None:
            settled = at
    return first, settled


def launch(build, document, screen, seconds):
    with tempfile.TemporaryDirectory() as data:
        env = {**os.environ, "LEANDOC_TEST_DATA_DIR": data, "LEANDOC_ASSETS_DIR": str(build.assets)}
        started = time.monotonic()
        process = subprocess.Popen([str(build.binary), "--trace-timing", "--", str(document)],
                                   stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, env=env)
        rendered = []

        def listen():
            for line in process.stdout:
                if re.match(r"LEANDOC_TIMING rendered ", line):
                    rendered.append((time.monotonic() - started) * 1000)

        reader = threading.Thread(target=listen, daemon=True)
        reader.start()
        captures = []
        try:
            while time.monotonic() - started < seconds:
                at = (time.monotonic() - started) * 1000
                shade = screen.look()
                if not captures or captures[-1][1] != shade:
                    captures.append((at, shade))
                time.sleep(0.008)
        finally:
            process.terminate()
            process.wait(20)
        first, settled = read(captures)
        return {"first text": first, "settled": settled, "rendered": rendered[0]}, captures


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--before", required=True, type=Path)
    parser.add_argument("--after", required=True, type=Path)
    parser.add_argument("--rounds", type=int, default=12)
    parser.add_argument("--part", type=int, nargs=4, default=(500, 150, 500, 500))
    parser.add_argument("--pictures", type=Path)
    args = parser.parse_args()
    before, after = Build.find(args.before.resolve()), Build.find(args.after.resolve())
    builds = {"before": before, "after": after, "before again": before}
    screen = Screen(*args.part)
    rows = {}
    with tempfile.TemporaryDirectory() as folder:
        made = make_report.make_all(Path(folder))
        documents = {"3-page report": (made["report-3"], 4), "300-page report": (made["report-300"], 6)}
        for turn in range(args.rounds):
            for name in order(list(builds), turn):
                for document, (path, seconds) in documents.items():
                    row, captures = launch(builds[name], path, screen, seconds)
                    print(f"round {turn + 1} {document} {name}: { {k: round(v) for k, v in row.items()} }", file=sys.stderr, flush=True)
                    if args.pictures and turn == 0:
                        args.pictures.mkdir(parents=True, exist_ok=True)
                        for at, shade in captures:
                            Path(args.pictures, f"{document}-{name.replace(' ', '-')}-{at:05.0f}.pgm").write_bytes(
                                b"P5 %d %d 255\n" % tuple(args.part[2:]) + shade)
                    for measure, value in row.items():
                        rows.setdefault((document, measure), {}).setdefault(name, []).append(value)
    print("| On the screen, Linux | Before | After | Change | Before again | Noise |")
    print("| --- | ---: | ---: | ---: | ---: | ---: |")
    for (document, measure), found in rows.items():
        middle = {name: statistics.median(found[name]) for name in builds}
        cells = {name: f"{middle[name]:.0f} ms ({min(found[name]):.0f} to {max(found[name]):.0f})" for name in builds}
        print(f"| {document}, {measure} | {cells['before']} | {cells['after']} | "
              f"{(middle['after'] / middle['before'] - 1) * 100:+.1f}% | {cells['before again']} | "
              f"{(middle['before again'] / middle['before'] - 1) * 100:+.1f}% |")


if __name__ == "__main__":
    main()
