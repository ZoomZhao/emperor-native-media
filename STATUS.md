# Status — ORIGINAL CITY FIDELITY

Stages 1–3: **6/6 recorded** each; default **6/6, 5/6, 4/6**. Prior outcomes: **89/89 recorded, 80/89 default**. Default zoom2/zoom3 first differ at N=32/400; guest clocks include startup and UI.
Stage 4: **30/30 references**, baseline **26 recorded / 21 default match**, with one/six mismatches and three blocked in each mode. By N: 2000 **6/4**, 4000 **6/5**, 6000 **5/4**, 8000 **5/4**, 9792 **4/4** (recorded/default). Zoom2 is blocked at the last three; zoom3 N=9792 differs. Sixteen checkpoints have SAV/input/clock repeats; all five zoom2 checkpoints also match probe and loaded runs; zoom1 and xiang1–3 match all five in both modes. Xiang1 N=5000 and zoom2 N=4437 pass four-way checks.

The combined candidate preserves all 89/89 recorded and 80/89 default prior outcomes, both N=1000/N=9792 progress gates 6/6, six-source Release playback and 616 focused checks. N=2000 is 6/6 recorded and 5/6 default in this host-timed run (baseline default 4/6); later Stage 4 replays continue.

## Next divergence

Zoom2: SAV/input/clock-matched N=1632 traces show slot 5 expiry writes −25 to city 0/faction 13 (31→6), then `441CD5` adds 2 to +6C. The bounded candidate matches all event bytes and compared relation fields at N=1632/2000/4000. N=4000's missing slot 5 flag bit 4 is covered by an untraced hypothesis. N=4437 matches scored fields in both modes but slot 9, relation 6 vs 18, +6C 28 vs 0 and both previous states 0 vs 1 differ. A SAV/input/clock-matched trace shows the first differing watched write at N=4437: `499051` resets reusable slot 9, then type 22 dispatch changes the previous states and relation. Allocator-manager and other callback writes were not watched.
N=4896's first reference reached mode 66 before Proceed; its input/clock prefix matches N=6000. Combined-candidate replays match scored fields in both modes provisionally, with 17 event-byte, one relation-value and three other relation-field differences. Reference/repeat SAVs and inputs/clocks match; the N=4896 probe/load run continues. Initialize the next city through the actual transition. Later zoom2 endpoints remain blocked.
Zoom3 N=9792: type22 amount 200 vs 300, one image and ten links differ; skipping draw-sort removes links, with UI and write order untraced. N=7134 trace selected slot 1377/type29/action9 for a type54 projectile, owner 1356, target field 0; predicates skipped impact. Runtime +0C was 1350, but dispatcher slot global was not captured. N=8000 trace matched SAV, 130 inputs and 803 clocks; poll metadata differed.

## Open hypotheses

- `quarterly-low-relation`: traced difficulty-2 row has no other represented effects; verify other cities, rows and thresholds. `completed-request-flag`: state 5 sets bit 4 on its next dispatch; trace the write. `request-expiry-notice`: OK/history has no other represented state; verify manager and callback.
- `victory-proceed`, `victory-checkpoint-boundary`, `victory-skips-city-draw`: trace panel boundary, initialization and draw. `scenario6-terrain-span`: verify markerless serialization.
- `monthly-request-counter-only`, `monthly-gift-rearm`, `monthly-unbound-event-manager`, `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: verify unbound event and UI branches.
- `station-import-resource-19`, `stall-supplier-trade-stock-status`, `market-goods-first-category`, `market-goods-companion-credit`, `crop-hold-road-exit-stable`, `stall-food-two-category-split`: verify stock, callback and road predicates.
- `monthly-kiln-reservations`, `seasonal-health-no-outbreak`, `harvest-yield-host-rounding`, `harvest-festival-static`, `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: verify original branches and later timelines. Evidence: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).
