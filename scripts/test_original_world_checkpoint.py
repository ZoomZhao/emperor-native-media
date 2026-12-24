#!/usr/bin/env python3
"""Build and exercise original-world disk checkpoints outside source/GameData.

Only explicitly named SAV inputs are read, through a per-process optional root.
This program never launches the original game or a GUI and never uses ASan.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

# These runtime fields postdate the frozen world wire format. They are not
# encoded or restored; adding them requires a separately reviewed wire version.
UNCOVERED = {
    'OriginalBuildingImageInputs': 'fillArt',
    'OriginalBuildingAnimationInputs': 'stock',
    'OriginalFigure': (
        'traderTransactionMode traderTransactionTimer traderSold traderLedgerIndex marketPickupCount '
        'marketPickupSources marketPickupAmounts palaceCompletedJobs combatOpponent emissaryPayload'),
    'OriginalFigureSavedServices': 'traderLedgers traderLedgerCursor',
    'OriginalFigurePopulation': 'rehousedExcess',
    'OriginalFigureBuildingLink::CropDelivery': 'progress monthly harvestYield',
    'OriginalBuildingFormation': 'animalCenter',
    'OriginalBuildingUpdateContext::DisasterServices': 'fireNotices fireNoticeCooldown destroyedSlotUnreservedHypothesis',
    'OriginalCombinedState': 'activeGoals goalCompletionObserved canalWork resourceRedraws palaceWork bankruptcyObserved',
    'OriginalFigureBuildingLink': (
        'stallSupplier traderPriceBonus marketFoodPolicy marketFoodGrade canalPartWorker canalConstruction canalCampWorkers quarryCartCount nextBuilding taxService '
        'marketPendingFoods marketServedFoods'),
    'OriginalFigureStoragePolicy': 'tradeCursor',
    'OriginalFigureUpdateContext': (
        'tradeBridge wellRankedReturn traderStationGoodsHypothesis canalWorkDuration stallFoodPickupEmptyHypothesis '
        'stockpiles foodStockpiles silkStockpiled finishedHolds traderScenarioNetworkMode harvestProductionDelta house6RoadVirtualHypothesis '
        'flameSpeed3EligibleHypothesis animalRegistry traderExportLimitHypothesis '
        'stationPartialReturnHypothesis stallParents marketClockReads marketClockCursor '
        'marketClockSample routeTerrainClasses quarryRoadDistance quarryExtractions treeExtractions stoneArrivalDestinationHypothesis canalWaitingParts canalAssignedJobs canalJobRoads canalCompletionRoots canalWorkPhase canalTravelJobs canalActiveJobs animalRegion '
        'effectViewportCenter effectViewportRequired inspectorFireRegistry inspectorFireFields palaceTimberRequests palaceTimberBalances palaceTimberReady '
        'palaceStageTwoDuration palaceLaborerLimit palaceJobsPerWorkerLimit palaceLaborFirstPhase banditIgnite criminalFallback'),
    'OriginalBuildingUpdateInputs': 'serialLowWord menagerieAnimals sentimentFoodDelay sentimentBuildingWeight',
    # Accounting::Buckets is a single omitted optional containing all of these
    # current and previous-year ledger values, including scratch/reset words.
    'OriginalBuildingUpdateContext::Accounting': 'buckets diplomaticFeeRaised goodsWithdrawalSlot',
    'OriginalBuildingUpdateContext::Labor': (
        'sentimentReached350 previousSentiment monthlyFoodConsumed debtMonths monthlyTimerActive '
        'monthlyTimerRemaining sentimentTaxable sentimentShortages sentimentReason sentimentHouseRating '
        'sentimentBuildingPercent sentimentNoticeDirty sentimentEventAdjustment'),
    'OriginalBuildingUpdateContext::Trade::Partner::Relation': 'price previousPrice pendingRequests',
    'OriginalBuildingUpdateContext::Trade::Partner': 'quotaUsed basePrice access cashGiftDivisor',
    'OriginalBuildingUpdateContext::CycleTail': 'populationHistory healthHighPopulation healthHerbalistPopulation healthScratch11392 healthScratch12067 monthlyProduction previousMonthArrivals monthlyStatistics annualUiFlag annualManagerFlag annualHouseRegistryFlag annualHousePopulation annualElitePopulation',
    'OriginalBuildingUpdateContext': (
        'lastFireLocation fireLocationSerial '
        'freshFigureHeapZero farmerClockReads farmerClockCursor serviceCombinedRating warehouseFoodFlags warehouseResourceFlags '
        'monthlyRolloverHypotheses partnerEventHypotheses landTraderDispatch scenarioPartnerConflict '
        'previousYearProduction sentimentHypotheses sentimentTaxTable scenarioMonthCounter '
        'inactiveHouseRegistryHypothesis farmerClockSample stationNetworkMode harvestFestivalDeity '
        'harvestYieldHostRounding houseRegistry monumentRegistry monumentDefinitions genericMonumentStages academyPaperEnabled'),
    'OriginalCombinedProcessInputs': (
        'freshFigureHeapZero animalSpawnMissHypothesis singleMillFoodHypothesis '
        'stationCargoDeniedHypothesis stallFoodPickupEmptyHypothesis wellRankedReturn '
        'sentimentHypotheses partnerEventHypotheses landTraderDispatch monthlyRolloverHypotheses '
        'savedFlameAnimationFromCell savedRuinRoadIdentity animalRegistryOrderHypothesis '
        'house6RoadVirtualHypothesis traderExportLimitHypothesis stationPartialReturnHypothesis '
        'destroyedSlotUnreservedHypothesis inactiveHouseRegistryHypothesis diplomacyShortRoutes'),
    'OriginalMapCamera': 'zoom',
}

# App world v2 appends every UNCOVERED field except these. Callbacks are host
# process state; the pass scratch pointers are reset when a pass commits,
# and v2 refuses a world in which they are still set.
V2_TRANSIENT = {
    # The menu observes ingredient IDs on live pickup/delivery only. Neither
    # the simulation nor old checkpoint readers require this UI history.
    'OriginalFigureBuildingLink': ['marketPendingFoods', 'marketServedFoods'],
    # The live locator starts empty on load, even if a popup count was saved.
    'OriginalBuildingUpdateContext': ['farmerClockSample', 'genericMonumentStages', 'lastFireLocation', 'fireLocationSerial'],
    'OriginalFigureUpdateContext': ['marketClockSample', 'harvestProductionDelta', 'quarryExtractions', 'treeExtractions',
                                    'palaceTimberRequests', 'palaceTimberBalances', 'palaceTimberReady',
                                    'palaceStageTwoDuration', 'palaceLaborerLimit', 'palaceJobsPerWorkerLimit', 'palaceLaborFirstPhase',
                                    'banditIgnite', 'criminalFallback'],
    'OriginalMapCamera': ['zoom'],
}
# The bridge is rebuilt from the authoritative city treasury before every pass.
V2_RECORD_DERIVED = {'OriginalFigureTradeBridge': ['treasuryAtPassStart']}
V2_APP_FIELDS = ['world', 'sourceKind', 'loadHypotheses', 'campaign', 'victoryProceeded', 'opening', 'construction', 'pendingFireNotices']

UNCOVERED_ANNUAL_FINANCE = (
    'tribute otherIncome11440 otherIncome11061 exports expense11400 expense11161 '
    'expense10534 expense10514 imports priorTax priorWages priorExports priorImports '
    'priorExpense10514 priorExpense11400 priorExpense11161 priorExpense10534 '
    'priorIncome11440 priorIncome11061 priorTribute taxScratchA taxScratchB '
    'misc11125 priorMisc11121 reset11109 reset11113 reset11133 reset11137 reset10526'
).split()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mode', choices=['release', 'undefined'], default='release')
    p.add_argument('--build-dir', type=Path, required=True)
    p.add_argument('--source', action='append', default=[])
    p.add_argument('--base-source', action='append', default=[])
    p.add_argument('--retired-source', action='append', default=[])
    p.add_argument('--campaign-source', action='append', default=[])
    p.add_argument('--legacy', action='store_true')
    a = p.parse_args()
    repo = Path(__file__).resolve().parents[1]
    build = a.build_dir.resolve()
    data = os.environ.get('EMPEROR_GAMEDATA_ROOT')
    if not a.build_dir.is_absolute() or build == repo or repo in build.parents:
        p.error('absolute, fresh build directory outside source required')
    if data and (build == Path(data).resolve() or Path(data).resolve() in build.parents):
        p.error('outputs must remain outside GameData')
    build.mkdir(parents=True, exist_ok=False)
    flags = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror']
    if a.mode == 'undefined':
        flags += ['-g', '-fsanitize=undefined', '-fno-sanitize-recover=all']
    env = dict(os.environ)
    env.pop('EMPEROR_GAMEDATA_ROOT', None)
    if a.mode == 'undefined':
        env['UBSAN_OPTIONS'] = 'halt_on_error=1:print_stacktrace=1'
    jobs = []
    # Includes inline units and the exact frozen wire-schema, plus UI consumer.
    sources = [f for folder in ['game_lab', 'file_io/include'] for f in (repo / folder).rglob('*')
               if f.is_file() and f.suffix in ('.cpp', '.hpp', '.inc', '.mm', '.py', '.sh')]
    sources += [Path(__file__).resolve()]
    hashes = {str(f.relative_to(repo)): hashlib.sha256(f.read_bytes()).hexdigest() for f in sources}

    def run(argv, label, environment=env):
        start = datetime.now(timezone.utc).isoformat()
        with (build / (label + '.stdout')).open('x') as out, (build / (label + '.stderr')).open('x') as err:
            result = subprocess.run(list(map(str, argv)), cwd=repo, env=environment, stdout=out, stderr=err, timeout=1200)
        jobs.append(dict(name=label, argv=list(map(str, argv)), exit=result.returncode,
                         started_utc=start, finished_utc=datetime.now(timezone.utc).isoformat()))
        print(json.dumps({'name': label, 'exit': result.returncode}), flush=True)
        if result.returncode:
            raise RuntimeError(label + ': ' + (build / (label + '.stderr')).read_text()[-3000:])

    def compile_file(name):
        obj = build / (name.replace('/', '_') + '.o')
        run(['/usr/bin/clang++', *flags, '-c', repo / 'game_lab' / (name + '.cpp'), '-o', obj], name.replace('/', '_') + '-compile')
        return obj

    error = None
    helpers = ['original_map', 'original_terrain', 'original_ground', 'original_save', 'original_pak',
               'resource_root', 'sg3', 'map_reference', 'app/map_surface', 'app/map_surface_preview', 'app/city_playback']
    tests = ['original_world_checkpoint_codec_tests', 'original_world_checkpoint_io_tests', 'original_world_checkpoint_composition_tests', 'app/original_world_checkpoint_tests']
    if a.legacy:
        tests += ['original_kernel_contract_tests', 'original_market_base_codec_tests', 'original_building_update_tests',
                  'original_market_transfer_tests', 'original_house_goods_contract_tests', 'native_city_context_tests',
                  'native_population_wire_tests', 'native_city_contract_tests', 'native_session_tests', 'original_figure_tests',
                  'app/city_notifications_tests', 'app/map_surface_tests', 'original_food_contract_composition_tests']
    try:
        # Compare declarations obtained from current source, not merely encode
        # and decode visitors agreeing with each other about omitted members.
        inspect = build / 'coverage.cpp'
        inspect.write_text('#include "' + str(repo / 'game_lab/original_world_checkpoint_codec.hpp') + '"\n')
        run(['/usr/bin/clang++', '-std=c++17', '-fsyntax-only', '-Xclang', '-ast-dump', '-Xclang', '-ast-dump-filter=game_lab', inspect], 'declarations')
        records, stack, identities = {}, [], {}
        for line in (build / 'declarations.stdout').open():
            m = re.match(r'^([ |`-]*)([A-Za-z][A-Za-z0-9_]*)\s+(.*)$', line)
            if not m:
                continue
            depth, kind, body = len(m[1]), m[2], m[3].rstrip()
            while stack and depth <= stack[-1]['depth']:
                stack.pop()
            if kind == 'CXXRecordDecl' and ' definition' in body:
                n = re.search(r'\b(struct|class|union)\s+([\w:]+)\s+definition', body)
                name = n[2] if n else '<anonymous>'
                full = '::'.join([v['name'] for v in stack if v['name'] != '<anonymous>'] + [name])
                parent = re.search(r' parent (0x[0-9a-f]+)', body)
                if parent and parent[1] in identities:
                    full = identities[parent[1]] + '::' + name
                identities[body.split()[0]] = full
                record = dict(name=name, depth=depth, fields=[])
                stack.append(record)
                if name != '<anonymous>' and ' implicit ' not in body:
                    records[full] = record
            elif kind == 'FieldDecl' and stack:
                q = re.search(r"\s'([^']*)'", body)
                if q:
                    name = body[:q.start()].split()[-1]
                    if re.match(r'^\w+$', name):
                        stack[-1]['fields'].append(name)
        schema = (repo / 'game_lab/original_world_checkpoint_fields.inc').read_text()
        expected = {m[1]: re.findall(r'v.field\(\d+,x\.(\w+)\)', m[2]) for m in re.finditer(r'worldFields\(V& v,([\w:]+)& x\)\{(.*?)\n\}', schema, re.S)}
        # Animation stock is an optional field in the v2 direct record; v1 remains six fields.
        expected['OriginalBuildingAnimationInputs'].remove('stock')
        uncovered = {name: fields.split() for name, fields in UNCOVERED.items()}
        mismatches = {}
        for name, fields in expected.items():
            actual = records.get(name, {}).get('fields')
            # The playback optimization moved these same fields to a base
            # class; the frozen wire still writes figures first, then the base.
            if name == 'OriginalFigureUpdateContext' and actual == ['figures']:
                base = records.get('OriginalFigureUpdateFields', {}).get('fields')
                actual = actual + base if base is not None else None
            excluded = uncovered.get(name, [])
            if actual is None or any(field not in actual for field in excluded) or [field for field in actual if field not in excluded] != fields:
                mismatches[name] = dict(expected=fields, actual=actual, uncovered=excluded)
        for name in uncovered.keys() - expected.keys():
            mismatches[name] = dict(error='uncovered record is absent from the frozen schema')
        buckets = records.get('OriginalBuildingUpdateContext::Accounting::Buckets', {}).get('fields')
        if buckets != UNCOVERED_ANNUAL_FINANCE:
            mismatches['OriginalBuildingUpdateContext::Accounting::Buckets'] = dict(
                expected_uncovered=UNCOVERED_ANNUAL_FINANCE, actual=buckets)
        implementation = (repo / 'game_lab/original_world_checkpoint_codec.cpp').read_text()
        remainder = re.search(r'worldFields\(V& v,Remainder& x\)\{(.*?)\nstruct Writer', implementation, re.S)
        remainder_fields = re.findall(r'v.field\(\d+,x.f\.(\w+)\)', remainder[1]) if remainder else []
        if remainder_fields != [f for f in expected['OriginalFigureUpdateContext'] if f != 'figures']:
            mismatches['section5-remainder'] = dict(actual=remainder_fields)
        v2 = {}
        for line in (repo / 'game_lab/original_world_checkpoint_fields_v2.inc').read_text().splitlines():
            m = re.fullmatch(r'template<class V> void (worldExtra|worldFields)\(V& v,([\w:]+)& x\)\{(.*)\}', line)
            if m:
                body = m[3]
                fixed = re.match(r'v\.record\((\d+)\);', body)
                evolving = re.match(r'const auto fields=v\.evolvingRecord\((\d+),(\d+),[^;]+\);', body)
                fields = re.findall(r'v\.field\((\d+),x\.(\w+)\);', body)
                if fixed:
                    count = int(fixed[1])
                elif evolving:
                    count = int(evolving[2])
                    guarded = [int(n) for n in re.findall(r'if\(fields>=(\d+)\)v\.field', body)]
                    if guarded != list(range(int(evolving[1]) + 1, count + 1)):
                        mismatches['v2-extensions:' + m[2]] = dict(actual=guarded)
                else:
                    count = None
                if [int(n) for n, _ in fields] != list(range(1, len(fields) + 1)) or count != len(fields):
                    mismatches['v2:' + m[2]] = dict(error='field ids or count')
                v2[(m[1], m[2])] = [f for _, f in fields]
        if not re.search(r'case 3:.*?if\(v.v2\).*?worldExtra\(v,s.city\);.*?break;', implementation, re.S):
            mismatches['v2-city-section'] = 'combined extras are absent'
        for name, excluded in uncovered.items():
            actual = records.get(name, {}).get('fields') or []
            if name == 'OriginalFigureUpdateContext':
                actual = actual + (records.get('OriginalFigureUpdateFields', {}).get('fields') or [])
            transient = V2_TRANSIENT.get(name, [])
            want = [f for f in actual if f in excluded and f not in transient]
            if name == 'OriginalFigure':
                # Preserve the existing v2 append order, independent of the C++ declaration order.
                want.remove('combatOpponent')
                want.append('combatOpponent')
            if name == 'OriginalCombinedState':
                want.remove('bankruptcyObserved')
                want.append('bankruptcyObserved')
            if name == 'OriginalBuildingUpdateInputs':
                want.remove('menagerieAnimals')
                want.append('menagerieAnimals')
            if name == 'OriginalBuildingAnimationInputs':
                want.remove('stock')
                if not re.search(r'if\(count>=7\)v\.field\(7,x\.stock\)', schema):
                    mismatches['v2-animation-stock'] = 'guarded direct field is absent'
            if v2.get(('worldExtra', name), []) != want or any(f not in excluded for f in transient):
                mismatches['v2-extra:' + name] = dict(expected=want, actual=v2.get(('worldExtra', name)))
        for (kind, name), fields in v2.items():
            actual = records.get(name, {}).get('fields')
            derived = V2_RECORD_DERIVED.get(name, [])
            if kind == 'worldFields' and (name in expected or actual is None or
                    any(f not in actual for f in derived) or [f for f in actual if f not in derived] != fields):
                mismatches['v2-record:' + name] = dict(expected=actual, actual=fields, derived=derived)
        if records.get('OriginalAppWorld', {}).get('fields') != V2_APP_FIELDS:
            mismatches['v2-section15'] = dict(actual=records.get('OriginalAppWorld', {}).get('fields'))
        coverage = dict(records=len(expected), direct_fields=sum(map(len, expected.values())),
                        v2_records=len(v2), v2_fields=sum(map(len, v2.values())), v2_transient=V2_TRANSIENT,
                        uncovered=uncovered, uncovered_annual_finance=UNCOVERED_ANNUAL_FINANCE,
                        uncovered_reason='Outside the v1 wire format. The App reconstructs partner resource access from the bound SAV and saved city status.', mismatches=mismatches)
        (build / 'coverage.json').write_text(json.dumps(coverage, indent=2) + '\n')
        if mismatches or not expected:
            raise RuntimeError('current declarations differ from the reviewed persistent wire schema')
        with ThreadPoolExecutor(max_workers=2) as pool:
            objects = dict(zip(helpers + tests, pool.map(compile_file, helpers + tests)))
        for name in tests:
            label = name.replace('/', '_')
            binary = build / label
            run(['/usr/bin/clang++', *flags, objects[name], *[objects[h] for h in helpers], '-framework', 'CoreGraphics', '-framework', 'CoreFoundation', '-lz', '-o', binary], label + '-link')
            argv = [binary]
            if name in ['original_world_checkpoint_io_tests', 'original_world_checkpoint_composition_tests', 'app/map_surface_tests']:
                argv.append(build / (label + '-output'))
            run(argv, label)
        if a.legacy:
            run([build / 'original_figure_tests', '--timeline-mode', 'combined', '--city-clocks', '0,0,0,0,0,0,0,0,0,0'], 'combined-authored')
        if data and (a.source or a.base_source or a.retired_source or a.campaign_source):
            real_env = dict(env, EMPEROR_GAMEDATA_ROOT=data)
            if a.source:
                run([build / 'app_original_world_checkpoint_tests', build / 'real-world', *a.source], 'real-world', real_env)
            if a.campaign_source:
                run([build / 'app_original_world_checkpoint_tests', build / 'real-campaign', '--campaign', *a.campaign_source], 'real-campaign', real_env)
            for kind, names in [('base', a.base_source), ('retired', a.retired_source)]:
                if names:
                    run([build / 'app_original_world_checkpoint_tests', build / ('real-' + kind), '--' + kind, *names], 'real-' + kind, real_env)
        else:
            print(json.dumps({'SKIP': 'EMPEROR_GAMEDATA_ROOT unset or no explicit source paths'}), flush=True)
    except (OSError, RuntimeError, subprocess.SubprocessError) as e:
        error = str(e)
    stable = all((repo / f).is_file() and hashlib.sha256((repo / f).read_bytes()).hexdigest() == h for f, h in hashes.items())
    report = dict(mode=a.mode, passed=error is None and stable, error=error, source_stable=stable,
                  source_sha256=hashes, jobs=jobs, original_game_executed=False, GUI_executed=False, ASan=False)
    (build / 'verification.json').write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n')
    print(json.dumps({'passed': report['passed'], 'error': error, 'report': str(build / 'verification.json')}), flush=True)
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
