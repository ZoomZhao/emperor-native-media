"""Fidelity check: run an earlier original save forward and compare with a later one.

Reads original data only through EMPEROR_GAMEDATA_ROOT and exits 0 with SKIP when
that is unset or empty. The build directory is always outside the data root.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCES = [
    'game_lab/app/fidelity_tests.cpp',
    'game_lab/app/map_surface.cpp', 'game_lab/app/map_surface_preview.cpp',
    'game_lab/app/city_playback.cpp', 'game_lab/map_reference.cpp',
    'game_lab/original_map.cpp', 'game_lab/original_terrain.cpp', 'game_lab/original_ground.cpp',
    'game_lab/original_save.cpp', 'game_lab/original_pak.cpp', 'game_lab/sg3.cpp',
    'game_lab/resource_root.cpp',
]

def main():
    if not os.environ.get('EMPEROR_GAMEDATA_ROOT') and '--self-test' not in sys.argv:
        print('{"skipped":true,"reason":"EMPEROR_GAMEDATA_ROOT unset or empty"}')
        return 0
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=['release', 'undefined'], default='release')
    parser.add_argument('--build-dir', type=Path)
    parser.add_argument('--self-test', action='store_true', help='run synthetic calendar and agreement checks')
    parser.add_argument('--draw-region', nargs=4, type=int, metavar=('MIN_SUM','MAX_SUM','MIN_DIFF','MAX_DIFF'),
                        help='observed draw region in active-grid x+y and x-y coordinates, repeated each update')
    parser.add_argument('--farmer-clock-log', type=Path, help='original emulator run.log with per-allocation farmer clock observations')
    parser.add_argument('--dialog-choice-log', type=Path, help='original emulator run.log with dialog choices to replay')
    parser.add_argument('--source-update', type=int, help='source save position in the recorded input log')
    parser.add_argument('--pair', nargs=2, action='append', default=[], metavar=('EARLY', 'LATE'))
    parser.add_argument('--event-pair', nargs=2, action='append', default=[], metavar=('EARLY', 'LATE'),
                        help='pair containing the recorded unmet request and rating notice')
    args = parser.parse_args()
    configured=os.environ.get('EMPEROR_GAMEDATA_ROOT')
    data=Path(configured).resolve() if configured else None
    build = (args.build_dir or Path(tempfile.mkdtemp(prefix='emperor-fidelity-'))).resolve()
    if data and build.is_relative_to(data):
        parser.error('--build-dir must be outside the data root')
    build.mkdir(parents=True, exist_ok=True)
    binary = build / ('fidelity-' + args.mode)
    flags = ['-O2'] if args.mode == 'release' else ['-O1', '-g', '-fsanitize=undefined', '-fno-sanitize-recover=all']
    subprocess.run(['/usr/bin/clang++', '-std=c++17', '-Wall', '-Wextra', '-Werror', *flags,
                    *[str(ROOT / s) for s in SOURCES],
                    '-framework', 'CoreGraphics', '-framework', 'CoreFoundation', '-framework', 'Security',
                    '-lz', '-o', str(binary)], check=True)
    command=[str(binary)]
    if args.self_test:
        if args.pair or args.event_pair or args.draw_region or args.farmer_clock_log or args.dialog_choice_log or args.source_update is not None: parser.error('--self-test cannot be combined with pairs or replay inputs')
        command+=['--self-test']
    if args.draw_region:
        if not args.pair and not args.event_pair: parser.error('--draw-region requires an explicit pair')
        command+=['--draw-region', *map(str,args.draw_region)]
    if args.farmer_clock_log:
        if not args.pair and not args.event_pair: parser.error('--farmer-clock-log requires an explicit pair')
        command+=['--farmer-clock-log',str(args.farmer_clock_log.resolve())]
    if args.dialog_choice_log:
        if not args.pair and not args.event_pair: parser.error('--dialog-choice-log requires an explicit pair')
        command+=['--dialog-choice-log',str(args.dialog_choice_log.resolve())]
    if args.source_update is not None:
        if args.source_update < 0 or not args.dialog_choice_log and not args.farmer_clock_log: parser.error('--source-update requires a nonnegative position and a recorded log')
        command+=['--source-update',str(args.source_update)]
    for pair in args.pair: command+=['--pair',*pair]
    for pair in args.event_pair: command+=['--event-pair',*pair]
    result = subprocess.run(command, check=False)
    return result.returncode

if __name__ == '__main__':
    raise SystemExit(main())
