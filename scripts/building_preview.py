"""Fractional zoom, construction ghost, placement validity and drag-path tests.

Real inputs read only EMPEROR_GAMEDATA_ROOT; the binary prints SKIP for them when unset."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ['game_lab/app/building_preview_tests.cpp', 'game_lab/app/map_surface_preview.cpp',
           'game_lab/map_reference.cpp', 'game_lab/original_map.cpp', 'game_lab/original_terrain.cpp',
           'game_lab/original_ground.cpp', 'game_lab/original_save.cpp', 'game_lab/original_pak.cpp',
           'game_lab/sg3.cpp', 'game_lab/resource_root.cpp']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=['release', 'undefined'], default='release')
    parser.add_argument('--build-dir', type=Path)
    args = parser.parse_args()
    if args.build_dir and not args.build_dir.is_absolute():
        parser.error('absolute build directory required')
    build = (args.build_dir or Path(tempfile.mkdtemp(prefix='b-building-preview-'))).resolve()
    configured = os.environ.get('EMPEROR_GAMEDATA_ROOT')
    if configured and (build == Path(configured).resolve() or Path(configured).resolve() in build.parents):
        parser.error('build directory must stay outside GameData')
    build.mkdir(parents=True, exist_ok=True)
    flags = ['-O2'] if args.mode == 'release' else ['-O1', '-g', '-fsanitize=undefined', '-fno-sanitize-recover=all']
    binary = build / ('building-preview-' + args.mode)
    subprocess.run(['/usr/bin/clang++', '-std=c++17', '-Wall', '-Wextra', '-Werror', *flags,
                    *[str(ROOT / p) for p in SOURCES], '-framework', 'CoreGraphics',
                    '-framework', 'CoreFoundation', '-lz', '-o', str(binary)], check=True)
    return subprocess.run([str(binary)], check=False).returncode


if __name__ == '__main__':
    raise SystemExit(main())
