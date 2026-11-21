# Status — ORIGINAL CITY FIDELITY

Stage pass requires every checkpoint. Cells are recorded/default; P = pass, F = fail, B = blocked.

| Save | Stage 1 | Stage 2 | Stage 3 |
|---|---|---|---|
| zoom1 | P/P | P/P | P/P |
| zoom2 | P/P | P/F | P/F |
| zoom3 | P/P | P/P | P/F |
| xiang1 | P/P | P/P | P/P |
| xiang2 | P/P | P/P | P/P |
| xiang3 | P/P | P/P | P/P |

Stage 3 **6/6 recorded, 4/6 default** (30/30, 24/30 checkpoints); Stage 1 **6/6, 6/6**; Stage 2 **6/6, 5/6**. The 59-reference Stage 1/2 corpus is 59/59 recorded, 56/59 default. Older unlabeled acknowledgments use byte-identical labeled probes; zoom3 recorded Stage 3 uses byte-identical Market-clock probe inputs. The pre-change table was Stage 3 1/6, 1/6 and did not replay choices.
Stage 4 checkpoints are **N = 2000, 4000, 6000, 8000, 9792**; a save passes only if every checkpoint matches under recorded-input replay. Score pending: zoom1 N=2000, N=4000 and N=6000 pass recorded/default; N=2000 repeat/probe/load SAVs and inputs match. Zoom2 N=2000 is blocked.
Release 1,000-update and full-year gates: **6/6**. Figure-scene passes in Release and UBSan with saved stall parents and original-derived callback expectations.

## Current blocker and next step

All recorded Stage 1–3 checkpoints pass. Zoom2 first observed scored mismatch is N=1102: hold 476 stock 0/57 and harvest workers 1/0, farmer 1954 action 9/13 (port/original); N=1000 passes. Bisect and trace the earliest write before fixing it. N=2000 later refuses at update 1817 (`farmer_clock_observation_count`), where the original has two 4C3B8C grow-farmer reads. Its N=1632 message 224 record 0 closes with OK; verify callback and saved effects. Instrumentation reproduces zoom3 N=200 across repeat/probe/load (no Market reads); an earlier zoom3 N=1000 Market probe has four reads and a byte-identical SAV. Default-clock zoom2 first differs at N=32 and zoom3 fails N=400. The 1,000- and 9,792-update gates are 6/6 and Release playback passes. Full trace and hypotheses: [SAV.md](docs/SAV.md#original-city-fidelity-dialog-replay-and-open-hypotheses).

## Open hypotheses

- `dialog-ok-no-state-effect`: N=77/N=24 byte-identical probes show no changes to watched event/financial state; trace the zoom2 N=1632 acknowledgment.
- `dialog-tribute-queue-index`: manager records 1 then 0 select pending event slots 9 then 10; trace other queue shapes.
- `gift-emissary-ui-manager`: observed cash-gift event states and ledger are modeled; trace unbound UI-manager behavior and other relation branches.
- `seasonal-health-no-outbreak`: zoom1/xiang2 byte-identical probes show the N=867 check draws and returns false; bind cached metric and trace outbreak branch.
- `harvest-yield-host-rounding`: host arithmetic matches observed x87 yields; verify boundary values where host and x87 precision may differ. Strict callers can refuse.
- `harvest-festival-static`: saved Festival4 harvest mode is unchanged during replay; trace festival transitions. Strict callers can refuse.
- `scene-original-callback-aggregate`: farmer wait 4CC725/4CC936, inspector road 4CD41A and entertainer return 48B9B0/51D31B explain stale rows in A/B runs; verify the scene-only timeline in the EXE.
- `pheasant-herd-late-timeline`: 0ec49bc matches 59F48D..496; source 3 refuses at N525 slot 285; seeded N500 changes from three old-branch draws to zero. Verify the later sequence in the EXE.
- Other primary-path hypotheses, evidence and verification are retained in [SAV.md](docs/SAV.md#open-primary-path-hypotheses), including house lifecycle, host clocks, trader routing, animal allocation and stall transfer assumptions.
