# Status — ORIGINAL CITY FIDELITY

Stages 1–3: **6/6 recorded** each; default **6/6, 5/6, 4/6**. Prior outcomes: **89/89 recorded, 80/89 default**. Default zoom2 first differs at N=32 and zoom3 at N=400; guest clock includes startup and UI execution.

Stage 4 has all **30/30** references; **26 match recorded**, one differs and three are blocked. Independent repeats match SAV bytes, ordered inputs and sampled guest clocks at 12/30 corpus checkpoints. Four saves (zoom1 and xiang1–3) match all five checkpoints in both modes; later repeat/probe/load coverage is partial.
- N=2000: 6/6 recorded, 4/6 default. N=4000: 6/6 recorded, 5/6 default.
- N=6000: 5/6 recorded and 4/6 default match. N=8000: 5/6 in both modes. N=9792: 4/6 in both modes. Zoom2 is blocked at each after entering the next city; zoom3 N=9792 differs.
- Xiang1 N=5000 and zoom2 N=4437 pass reference/repeat/probe/load SAV, ordered input and guest-clock checks. Zoom2 N=4437 matches every scored field in both modes. Zoom3 N=6000/8000 repeats match SAVs, inputs and clocks.

Release playback and focused tests pass; progress gates N=1000 and N=9792 are 6/6. The N=816 and N=1632 fixes preserve all 89/89 recorded and 80/89 default prior outcomes; Stage 4 replays are running. Recorded-input port diagnostics reach N=4896 then refuse `proceed-victory`; N=6000/8000/9792 load but refuse the unsupported mission transition in both modes. The scorer distinguishes mode 5 from 53 and refuses unreplayed UI choices.

## Next divergence

Zoom2 N=816 event counters match. At N=1632 a SAV/input/clock-matched original trace confirms request slot 5 expires and `49321B` passes city 0, faction 13 and −25, changing relation 31→6. The bounded fix matches all event bytes and relation values at N=1632 and N=2000; its logged OK is required by the scorer. N=4437 matches scored fields in both modes but has event and relation differences. At N=4000 the only event-byte mismatch is slot 5 flag bit 4, and all relation values match; EXE `49F8DE` branches on completed state 5 to `4A015E→497990` to set it, but the first write remains untraced. Regression gates are running. A chained N=4437/N=4896 reference/repeat/probe/load check is running in the gameplay slot; the next city must be initialized by the actual transition, never from a reference SAV.

Zoom3 N=9792: type22 slot 1148 amount 200 vs 300, one type20 image and ten figure links differ. A diagnostic skipping final draw-sort removes the link differences, consistent with victory UI but untraced; earlier stock divergence and write order remain unresolved. At N=7134 the validated original selected slot 1377/type29/action9 in cell 26765 for a type54 projectile with owner 1356 and target field 0; relationship and animal predicates returned zero and skipped impact. Projectile runtime +0C held 1350, but the dispatcher slot global was not independently captured. Its N=8000 trace SAV, 130 executed input lines and 803 guest clocks match; poll metadata differs (21 vs 18).

## Open hypotheses

- `victory-proceed`, `victory-checkpoint-boundary`, `victory-skips-city-draw`: verify original panel boundary, city initialization and draw dispatch.
- `scenario6-terrain-span`: markerless SAV19 profile uses observed S→terrain distance; verify intervening serialization and variable-length cases.
- `request-expiry-notice`: the traced OK and notification-history entry have no other represented state; verify manager serialization and callbacks. `monthly-request-counter-only`: the traced admitted, non-expiring request has no further represented effects; verify other city/permission and request shapes. `monthly-gift-rearm`, `monthly-unbound-event-manager`: re-arm matches observed type-26 records; trace remaining event kinds.
- `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: verify notice callbacks, queue shapes and additional choices.
- `station-import-resource-19`, `stall-supplier-trade-stock-status`, `market-goods-first-category`, `market-goods-companion-credit`, `crop-hold-road-exit-stable`, `stall-food-two-category-split`: verify source/stock predicates, request and shipment callbacks, road changes and other demand shapes.
- `monthly-kiln-reservations`, `seasonal-health-no-outbreak`, `harvest-yield-host-rounding`, `harvest-festival-static`, `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: verify remaining original branches and later timelines. Further evidence: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
