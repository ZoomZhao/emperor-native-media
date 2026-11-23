# Status — ORIGINAL CITY FIDELITY

Stages 1–3: **6/6 recorded** each; default **6/6, 5/6, 4/6**. Prior outcomes: **89/89 recorded, 80/89 default**. Default zoom2 first differs at N=32 and zoom3 at N=400; guest clock includes startup and UI execution.

Stage 4 has all **30/30** references; **26 match recorded**, one differs and three are blocked. Independent repeats match SAV bytes, ordered inputs and sampled guest clocks at 12/30 corpus checkpoints. Four saves (zoom1 and xiang1–3) match all five checkpoints in both modes; later repeat/probe/load coverage is partial.
- N=2000: 6/6 recorded, 4/6 default. N=4000: 6/6 recorded, 5/6 default.
- N=6000: 5/6 recorded and 4/6 default match. N=8000: 5/6 in both modes. N=9792: 4/6 in both modes. Zoom2 is blocked at each after entering the next city; zoom3 N=9792 differs.
- Xiang1 N=5000 and zoom2 N=4437 pass reference/repeat/probe/load SAV, ordered input and guest-clock checks. Zoom2 N=4437 matches every scored field in both modes. Zoom3 N=6000/8000 repeats match SAVs, inputs and clocks.

Release playback and focused tests pass; progress gates N=1000 and N=9792 are 6/6. Recorded-input port diagnostics reach N=4896 then refuse `proceed-victory`; N=6000/8000/9792 load but refuse the unsupported mission transition in both modes. The scorer distinguishes mode 5 from 53 and refuses unreplayed UI choices.

## Next divergence

Zoom2 event records match at N=815 and differ at N=816: slot 5 REQUEST counter 2→1 and slot 9 EMISSARY_STATUS −21→−22 in the original; the port retains both. These fields are unscored. The old N=815/816 logs lack a market-clock completeness marker, although their recorded prefixes match the complete N=4437 trajectory, which has no market reads through N=816. Trace and reproduce N=816 before attributing the request branch. The original month rollover calls ordered scan `491CF0` before re-arm; port skips that scan. Original N=4437 matches scored fields but event slot 9 changes further. Capture and score N=4896 on the victory panel once the earlier boundary is resolved; never initialize the next city from a reference SAV.

Zoom3 N=9792: type22 slot 1148 amount 200 vs 300, one type20 image and ten figure links differ. A diagnostic skipping final draw-sort removes the link differences, consistent with victory UI but untraced; earlier stock divergence and write order remain unresolved. At N=7134 the validated original selected slot 1377/type29/action9 in cell 26765 for a type54 projectile with owner 1356 and target field 0; relationship and animal predicates returned zero and skipped impact. Projectile runtime +0C held 1350, but the dispatcher slot global was not independently captured. Its N=8000 trace SAV, 130 executed input lines and 803 guest clocks match; poll metadata differs (21 vs 18).

## Open hypotheses

- `victory-proceed`, `victory-checkpoint-boundary`, `victory-skips-city-draw`: verify original panel boundary, city initialization and draw dispatch.
- `scenario6-terrain-span`: markerless SAV19 profile uses observed S→terrain distance; verify intervening serialization and variable-length cases.
- `monthly-gift-rearm`, `monthly-unbound-event-manager`: re-arm matches observed type-26 records; trace the preceding event scan and other kinds.
- `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: verify notice callbacks, queue shapes and additional choices.
- `station-import-resource-19`, `stall-supplier-trade-stock-status`, `market-goods-first-category`, `market-goods-companion-credit`, `crop-hold-road-exit-stable`, `stall-food-two-category-split`: verify source/stock predicates, request and shipment callbacks, road changes and other demand shapes.
- `monthly-kiln-reservations`, `seasonal-health-no-outbreak`, `harvest-yield-host-rounding`, `harvest-festival-static`, `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: verify remaining original branches and later timelines. Further evidence: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
