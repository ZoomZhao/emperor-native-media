# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): **3/6** match all scored `fidelity.py` fields, under load and camera hypotheses. Fixed-clock EXE references exist for all six corpus saves; the first new save's two outputs are byte-identical.

| Save | N = 5 result |
|---|---|
| `zoom/历史战役自动保存_1.sav` | 1 terrain cell and 21 figure fields differ |
| `zoom/历史战役自动存档_2.sav` | match |
| `zoom/载入旧存档自动保存.sav` | match |
| `项羽/.sav` | 4 terrain cells and 10 building identity fields differ |
| `项羽/历史战役自动保存_1.sav` | match |
| `项羽/历史战役自动存档_2.sav` | 4 terrain cells differ |

Regression gate: `make primary-metric UPDATES=9792` and `UPDATES=1000` were **6/6 in Release** on 2026-11-19 before this investigation.

## Current blocker

First failing save differs at N = 1. During load, `0x53EAE0` clears and rebuilds terrain cell 17196; `0x53EBEE` adds `0x20000000` before the first update. The existing ground snapshot projection omits height repair and cannot safely be copied wholesale. The update then changes overlapping pheasant fields at `0x59EB33..4A` without updating their projectile aliases.

The camera rectangle is contradicted for the first save: 826 predicted cells plus one additional draw visit through `0x470E1D` on each of five updates. The other five references each match their predicted rectangle. Investigate the extra draw path and load terrain repair before claiming general fidelity.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view from saved camera coordinates. Five saves match; one has an extra draw visit at `0x470E1D`. The assumption is contradicted there and needs correction. Strict premises withhold it.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see historical reference in SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (OK acknowledgement of the update-24 city notification, observed on this save only), `virtual-filetime`.

## Next step

Fix the first load-time terrain divergence and the extra draw path, then the pheasant field alias; rescore in order and preserve the full-year regression gate.

Known pre-existing failures: real-data `figure-scene-test` N83 placed/components (also baseline `2f0c2ab`); selected-source `app-playback-test` non-admitted process-state assertion (also baseline `188889b`).
