# Status — ORIGINAL CITY FIDELITY

Stage pass requires every checkpoint. Cells are recorded/default; P = pass, F = fail, B = blocked.

| Save | Stage 1 | Stage 2 | Stage 3 |
|---|---|---|---|
| zoom1 | P/P | P/P | P/P |
| zoom2 | P/P | P/F | F/F |
| zoom3 | P/P | P/P | P/F |
| xiang1 | P/P | P/P | P/P |
| xiang2 | P/P | P/P | P/P |
| xiang3 | P/P | P/P | P/P |

Stage 3 **5/6 recorded, 4/6 default** (29/30, 24/30 checkpoints); Stage 1 **6/6, 6/6**; Stage 2 **6/6, 5/6**. The 59-reference Stage 1/2 corpus is 59/59 recorded, 56/59 default. Older unlabeled acknowledgments use byte-identical labeled probes; zoom3 recorded Stage 3 uses byte-identical Market-clock probe inputs. The pre-change table was Stage 3 1/6, 1/6 and did not replay choices.

## Current blocker and next step

Zoom2's permit/accept at N=816 is replayed with its event state and distinct cash-income bucket. The seasonal health RNG draw at N=867 is modeled; all six saves match there and five match at N=900 with recorded inputs. Zoom2 differs in crop/industry at N=900; bisect N=868–900 and trace the first original write. Full trace and hypotheses: [SAV.md](docs/SAV.md#original-city-fidelity-dialog-replay-and-open-hypotheses).

## Open hypotheses

- `dialog-ok-no-state-effect`: N=77/N=24 byte-identical probes show no changes to watched event/financial state; trace later acknowledgments.
- `dialog-tribute-queue-index`: manager records 1 then 0 select pending event slots 9 then 10; trace other queue shapes.
- `gift-emissary-ui-manager`: observed cash-gift event states and ledger are modeled; trace unbound UI-manager behavior and other relation branches.
- `seasonal-health-no-outbreak`: zoom1/xiang2 byte-identical probes show the N=867 check draws and returns false; bind cached metric and trace outbreak branch.
- Other primary-path hypotheses, evidence and verification are retained in [SAV.md](docs/SAV.md#open-primary-path-hypotheses), including house lifecycle, host clocks, trader routing, animal allocation and stall transfer assumptions.
