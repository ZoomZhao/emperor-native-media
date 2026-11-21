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

## Current blocker and next step

All recorded Stage 1–3 checkpoints pass; no recorded divergence remains observed in this corpus. Default-clock zoom2 first differs at N=32 and zoom3 fails N=400. The N=949 harvest callback matches through N=1000; later loaded-farmer cargo return remains unmodeled. The 1,000- and 9,792-update gates are 6/6 and Release playback passes. Full trace and hypotheses: [SAV.md](docs/SAV.md#original-city-fidelity-dialog-replay-and-open-hypotheses).

## Open hypotheses

- `dialog-ok-no-state-effect`: N=77/N=24 byte-identical probes show no changes to watched event/financial state; trace later acknowledgments.
- `dialog-tribute-queue-index`: manager records 1 then 0 select pending event slots 9 then 10; trace other queue shapes.
- `gift-emissary-ui-manager`: observed cash-gift event states and ledger are modeled; trace unbound UI-manager behavior and other relation branches.
- `seasonal-health-no-outbreak`: zoom1/xiang2 byte-identical probes show the N=867 check draws and returns false; bind cached metric and trace outbreak branch.
- `harvest-yield-host-rounding`: host arithmetic matches observed x87 yields; verify boundary values where host and x87 precision may differ. Strict callers can refuse.
- `harvest-festival-static`: saved Festival4 harvest mode is unchanged during replay; trace festival transitions. Strict callers can refuse.
- Other primary-path hypotheses, evidence and verification are retained in [SAV.md](docs/SAV.md#open-primary-path-hypotheses), including house lifecycle, host clocks, trader routing, animal allocation and stall transfer assumptions.
