# Status — ORIGINAL CITY FIDELITY

## Primary metric

| Save | Stage 1 | Stage 2, recorded | Recorded Stage 3 observations |
|---|---|---|---|
| zoom1 | pass | pass | matches through N = 800 |
| zoom2 | pass | pass | matches N = 350; N = 400 differs |
| zoom3 | pass | pass | matches N = 346; N = 350 differs |
| xiang1 | pass | pass | matches N = 637; N = 638 differs |
| xiang2 | pass | pass | N = 102 differs after unmodeled Accept |
| xiang3 | pass | pass | matches through N = 800 |

Stage 1 and 2: **6/6** with recorded farmer clocks; all 59 canonical
references pass. Default clocks: **56/59**, with zoom2 N = 32, 50, 100
failing. Stage 3 baseline at N = 1000 was **0/6**. Release primary-path
runs: **6/6 at 1,000 and 9,792 updates**; app playback passed.

## Current blocker

Zoom3 N = 346 now matches: station 458 imports resource 25 after the
single-player `0x443BA0` permission check; `0x5DE130` selects Warehouse 472,
and `0x4EA050`/`0x4CBA70` allocate its carrier and two carts at update 338.
N = 350 still differs: at update 347 Market pickup `0x4E3C70`/`0x5464E0`
withdraws food and `0x546960` creates four companions. The original
instrumented N = 346 and N = 350 saves match uninstrumented references.
Xiang2's N = 102 treasury/accounting difference follows an unmodeled choice.
The known figure-scene refusal expectation awaits a user decision.

## Open hypotheses and next step

- `farmer-host-clock-elapsed`: allocation clocks advance with host monotonic
  time; compare against original per-call clocks. Recorded replay is checked.
- `animal-registry-creation-order`: load order plus appended births matches
  zoom2 N = 261; trace removals and empty-vector rebuild.
- `fresh-figure-heap-zero`: the reference allocator zeroed observed new
  figures; trace heap reuse and compare Windows.
- `station-import-unique-warehouse`: the N = 338 search has one eligible,
  reachable warehouse; verify registry and route tie order with multiple sources.
  Other station dispatches retain `station-cargo-permission-denied`.
- `stall-food-pickup-empty` is contradicted by the N = 347 trace; replace it.
- Other open assumptions and verification steps remain in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).

Finish the N = 337/338 scores, rescore Stage 3 and implement the N = 347
Market pickup, preserving per-allocation clock observations.
