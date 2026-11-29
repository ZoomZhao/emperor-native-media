"""Release AppKit window regression: click-build a Masons' Guild, then step 100 updates."""
import argparse
import ast
import hashlib
import json
import os
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def compiled_sources():
    module = ast.parse((ROOT / 'game_lab/app/build_provenance.py').read_text())
    names = next(ast.literal_eval(node.value) for node in module.body
                 if isinstance(node, ast.Assign)
                 and any(isinstance(t, ast.Name) and t.id == 'compiled' for t in node.targets))
    return ['game_lab/app/original_masons_guild_window_tests.mm'
            if name == 'game_lab/app/main.mm' else name for name in names]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    args = parser.parse_args()
    if not os.environ.get('EMPEROR_GAMEDATA_ROOT'):
        print('SKIP: EMPEROR_GAMEDATA_ROOT is unset')
        raise SystemExit(0)
    out = Path(tempfile.gettempdir()) / 'emperor-masons-guild-window'
    out.mkdir(parents=True, exist_ok=True)
    flags = ['-std=c++17', '-fobjc-arc', '-fno-modules', '-Wall', '-Wextra', '-Werror',
             '-mmacosx-version-min=15.0', '-O2', '-I' + str(ROOT),
             '-I' + str(ROOT / 'media_demo'), '-I' + str(ROOT / 'file_io/include')]
    cache_path = out / 'object-cache.json'
    cache = json.loads(cache_path.read_text()) if cache_path.exists() else {}
    objects = []
    for index, name in enumerate(compiled_sources()):
        obj = out / f'{index}.o'
        dep = out / f'{index}.d'
        command = ['/usr/bin/clang++', *flags, '-MMD', '-MF', str(dep), '-c',
                   str(ROOT / name), '-o', str(obj)]
        old = cache.get(name, {})
        if not (old.get('command') == command and obj.exists() and dep.exists()
                and digest(obj) == old.get('object_sha256')
                and all((ROOT / k).exists() and digest(ROOT / k) == h
                        for k, h in old.get('sources_sha256', {}).items())):
            subprocess.run(command, check=True)
        unit = {}
        for token in shlex.split(dep.read_text().replace('\\\n', ' ').split(':', 1)[1]):
            path = Path(token).resolve()
            if ROOT in path.parents:
                unit[str(path.relative_to(ROOT))] = digest(path)
        cache[name] = {'command': command, 'object_sha256': digest(obj), 'sources_sha256': unit}
        objects.append(obj)
    cache_path.write_text(json.dumps(cache, indent=2) + '\n')
    binary = out / 'masons-guild-window-tests'
    frameworks = ['AppKit', 'Foundation', 'AVFoundation', 'AudioToolbox', 'CoreMedia',
                  'CoreVideo', 'ImageIO', 'CoreGraphics', 'Metal', 'QuartzCore']
    subprocess.run(['/usr/bin/clang++', *flags, *map(str, objects),
                    *[item for f in frameworks for item in ('-framework', f)],
                    '-lz', '-o', str(binary)], check=True)
    guild = subprocess.run([str(binary), str(args.source)], text=True, capture_output=True)
    sys.stderr.write(guild.stderr)
    bystander = subprocess.run([str(binary), str(args.source)], text=True, capture_output=True,
                               env={**os.environ, 'MASONS_GUILD_WINDOW_NO_GUILD': '1'})
    sys.stderr.write(bystander.stderr)
    guild_out, bystander_out = guild.stdout, bystander.stdout
    sys.stdout.write(guild_out)
    sys.stdout.write(bystander_out)
    guild_block = next((line for line in guild_out.splitlines() if line.startswith('GUILD-COVERAGE ')), '')
    bystander_block = next((line for line in bystander_out.splitlines() if line.startswith('BYSTANDER ')), '')
    passed = 'PASS: window click built masons guild' in guild_out
    bystander_passed = 'PASS: without a guild' in bystander_out
    if guild_block and bystander_block:
        def update(line):
            for field in line.split():
                if field.startswith('update='):
                    return int(field.split('=', 1)[1])
            return -1
        def blocker(line):
            return next((field.split('=', 1)[1] for field in line.split() if field.startswith('blocker=')), '')
        same = (update(guild_block) == update(bystander_block)
                and blocker(guild_block).split('_slot_')[0] == blocker(bystander_block).split('_slot_')[0])
        if not same:
            print('FAIL: guild run and bystander run stop at different window blockers')
            raise SystemExit(1)
        if guild.returncode or bystander.returncode:
            print('FAIL: covered blocker run exited nonzero')
            raise SystemExit(1)
        print('PASS: guild covered to the shared window blocker at update %d' % update(guild_block))
        return
    if not (passed and bystander_passed):
        print('FAIL: neither the shared blocker nor a full 101-update window run was produced')
        raise SystemExit(1)
    print('PASS: 101-update window run with and without the guild')


if __name__ == '__main__':
    main()
