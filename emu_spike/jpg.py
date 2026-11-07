"""Minimal JPEG -> RGB decode helper used by the ijl10 handlers.

HYPOTHESIS(tooling): the spike decodes JPEGs with the macOS `sips` tool
(converting to BMP once, cached by content hash) instead of shipping a
JPEG decoder.  This keeps the emulator free of third-party packages; the
decoded pixels are what IJL would have produced.
"""

import hashlib
import os
import struct
import subprocess


def _parse_bmp(data):
    if data[:2] != b"BM":
        raise ValueError("not a BMP")
    off = struct.unpack_from("<I", data, 10)[0]
    hdr_size, w, h, planes, bpp = struct.unpack_from("<IiiHH", data, 14)
    if bpp not in (24, 32):
        raise ValueError("unsupported BMP depth %d" % bpp)
    topdown = h < 0
    h = abs(h)
    stride = ((w * bpp + 31) // 32) * 4
    out = bytearray(w * h * 3)
    for y in range(h):
        row = off + (y if topdown else (h - 1 - y)) * stride
        for x in range(w):
            p = row + x * (bpp // 8)
            b, g, r = data[p], data[p + 1], data[p + 2]
            q = (y * w + x) * 3
            out[q] = r
            out[q + 1] = g
            out[q + 2] = b
    return w, h, bytes(out)


def decode_bytes(data, cache_dir):
    key = hashlib.sha1(data).hexdigest()
    bmp = os.path.join(cache_dir, key + ".bmp")
    if not os.path.exists(bmp):
        os.makedirs(cache_dir, exist_ok=True)
        src = os.path.join(cache_dir, key + ".jpg")
        if not os.path.exists(src):
            with open(src, "wb") as f:
                f.write(data)
        tmp = bmp + ".tmp"
        subprocess.run(["/usr/bin/sips", "-s", "format", "bmp", src, "--out", tmp],
                       check=True, capture_output=True)
        os.replace(tmp, bmp)
    with open(bmp, "rb") as f:
        return _parse_bmp(f.read())


def decode_file(path, cache_dir):
    with open(path, "rb") as f:
        return decode_bytes(f.read(), cache_dir)
