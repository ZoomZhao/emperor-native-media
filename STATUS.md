# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): **6/6** match all scored `fidelity.py` fields, under load and camera hypotheses. Fixed-clock EXE references exist for all six corpus saves; the first new save's two outputs are byte-identical.

| Save | N = 5 result |
|---|---|
| `zoom/历史战役自动保存_1.sav` | match |
| `zoom/历史战役自动存档_2.sav` | match |
| `zoom/载入旧存档自动保存.sav` | match |
| `项羽/.sav` | match |
| `项羽/历史战役自动保存_1.sav` | match |
| `项羽/历史战役自动存档_2.sav` | match |

Stage 2 (N = 100): **3/6**. All six match at N = 10. First mismatch: `zoom/载入旧存档自动保存.sav` at 24, `zoom/历史战役自动存档_2.sav` at 32, `项羽/.sav` at 77; the other three match at 100. References and reproduction manifest: `.local/stage2/`.

Regression gate: `make primary-metric UPDATES=1000` and `UPDATES=9792` are **6/6 in Release** with the current hypotheses.

## Current blocker

`labor.growthCursor` at update 24 on `zoom/载入旧存档自动保存.sav` (N = 23 matches every field): original 20, port 21. The original `0x590E1E → 0x4ADFB0` stores the cursor at `0x4AE08F` (`0x1311FA8`) over a zero-based 26-entry house vector whose index 0 is a real house; the port prepends a synthetic entry (`original_building_update.hpp:3079`).

The camera cell sets match all six traces at N = 1..5 and N = 100; first-occurrence draw order differs on four saves.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Ground: `load-ground-derived-flags` models two load prepasses with default-mode `0x4740D0` height repair and applies direct elevation bits; it preserves paired-cliff bits and clears `0x200` only for a bare former elevation cell with no higher neighbour. All six N = 5 references support the bounded bits. Trace pass count, other modes and paired writers; strict premises withhold it.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view. `saved-camera-draw-edge` adds the observed elevation visit via `0x470E1D` at the lower-left boundary. All six N = 1..5 cell sets match; order differs on four, and the visited-mask gate needs tracing. Strict premises withhold both.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see historical reference in SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (OK acknowledgement of the update-24 city notification, observed on this save only), `virtual-filetime`.

## Next step

Recover draw order and the `0x470E1D` visited-mask gate, then measure Stage 2 at N = 100.

Known failures: real-data `figure-scene-test` now reaches N500 in source 3 where the test expects a CRT refusal at N314; the corrected pheasant herd-link branch moves that boundary, but the later original sequence is not verified. Its N83 placed/components assertion also failed at baseline `2f0c2ab`. Selected-source `app-playback-test` has a separate non-admitted process-state assertion, also present at baseline `188889b`.
