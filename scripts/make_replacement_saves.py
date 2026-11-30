#!/usr/bin/env python3
"""Generate a private GameData fixture root for the three historical SAV tests.

Usage: EMPEROR_GAMEDATA_ROOT=/absolute/owned/GameData python3 \
scripts/make_replacement_saves.py /absolute/new/fixture-root
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import tempfile
import zlib

from building_record_audit import COMMON_BYTES, parse_table, save_table_start
from save_state_audit import parse_save


EMPTY = 'Save/zoom/历史战役自动保存_1.sav'
EARLY = 'Save/zoom/载入旧存档自动保存.sav'
LATE = 'Save/zoom/历史战役自动存档_2.sav'
# Checked with originalWalkGoalLists on the two shipped corpus snapshots.
# The old collector accepts five goal classes. Install an authored list while
# keeping all downstream archive object IDs (null + class + 28 instances).
GOAL_PREFIX = slice(3355, 3979)
GOAL_DIGEST = {
    EARLY: '6a5759dc5b315cc5f6587b7ea5f33a3b470d838c6b56f44347fff47f304073c4',
    LATE: 'a2c60e85daaa93cf2bf96a77067fe38e5eaf14ddbecbcbab8da045bd32e26ed7',
}
PHASE = 1299328  # original_save19::c82ef8, relative to the terrain plane
BAYS = (0, 100, 200, 400)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def framed(data):
    result = bytearray(struct.pack('<I', 0xfedcbaaa))
    for start in range(0, len(data), 32768):
        block = data[start:start + 32768]
        encoded = zlib.compress(block)
        result.extend(struct.pack('<III', 0xabcdefff, len(encoded), len(block)))
        result.extend(encoded)
    return result


def collector_goals():
    name = b'cPopulationGoal'
    result = bytearray(struct.pack('<HI', 1, 28))
    for index in range(28):
        if index == 0:
            result.extend(struct.pack('<HHH', 0xffff, 0, len(name)) + name)
        else:
            result.extend(struct.pack('<H', 0x8001))
        result.extend(struct.pack('<HIHI', 1, 0, 1, 100 + index))
    return result + struct.pack('<HI', 1, 0) * 9


def generate(root, out):
    manifest = {'kind': 'synthetic-regression-fixtures', 'original_observation': False,
                'description': 'Independent authored snapshots; filenames follow the existing test harness.',
                'collector_goals': {'sources': [EARLY, LATE], 'class': 'cPopulationGoal',
                                    'instances': 28, 'total_cache_entries': 30},
                'sources': {}, 'files': {}, 'support_files': {}}
    templates = {}
    for name in (EMPTY, EARLY, LATE):
        data = (root / name).read_bytes()
        save = parse_save(data)
        manifest['sources'][name] = digest(data)
        body = bytearray(save.payload)
        population = save.size_offset - 12287
        if (struct.unpack_from('<H', body, population)[0] != 7 or
                struct.unpack_from('<H', body, save.size_offset - 28)[0] != 6):
            raise ValueError('Expected Population7 / Scenario6 in ' + name)
        if name != EMPTY:
            if digest(body[GOAL_PREFIX]) != GOAL_DIGEST[name]:
                raise ValueError('Unrecognized goal archive in ' + name)
            body[GOAL_PREFIX] = collector_goals()
        shift = len(body) - len(save.payload)
        templates[name] = body, save.size_offset + shift, save.terrain_offset + shift

    body, _, terrain = templates[LATE]
    table = parse_table(body, save_table_start(body, terrain), terrain)
    if not table['complete']:
        raise ValueError('Expected a complete building table')
    mill = next(r for r in table['records'] if r['type'] == 53 and r['alive'] == 1)
    first_bay = mill['body'] + COMMON_BYTES[mill['version']] + 132
    for bay in range(8):
        version, resource, _, capacity = struct.unpack_from('<HIII', body, first_bay + 14 * bay)
        if version != 1 or not 1 <= resource <= 9 or capacity != max(BAYS):
            raise ValueError('Expected eight framed food bays with capacity 400')

    def write(name, source, funds, phase=None, month_part=None, stock=None, entry_road=False):
        payload, side, terrain = templates[source]
        data = bytearray(payload)
        struct.pack_into('<i', data, side - 12287 + 14, funds)
        fields = {'treasury': funds}
        if entry_road:
            # Short dry source road near the first buildable house footprint.
            # The runtime tests still have to construct a connecting road.
            width, height, crop = struct.unpack_from('<III', data, side)
            if (width, height, crop) != (112, 112, 13282):
                raise ValueError('Unexpected shape for the empty-city layout')
            for x in range(54, 63):
                cell = crop + 228 * 6 + x
                pos = terrain + 4 * cell
                flags = struct.unpack_from('<I', data, pos)[0]
                owner = struct.unpack_from('<H', data, terrain - 103968 + 2 * cell)[0]
                if flags not in (0, 128) or owner:
                    raise ValueError('Expected unowned dry road site')
                struct.pack_into('<I', data, pos, flags | 0x40)
            struct.pack_into('<4h', data, side - 28 + 794, 62, 6, 54, 6)
            fields['road_endpoints'] = [[62, 6], [54, 6]]
            fields['road_cells'] = [[x, 6] for x in range(54, 63)]
        if phase is not None:
            struct.pack_into('<I', data, terrain + PHASE, phase)
            fields['phase'] = phase
        if month_part is not None:
            cycle = struct.unpack_from('<I', data, terrain + PHASE + 8)[0]
            cycle = cycle - cycle % 16 + month_part
            struct.pack_into('<II', data, terrain + PHASE + 4, month_part, cycle)
            fields.update(month_part=month_part, cycle=cycle)
        if stock is not None:
            bay, amount = stock
            struct.pack_into('<I', data, first_bay + 14 * bay + 6, amount)
            fields['mill'] = dict(slot=mill['slot'], bay=bay, amount=amount)
        raw = framed(data)
        path = out / 'Save' / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(raw)
        manifest['files']['Save/' + name] = dict(source=source, fields=fields, sha256=digest(raw))

    write('2026102301/历史战役自动保存_1.sav', EMPTY, 12000, entry_road=True)
    for i, source in enumerate((EMPTY, EARLY, LATE)):
        write('2026102301/%d.sav' % (320110 + i), source, 8000 + 100 * i, phase=i)
    for i in range(16):
        write('2026102801/%d.sav' % (280001 + i), EARLY, 8500, phase=50, month_part=i)
    for i in range(32):
        write('2026102802/%d.sav' % (281001 + i), LATE, 9000, phase=i,
              stock=(i // len(BAYS), BAYS[i % len(BAYS)]))

    assets = ['EmperorText.eng', 'Model/EmperorBuildingModels.txt', 'Model/EmperorFigureModels.txt']
    for name in ('China_General', 'China_Terrain', 'China_Elevation', 'SprAmbient', 'SprMain', 'SprMain2', 'SprMain3'):
        assets.extend('DATA/' + name + ext for ext in ('.sg3', '.555'))
    for name in assets:
        dest = out / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / name, dest)
        manifest['support_files'][name] = digest(dest.read_bytes())
    (out / 'fixture-manifest.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path, help='new directory outside owned GameData')
    args = parser.parse_args()
    configured = os.environ.get('EMPEROR_GAMEDATA_ROOT', '')
    if not Path(configured).is_absolute():
        parser.error('set EMPEROR_GAMEDATA_ROOT to the owned absolute GameData path')
    root = Path(configured).resolve(strict=True)
    out = args.output.resolve()
    if out.is_relative_to(root) or out.exists():
        parser.error('output must be new and outside the source data root')
    with tempfile.TemporaryDirectory(dir=out.parent, prefix='.replacement-saves-') as tmp:
        staged = Path(tmp) / 'data'
        generate(root, staged)
        out.mkdir()  # exclusively reserve the target before publishing
        staged.replace(out)
    print(out / 'fixture-manifest.json')


if __name__ == '__main__':
    main()
