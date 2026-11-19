# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): **4/6** match all scored `fidelity.py` fields, under load and camera hypotheses. Fixed-clock EXE references exist for all six corpus saves; the first new save's two outputs are byte-identical.

| Save | N = 5 result |
|---|---|
| `zoom/历史战役自动保存_1.sav` | match (extra draw visit not yet modeled) |
| `zoom/历史战役自动存档_2.sav` | match |
| `zoom/载入旧存档自动保存.sav` | match |
| `项羽/.sav` | 1 terrain cell differs |
| `项羽/历史战役自动保存_1.sav` | match |
| `项羽/历史战役自动存档_2.sav` | 1 terrain cell differs |

Regression gate: `make primary-metric UPDATES=1000` is **6/6 in Release** with the ground hypothesis. The full-year gate was 6/6 before that change and must be rerun.

## Current blocker

First remaining failing save is `项羽/.sav` at N = 1: terrain cell 16970 retains `0x200` in the port, while load prepass `0x53EB18` clears it in the EXE. The earlier vacant-house type mismatch was fixed at the `0x519F30` → `0x519060` redraw. The first `zoom` save now matches at N = 1 and N = 5 after the load-ground hypothesis and the `0x59EB33..4A` pheasant alias fix.

The camera rectangle is contradicted for the first save: 826 predicted cells plus one additional draw visit through `0x470E1D` on each of five updates. The other five references each match their predicted rectangle. Investigate the extra draw path and load terrain repair before claiming general fidelity.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Ground: `load-ground-derived-flags` models two load prepasses with default-mode `0x4740D0` height repair and applies direct elevation bits; it preserves `0x200` and paired-cliff bits. All six N = 5 references support the bounded bits, but two retain a `0x200` difference. Trace pass count, other modes and paired writers; strict premises withhold it.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view from saved camera coordinates. Five saves match; one has an extra draw visit at `0x470E1D`. The assumption is contradicted there and needs correction. Strict premises withhold it.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see historical reference in SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (OK acknowledgement of the update-24 city notification, observed on this save only), `virtual-filetime`.

## Next step

Correct the load-time `0x200` write for `项羽/.sav` and the extra draw path, then preserve the full-year regression gate.

Known pre-existing failures: real-data `figure-scene-test` N83 placed/components (also baseline `2f0c2ab`); selected-source `app-playback-test` non-admitted process-state assertion (also baseline `188889b`).
