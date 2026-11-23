# Status — ORIGINAL CITY FIDELITY

Stages 1–3 pass **6/6 recorded** each. Default-clock scores are **6/6, 5/6, 4/6**. All 178 prior checkpoint outcomes are preserved (89/89 recorded, 80/89 default). Default zoom2 first differs at N=32 and zoom3 at N=400. The guest clock includes startup and UI execution absent from port state.

Stage 4 has all 30 original checkpoints at N = 2000, 4000, 6000, 8000 and 9792. Independent repeats match SAV bytes, ordered executed inputs and sampled guest clocks at 16/30 checkpoints, including all six N=2000 saves. The canonical comparison now checks click coordinates and execution order across input kinds. Four saves (zoom1 and xiang1–3) match all five scored checkpoints in both modes. Recorded playback matched 26 of the first 28 comparisons. All five zoom2 checkpoints match across repeat, probe and loaded runs, including the three after the mission transition. All five zoom3 checkpoints match on independent repeat. Its N=9792 probe and loaded comparisons remain pending.
- N=2000: 6/6 recorded, 4/6 default. N=4000: 6/6 recorded, 5/6 default.
- N=6000: 5/6 recorded and 4/6 default; zoom2 is blocked. At N=8000 five saves match in both modes. At N=9792 four match in both modes and zoom3 differs. The newly published zoom2 N=8000 and 9792 still need replay.
- Zoom2 N=6000 onward is in the next campaign city after the N=4896 victory. The N=6000 SAV loads through the constrained Scenario6 profile. Port replay across the victory transition is still pending.
- Xiang1 N=5000 is an additional midpoint. Reference, repeat, probe and loaded SAVs are byte-identical, including agreement on ordered inputs and all 503 sampled guest clocks.

Release playback and focused figure tests pass. All six saves complete both the 1000- and 9792-update progress gates. The scorer now distinguishes dialog mode 5 from next-city mode 53; its Release self-test passes.

## Next divergence

Zoom2 N=4437 is the first newly observed notice after its matching N=4000; a canonical four-way N=4437 check is running. Its N=6000 crosses into a new mission at N=4896 and is not scoreable. Zoom3 N=9792 recorded differs after matching N=8000: type22 slot 1148 amount is 200 versus original 300; ten figure links and one type20 image differ. Port slot 1148 returns 100 units to warehouse 472 at N=9619. At N=9399 port slot 1190 withdraws resource25 and slot 1197 returns resource18 in the same update; original final stock alone does not establish a divergence there. Skipping only the final draw-sort removes all ten link differences, consistent with mode66 victory UI but not yet traced; earlier unscored stock divergence and write order remain unresolved. The N=9000 zoom3 check was paused to address the earlier zoom2 boundary; score the published zoom2 endpoints after resolving the transition. At zoom3 N=7134 the port selected slot 1377 for projectile 1350; the validated original trace selected slot 1377/type29/action9 in cell 26765 for a type54 projectile with owner 1356 and target field 0. Relation and animal predicates both returned zero and execution skipped impact; N=7135 repeated it. Projectile runtime +0C held 1350; 4C75A0 treats it as a cached pool index, but the dispatcher slot global was not captured independently. Trace N=8000 SAV, 130 executed input/event lines and 803 guest-clock samples match; poll metadata differs (21 configured events versus 18). Zoom3 N=9792 differs in both modes, with identical aggregate reports.

## Open hypotheses

- `victory-proceed`: zoom2 logged Proceed (mode 66) and entry to the next city (mode 53) at N=4896. Verify the city initialization and subsequent state against that trajectory.
- `victory-checkpoint-boundary`: zoom3 N=9792 was serialized on the victory panel before Proceed. The independent repeat matches the SAV, inputs and sampled clocks. Verify the same boundary under probe and load.

- `scenario6-terrain-span`: markerless SAV19 profile assumes the observed S→terrain distance; full intervening mission-description serialization is unverified. Require complete crop/grid and nested version validation; verify variable-length cases in the serializer.

- `station-import-resource-19`: the N=2021 EXE allocation and N=2217 withdrawal support using the existing unique-warehouse source search for resource 19. Verify other source sets and network modes.
- `stall-supplier-trade-stock-status`: 544190/592AF0 reads station stock for status 2; N=4000 agrees with this scoped rule. Trace the original status write and unavailable-resource cases.
- `market-goods-first-category`, `market-goods-companion-credit`: category-1 demand and 100-unit companion credit follow 546440/5468A0 and the existing food path; verify the request list, shipment and Market callback in the EXE.
- `crop-hold-road-exit-stable`: reuse the initial 4BA6F0 adjacent-road selection for farmer-triggered cart dispatch; verify after road or network changes. Missing exit context still refuses.
- `stall-food-two-category-split`: 400/500 requests yield two 200-unit foods; verify other grades and imbalanced stocks.
- `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: the xiang1 N=4000 log confirms OK at N=2302 (message 224). Trace the callback effects of this and the other late notices, plus additional queue shapes.
- `monthly-gift-rearm`, `monthly-unbound-event-manager`: the EXE re-arms completed repeatable type-26 records and initializes their ranges; the preceding event pass and callers without records retain scoped fallbacks. Verify other event kinds and the re-armed state against an instrumented rollover.
- `monthly-kiln-reservations`: `4AC78F → 4EB850` rebuilds incoming reservations; the port handles type-43 kilns and retains other target classes. Verify the virtual predicates and additional reservation shapes.
- `victory-skips-city-draw`: N=9792 enters mode66 and a port diagnostic skipping the final draw-sort removes ten link differences; trace the original draw dispatch and other victory states.
- `seasonal-health-no-outbreak`: N=867 probes draw and return false; trace outbreak and cached metric.
- `harvest-yield-host-rounding`, `harvest-festival-static`: observed yields and saved festival mode match; verify x87 boundaries and transitions.
- `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: cited scene callbacks and herd trace explain observed prefixes; verify later EXE timelines.
- Further primary-path hypotheses, evidence and verification: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
