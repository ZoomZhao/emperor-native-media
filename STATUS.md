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
Stage 4 checkpoints are **N = 2000, 4000, 6000, 8000, 9792**; a save passes only if every checkpoint matches under recorded-input replay. The reference corpus has 30/30 checkpoints and all six N=2000 repeats match; zoom2 advances to the next campaign city at N=4896, and zoom3 N=9792 uses the victory-boundary hypothesis below. Score pending: zoom1 N=2000, N=4000 and N=6000 pass recorded/default; N=2000 repeat/probe/load SAVs and inputs match. Zoom2 N=2000 is blocked.
Release 1,000-update and full-year gates: **6/6**. Figure-scene passes in Release and UBSan with saved stall parents and original-derived callback expectations.

## Current blocker and next step

All recorded Stage 1–3 checkpoints pass; no recorded divergence remains observed in this corpus. Default-clock zoom2 first differs at N=32; zoom3 next fails at N=400. Both clock sites call `766DA0` / `GetSystemTimeAsFileTime`. The reference clock depends on guest instruction and sleep history, including startup and UI work absent from port state; update count does not determine the sampled values in the current port. No exact default model has been established. Next: reproduce that execution history or supply recorded clock inputs; do not fit a per-save clock. The N=949 harvest callback matches through N=1000; later loaded-farmer cargo return remains unmodeled. The 1,000- and 9,792-update gates are 6/6 and Release playback passes. Evidence: [SAV.md](docs/SAV.md#original-city-fidelity-dialog-replay-and-open-hypotheses).
Stage 4 in progress on `wip/stage4-crop-reset` (uncommitted to main: it fixes the zoom2 N=1632 crop reset at 4C173C but drops the full-year gate to 4/6 at returning harvest farmers, action 13). Next divergence there: zoom2 N=1632 random state three draws behind in monthly event setup (498F72/499227/499244, scenario record 7).

## Open hypotheses

- `dialog-choice-policy`: acknowledge xiang1 N=2302 message 224, xiang3 N=1269 message 220, and zoom3 N=3086 message 224 as notices. All three choices were observed in reference logs; xiang1 continued past N=2302. Verify callback effects against the original.
- `dialog-choice-policy`: acknowledge zoom2 N=4437 message 224 as a notice; a `CITY_STATUS_CHANGE` event immediately precedes it. The OK choice was logged and the run continued; verify its callback effects.
- `dialog-choice-policy`: acknowledge zoom3 N=4080 message 224 as a notice; the preceding `REQUEST` state matches zoom2's N=1632 notice. The OK choice was logged and the run continued; verify its callback effects.
- `dialog-choice-policy`: zoom3 N=4896 message 224 follows `GIFT` state 0/counter 9. Permit-emissary and accept-cash-gift were logged and the run continued; verify their effects.
- `dialog-choice-policy`: acknowledge zoom3 N=6528 message 224 as a notice; the preceding `REQUEST` state 1/counter 1 matches zoom2 N=1632. The OK choice was logged and the run continued; verify its callback effects.
- `dialog-choice-policy`: acknowledge zoom3 N=9333 message 224 as a notice; the preceding `CITY_STATUS_CHANGE` matches zoom2 N=4437. The OK choice was logged and the run continued; verify its callback effects.
- `victory-proceed`: zoom2 reaches a mode-66 victory panel at N=4896; Proceed and "To the city" entered the next campaign city, and the full trajectory continued beyond N=5000. Verify transition effects and subsequent checkpoints.
- `victory-checkpoint-boundary`: capture a checkpoint on the victory panel before Proceed when its update is the target; Proceed leaves zoom3's city for campaign mode 53, preventing the next update hook. Verify the serialized city against an independent original run.
- `dialog-ok-no-state-effect`: N=77/N=24 byte-identical probes show no changes to watched event/financial state; trace the zoom2 N=1632 acknowledgment.
- `dialog-tribute-queue-index`: manager records 1 then 0 select pending event slots 9 then 10; trace other queue shapes.
- `gift-emissary-ui-manager`: observed cash-gift event states and ledger are modeled; trace unbound UI-manager behavior and other relation branches.
- `seasonal-health-no-outbreak`: zoom1/xiang2 byte-identical probes show the N=867 check draws and returns false; bind cached metric and trace outbreak branch.
- `harvest-yield-host-rounding`: host arithmetic matches observed x87 yields; verify boundary values where host and x87 precision may differ. Strict callers can refuse.
- `harvest-festival-static`: saved Festival4 harvest mode is unchanged during replay; trace festival transitions. Strict callers can refuse.
- `scene-original-callback-aggregate`: farmer wait 4CC725/4CC936, inspector road 4CD41A and entertainer return 48B9B0/51D31B explain stale rows in A/B runs; verify the scene-only timeline in the EXE.
- `pheasant-herd-late-timeline`: 0ec49bc matches 59F48D..496; source 3 refuses at N525 slot 285; seeded N500 changes from three old-branch draws to zero. Verify the later sequence in the EXE.
- Other primary-path hypotheses, evidence and verification are retained in [SAV.md](docs/SAV.md#open-primary-path-hypotheses), including house lifecycle, host clocks, trader routing, animal allocation and stall transfer assumptions.
