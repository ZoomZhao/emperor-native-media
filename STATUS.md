# Status — ORIGINAL CITY FIDELITY

## Primary metric

Stage 1 requires all N = 1–5; Stage 2 requires N = 10, 25, 50, 100. Canonical DATA1024 EXE SHA-256 `0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658`.

| Save | Stage 1 | Stage 2 | First observed remaining mismatch |
|---|---|---|---|
| zoom1 | pass | pass | — |
| zoom2 | pass | pass* | default clock first observed N = 32; recorded clocks match |
| zoom3 | pass | pass | — |
| xiang1 | pass | pass | — |
| xiang2 | pass | pass | — |
| xiang3 | pass | pass | — |

Stage 1 **6/6**; Stage 2 **6/6 with recorded farmer clocks** (default-clock scoring is **5/6**). All 59 canonical references match with recorded inputs. The prior 800-wide rectangle missed zoom3 cell 25172; DATA1024 `0x53CA80` selects a 1024-wide scan. At update 2 movement appends slot 310 after 319 (`0x4EA68F`, `0x4EA501`); ordinary draw `0x470E1D→0x469580` reverses them (`0x46965E`, `0x469675`). Both write-probed SAVs are byte-identical to canonical N = 2.

Stage 3, port baseline `0b59cf8`: **0/6 at N = 1000 in both clock modes**. First failing checkpoints: zoom1 1000, zoom2 200, zoom3 200, xiang1 800, xiang2 200, xiang3 1000. All 30 references validate; zoom2 N = 1000 repeats byte-for-byte with 103 update clocks, 16 farmer clocks and two choices identical. The initial xiang3 N = 1000 timed out at a notice at 963; its guarded original-save replacement is recorded in `.local/refs-stage3/xiang3-repair-provenance.json`. These scores precede the concurrent port fixes above.

## Current blocker

Default-clock zoom2 first differs at N = 32: farmer variants use separately sampled `0x766DA0` times. Recorded zoom2 clocks now match through N = 200: school walker 1996 uses its model speed at `0x48A9AE`/`0x48AB7A`, fixing the N = 165 phase mismatch. Zoom3 N = 135 now matches after replacing cached road access with the live `0x4BA580` query (`0x4CD466`, `0x4CD479`), including the `0x46965E` cell link; N = 175 now matches: partial supplier delivery writes Figure+70 (`0x4D16FC`/`0x4D1782`) without overwriting its movement phase. N = 185 Market slot32 now advances its timer with an occupied primary and free secondary (`0x543EE6→0x429670`); non-bulk carts retain default direction at `0x4CBA70` instead of copying their leader. All scored N = 185 fields now match. Entertainment type36 now removes on road arrival via owner `0x48B9B0`/`0x51D31B`; all scored N = 200 fields match; zoom2 now matches through N = 250 after implementing animal candidate search and pheasant allocation (`0x4EA98A–0x4EAA99`). Zoom3 now matches at N = 250: entertainment slot37 increments its counter at update 236 (`0x51D001`) after the live adjacent-road gate and active descriptor staffing (`0x48B780`). Zoom2 N = 260 matches; at N = 261 newborn pheasant1991 has a herd-target mismatch. Correcting the near-spawn predicate order (`0x59F620`–`0x59F64E`) removed its destination and RNG differences through N = 275. Zoom3 matches N = 275 but differs at N = 300. Xiang2 N = 102 treasury/accounting differs after an unmodeled scratch Accept choice. The 1,000-update gate is 6/6; the first 9,792-update run after animal births fell to 3/6 at `0x4E57A0` collision refusals. Zero-relation pheasant/service pairs now pass, and the rerun was 6/6 after the entertainment fix; the pheasant predicate fix is being checked. Release playback passed. The known `figure-scene-test` refusal expectation awaits a user decision.

## Open hypotheses

