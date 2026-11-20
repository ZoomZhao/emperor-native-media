# Status — ORIGINAL CITY FIDELITY

| Save | Stage 1/2, recorded | Stage 3 observations |
|---|---|---|
| zoom1 | pass | matches through N = 800 |
| zoom2 | pass | matches N = 562; N = 575 differs |
| zoom3 | pass | matches N = 550*; N = 575 differs* |
| xiang1 | pass | N = 637 matches; N = 638 differs |
| xiang2 | pass | N = 102 differs after unmodeled Accept |
| xiang3 | pass | matches through N = 800 |

Recorded Stage 1/2: **59/59** references. Default clocks: **56/59** in the
latest run; zoom2 N = 32, 50 and 100 differ (results vary by run).
Stage 3 baseline at N = 1000 was **0/6**. *Zoom3 uses four Market clocks
observed through N = 600; the probed N = 600 save matches the reference.
Release 1,000-update gate is **6/6**; full-year and playback passed
before the latest fix.

## Current blocker

Both zoom saves match N = 439; the N = 440 Watchtower action-7 frame reset
was removed to follow `0x4D3BC5`–`0x4D3CC2`, and N = 440 now matches.
Both zoom saves match N = 550 and differ at N = 575 in Watchtower state
and RNG; zoom2 also matches N = 562. At N = 571 its original Watchtower
chooses its current road cell while the port chooses `(29,37)`. N = 570/571
references and a road-query probe are running.
Rehousing subtracts excess departures at `0x4CB1F4→0x591930` (confirmed N = 503). Inspector
stall visits now redirect at `0x4B38C0→0x490700` (N = 549 trace); earlier
N = 502/503 and N = 548/549 references are being scored.
Xiang2's treasury/accounting change follows an unmodeled player choice. The
known figure-scene refusal expectation awaits a user decision.

## Open hypotheses and next step

- `farmer-host-clock-elapsed`: per-allocation host clocks approximate the
  original; compare the actual clock rate and epoch. Recorded replay is checked.
- `animal-registry-creation-order`: load order plus appended births matches
  zoom2 N = 261; trace removals and empty-vector rebuild.
- `animal-spawn-missed-candidates`: without a saved center, candidates are
  assumed unusable; trace a successful birth from that state.
- `fresh-figure-heap-zero`: the reference allocator zeroed observed figures;
  trace heap reuse and compare Windows.
- `station-import-unique-warehouse`: N = 338 has one eligible reachable
  warehouse; verify registry and route tie order with multiple sources.
- `stall-food-two-category-split`: N = 347 takes two loads of each of two
  foods; trace other grades and imbalanced stock. `stall-food-pickup-empty`
  assumes unbound selections find no food; trace those selections.
- `stall-companion-credit`: 100 units return to a same-quality Market bay;
  trace `0x4D2AF9` and Market+260 for mixed grades and partial capacity.
- `market-host-clock-elapsed`: unrecorded clocks use host elapsed time; four
  recorded `0x546A45` values match through N = 500.
- Other assumptions remain in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).

Find the earliest recorded divergence after N = 550 in the zoom saves.
