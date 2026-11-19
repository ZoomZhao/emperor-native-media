# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): original SAVs matching the original EXE on every scored `fidelity.py` field after five city updates. **1/6 with `HYPOTHESIS(saved-camera-draw-rectangle)`**; the other five are unmeasured.

Regression gate: `make primary-metric UPDATES=9792` and `UPDATES=1000` are **6/6 in Release** on 2026-11-19 with the camera hypothesis.

Emulator reference (`--fixed-clock`, `emu_spike/scripts/load_first_save_ack.json`, `cd9a3a4`): two N = 5 runs are byte-identical; N = 100 reaches its target and saves (about 7 min end to end). The original visited the same 826 draw cells after each of N = 1..5. With that observed region supplied, or the default camera hypothesis, every scored field agrees: at N = 5 buildings 23659/23659, labor 20/20, figure state 7040/7040, images 128/128, type-76 10/10, formation 60/60, RNG 2/2.

## Current blocker

The reference pair matches at N = 1..5; its default draw region uses an unverified camera hypothesis. Five other corpus saves have no emulator scripts, and camera movement/resolution-dependent draw visits remain unverified.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view from saved camera coordinates. `0x53CA80`, `0x4699D0`, `0x4702C9` and five updates of one emulator trace support 826/826 visited cells; verify other saves, resolutions, camera moves and terrain. Strict premises withhold it.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see historical reference in SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (OK acknowledgement of the update-24 city notification, observed on this save only), `virtual-filetime`.

## Next step

Verify the camera hypothesis across views and script the other five SAVs. Preserve the full-year regression gate.

Known pre-existing failures: real-data `figure-scene-test` N83 placed/components (also baseline `2f0c2ab`); selected-source `app-playback-test` non-admitted process-state assertion (also baseline `188889b`).