Evidence and verification steps, including strict-refusal alternatives, are in [SAV.md](docs/SAV.md#save-pair-fidelity-and-historical-hypotheses). These remain unverified.

- Load defaults: `event-ui-gates-closed-at-load`, `scenario-slots-empty-at-load`, `manager-gate-closed-at-load`, `migrant-spacing-zero-at-load`, `notice-history-at-file-initial`, `service-coverage-zero-at-load`, `highest-building-slot-zero-at-load`, `religion-bonus-off-at-load`, `religion-scratch-at-file-initial`, `producer-tails-zero-at-load`, `effect-scratch-zero-at-load`, `force-evolution-off-at-load`, `previous-health-zero-at-load`, `fire-wind-zero-at-load`.
- Ground: `load-ground-derived-flags` models two load prepasses with default-mode `0x4740D0` height repair and applies direct elevation bits; it preserves paired-cliff bits and clears `0x200` only for a bare former elevation cell with no higher neighbour. All six N = 5 references support the bounded bits. Trace pass count, other modes and paired writers; strict premises withhold it.
- View: `saved-camera-draw-rectangle` assumes a stationary 1024-wide view. DATA1024 selects 10/37 scan dimensions at `0x53CA80`; update-2 zoom3 confirms cell 25172's ordinary and elevated visits. Trace all visit order, mask and camera motion to verify; strict premises withhold it. Retired `saved-camera-draw-edge`, derived from the invalid 800-wide reference.
- Clocks: `farmer-host-clock-elapsed` samples host monotonic time at each allocation, anchored to the frame clock; original `0x4C3B8C` reads were 88 ms apart in zoom2 N = 32, but the emulator clock epoch and rate differ. Compare per-allocation host and original observations; recorded replay remains authoritative.
- Figures and buildings: `fresh-figure-heap-zero` assumes new figure objects have zero inline effect bytes; the three zoom2 N = 32 allocations and deterministic reference allocator support it. Trace allocator reuse over longer runs and on Windows; an unset heap policy refuses. Also `animal-spawn-missed-candidates`, `single-mill-food-qualifies`, `saved-flame-animation-from-cell`, `saved-ruin-road-identity`.
- Trade and sentiment: `stall-food-pickup-empty`, `station-cargo-permission-denied`, `trader-station-offers-goods`, `trader-god-price-neutral`, `sentiment-tax-table`, `sentiment-monuments`, `sentiment-notice-state`, `sentiment-reason-multiplier`.
- Monthly events: `monthly-partner-4936d0-empty`, `monthly-partner-495a50-empty`, `monthly-part12-candidates-empty`, `monthly-part12-relation-default`, `census-skip-phase` (diagnostic only).
- Rollover: `rollover-manager-empty`, `rollover-primary-building-inactive`, `rollover-tax-recount-stable`, `rollover-normal-finance-mode`, `rollover-food-prelude-neutral`, `rollover-monument-timer-inactive`, `rollover-religion-monthly-neutral`, `rollover-other-notice-counters-zero`, `rollover-road-refresh-stable`, `rollover-notice-sort-neutral`, `rollover-incoming-cargo-stable`, `rollover-monthly-events-empty`, `rollover-scenario-events-empty`.
- Emulator: `save-fn-direct` (see SAV.md), `fixed-clock-rate`, `threads`, `message-ok-ack`, `virtual-filetime`. `windows-x86-fp-initial-state` uses masked x87 `0x27f` and MXCSR `0x1f80` per thread: Unicorn starts with zero control words, and the CRT took its unmasked-inexact branch at `0x468303→0x7669bd→0x76fa60`; the CRT checks for `0x27f` at `0x7734e6`, and initialized runs pass update 867. Verify the full caller control word and original Windows initial state. `dialog-choice-policy` acknowledges OK notices, admits the emissary and accepts cash gifts; guest message/record identities and confirmed inputs are logged, and `--no-dialog-policy` leaves them open. Compare those choices with a Windows playthrough. `fixed-input-filetime` uses the fixed epoch because original Windows input timestamps are unavailable; compare with a known installation. `fixed-find-order` uses case-insensitive ordering; compare with Windows enumeration. `unlisted-find-empty` assumes wildcard searches outside the pinned filter have no relevant entries; use `--strict-find-filter` to expose them. `fixed-rdtsc-rate` advances static executable RDTSC sites at the instruction-clock rate; trace calibration and check dynamically generated code. `native-1024x768-table` remains unverified for DATA1920; DATA1024 needs no patch.

## Next step

Rescore longer recorded-clock checkpoints and locate the earliest remaining divergence; calibrate default-clock zoom2 against original per-allocation time.
