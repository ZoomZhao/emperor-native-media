# Status — ORIGINAL CITY FIDELITY

## Primary metric

| Save | Stage 1 | Stage 2, recorded | Recorded Stage 3 observations |
|---|---|---|---|
| zoom1 | pass | pass | matches through N = 800 |
| zoom2 | pass | pass | matches N = 350; N = 400 differs |
| zoom3 | pass | pass | matches N = 325; N = 346 differs |
| xiang1 | pass | pass | matches N = 637; N = 638 differs |
| xiang2 | pass | pass | N = 102 differs after unmodeled Accept |
| xiang3 | pass | pass | matches through N = 800 |

Stage 1 and 2: **6/6** with recorded farmer clocks; all 59 canonical
references pass. Default clocks: **56/59**, with zoom2 N = 32, 50, 100
failing. Stage 3 baseline at N = 1000 was **0/6**. Release primary-path
runs: **6/6 at 1,000 and 9,792 updates**; app playback passed.

## Current blocker

The next recorded-clock divergence is zoom3 between N = 326 and 346.
By N = 346 the EXE has dispatched station 458's resource-25 carrier and two
carts, while `station-cargo-permission-denied` suppresses them; the resulting
three RNG draws also alter a pheasant destination. Trace `0x5DDD30`, supplier
search `0x5DE130`, permission `0x443BA0`, and allocation `0x4EA050` to locate
the first write. At N = 347 a separate later divergence is confirmed: Market
pickup `0x4E3C70`/`0x5464E0` withdraws food and `0x546960` creates four
companions; the instrumented N = 350 save matches the uninstrumented one.
Xiang2's N = 102 treasury/accounting difference follows an unmodeled choice.
The known figure-scene refusal expectation awaits a user decision.

## Open hypotheses and next step

- `farmer-host-clock-elapsed`: allocation clocks advance with host monotonic
  time; compare against original per-call clocks. Recorded replay is checked.
- `animal-registry-creation-order`: load order plus appended births matches
  zoom2 N = 261; trace removals and empty-vector rebuild.
- `fresh-figure-heap-zero`: the reference allocator zeroed observed new
  figures; trace heap reuse and compare Windows.
- `station-cargo-permission-denied` and `stall-food-pickup-empty` are
  contradicted by the Stage 3 observations above; replace their affected paths.
- Other open assumptions and verification steps remain in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses).

Finish the station trace and first-divergence bisection, implement that path,
then rescore the corpus and proceed to the next recorded-clock divergence.
