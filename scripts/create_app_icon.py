#!/usr/bin/env python3
"""Build an AppIcon.icns from a self-authored or locally owned game icon.

High-resolution raster sources (min(width, height) >= 256, such as the
self-authored 1024x1024 game_lab/app/assets/SelfAuthoredIcon.jpg) are scaled
smoothly with macOS sips and framed inside a 4x-supersampled anti-aliased
macOS continuous-curvature squircle mask (824x824 centered on a 1024x1024
RGBA canvas).  Small pixel-art sources (< 256, such as a 32x32 .ico) keep
crisp nearest-neighbor pixel scaling.  Original game icons are never copied
into Git; the generated .icns is written only into local App bundles.
"""
from pathlib import Path
import argparse, shutil, struct, subprocess, tempfile, zlib

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_SOURCE = ROOT / "game_lab" / "app" / "assets" / "SelfAuthoredIcon.jpg"
ICONSET_NAMES = {
    16: ["icon_16x16.png"],
    32: ["icon_16x16@2x.png", "icon_32x32.png"],
    64: ["icon_32x32@2x.png"],
    128: ["icon_128x128.png"],
    256: ["icon_128x128@2x.png", "icon_256x256.png"],
    512: ["icon_256x256@2x.png", "icon_512x512.png"],
    1024: ["icon_512x512@2x.png"],
}

# Standard macOS Big Sur / Sequoia icon grid: 824x824 squircle centered in 1024x1024.
MASTER_SIZE = 1024
SQUIRCLE_SIZE = 824
SQUIRCLE_EXPONENT = 4.5
SUPERSAMPLE = 4
HIGH_RES_THRESHOLD = 256


def _chunks(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG")
    pos = 8
    while pos + 12 <= len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        kind = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + length]
        if len(body) != length:
            raise ValueError("truncated PNG chunk")
        yield kind, body
        pos += 12 + length
        if kind == b"IEND":
            return


def _paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def read_png(path):
    """Return (width, height, channels, rows) for 8-bit PNGs."""
    header = None
    compressed = bytearray()
    for kind, body in _chunks(Path(path).read_bytes()):
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            compressed.extend(body)
        elif kind == b"IEND":
            break
    if header is None:
        raise ValueError("PNG has no IHDR")
    width, height, depth, color, compression, filtering, interlace = header
    if depth != 8 or compression != 0 or filtering != 0 or interlace != 0:
        raise ValueError("unsupported PNG format")
    channels = {0: 1, 2: 3, 4: 2, 6: 4}.get(color)
    if channels is None:
        raise ValueError("unsupported PNG color type")
    raw = zlib.decompress(bytes(compressed))
    stride = width * channels
    if len(raw) != (stride + 1) * height:
        raise ValueError("unexpected PNG payload size")
    rows, previous, offset = [], bytearray(stride), 0
    for _ in range(height):
        kind = raw[offset]
        offset += 1
        scan = bytearray(raw[offset:offset + stride])
        offset += stride
        for x in range(stride):
            left = scan[x - channels] if x >= channels else 0
            up = previous[x]
            upper_left = previous[x - channels] if x >= channels else 0
            if kind == 1:
                scan[x] = (scan[x] + left) & 0xff
            elif kind == 2:
                scan[x] = (scan[x] + up) & 0xff
            elif kind == 3:
                scan[x] = (scan[x] + (left + up) // 2) & 0xff
            elif kind == 4:
                scan[x] = (scan[x] + _paeth(left, up, upper_left)) & 0xff
            elif kind != 0:
                raise ValueError("unsupported PNG filter")
        rows.append(scan)
        previous = scan
    return width, height, channels, rows


def _rgba(rows, channels):
    for row in rows:
        if channels == 4:
            yield from row
        elif channels == 3:
            for x in range(0, len(row), 3):
                yield from (row[x], row[x + 1], row[x + 2], 255)
        elif channels == 2:
            for x in range(0, len(row), 2):
                gray = row[x]
                yield from (gray, gray, gray, row[x + 1])
        else:
            for gray in row:
                yield from (gray, gray, gray, 255)


def _png_chunk(kind, body):
    return (struct.pack(">I", len(body)) + kind + body
            + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff))


