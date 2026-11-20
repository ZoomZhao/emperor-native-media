# Status — ORIGINAL CITY FIDELITY

## Primary metric

| Save | Stage 1 | Stage 2, recorded | Recorded Stage 3 observations |
|---|---|---|---|
| zoom1 | pass | pass | matches through N = 800 |
| zoom2 | pass | pass | matches N = 350; N = 375 differs |
| zoom3 | pass | pass | matches N = 375*; N = 400 differs |
| xiang1 | pass | pass | matches N = 637; N = 638 differs |
| xiang2 | pass | pass | N = 102 differs after unmodeled Accept |
| xiang3 | pass | pass | matches through N = 800 |

Stage 1 and 2: **6/6** with recorded farmer clocks; all 59 canonical
references pass. Default clocks: **56/59**, with zoom2 N = 32, 50, 100
failing. Stage 3 baseline at N = 1000 was **0/6**. *N = 350 uses four extra
recorded Market clocks. Release 1,000- and 9,792-update gates are **6/6**; Release playback passed.

## Current blocker

Zoom2 matches N = 350 but differs at N = 375 in two pheasant herd targets;
its earliest mismatch is in updates 351–375. Zoom3 matches N = 375 with four
recorded Market clocks; N = 400 differs. Its walker allocated at update 389
uses `0x48B980→0x4189A0` for a 200–249 countdown, currently missing in port.
The N = 1108 farm-carrier refusal was fixed: `0x4C8DB4`/`0x4C8DC8`
leave unrelated owner links intact, and the full-year gate passes.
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
- `stall-food-two-category-split`: N = 347 takes two loads of each of two
  foods; trace other grades and imbalanced stock. Other cases retain the
  `stall-food-pickup-empty` fallback.
- `stall-companion-credit`: 100 units return to a same-quality Market bay;
  trace `0x4D2AF9` and Market+260 for mixed grades and partial capacity.
- `market-host-clock-elapsed`: unrecorded companion clocks use host elapsed
  time; four recorded `0x546A45` values matched the N = 350 reference.
- Other open assumptions and verification steps remain in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).

Finish the full-year gate and bisect zoom2 N = 351–375; repair its first
herd-target divergence, then resume zoom3 at update 389.
