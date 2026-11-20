# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 requires every N = 1–5 to match; first-pass result **5/6 provisional** (`zoom3` fails at N = 2). Stage 2 requires all N = 10, 25, 50 and 100 checkpoints to match; first-pass result **3/6 provisional**: `zoom1`, `xiang2`, `xiang3` match; `zoom2` (first observed N = 32), `zoom3` (N = 2) and `xiang1` (first observed N = 77) mismatch. Release `fidelity.py` scored all 59 required and bisection pairs without blocking. All six ordinary repeats match the reference SAVs and logged clocks; separate probe-only and load-only checks remain in progress. Two-save N = 1 checks pass all four modes. Save IDs are in `emu_spike/scripts/reference.py`. Old 6/6 and 3/6 figures are superseded; fresh references and scores are under `.local/refs/`.

Canonical EXE: `DATA1024/Emperor[CH].exe`, SHA-256 `0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`. Its mode-3 constants are already 1024×768; the emulator writes no display patches.

## Current blocker

A reported Stage 2 reference command used `extracted/Emperor[CH].exe`, identical to DATA1920. It differs from DATA1024 in 314 executable-section bytes, including resolution constants and changed branches/jumps; patching four mode constants does not establish equivalence. The later replay's command is unavailable, so the historical drift's cause is unproven and old references are invalid. Two parents with two children each matched without/with the `0x469580` probe and under load; extra saves change row selection, while the filtered clean and extra-save roots agree. A strict-filter `zoom3` N = 100 run passed and matched its SAV and logged clocks. The former clock charged a full slice on early return; the new counter and filtered recipe reproduce all six N = 5 SAVs under probe and load. All six first-pass N = 1 scores match. The first observed new divergence is `zoom/载入旧存档自动保存.sav` at update 2: figure type 11 slots 310 and 319 have swapped `next` links; both boundary references repeat with probe and load. N = 10 matches again, so mismatch is not monotonic and other bisection results are only first observed boundaries. The original write order remains to be checked.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Ground: `load-ground-derived-flags` models two load prepasses with default-mode `0x4740D0` height repair and applies direct elevation bits; it preserves paired-cliff bits and clears `0x200` only for a bare former elevation cell with no higher neighbour. All six N = 5 references support the bounded bits. Trace pass count, other modes and paired writers; strict premises withhold it.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view. `saved-camera-draw-edge` adds the observed elevation visit via `0x470E1D` at the lower-left boundary. All six N = 1..5 cell sets match; order differs on four, and the visited-mask gate needs tracing. Strict premises withhold both.
- Figures and buildings: `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (visible bottom-right OK, observed on one save), `virtual-filetime`. `fixed-input-filetime` uses the fixed epoch because original Windows input timestamps are unavailable; compare with a known installation. `fixed-find-order` uses case-insensitive ordering; compare with Windows enumeration. `unlisted-find-empty` assumes wildcard searches outside the pinned filter have no relevant entries; use `--strict-find-filter` to expose them. `fixed-rdtsc-rate` advances static executable RDTSC sites at the instruction-clock rate; trace calibration and check dynamically generated code. `native-1024x768-table` remains unverified for DATA1920; DATA1024 needs no patch.

## Next step

Finish the same-manifest ordinary repeats and separate probe-only and load-only comparisons for all checkpoints. Trace the update-2 divergence next. The known `figure-scene-test` refusal expectation awaits a user decision.
