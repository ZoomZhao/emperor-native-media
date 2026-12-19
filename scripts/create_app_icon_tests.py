#!/usr/bin/env python3
"""Authored tests for the app icon (.jpg/.png/.ico) to ICNS conversion."""
from pathlib import Path
import importlib.util, struct, subprocess, tempfile, unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    "create_app_icon", Path(__file__).with_name("create_app_icon.py"))
icon = importlib.util.module_from_spec(spec)
spec.loader.exec_module(icon)


def authored_ico(path, size=32):
    """A synthetic 32x32 ICO with four opaque colour quadrants."""
    pixels = bytearray()
    for y in range(size - 1, -1, -1):
        for x in range(size):
            blue = 255 if x < size // 2 else 0
            green = 255 if y < size // 2 else 0
            pixels.extend((blue, green, 0, 255))
    mask = b"\x00" * (((size + 31) // 32) * 4 * size)
    bitmap = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0,
                         len(pixels) + len(mask), 0, 0, 0, 0) + pixels + mask
    header = struct.pack("<HHH", 0, 1, 1)
    entry = struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(bitmap), 22)
    Path(path).write_bytes(header + entry + bitmap)


def authored_high_res_png(path, size=512):
    """A synthetic opaque high-res gradient PNG with no alpha channel."""
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            r = (x * 255) // max(1, size - 1)
            g = (y * 255) // max(1, size - 1)
            b = ((x + y) * 127) // max(1, size - 1)
            pixels.extend((r, g, b, 255))
    icon._write_rgba_png(size, pixels, path)


class IconTests(unittest.TestCase):
    def _assert_valid_icns(self, icns_path, temp_dir):
        self.assertEqual(icns_path.read_bytes()[:4], b"icns")
        iconset = temp_dir / "roundtrip.iconset"
        subprocess.run(
            ["/usr/bin/iconutil", "-c", "iconset", "-o", str(iconset), str(icns_path)],
            check=True,
        )
        self.assertEqual(
            sorted(p.name for p in iconset.iterdir()),
            sorted(n for names in icon.ICONSET_NAMES.values() for n in names),
        )
        master_png = iconset / "icon_512x512@2x.png"
        probe = subprocess.run(
            ["/usr/bin/sips", "-g", "pixelWidth", "-g", "hasAlpha", str(master_png)],
            check=True, capture_output=True, text=True,
        )
        self.assertIn("1024", probe.stdout)
        return master_png

    def test_builds_every_iconset_representation_from_ico(self):
        with tempfile.TemporaryDirectory(prefix="emperor-icon-test-") as temp:
            temp = Path(temp)
            source = temp / "authored.ico"
            authored_ico(source)
            output = temp / "AppIcon.icns"
            icon.create_icon(source, output)
            master_png = self._assert_valid_icns(output, temp)
            w, h, ch, rows = icon.read_png(master_png)
            self.assertEqual((w, h, ch), (1024, 1024, 4))
            # Outer corners must be fully transparent under the macOS squircle mask.
            self.assertEqual(rows[0][3], 0)
            self.assertEqual(rows[0][-1], 0)
            self.assertEqual(rows[-1][3], 0)
            self.assertEqual(rows[-1][-1], 0)
            # Center pixel must remain opaque.
            center_a = rows[512][512 * 4 + 3]
            self.assertEqual(center_a, 255)

    def test_ico_no_mask_keeps_opaque_corners(self):
        with tempfile.TemporaryDirectory(prefix="emperor-icon-test-") as temp:
            temp = Path(temp)
            source = temp / "authored.ico"
            authored_ico(source)
            output = temp / "AppIcon.icns"
            icon.create_icon(source, output, apply_mask=False)
            master_png = self._assert_valid_icns(output, temp)
            w, h, ch, rows = icon.read_png(master_png)
            self.assertEqual((w, h, ch), (1024, 1024, 4))
            self.assertEqual(rows[0][3], 255)
            self.assertEqual(rows[-1][-1], 255)

    def test_builds_squircle_icon_from_high_res_png_and_jpg(self):
        with tempfile.TemporaryDirectory(prefix="emperor-icon-test-") as temp:
            temp = Path(temp)
            png_src = temp / "highres.png"
            authored_high_res_png(png_src, size=512)
            jpg_src = temp / "highres.jpg"
            subprocess.run(
                ["/usr/bin/sips", "-s", "format", "jpeg", str(png_src), "--out", str(jpg_src)],
                check=True, capture_output=True, text=True,
            )
            for label, src in (("png", png_src), ("jpg", jpg_src)):
                out = temp / ("AppIcon-%s.icns" % label)
                icon.create_icon(src, out)
                sub = temp / ("rt-%s" % label)
                sub.mkdir()
                master_png = self._assert_valid_icns(out, sub)
                w, h, ch, rows = icon.read_png(master_png)
                self.assertEqual((w, h, ch), (1024, 1024, 4))
                # Corners and outer margin outside the 824x824 squircle are transparent.
                self.assertEqual(rows[0][3], 0)
                self.assertEqual(rows[50][512 * 4 + 3], 0)
                # Diagonal inside the bounding box but outside the squircle curve is transparent.
                self.assertEqual(rows[110][110 * 4 + 3], 0)
                # Center pixel is opaque.
                self.assertEqual(rows[512][512 * 4 + 3], 255)
                # Anti-aliased edge has intermediate alpha values.
                mask = icon.compute_squircle_mask()
                self.assertTrue(any(0 < a < 255 for a in mask))

    def test_default_source_is_self_authored_icon(self):
        self.assertEqual(
            icon.DEFAULT_SOURCE.relative_to(icon.ROOT).as_posix(),
            "game_lab/app/assets/SelfAuthoredIcon.jpg",
        )
        self.assertTrue(icon.DEFAULT_SOURCE.is_file())

    def test_missing_source_is_reported(self):
        with tempfile.TemporaryDirectory(prefix="emperor-icon-test-") as temp:
            with self.assertRaises(FileNotFoundError):
                icon.create_icon(Path(temp) / "absent.ico",
                                 Path(temp) / "AppIcon.icns")

    def test_tool_failure_surfaces_stderr(self):
        fake = subprocess.CompletedProcess(
            args=["/usr/bin/sips"], returncode=13,
            stdout="", stderr="synthetic sips decode error detail",
        )
        with tempfile.TemporaryDirectory(prefix="emperor-icon-test-") as temp:
            src = Path(temp) / "bad.jpg"
            src.write_bytes(b"not-an-image")
            with patch.object(icon.subprocess, "run", return_value=fake):
                with self.assertRaises(RuntimeError) as ctx:
                    icon.create_icon(src, Path(temp) / "AppIcon.icns")
        self.assertIn("sips", str(ctx.exception))
        self.assertIn("13", str(ctx.exception))
        self.assertIn("synthetic sips decode error detail", str(ctx.exception))


if __name__ == "__main__":
    unittest.main()
