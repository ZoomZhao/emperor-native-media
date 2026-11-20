# Status — ORIGINAL CITY FIDELITY

| Save | Stage 1/2, recorded | Stage 3 observations |
|---|---|---|
| zoom1 | pass | matches through N = 800 |
| zoom2 | pass | matches N = 550; N = 600 differs |
| zoom3 | pass | matches N = 525*; N = 550 differs* |
| xiang1 | pass | N = 637 matches; N = 638 differs |
| xiang2 | pass | N = 102 differs after unmodeled Accept |
| xiang3 | pass | matches through N = 800 |

Recorded Stage 1/2: **59/59** references. Default clocks: **57/59** in the
latest run; zoom2 N = 50 and 100 differ (results can vary by run).
Stage 3 baseline at N = 1000 was **0/6**. *Zoom3 uses four observed Market
clocks. Release 1,000-update gate is **6/6**; full-year and playback passed
before the latest fix.

## Current blocker

Both zoom saves match N = 439; the N = 440 Watchtower action-7 frame reset
was removed to follow `0x4D3BC5`–`0x4D3CC2`, and N = 440 now matches.
Zoom2 matches N = 550 and differs at N = 600. Zoom3 matches N = 525;
N = 550 differs in Market 32 fire risk (port 67, original 0). Rehousing
now subtracts excess departures at `0x4CB1F4→0x591930`; N = 502/503
references and an original write probe are running to confirm the boundary.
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

Confirm the rehouse boundary and trace the Market risk divergence after N = 525.
