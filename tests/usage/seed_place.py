#!/usr/bin/env python3
"""Writes a places file with one saved place, for hosts a test cannot scroll.

    python3 tests/usage/seed_place.py places.txt report.docx [--edited]

The keys are built as src/core/Places.h and DocCore.cpp (ContentKey) say.
With --edited the content key is another file's, so only the path matches.
"""
import sys
import zipfile
from pathlib import Path


def fnv1a(data: bytes) -> str:
    value = 14695981039346656037
    for byte in data:
        value = (value ^ byte) * 1099511628211 % 2**64
    return f"{value:016x}"


store, document = Path(sys.argv[1]), Path(sys.argv[2])
with zipfile.ZipFile(document) as archive:
    listing = "".join(f"{entry.filename}\n{entry.file_size} {entry.CRC}\n" for entry in archive.infolist())
content = fnv1a(listing.encode() + (b"edited" if "--edited" in sys.argv else b""))
store.write_text(f"{content}\t{fnv1a(str(document).encode())}\tv1;1;0;00000000\t1\n")