def _write_rgba_png(size, pixels, output):
    raw = b"".join(b"\x00" + bytes(pixels[y * size * 4:(y + 1) * size * 4])
                   for y in range(size))
    png = (b"\x89PNG\r\n\x1a\n"
           + _png_chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
           + _png_chunk(b"IDAT", zlib.compress(raw, 9))
           + _png_chunk(b"IEND", b""))
    Path(output).write_bytes(png)


def _run_tool(cmd):
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode != 0:
        detail = (proc.stderr or proc.stdout or "").strip()
        tool = Path(cmd[0]).name
        raise RuntimeError(
            "%s failed (exit %d)%s"
            % (tool, proc.returncode, (": " + detail) if detail else "")
        )
    return proc


def _squircle_value(dx, dy, radius, exponent=SQUIRCLE_EXPONENT):
    return (abs(dx) / radius) ** exponent + (abs(dy) / radius) ** exponent


def compute_squircle_mask(size=MASTER_SIZE, squircle_size=None,
                          exponent=SQUIRCLE_EXPONENT, supersample=SUPERSAMPLE):
    """Return a bytearray of length size*size with anti-aliased alpha 0..255."""
    if squircle_size is None:
        squircle_size = size * SQUIRCLE_SIZE / MASTER_SIZE
    radius = squircle_size / 2.0
    center = size / 2.0
    mask = bytearray(size * size)
    half_samples = supersample * supersample
    inv_samples = 1.0 / supersample
    half = (size + 1) // 2
    for y in range(half):
        # Farthest and nearest |dy| within pixel row y
        y0 = y - center
        y1 = y + 1.0 - center
        dy_near = 0.0 if (y0 <= 0.0 <= y1) else min(abs(y0), abs(y1))
        dy_far = max(abs(y0), abs(y1))
        my = size - 1 - y
        row_off = y * size
        mrow_off = my * size
        for x in range(half):
            x0 = x - center
            x1 = x + 1.0 - center
            dx_near = 0.0 if (x0 <= 0.0 <= x1) else min(abs(x0), abs(x1))
            dx_far = max(abs(x0), abs(x1))
            if _squircle_value(dx_far, dy_far, radius, exponent) <= 1.0:
                alpha = 255
            elif _squircle_value(dx_near, dy_near, radius, exponent) > 1.0:
                alpha = 0
            else:
                hits = 0
                for sy in range(supersample):
                    sy_pos = y0 + (sy + 0.5) * inv_samples
                    for sx in range(supersample):
                        sx_pos = x0 + (sx + 0.5) * inv_samples
                        if _squircle_value(sx_pos, sy_pos, radius, exponent) <= 1.0:
                            hits += 1
                alpha = (hits * 255 + half_samples // 2) // half_samples
            mx = size - 1 - x
            mask[row_off + x] = alpha
            mask[row_off + mx] = alpha
            mask[mrow_off + x] = alpha
            mask[mrow_off + mx] = alpha
    return mask


def _scale_rgba_nearest(pixels, src_w, src_h, dst_w, dst_h):
    scaled = bytearray(dst_w * dst_h * 4)
    out = 0
    for y in range(dst_h):
        sy = y * src_h // dst_h
        row_start = sy * src_w * 4
        for x in range(dst_w):
            sx = x * src_w // dst_w
            at = row_start + sx * 4
            scaled[out:out + 4] = pixels[at:at + 4]
            out += 4
    return scaled


def _compose_squircle_canvas(inner_pixels, inner_size, canvas_size, mask):
    """Center inner_size x inner_size RGBA pixels inside canvas_size with mask."""
    canvas = bytearray(canvas_size * canvas_size * 4)
    pad = (canvas_size - inner_size) // 2
    for y in range(inner_size):
        src_row = y * inner_size * 4
        dst_y = y + pad
        dst_row = (dst_y * canvas_size + pad) * 4
        canvas[dst_row:dst_row + inner_size * 4] = inner_pixels[src_row:src_row + inner_size * 4]
    for i in range(canvas_size * canvas_size):
        m = mask[i]
        a_idx = i * 4 + 3
        if m == 0:
            canvas[i * 4] = 0
            canvas[i * 4 + 1] = 0
            canvas[i * 4 + 2] = 0
            canvas[a_idx] = 0
        elif m < 255:
            canvas[a_idx] = (canvas[a_idx] * m + 127) // 255
    return canvas


def write_scaled_png(source, size, output):
    """Scale PNG using nearest-neighbor sampling (for small pixel-art icons)."""
    width, height, channels, rows = read_png(source)
    pixels = bytes(_rgba(rows, channels))
    scaled = _scale_rgba_nearest(pixels, width, height, size, size)
    _write_rgba_png(size, scaled, output)


def _write_master_png(decoded_png, output, temp_dir, apply_mask=True):
    """Produce a 1024x1024 RGBA master PNG with smooth or nearest scaling."""
    width, height, channels, rows = read_png(decoded_png)
    is_high_res = min(width, height) >= HIGH_RES_THRESHOLD
    inner_size = SQUIRCLE_SIZE if apply_mask else MASTER_SIZE

    if is_high_res:
        resized_path = temp_dir / ("inner_%d.png" % inner_size)
        _run_tool([
            "/usr/bin/sips",
            "-z", str(inner_size), str(inner_size),
            "-s", "format", "png",
            str(decoded_png),
            "--out", str(resized_path),
        ])
        rw, rh, rch, rrows = read_png(resized_path)
        if rw != inner_size or rh != inner_size:
            raw_pixels = bytes(_rgba(rrows, rch))
            inner_pixels = _scale_rgba_nearest(raw_pixels, rw, rh, inner_size, inner_size)
        else:
            inner_pixels = bytearray(_rgba(rrows, rch))
    else:
        raw_pixels = bytes(_rgba(rows, channels))
        inner_pixels = _scale_rgba_nearest(raw_pixels, width, height, inner_size, inner_size)

    if apply_mask:
        mask = compute_squircle_mask(MASTER_SIZE, SQUIRCLE_SIZE, SQUIRCLE_EXPONENT, SUPERSAMPLE)
        canvas = _compose_squircle_canvas(inner_pixels, inner_size, MASTER_SIZE, mask)
    else:
        canvas = inner_pixels

    _write_rgba_png(MASTER_SIZE, canvas, output)
    return is_high_res


def create_icon(source, output, apply_mask=True):
    source = Path(source)
    output = Path(output)
    if not source.is_file():
        raise FileNotFoundError("icon source not found: %s" % source)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="emperor-app-icon-") as temp:
        temp = Path(temp)
        decoded = temp / "source.png"
        # sips decodes .jpg/.png/.ico and normalises to 8-bit PNG with no external imaging deps.
        _run_tool([
            "/usr/bin/sips", "-s", "format", "png",
            str(source), "--out", str(decoded),
        ])
        master = temp / "master_1024.png"
        _write_master_png(decoded, master, temp, apply_mask=apply_mask)

        iconset = temp / "AppIcon.iconset"
        iconset.mkdir()
        for size in sorted(ICONSET_NAMES):
            if size == MASTER_SIZE:
                scaled_bytes = master.read_bytes()
            else:
                scaled = temp / ("%d.png" % size)
                _run_tool([
                    "/usr/bin/sips",
                    "-z", str(size), str(size),
                    "-s", "format", "png",
                    str(master),
                    "--out", str(scaled),
                ])
                scaled_bytes = scaled.read_bytes()
            for name in ICONSET_NAMES[size]:
                (iconset / name).write_bytes(scaled_bytes)
        partial = temp / "AppIcon.icns"
        _run_tool([
            "/usr/bin/iconutil", "-c", "icns",
            "-o", str(partial), str(iconset),
        ])
        shutil.copyfile(partial, output)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--source", type=Path, default=DEFAULT_SOURCE,
        help="source .jpg/.png/.ico (default: game_lab/app/assets/SelfAuthoredIcon.jpg)",
    )
    parser.add_argument(
        "--output", type=Path, required=True,
        help="destination .icns path",
    )
    parser.add_argument(
        "--no-mask", action="store_true",
        help="disable the macOS continuous-curvature squircle alpha mask",
    )
    args = parser.parse_args()
    path = create_icon(args.source, args.output, apply_mask=not args.no_mask)
    print("Wrote %s from icon %s" % (path, args.source))


if __name__ == "__main__":
    main()
