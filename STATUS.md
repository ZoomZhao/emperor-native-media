# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 requires all N = 1–5; Stage 2 requires N = 10, 25, 50, 100. Canonical DATA1024 EXE SHA-256 `0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`.

| Save | Stage 1 | Stage 2 | First observed remaining mismatch |
|---|---|---|---|
| zoom1 | pass | pass | — |
| zoom2 | pass | pass* | clock-controlled N = 32, 50, 100 match |
| zoom3 | pass | pass | — |
| xiang1 | pass | fail | N = 77 (76 matches) |
| xiang2 | pass | pass | — |
| xiang3 | pass | pass | — |

Stage 1 **6/6**; Stage 2 **5/6 with recorded farmer clocks** (default single-frame-clock scoring remains **4/6**). All 59 canonical references were rescored with the recorded inputs without regressions; six N = 100 clock probes produced byte-identical canonical SAVs. The prior 800-wide draw rectangle missed zoom3 cell 25172; DATA1024 `0x53CA80` selects a 1024-wide scan. At update 2 movement appends slot 310 after 319 (`0x4EA68F`, `0x4EA501`); ordinary draw `0x470E1D→0x469580` reverses them (`0x46965E`, `0x469675`), then elevated draw `0x470D09` visits again. Both write-probed SAVs are byte-identical to canonical N = 2.

## Current blocker

`xiang1` first diverges at N = 77 (76 matches): a building destruction and its figure effects. New ruins' common fields now match: constructor `0x426E6E` clears category and supplier status; `0x4271EA` assigns the model category later. Original has 108 live type-1 effects versus 81 in the port; `0x4175E6→0x4E9620` passes figure speed as the movement count and ignores the arrival result. Trace and fix that path. Zoom2 N = 32 matches with the original two `0x766DA0` observations (131253 and 131341 ms) passed explicitly; a missing, extra or wrong-kind clock observation refuses. The known `figure-scene-test` refusal expectation awaits a user decision.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Ground: `load-ground-derived-flags` models two load prepasses with default-mode `0x4740D0` height repair and applies direct elevation bits; it preserves paired-cliff bits and clears `0x200` only for a bare former elevation cell with no higher neighbour. All six N = 5 references support the bounded bits. Trace pass count, other modes and paired writers; strict premises withhold it.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view. DATA1024 selects 10/37 scan dimensions at `0x53CA80`; update-2 zoom3 confirms cell 25172's ordinary and elevated visits. Trace all visit order, mask and camera motion to verify; strict premises withhold it. Retired `saved-camera-draw-edge`, derived from the invalid 800-wide reference.
- Figures and buildings: `fresh-figure-heap-zero` assumes new figure objects have zero inline effect bytes; the three zoom2 N = 32 allocations and deterministic reference allocator support it. Trace allocator reuse over longer runs and on Windows; an unset heap policy refuses. Also `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack` (visible bottom-right OK, observed on one save), `virtual-filetime`. `fixed-input-filetime` uses the fixed epoch because original Windows input timestamps are unavailable; compare with a known installation. `fixed-find-order` uses case-insensitive ordering; compare with Windows enumeration. `unlisted-find-empty` assumes wildcard searches outside the pinned filter have no relevant entries; use `--strict-find-filter` to expose them. `fixed-rdtsc-rate` advances static executable RDTSC sites at the instruction-clock rate; trace calibration and check dynamically generated code. `native-1024x768-table` remains unverified for DATA1920; DATA1024 needs no patch.

## Next step

Trace and correct xiang1 N = 77 debris movement and lifetime, then rescore with explicitly recorded farmer-clock inputs.
