#!/usr/bin/env python3
"""Writes sce_sys/param.sfo."""
import struct

E = {  # key: (value, max length)
    "APP_TYPE": (1, 4), "APP_VER": ("01.00", 8), "ATTRIBUTE": (0, 4),
    "CATEGORY": ("gd", 4),
    "CONTENT_ID": ("IV0000-APFS00001_00-APFSHEN000000000", 48),
    "TITLE": ("APFS_HEN", 128), "TITLE_ID": ("APFS00001", 12),
    "VERSION": ("01.00", 8),
}
keys, data, index = b"", b"", b""
for k in sorted(E):
    v, size = E[k]
    if isinstance(v, int):
        fmt, raw = 0x0404, struct.pack("<I", v)
    else:
        fmt, raw = 0x0204, v.encode() + b"\0"
    index += struct.pack("<HHIII", len(keys), fmt, len(raw), size, len(data))
    keys += k.encode() + b"\0"
    data += raw.ljust(size, b"\0")
keys += b"\0" * (-len(keys) % 4)
key_off = 20 + len(index)
head = struct.pack("<4sIIII", b"\0PSF", 0x101, key_off, key_off + len(keys), len(E))
with open("sce_sys/param.sfo", "wb") as f:
    f.write(head + index + keys + data)
