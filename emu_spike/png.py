"""Tiny PNG writer (no external deps)."""

import struct
import zlib


def _chunk(tag, data):
    return (struct.pack(">I", len(data)) + tag + data +
            struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))


def write_png(path, width, height, rgb):
    """rgb: bytes of width*height*3."""
    raw = bytearray()
    stride = width * 3
    for y in range(height):
        raw.append(0)
        raw += rgb[y * stride:(y + 1) * stride]
    data = (b"\x89PNG\r\n\x1a\n" +
            _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
            _chunk(b"IDAT", zlib.compress(bytes(raw), 6)) +
            _chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(data)


def expand_16bpp(buf, width, height, pitch, rmask, gmask, bmask):
    out = bytearray(width * height * 3)
    def shift(mask):
        if not mask:
            return 0, 0
        s = 0
        while not (mask >> s) & 1:
            s += 1
        bits = 0
        while (mask >> (s + bits)) & 1:
            bits += 1
        return s, bits
    rs, rb = shift(rmask)
    gs, gb = shift(gmask)
    bs, bb = shift(bmask)
    for y in range(height):
        row = y * pitch
        for x in range(width):
            px = struct.unpack_from("<H", buf, row + x * 2)[0]
            r = ((px & rmask) >> rs) * 255 // ((1 << rb) - 1)
            g = ((px & gmask) >> gs) * 255 // ((1 << gb) - 1)
            b = ((px & bmask) >> bs) * 255 // ((1 << bb) - 1)
            o = (y * width + x) * 3
            out[o] = r
            out[o + 1] = g
            out[o + 2] = b
    return bytes(out)


def expand_32bpp(buf, width, height, pitch, rmask, gmask, bmask, ashift=24):
    out = bytearray(width * height * 3)
    for y in range(height):
        row = y * pitch
        for x in range(width):
            px = struct.unpack_from("<I", buf, row + x * 4)[0]
            r = (px >> 16) & 0xFF
            g = (px >> 8) & 0xFF
            b = px & 0xFF
            if rmask and rmask != 0x00FF0000:
                s = (rmask & -rmask).bit_length() - 1
                bits = (rmask >> s).bit_length()
                r = ((px & rmask) >> s) * 255 // ((1 << bits) - 1)
                s = (gmask & -gmask).bit_length() - 1
                bits = (gmask >> s).bit_length()
                g = ((px & gmask) >> s) * 255 // ((1 << bits) - 1)
                s = (bmask & -bmask).bit_length() - 1
                bits = (bmask >> s).bit_length()
                b = ((px & bmask) >> s) * 255 // ((1 << bits) - 1)
            o = (y * width + x) * 3
            out[o] = r
            out[o + 1] = g
            out[o + 2] = b
    return bytes(out)


def expand_8bpp(buf, width, height, pitch, palette):
    out = bytearray(width * height * 3)
    for y in range(height):
        row = y * pitch
        for x in range(width):
            idx = buf[row + x]
            r, g, b = palette.get(idx, (0, 0, 0))
            o = (y * width + x) * 3
            out[o], out[o + 1], out[o + 2] = r, g, b
    return bytes(out)
