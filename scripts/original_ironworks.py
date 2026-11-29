"""Release headless original ironworks placement check with supplied SAVs."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile
from app_map_surface import build_binary

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('source', type=Path)
parser.add_argument('reference', type=Path)
parser.add_argument('--steps', type=int, default=3)
parser.add_argument('--later-reference', type=Path)
args = parser.parse_args()
if not os.environ.get('EMPEROR_GAMEDATA_ROOT'):
    print('SKIP: EMPEROR_GAMEDATA_ROOT is unset')
    raise SystemExit(0)
sources = ['game_lab/app/map_surface.cpp', 'game_lab/app/map_surface_preview.cpp',
           'game_lab/app/city_playback.cpp', 'game_lab/app/original_ironworks_integration_tests.cpp',
           'game_lab/map_reference.cpp', 'game_lab/original_map.cpp', 'game_lab/original_terrain.cpp',
           'game_lab/original_ground.cpp', 'game_lab/original_save.cpp', 'game_lab/original_pak.cpp',
           'game_lab/sg3.cpp', 'game_lab/resource_root.cpp']
build = Path(tempfile.gettempdir()) / 'emperor-ironworks-release'
build.mkdir(parents=True, exist_ok=True)
binary = build_binary(build, 'release', sources, ['-O2'])
command = [str(binary), str(args.source), str(args.reference), str(args.steps)]
if args.later_reference:
    command.append(str(args.later_reference))
raise SystemExit(subprocess.call(command))
