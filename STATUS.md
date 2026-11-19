# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 (N = 5): **6/6** match all scored fields. Stage 2 (N = 100): **3/6**, under the load and camera hypotheses. Fixed-clock references and checkpoints: `.local/stage2/`.

| Save | Stage 2 |
|---|---|
| `zoom/历史战役自动保存_1.sav` | match |
| `zoom/历史战役自动存档_2.sav` | mismatch: building links and figures |
| `zoom/载入旧存档自动保存.sav` | mismatch: figures |
| `项羽/.sav` | mismatch: buildings, figures and RNG |
| `项羽/历史战役自动保存_1.sav` | match |
| `项羽/历史战役自动存档_2.sav` | match |

## Current blocker

The `zoom/载入旧存档自动保存.sav` growth cursor at update 24 now matches: `0x590E1E → 0x4ADFB0` uses a zero-based house vector, stores at `0x4AE08F`, and wraps to 1 at `0x4AE015`. Against existing references N = 23–25 match; its next divergence is between 26 and 50. A clean rerun with the existing center click stalls at 24; the visible bottom-right OK advances and produces two byte-identical N = 25 runs, but swaps `figure.next` on slots 302 and 371 versus the existing N = 25 reference. The original and rerun parent logs also differ in thread call order. Reconcile the acknowledgement and scheduler before accepting new checkpoints. `zoom/历史战役自动存档_2.sav` diverges at 32 (original writes building 202's farmer link via `0x4C3AFE`); `项羽/.sav` diverges at 77.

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

Reproduce the existing reference trajectory or establish the intended acknowledgement and draw order, then trace the earliest remaining divergence. Release gates: 1,000 and 9,792 updates **6/6**, `app-playback-test` passed. The known `figure-scene-test` refusal expectation awaits a user decision.
