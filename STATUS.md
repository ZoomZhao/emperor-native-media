# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): original SAVs matching the original EXE on every scored `fidelity.py` field after five city updates; **not yet measurable** across the 6-save corpus.

Regression gate: `make primary-metric UPDATES=9792` was 6/6 in Release and UBSan on 2026-11-03; rechecked 6/6 at 1000 updates on 2026-11-19.

Latest emulator reference comparison after 5 updates: buildings 23659/23659, labor 19/20, figure state 7013/7040, type-76 figures 5/10, RNG −14 draws. These counts do not establish a reproducible reference.

## Current blocker

The emulator reference is not deterministic: the city clock runs on wall time, while `--fixed-clock` stalls after 24 updates. Two runs from the same SAV must produce identical output.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator serialization: `save-fn-direct` (see historical reference in SAV.md).

## Next step

Make the emulator clock reproducible and resolve the fixed-clock stall; then compare the earliest original write divergence and continue in order. Preserve the full-year regression gate.

Known pre-existing failure: real-data `figure-scene-test` fails N83 placed/components on baseline `2f0c2ab` too (170/183 actual vs 169/182 expected).
