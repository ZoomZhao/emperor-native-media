# Original city fidelity

| Stage | Recorded saves | Default saves |
|---|---:|---:|
| 1 | 6/6 | 6/6 |
| 2 | 6/6 | 5/6 |
| 3 | 6/6 | 4/6 |
| 4 | **6/6** | **4/6** |

Across N=2000, 4000, 6000, 8000 and 9792, full-source playback matches **30/30 recorded checkpoints and 22/30 default**. Zoom1, xiang1, xiang2 and xiang3 pass all five in both modes. Default zoom2 passes N=4000 and default zoom3 passes N=9792. The 178 prior outcomes are unchanged (89/89 recorded, 80/89 default). All six source saves reach N=1000 and N=9792 without refusal.

**Zoom2** passes all five recorded checkpoints from the source SAV. At N=4896 the original opens the victory panel with housing 731/600 and production 1800/1200. Playback takes Proceed and To the city, builds mission 1 from campaign assets and outgoing state, and samples the recorded mission clock. The 26 scored groups and all event bytes match at N=6000, 8000 and 9792. Four unscored diplomatic values differ by one at N=9792. Default replay draws 11 fewer random values at city initialization. Both RNG words and 16 event bytes differ at all three later checkpoints. AppKit still uses the old-city fallback when choices are absent.

Published references reproduced 30/30 SAVs, ordered inputs and sampled clocks in each of repeat, probe and CPU-load runs under the original schema. The first production pass with the new mission-clock channel reproduces the published zoom2 N=6000 SAV, all 102 ordered inputs from the augmented log, and all 603 sampled clocks. Both the production and instrumented runs observed mission clock 1517467. Repeat, probe and CPU-load checks with this channel are pending.

**Zoom3 at N=9792.** The recorded source replay matches all 101,713 scored comparisons at the victory panel. On update 9619 warehouse 472 fills its last compatible bay and supplier 1148 retains all 300 units. Skipping the city draw on the victory frame restores the figure links. Default replay also passes N=9792, with earlier mismatches at the four preceding checkpoints. Two diplomatic values and one event byte differ outside the score in both modes. The original intermediate trace is queued to confirm the delivery and draw order.

The combined real-data test still fails its N=22 aggregate fixture. Across all 72 source/horizon rows the before-and-after Release results agree, including 184 placed figures against the fixture’s 183 at N=22. The separate source-2 clock refusal remains at update 32.

<details>
<summary>Open hypotheses and verification</summary>

- `station-partial-return-mode3-route`: mode 3 shares the modeled 5B04A0 first search; an unsuccessful search still refuses before 5AE970. `station-partial-return-empty-route`: mode-3 empty search changes only modeled allocator state; trace 5B04A0/5AE970 scratch effects. `station-partial-return-search`: reuse 4E2960 supplier search for a partial station return only with matching resource identity; verify the no-target branch and other destinations. `partner-type22-reuse`, `partner-type22-notice`: process-only allocation gates and unobserved manager/callback effects are neutral for the admitted type-40 reuse; trace them. `quarterly-low-relation`: traced difficulty-2 rows add 2 at relation 6 and 1 at relation 18; other effects, cities and thresholds remain unverified. `completed-request-flag`: state 5 sets bit 4 on its next dispatch; trace the write. `request-expiry-notice`: OK/history has no other represented state; verify manager and callback.
- `victory-goal-gates`: supported goals imply success in ordinary local play; trace overrides, war and network branches. `victory-resume-old-city`: AppKit fallback after victory; verify panel actions. `campaign-footer-selector`, `campaign-empire-span`: the traced mission uses the active footer slot and preceding empire stream; verify other campaign versions and indices. `campaign-event-initialization`: verify all event types. `campaign-startup-rng`: 93 draws match at zoom2 initialization; verify further missions. `default-mission-clock-admission`: default scorer uses synthetic frame time; compare actual host timing. `campaign-fish-allocation`: verify unrepresented constructor fields and nonempty pools. `campaign-fresh-city-empty`, `campaign-population-reset`, `campaign-fresh-figure-context`, `campaign-combined-reset`: check other supported reset and carry shapes. `campaign-trade-carry`: verify place visibility, routes and diplomatic callbacks. `campaign-linear-advance`: verify non-linear and terminal mission paths. `victory-proceed-city-status`: bind unrepresented permissions and notices. `victory-proceed`, `victory-checkpoint-boundary`, `victory-skips-city-draw`: compare victory-frame draw dispatch and panel entry. `scenario6-terrain-span`: verify markerless serialization.
- `monthly-request-counter-only`, `monthly-gift-rearm`, `monthly-unbound-event-manager`, `dialog-choice-policy`, `dialog-ok-no-state-effect`, `dialog-tribute-queue-index`, `gift-emissary-ui-manager`: verify unbound event and UI branches.
- `station-import-resource-19`, `stall-supplier-trade-stock-status`, `market-goods-first-category`, `market-goods-companion-credit`, `crop-hold-road-exit-stable`, `stall-food-two-category-split`: verify stock, callback and road predicates.
- `monthly-kiln-reservations`, `seasonal-health-no-outbreak`, `harvest-yield-host-rounding`, `harvest-festival-static`, `scene-original-callback-aggregate`, `pheasant-herd-late-timeline`: verify original branches and later timelines. Evidence: [SAV.md](docs/SAV.md#open-primary-path-hypotheses).

</details>
