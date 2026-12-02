"""Release test of the per-building Working toggle on a private city snapshot."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

from app_map_surface import build_binary


def main():
    configured = os.environ.get('EMPEROR_GAMEDATA_ROOT')
    if not configured:
        print('SKIP: EMPEROR_GAMEDATA_ROOT unset')
        return 0
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--build-dir', type=Path, default=Path(tempfile.gettempdir()) / 'emperor-building-working')
    args = parser.parse_args()
    build = args.build_dir.resolve()
    if build.is_relative_to(Path(configured).resolve()):
        parser.error('build directory must be outside data root')
    build.mkdir(parents=True, exist_ok=True)
    sources = ['game_lab/app/map_surface.cpp', 'game_lab/app/map_surface_preview.cpp',
               'game_lab/app/city_playback.cpp', 'game_lab/app/original_building_working_tests.cpp',
               'game_lab/map_reference.cpp', 'game_lab/original_map.cpp', 'game_lab/original_terrain.cpp',
               'game_lab/original_ground.cpp', 'game_lab/original_save.cpp', 'game_lab/original_pak.cpp',
               'game_lab/sg3.cpp', 'game_lab/resource_root.cpp']
    binary = build_binary(build, 'release', sources, ['-O2'])
    with tempfile.TemporaryDirectory(prefix='building-working-', dir=build) as directory:
        return subprocess.run([str(binary), 'parent', str(args.source.resolve()),
                               str(Path(directory) / 'city.emworld')], check=False).returncode


if __name__ == '__main__':
    raise SystemExit(main())
