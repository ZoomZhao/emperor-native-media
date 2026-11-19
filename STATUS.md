# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): **5/6**; all six reference SAVs matched a second run with the extra probe and CPU load. Stage 2 (N = 100): **remeasurement pending**. Previous 6/6 and 3/6 figures are superseded: their reference trajectory cannot be regenerated and the clock and filesystem model have changed. Fresh references and the scoring copy belong under `.local/refs/`.

## Current blocker

The exact cause of the old batch trajectory remains unproven. Two parents with two children each reproduced the newer N = 25 bytes with and without the `0x469580` probe, and two loaded parents did likewise. Extra saves change the row selected; filtering the enumeration made clean and extra-save roots agree. The former clock charged a full slice on early return; the new counter and filtered recipe reproduce all six N = 5 SAVs under probe and load. The first observed new divergence is `zoom/载入旧存档自动保存.sav` at update 2: figure type 11 slots 310 and 319 have swapped `next` links (N = 1 matches); both boundary references repeat with probe and load. The original write order remains to be checked.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Ground: `load-ground-derived-flags` models two load prepasses with default-mode `0x4740D0` height repair and applies direct elevation bits; it preserves paired-cliff bits and clears `0x200` only for a bare former elevation cell with no higher neighbour. All six N = 5 references support the bounded bits. Trace pass count, other modes and paired writers; strict premises withhold it.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view. `saved-camera-draw-edge` adds the observed elevation visit via `0x470E1D` at the lower-left boundary. All six N = 1..5 cell sets match; order differs on four, and the visited-mask gate needs tracing. Strict premises withhold both.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (visible bottom-right OK, observed on one save), `virtual-filetime`. `fixed-input-filetime` uses the fixed epoch because original Windows input timestamps are unavailable; compare with a known installation. `fixed-find-order` uses case-insensitive ordering; compare with Windows enumeration. `fixed-rdtsc-rate` advances static executable RDTSC sites at the instruction-clock rate; trace calibration and check dynamically generated code.

## Next step

Finish the counted-clock reproducibility check and regenerate and score all six Stage 1/2 references; bisect and trace the earliest divergence. The known `figure-scene-test` refusal expectation awaits a user decision.
