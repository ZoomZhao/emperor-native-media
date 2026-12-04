"""Saved figure playback and scored forward selection; corpus uses EMPEROR_GAMEDATA_ROOT."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mode', choices=['release', 'undefined'], default='release')
    p.add_argument('--build-dir', type=Path)
    p.add_argument('--timeline-horizons', help='Comma-separated positive horizons, at most 10000 (default: regression corpus)')
    p.add_argument('--timeline-audio', choices=['off', 'on', 'both'], default='both')
    p.add_argument('--timeline-mode', choices=['figure', 'combined'], default='figure')
    p.add_argument('--city-clocks', help='Required combined initial values: ten unsigned dwords in executable order')
    p.add_argument('--farmer-wall-clock', type=int, help='Explicit 766DA0 value at farmer creation; absent refuses when consumed')
    p.add_argument('--crt-random-state', type=int, help='Explicit CRT rand state, independent of farmer wall time')
    p.add_argument('--generic-monument-test', action='store_true')
    a = p.parse_args()
    if a.timeline_mode == 'combined' and not a.city_clocks:
        p.error('--timeline-mode combined requires --city-clocks')
    if a.timeline_mode == 'combined' and a.timeline_horizons:
        p.error('combined mode measures the fixed 1,20,22,40,51,77,83,100,120,153,180,200 matrix')
    if a.farmer_wall_clock is not None and not 0 <= a.farmer_wall_clock <= 0xffffffff:
        p.error('farmer wall clock must be an unsigned dword')
    if a.crt_random_state is not None and not 0 <= a.crt_random_state <= 0xffffffff:
        p.error('CRT random state must be an unsigned dword')
    horizons = None
    if a.timeline_horizons:
        try:
            horizons = sorted(set(int(value) for value in a.timeline_horizons.split(',')))
        except ValueError:
            p.error('timeline horizons must be comma-separated integers')
        if not horizons or horizons[0] < 1 or horizons[-1] > 10000:
            p.error('timeline horizons must be in 1..10000')
    if a.build_dir and not a.build_dir.is_absolute():
        p.error('absolute build directory required')
    build = (a.build_dir or Path(tempfile.mkdtemp(prefix='a7-figure-scene-'))).resolve()
    configured = os.environ.get('EMPEROR_GAMEDATA_ROOT')
    if configured and (build == Path(configured).resolve() or Path(configured).resolve() in build.parents):
        p.error('build directory must stay outside GameData')
    build.mkdir(parents=True, exist_ok=True)
    binary = build / ('figure-scene-' + a.mode)
    flags = ['-O2'] if a.mode == 'release' else ['-O1', '-g', '-fsanitize=undefined', '-fno-sanitize-recover=all']
    sources = ['original_figure_tests.cpp', 'app/map_surface.cpp', 'map_reference.cpp',
               'original_map.cpp', 'original_save.cpp', 'original_pak.cpp', 'original_terrain.cpp',
               'original_ground.cpp', 'resource_root.cpp', 'sg3.cpp']
    subprocess.run(['/usr/bin/clang++', '-std=c++17', '-Wall', '-Wextra', '-Werror', *flags,
                    *[str(ROOT / 'game_lab' / s) for s in sources], '-framework', 'CoreGraphics',
                    '-framework', 'CoreFoundation', '-lz', '-o', str(binary)], check=True)
    if a.generic_monument_test:
        return subprocess.run([str(binary), '--generic-monument-test'], check=False).returncode
    command = [str(binary), '--timeline-audio', a.timeline_audio]
    command += ['--timeline-mode', a.timeline_mode]
    if a.city_clocks:
        command += ['--city-clocks', a.city_clocks]
    if a.farmer_wall_clock is not None:
        command += ['--farmer-wall-clock', str(a.farmer_wall_clock)]
    if a.crt_random_state is not None:
        command += ['--crt-random-state', str(a.crt_random_state)]
    if horizons:
        command += ['--timeline-horizons', ','.join(map(str, horizons))]
    return subprocess.run(command, check=False).returncode


if __name__ == '__main__':
    raise SystemExit(main())
