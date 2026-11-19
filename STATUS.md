# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): original SAVs matching the original EXE on every scored `fidelity.py` field after five city updates. **0/6**; only `Save/zoom/载入旧存档自动保存.sav` has an emulator script so far, and it diverges. The other five are unmeasured.

Regression gate: `make primary-metric UPDATES=9792` was 6/6 in Release and UBSan on 2026-11-03; rechecked 6/6 at 1000 updates on 2026-11-19. The pheasant fix exposed later cell-sharing refusals; full-year recheck is in progress.

Emulator reference (`--fixed-clock`, `emu_spike/scripts/load_first_save_ack.json`, `cd9a3a4`): two N = 5 runs are byte-identical; N = 100 reaches its target and saves (about 7 min end to end). After correcting the pheasant herd predicate, N = 1..5 RNG and type-76 fields agree. At N = 5: buildings 23659/23659, labor 20/20, figure state 7036/7040, images 128/128, type-76 10/10, formation 60/60, RNG 2/2.

## Current blocker

At N = 1, figure cell links 237/238 differ after drawing; N = 2..5 also differ for links 310/319. All other scored fields agree through N = 5. The port sorts every active map cell; the original may sort only visible cells.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see historical reference in SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (OK acknowledgement of the update-24 city notification, observed on this save only), `virtual-filetime`.

## Next step

Trace the original draw-cell visits and reproduce their viewport-dependent link writes; rescore N = 1..5. Preserve the full-year regression gate.

Known pre-existing failure: real-data `figure-scene-test` fails N83 placed/components on baseline `2f0c2ab` too (170/183 actual vs 169/182 expected).
