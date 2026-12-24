# Native map input contract

`game_lab/map_geometry.hpp` maps finite view coordinates to grid indices without
depending on a city model, assets, AppKit, or a device. It rejects NaN, infinity,
nonpositive dimensions and points outside `[0, width) × [0, height)`, leaving both
output values unchanged. Valid coordinates use a bottom-left view origin and a
top-left grid origin; the bottom edge maps to the last row.

The previous implementation multiplied a coordinate by the grid dimension before
dividing by the view width. A finite `DBL_MAX` width and its half-width coordinate
overflowed that intermediate product and then converted infinity to `int`.
The shared component normalizes before scaling and checks finite inputs.

Run the standalone synthetic contract test from any working directory:

```sh
python3 -I -B /absolute/repo/scripts/map_geometry_runner.py --mode release --output /absolute/fresh/results
python3 -I -B /absolute/repo/scripts/map_geometry_runner.py --mode undefined --output /absolute/fresh/results
python3 -I -B /absolute/repo/scripts/map_geometry_runner.py --verify /absolute/results/map-input-undefined-RUN_ID
```

Release and UBSan with `float-cast-overflow` each passed 34 cases: the original
large-width/NaN/infinity defects, four edges, finite largest/smallest dimensions,
the maximum `int` grid dimension, and failure output preservation. Each compiler
and test process has a 60-second limit. Reports bind the three explicit authored
sources, binary, process output and result hashes. No city model, GameData,
original game, GUI or audio device is executed.

This verifies the coordinate component. It does not establish original terrain
semantics, faithful city rules, App interaction, rendering or original save
compatibility. The separate local city prototype has no demonstrated original
rule source and is outside this component's publication.

## Quarter turns: flat geometry only

The manual (p. 19) separates clockwise / counterclockwise map turns and
reset to north from building rotation. The live compass stays disabled.
`FlatMapTurn` is an explicit diagnostic argument, **not** a saved view
number or a change to `OriginalMapCamera`. Its axes describe the displayed
world, not a camera orbit: a clockwise step sends a southeast offset
southwest. Rotate relative cell coordinates before applying the diamond
aspect ratio. Invert before rounding a click in world coordinates. For a
fractional zoom, inverse-rotate the splitter's logical chunk offsets too.

Run `python3 scripts/map_data.py test` and repeat with `--mode undefined`.
For all four turns the tests compare asymmetric flags, cell centres and
inverse picks with an independently permuted north-facing grid at seven
zoom levels, plus a 981×965 half-zoom view split on both axes. This is a
flat, top-left image-space contract. A bare geometric pick tests crop
bounds, not terrain eligibility, elevation, sprite opacity or object hits.

Do not enable live rotation until the following agree in the same scene:

* `map_reference.cpp` consumes multi-cell stamps and schedules their
  `View0DrawCorner`; directional ground variants and draw flags cannot
  be recovered by rotating the output pixels.
* `original_building_scene.hpp` has multiple logical footprint corners,
  but placement offsets, composite bases and overlay draw/pick order
  are not bound for the other views. Figure facing in
  `original_figure_image.hpp` is separate from walking offsets and
  depth ordering. Changing the figure update view is not a camera fix.
* `app/main.mm` screen panning, hover/drag, zoom anchoring, and
  `app/original_minimap_view.hpp` viewport inversion must use the same
  basis. Camera invalidation in `app/map_surface.cpp` and checkpoint
  restoration also need an explicit view contract before exposure.

## Residential wall selector

The supplied manual p.98 shows Gardens at the top left and Residential
Walls in the lower middle of the **main** Aesthetics selector. The latter
matches the planted wall on China_Interface physical record 1638. At
1024×768 its 54×53 face belongs at (911,372), not the first slot
(857,318). The native tool is still the direct type-231 construction
action. Neither a separate submenu, its first cell, nor the roles of the
related 1639 and 1640 states have been established. The Military
Fortifications entry on p.109 is different.

The default AppKit geometry audit temporarily admits inactive tools.
It compares the rendered type-231 neutral button against record 1638
at 1× and 2×, checks the Military type-129 button independently and
excludes the residential family from the type-232 gate binding.
These fixture checks do not override normal mission permissions.

## City map inspection

### Original evidence

The supplied Emperor Manual p. 8 documents right-click inspection for regular
walkers and buildings. Page 32 calls out the house's evolution feedback. Page
25 distinguishes leaving Road placement by right click from Undo. The provided
EmperorBuildingModels and EmperorFigureModels tables identify the requirements
and ordinary walker roles. Original house text also describes a supply-detail
toggle and tax/sentiment messages; the first native dialog here is not a full
recreation of that panel.

### Native behavior

- In an active tool, right click cancels the tool; it does not look up the object
  beneath it, refund a completed road or place anything. An idle left click
  doesn't open these inspections. Normal left-click placement is unaffected.
- Right click on ordinary walkers opens their role and available relevant live
  details. The population Walkers view can still inspect visible walkers while
  hidden buildings are no longer targets.
- A house is inspectable on its footprint or its visible artwork. Its occupants,
  water service and first known hold come from live simulation state and models.
  This is read-only and does not run an evolution update. Market inspection
  still resolves child stalls to the parent and lists its stock.
- Picking uses the current native scene's ordered sprite commands and nonzero
  alpha. At fractional zoom it samples the center of the corresponding logical
  pixel. Foremost drawn art is a native choice, not a verified original rule
  for overlapping walkers/roofs. Hero/banner commands, the full styled original
  dialogs and original bare-ground/road behavior are not certified.

### Validation

Build the AppKit suite with the legal local data root using
`game_lab/app/build.sh --playable-ui-window-test`. The optional
`--population-world PATH` argument uses a disposable, read-only populated native
checkpoint. Its inspection assertions send left/right mouse events through the
AppKit window and capture the alert's contents without waiting in the modal
loop. The test asserts that inspection does not change treasury or world
revision. Do not commit the checkpoint, screenshots of original resources or
any game data.

The star beside Undo centers the camera on the latest building that actually
caught fire in the current city. It remains disabled before the first such
event, while a campaign decision is pending and after opening a checkpoint.
The popup count survives a save. The map location is session-only.
Run the window harness with `--last-event` to test a synthetic fire in
isolation. It places a hunter's tent, sets the risk and random state of a
temporary copy just before phase 44, and exercises the timer, alert, star
and reload. It never saves these settings to the player's city.


### Clear cursor on the live map

The manual (pp. 25–26) distinguishes Clear's shovel pointer from its
toolbar face. The optional `EMPEROR_ORIGINAL_EXE` must explicitly name
a local original (see README). No automatic search, installation,
execution or copy. PE resource group 130, language 1033, points to a
single monochrome RT_CURSOR 1 (308 bytes including hotspot). The locally
examined EN and CH resources match the existing pinned SHA-256 and
hotspot (5,26); the 32×32 image is independent of toolbar art 1283.
Without a verified resource the map retains the system pointer in Clear.

Run the AppKit harness in separate processes with GameData configured.
Use `--clear-cursor-window original` with the explicit executable and
`--clear-cursor-window system` with it unset or invalid. The test compares
the authenticated NSCursor bitmap and hotspot, then inspects AppKit's
actual cursor-rectangle registration on the visible Xia I map, not the
hardware pointer or a composited screenshot. Select both Clear entries,
cancel via Esc and right-click, switch to Road and a normal building,
and remove one freshly built road tile at its displayed cost.

### Individual work settings in specialized dialogs

Manual p.54 separates the individual building switch from the industry
setting. The ironworks, Confucian academy and tax office retain their
staffing, material and road panels. For an independently employed
building, the action reads and changes only its own `laborDisabled` flag
via the common work command. An enabled building can have no employees.
Opening the dialog still refreshes road access and advances the revision
once; closing it does not submit a work command. A command requires the
same revision, owner, type and work setting that were displayed.

Local AppKit test: `playable-ui-window-tests --work-world MIXED OFFICE`
uses two disposable Xia IV checkpoints at N=39372. OFFICE has the staffed
tax office (slot 111, 61,61) near the administrative city. In a test-only
copy, allow Confucian worship and bypass mission placement restrictions,
place an ironworks (112, 63,60) and an academy (113, 42,58), then save
MIXED without stepping. The test right-clicks each, stops, closes,
resumes and closes again. It checks the other buildings' switches, cash,
and staff before any labor pass. Only OFFICE advances: after stop and
resume, two 102-update windows show 8 → 0 → 8 workers. These are controlled
UI checks, not campaign eligibility or production tests. In particular,
stepping the forced ironworks in this mission can hit the existing
`building_virtual20_416d20_slot_112_type_40` refusal.

### Materials at an individual workplace

The original Chinese text distinguishes wood and paper for both the tax
office (4007–4010) and academy (7481–7482). Read the current building's
selected input (model 10 or 27) and stock, not the empire's paper flag.
A mismatched or unsupported model is unknown, not timber. A conflicting
or negative quantity is unknown, not zero. For type 40, the iron furnace
text (7509–7522) describes ore. A returning miner credits the secondary
stock, and smelting dispatches the finished load directly on a cart.
The shared input word is not an inventory of finished iron.

Add a third checkpoint PAPER to `--work-world MIXED OFFICE [PAPER]` to
exercise a live change. In a disposable copy of OFFICE, enable Confucian
worship, visible own-city paper production (resource 27) and the paper
scenario flag. Place an academy at (42,58) without advancing. Do not set
the input field of either building. In this controlled fixture the new
academy already shows 0 paper, but the existing staffed office still
shows 100 wood at N=39412. Its own lifecycle selects paper and clears
the old wood at N=39413; the same right-click now shows 0 paper. This
checks model selection, not a delivery of paper or a Xia mission unlock.

### Residential supply detail

The native 供给详情 / 返回概况 buttons follow the housing detail toggle
attested in EmperorText 4282–4283. The overview still uses the evolution
pass's first known shortfall. The detail page reads this house's own
House1 payload, not the market or city totals. Goods use the seven mapped
MarketHouse inventory slots. Water, medicine, entertainment and religion
use the same counters that visits replenish and the service pass decays.
These numbers are not days or percentages. Water counters can refresh
before the next pass that derives the overview's supply flag. A missing
payload, negative stock or an out-of-range quality score is not a zero.
The layout is native, not a pixel match. Tax and sentiment are separate.

`--house-world PATH` opens a disposable Xia II N=20677 checkpoint. Four
map right-clicks on house 28 each open the real summary, enter the detail
page, return and close. N=20677 → 20685 shows ordinary water 82 → 96,
food unchanged at 39. N=21331 → 21332 shows food 34 → 44 and quality
20 → 31 with ordinary water unchanged at 95. The test checks the figure
links against displayed house data, zero service values, timer suspension
and unchanged scene/revision. Detached checks cover missing and invalid
values without modifying the simulation.

### Supply at the final housing tier

Manual pp. 29–32 distinguish the last common and elite tiers and their
continued dependence on supplies. For type 10/model 7 and type 17/model
14 the overview checks the **current** model, as the evolution pass does,
and reports its first missing supply even at the top. A satisfied supply
check is not a guarantee about desirability. Missing requirements are
unknown. This does not infer era caps, predict a date, change consumption
or claim the native transition to apartment graphics matches the original.

`EMPEROR_TEST_TOP_HOUSE=1` with `--house-world PATH` uses an isolated
copy of the same Xia II checkpoint. No top-tier home was present in the
six local original saves. To isolate supply, the test seeds goods and
services at occupied house 28 and uses the existing force-evolution flag
to bypass desirability. It never writes the building type, model table
or delay. The native simulation raises the cottage to the last common
tier at N=20899. It consumes its last tea at N=21256; the right-click
summary switches from sufficient supply to missing tea while the house
is still at the top. At N=21765 that warning remains. At N=21766 the
house drops a tier and tea becomes an upgrade requirement instead.
This is a controlled common-house regression, not a naturally achieved
apartment, original executable trace or elite-house window test.

### City reports and sound settings

The palace button opens City Summary and closes it on a second click.
The adviser tabs and number-key reports remain available. Crop inspection
opens the food and hemp article directly. Back returns to the field after
you finish following any related links.

The groundwater view uses the active terrain grid with the installed
blue and gold tiles. The goods view shows the stock in each home and
replaces unrelated buildings with grey footprints. Switch off the view
to return to the normal city without changing any stock or terrain.

Safety shows the city's health score, epidemic risk and household unrest.
W shows wells and homes. H keeps homes and medical facilities visible.
Z keeps inspection towers visible and marks building risk on the lots.
Press the same key again to return to normal. Right-click a clinic,
well, tower or school for staffing, the work switch and service details.
A building can have a reachable street nearby while still lacking a road
on its edge for dispatch.

Sound Options retains separate music, voice, game effects and ambience
settings for the running app. OK applies all four levels. Cancel discards
the draft. The master gain and mute apply to every channel, including
previews. The mixer does not add new campaign voice or ambient triggers.

### Household tax coverage and receipts

Manual pp. 68–70 distinguish recent visits from year-to-date receipts
and say to right-click a house for the latter. The overview uses this
home's active visit byte (not a citywide percentage), plus its House1
payment accumulator rounded the same way as originalBuildingMonthlyTaxes.
AnnualFinance clears that value for occupied houses. Lack of current
coverage is neither proof of debt nor zero past payments. An unbound
home or unrepresentable total does not become a false zero. Occupied homes now show
current service sufficiency and an explicitly estimated household mood.
The estimate uses the local unrest value and the city survey bands.
The exact original message cutoffs are still open.

Run `EMPEROR_TEST_HOUSE_TAX=1` with `--house-world PATH` on a controlled
Xia IV N=39372 checkpoint. This is **not** a campaign-permitted build.
The setup starts from the N=39168 trading checkpoint in an isolated
test map with mission construction restrictions off. Place an upright
administrative city (37,58), advance 102 updates, place the tax office
(61,61), then advance another 102. Supply 100 wood to the office and
its inventory mirrors. The city employs 40 administrators and 8 office
workers. No tax official, home visit, payment or treasury income is
injected. Reload normally. At N=39605 house 29 has no coverage; at
N=39606 official 258 has visited but no payment has posted. N=39983
still shows zero, N=39984 shows 4 gold (41000 ten-thousandths) for
this home versus 26 collected across the city. The regression opens
four real house dialogs. Detached checks cover expired coverage and
missing data. The tax calculation itself is unchanged.

### Warehouse and mill

The supplied manual pp. 58–60 and 63 describes per-resource stock, limit
and orders in these buildings' own right-click dialogs. The native modal
shows the building's eight bays, live staffing and a row per listed resource.
Labels follow EmperorText 4386–4397. Stock is in units (件); the limit is in
loads (担, 100 units). Each row has an order button and two limit arrows.
The original Xia II warehouse cycles 接受 → 获取 → 清空 → 不接受 → 接受
for hemp. Both the empty hemp warehouse and an empty millet row at the
mill allowed 清空. The native button follows that sequence for supported
resources. 获取 needs at least one load of capacity. An empty row can
keep its 清空 order until goods arrive. No cart leaves without cargo.

Get is limited to listed mill foods 1–9 and warehouse resources 19 and 25
with the playable partial-return guard and normal scheduler. A valid order
is not a promise of delivery: the home building still needs workers, an
available cart, space and a reachable stocked source. Strict play and
unbound resources cannot issue Get or Empty.

The manual pp. 59–60 specifies a loaded worker, not immediate deletion of
goods, when there is no accepting mill or warehouse. A waiting cart keeps
its payload even if the source changes its orders. The following are native
assumptions, not verified original timings or priorities:
`HYPOTHESIS(storage-empty)` takes up to 100 units from the first stocked
Empty commodity before Get when the primary cart is free. It retries every
12 updates using the nearest road-connected staffed store explicitly set to
Accept, checks the target's current policy and compatible bays at arrival,
and retries with any undelivered remainder. Native-only cart actions 240–242
distinguish this path from an existing Get or a depot's trade cart.
Strict dispatch retains its prior refusal.

The × control sets all listed orders to 不接受 for this building only, keeping
stock and limits intact; it is disabled if a row cannot safely be edited.
An unsupported legacy limit is shown without normalizing it. Confirm applies
all changes on one private world clone, publishing once and only if every
row validates. Cancel and unmodified confirmation make no changes.
The Developer warehouse policy command is unchanged.

Use the AppKit suite's `--storage-world PATH` with a disposable populated
checkpoint with 100 units of game meat in a mill, room and labor for a
second road-connected mill and a warehouse, and no competing deliveries
during that transfer. The harness constructs both buildings in memory. Right clicks open the real modal
loop: the harness sends test-window mouse events to change orders, step
limits, cancel, confirm and reopen. The second mill requests game meat with
a four-load cap. The fixture checks the home cart, source debit, return
credit and physical stock plus cargo on every step. This is not a natural playthrough
or a measurement of the original executable.

For the in-flight checkpoint regression, set `EMPEROR_GAMEDATA_ROOT` and run
`python3 scripts/storage_checkpoint.py APPKIT_TEST_BINARY OCCUPIED_WORLD`.
Use the same disposable input as above with 32 additional updates free of
competing transfers. The source refuses game meat at a three-load limit;
the requester uses Get at four. The test checks both policy records every
step and compares the loaded cart's identity, position, action, cargo and
the two stocks at matching updates through 32 steps beyond delivery.
It compares uninterrupted play, cancelling the File menu's load while
paused and while running a finite target, and saving from the File menu
then restoring in a fresh process. Only the file chooser result is stubbed
for menu actions. The fresh process uses the native checkpoint open routine.
The script creates and removes its own temporary checkpoint, never replacing
the input.

The mill illustration on p. 59 shows stock in units and a separate limit in
loads on each row. It does not establish the exact Chinese warehouse layout
or threshold for Get. The storage dialog's bottom X refuses all resources at
that building; it is not the Commerce screen's citywide stockpile setting.
Archived original market-buyer pickup (100 units left the mill) is a control,
not evidence for a mill-owned cart. The synthetic figure suite covers
player-set Get for all eleven bound combinations against a stocked warehouse
with a second resource. This does not establish original dispatch timing
or any other commodity route.

The English manual's mill paragraph (printed p. 58, following the
Commerce description on p. 57) excludes food held at a warehouse or
marked Get by that warehouse. Those are different orders. For game meat
and millet with an active mill Get, exclude a city-held ingredient from
warehouse sources at dispatch and on the cart's next search. Keep other
requested foods and mill/depot sources eligible. **HYPOTHESIS(mill-hold-at-pickup)**:
if the player places the hold en route, re-check before withdrawing from
the warehouse. Use the existing zero-load retry or cleanup and leave
already loaded returns alone. Compare a warehouse debit just after an
original late click to settle timing. No new automatic low-stock order,
salt rule, general store withdrawal gate or checkpoint field is introduced.

Run `original_figure_tests --mill-stockpile-test` for ordered cart paths
including both owner slots, alternative suppliers, a warehouse's own Get,
late holds, already loaded cargo, and the normal Get and Empty regressions.

For the AppKit run, use the occupied Xia input described above with
`EMPEROR_TEST_MILL_HOLD=4` or `5` and `--storage-world PATH`. This places
a test warehouse, accepts both ingredients and seeds 100 units of each
after staffing. Keep the peer held in all four trials. Load the same
disposable file before each trial; use the production order API to
vary only when the target is held: never, the first 100 updates, after
the cart reaches the warehouse but before the debit, or after loading.
In the third trial release once the empty carts retire. Track warehouse
balance, cart cargo and the one-step credit on unload. A separate market
buyer can consume food from the mill while the cart is away, so total mill
stock by itself is not a valid measure of the Get transfer. These checks
use real playback and the File menu, not a natural campaign or an
original-game run.

Original Chinese recording evidence (local `BV1W4411971F_p2`, 05:31–05:41):
the warehouse and mill each have a separate order table. The warehouse
shows stored 0 and remaining 32 loads even though no workers are present.
In the mill, game meat shows 1,000 physical units with 获取, and millet
shows 0 with 接受. At 05:35 the millet order changes from 不接受 to 接受 when the pointer is
over its outlined order field. The recording does not identify the mouse
button or every state of the cycle. Each row has its own limit and down/up triangles.
Across 05:37.6–05:40.8 the down arrow changes each of these two mill rows
through 32 → 28 → 24 → 20 → 16 loads, one row at a time. This verifies
the high-range mill steps and separation of quantity, order and limit.
Neither the low range, warehouse step sizes, full order cycle, Get
dispatch nor the original dialog's anchoring rule follows from this clip.
The opening crop includes a viewport edge, so it cannot calibrate panel
placement. Source frames remain local.

A changed row shows 恢复本行. This is a native editing aid, not a verified
original control. It restores **both** the order and the limit recorded
when the panel opened, including after ×. It does not touch stock, commit
an order or reset any other row. Confirm applies the remaining drafts;
Cancel discards them. The admission fixture below stages Empty for ramie
and refusal for porcelain, restores ramie to Accept at one load, then
checks cancellation, confirmation and reopening. The mill Get fixture
checks restoration to a four-load Get after a limit change and ×.

Commerce (manual pp. 56–57) has a separate goods list.
It includes mission-listed goods at zero, configured trade goods and stock
in live mills, warehouses and trading depots. Sum physical units per item
before counting whole loads of 100. Cart cargo and unused space do not count;
missing storage data gives an unknown amount. Counting disconnected stock is
a physical inventory convention, not a verified original availability rule.
The original Chinese help (EmperorMM.txt, 商品囤积, line 161) specifies a
red name, a second click to release, no market pickup or sale, and retention
for gifts/offerings. **HYPOTHESIS(city-stockpile-scope)**: click the name
column for ramie (19), lacquerware (22), bronzeware (23), finished silk (24),
or porcelain (25) to suppress market dispatch and pickup at arrival, not
already loaded cargo. Raw bronze (11), raw silk (12) and raw lacquer (14)
remain unaffected. Withheld finished goods remain available for gifts.
**HYPOTHESIS(plain-mill-food-hold)**:
in a city with one live mill, no seasoning there and no grand market, game
meat (4) and millet (5) also have independent orders. Exclude held ingredients
before counting full-load varieties and ranking the foods. Never switch off
the whole food stall (28); release is allowed even after supply changes.
The export candidate and station sale checks exclude each of these seven
goods. Trade cases are authored, not a natural campaign or original trace.
Do not reinterpret the goods unavailable flags or any original SAV bit.
No new rules for other goods, imports, mill receipts, industry or construction.

The App v2 figure-context extra record keeps 29 fields with no orders, 30
for ramie/porcelain (two booleans, 19 then 25), and 31 when either food
is held (field 30 plus field 31, 4 then 5). Field 32 is present when
finished silk is held or when the following field is needed. Field 33 is
a nonzero 32-bit mask whose only allowed bits are 22 and 23, one per finished
good. It is never emitted for the older orders alone. The city and
continuation must agree. Release lacquerware and bronzeware for a 32-field
reader; also release silk for a 31-field reader, the foods for a 30-field
reader, and all orders for a 29-field reader. The v1 writer
refuses active orders instead of silently dropping them.

For this check, add `EMPEROR_TEST_COMMERCE=1` to each warehouse run below.
This replaces the transfers with a Commerce check using the same fixture:
one load of game meat, zero ramie and porcelain before setup, then three
loads of the test good across two warehouses. Confirming X on the first
changes its acceptance, not the second warehouse's rules, global goods
flags or the combined stock. Click the name in the scrolled list, save,
clear, load from disk, and release. The held row must survive at zero units;
the order changes neither warehouse balances nor local limits. Run the
building supplier checks and original_figure_tests --stockpile-test for
dispatch, pickup and trade. The --homage-world case spends held porcelain
through the same withdrawal path as a goods gift.
For finished lacquerware, bronzeware and silk choose
`EMPEROR_TEST_WAREHOUSE=22`, 23 and 24 in separate runs with
`EMPEROR_TEST_COMMERCE=1`; use 19 and 25 as regression controls. Separate
native dispatches used stocked disposable Xia IV saves and real city gifts:
each held commodity 400 → 0 with the normal 100 cash envoy fee and no stock
left to fund a second shipment. This setup does not demonstrate production.

For a warehouse round trip, run the same `--storage-world PATH` separately
with `EMPEROR_TEST_WAREHOUSE=19` and `EMPEROR_TEST_WAREHOUSE=25`. As with the
mill fixture, the test bypasses campaign construction restrictions to place
two warehouses. Staffing and access come from 100 normal updates. The test
prepares initial stocks of 200 and 100 through the normal storage callback
in a disposable checkpoint, then opens it. Right-click the second warehouse
to Get up to two loads; both warehouses now have 100 and 200 respectively.
Change the second warehouse to Accept up to three loads and the first to
Empty. The second cart must belong to the first warehouse, not the Get owner.
The trace checks loaded movement between the two road entrances, physical
arrival, all 300 units conserved, no mill deposits, and no duplicate delivery
32 updates after each return. No figure or route is seeded. This does not
test natural resource production or whether the campaign unlocks these tools.

For both warehouse commodities in fresh processes, set `EMPEROR_GAMEDATA_ROOT`
and run `python3 scripts/storage_checkpoint.py --warehouse APPKIT_TEST_BINARY OCCUPIED_WORLD`.
The live window saves to a new file via the File menu while the source's
loaded Empty cart is between the two road entrances. The run continues
through unloading, return and 32 subsequent updates. A new process opens
the temporary checkpoint paused and repeats that interval. The script
compares every update, including cart and policy IDs, action, position,
cargo and both stocks. Both branches check the orders, three-load limits
and all 300 units. Only the chooser path is supplied by the harness.
Omit `--warehouse` to run the separate mill Get and cancellation suite.

The 可收 (units) column previews the arrival gate in
`originalFigureWarehouseDeliver`, using the order and limit currently
shown in the panel. It is not dispatch eligibility, a promise that an
Empty cart will choose the store, or a reservation for cargo on the road.
Only matching bays and unassigned empty bays count. Different rows share
empty bays, so their numbers cannot be added. A rejected or over-limit
item has zero room. Unknown policy, invalid bay data or an unbound
ledger is not shown as a numeric allowance.

Use `EMPEROR_TEST_ADMISSION=1` with `--storage-world PATH`. A staffed
warehouse is seeded via normal delivery with seven full porcelain bays
and 200 ramie in the eighth. The modal must show 200 additional ramie
and no space for porcelain or another accepted item. Test a limit below
stock, cycle the orders, cancel, confirm a three-load cap and reopen.
Lower the cap from three loads to two (full, not over the limit), then
one. The inline notice distinguishes keeping the stock from choosing
Empty, which requests a transfer. Cancel the reduction, repeat and
confirm it, then reopen. The original 200 units and shared balance
must remain intact, with Accept still selected but zero new intake.
Check that copies of the live warehouse can take the indicated amount
but not one unit more. Never use a failed oversize delivery alone as
evidence of no available space: it can write a prefix before returning 0.

The same admission run then reopens a disposable copy with injected
limits of -1, 1350, 3600 units and a separate unsupported order (8).
These are compatibility probes, not values claimed to occur naturally.
Each row keeps its signed limit, gives a specific read-only reason and
offers no approximate admission number. Bulk refusal is unavailable.
Cancel and confirm edits to a different supported row, then save and
reopen. Both policy copies, order records and inventory must retain the
original values except for the one confirmed limit.

The right-click panel reports new Get/Empty dispatch separately from
cart activity. It checks the working switch (inputs.laborDisabled), the
selected dispatch exit (poolRoadSelected) and the model's half-staff
threshold. A stopped store can still show workers until reassignment.
An isolated road is not the same as no exit: a cart may still leave on
the local network. These gates do not diagnose every workshop delivery
or cancel a trip already underway.

Use `EMPEROR_TEST_DISPATCH_STATUS=1` with the same `--storage-world`
fixture. The harness orders Empty by right click and uses the existing
working API to stop and resume the same mill. Worker counts and cached
road-selection inputs are staged in disposable checkpoints, not produced
by removing roads in play. Each right-click reading is compared with the
native phase-31 dispatch on a copy of the displayed city, excluding other
building hooks. The controls check source stock and the owned 100-unit
load, not merely the presence of a cart animation.

The cart line is a snapshot at right-click. It follows only the building's
registered slots, checking the live figure's identity, owner and type
against the update and cleanup paths. A visiting market buyer does not
count. Empty starts in a waiting state even if it can dispatch later.
Show no reachable receiver only when the current native target selector
has data and actually finds none, not simply because the cart is waiting.
Unknown links or unclassified actions are not evidence of an idle cart.

Set `EMPEROR_TEST_CART_STATUS=1` on four separate `--storage-world` runs:
the ordinary mill Get, mill Empty with `EMPEROR_TEST_EMPTY=wait`, and each
of the two warehouse runs above. The harness right-clicks during transport,
reads the modal line and cancels without changing city revision or update
count. At the mill's first pickup the primary cart carries 100 units
back while the secondary cart is still fetching. Both lines must appear;
the cargo in transit is not yet counted in the receiving mill's bays.
The ordinary window suite separately exercises stale slots, a
visiting buyer, multiple cart roles and missing movement data.

To inspect the walker itself, run separate `--storage-world` tests with
`EMPEROR_TEST_WALKER_CARGO=1` and `EMPEROR_TEST_WAREHOUSE=19` or `25`.
This variant seeds **150 units in each warehouse**. The receiving order
limits Get to 200, leaving 50 units to fetch. The subsequent Empty trip
moves 100. Only the initial stock is staged: real carts must move through
the road network, and stock plus cargo must remain 300 on every update.
The harness right-clicks a visible cart pixel in each of three states:
empty outbound, loaded return and loaded delivery. The actual alert must
pause playback and report only this cart's owner, action and load without
advancing the city. Set `EMPEROR_CAPTURE_DIR` for the three alert captures.

The alert reuses the storage panel's per-slot checks for types 21 and 22.
For type 19 the amount is shown only on a registered primary cart in
actions 6–9 whose subtype matches its producer's output. Detached window
tests cover that case, invalid links and an ordinary walker with a nonzero
amount. Other role-specific cargo (e.g. traders) is not inferred.

For Empty, run the same `--storage-world` test with `EMPEROR_TEST_EMPTY=direct`
and `EMPEROR_TEST_EMPTY=wait`. The second run changes the target to Accept
by right click after observing 48 loaded waiting updates. Both runs check
the source-owned cart, physical arrival, per-step conservation and lack of
duplicate credit for 32 updates after return. The figure suite also changes
the order during transit and excludes a nearer mill for warehouse non-food.

The figure suite checks that an intake edit leaves the other resource,
the other building and existing goods untouched. With all eight warehouse
bays occupied it also checks that space in a bay reserved for another
commodity cannot receive a ninth bay's cargo. For future cart tests, assert
stock and cargo independently of the delivery function's return: physical
exhaustion can return zero after writing part of a delivery.

### Reopen a Qin victory and enter the next city

With the player's data root set for this command, run the campaign window
harness against an existing, earned Qin I or Qin II victory. Use a separate
build directory so the checks do not replace an installed application.

```sh
EMPEROR_GAMEDATA_ROOT="$PWD/GameData" EMPEROR_BUILD_DIR="$(mktemp -d)" \
  sh game_lab/app/build.sh --campaign-window-test --qin-earned-handoff "$VICTORY"
```

`VICTORY` is the absolute path to the player's victory checkpoint. The
harness checks both earned goals, clicks Proceed and Enter City, saves the
new city to a temporary file, reopens the original victory and then advances
the reloaded new city by 100 updates. In Qin II, the first two pending city
events unblock city 1 and disable city 10. The third, event 19, changes the
relationship between cities 1 and 0. The test checks both directions before
entry. No test sets a victory flag in this route.

### Reproduce the real Xia IV to V handoff

The goals panel shows annual merchandise production in loads (担).
One load equals 100 internal units. A target of 400 therefore reads
as 4, and 399 reads as 3.99. The progress bar and victory check still
use full internal units. The saved trading-partner goal contains only
its target. The panel reads the current count from the city's trade
relations even before the first monthly update.

Set `EMPEROR_GAMEDATA_ROOT` to the player's own data. The long
`python3 -B scripts/app_map_surface.py xia-hemudu-playthrough-test` also runs
the established Xia I–III paths in a temporary directory. For the separately
validated leg, run the map-surface test binary with
`--xia-hemudu-iv /absolute/path/to/disposable-copy.emworld` on the earned
Xia IV opening (currently N29376) or the pre-dispatch save at N36720.
The test writes to new sibling paths without replacing old snapshots.

After a January start the player pauses three hunting lodges, waits for
the May event and saves before the October dispatch. The player pays the
Hemudu envoy, waits for the agreement, opens the inherited warehouse to
jade and carved jade, builds the station and orders jade and rice. The
inherited mill also needs an explicit rice order.
Physical cargo and imports must reconcile at every update. It then checks
the natural yearly win, new Xia V terrain with empty stocks, and 100
additional updates after a fresh-process reload. The AppKit companion
`--xia-four-earned-handoff PATH` uses the produced Xia IV victory snapshot
to check the actual Proceed/Enter controls, save/reopen of the new city, and
manual opening of the old IV snapshot without changes. Original Xia VI points
to Xia V, not to IV. See [P03 result](ORIGINAL_GAME_GAP_AUDIT.md) for
the original comparison and observed amounts. No generated checkpoint,
log or original material is checked in.

### Develop the earned Xia V city

`python3 -B scripts/app_map_surface.py xia-five-playthrough-test` adds a
settlement leg to the Xia I–IV route. To reproduce just this leg, append
`--xia-five-entry PATH` with the earned, empty Xia V checkpoint at N48960.
The runner uses a temporary copy and keeps the configured data root.
Fifteen homes, a well and an inspector tower cost 266. The settlement reaches
30 residents and 8734 cash at N49980. A new process opens the sibling
`.settled.emworld` file and advances 100 updates. Neither immigration nor
construction alone earns credit toward the 40 qualifying residents or the
500 units of annual finished silk. Two copies of the settlement compare
roads before and after building a shed and a weaver. A corner road alone
cannot enable either exit. Each order passes a v2 reload and 102 updates
with the same costs and staffing.

`python3 -B scripts/app_map_surface.py xia-silk-playthrough-test` follows
the same route and accepts the same `--xia-five-entry PATH` shortcut.
The city pays for two sheds, two weavers, 39 mulberry trees, a warehouse
and roads. The test follows tending, raw silk carts and workshop stock.
The first 100 finished silk leave at N53633. A fresh process resumes
the shipment, buys an inspector tower at (70,66) and checks the warehouse
bays. A control without this tower lost the warehouse before the fifth
shipment. At N58752, 1200 units were stored and two 100-unit carts were
still traveling. The previous-year ledger and the goal both recorded
1400. This separate run from the earned Xia V opening supplied no stock,
workers or victory flags.

### Supply a third food in Xia V

`python3 -B scripts/app_map_surface.py xia-import-playthrough-test`
continues from the silk settlement. Use `--xia-five-entry PATH` to
start at the earned Xia V opening or `--xia-annual-entry PATH` to start
at the N58752 annual checkpoint. The runner copies the supplied file.

The first paid envoy to partner 0 returns without an agreement at favor
50. A 500 payment raises favor to 55 under the existing homage hypothesis.
Both envoys cost 100 each. The second request opens trade at N63648.
A station at (68,55) costs 140. Its 400-unit millet order produces a
first receipt of 100 at N64837. The city spends 27 and uses one quota
unit. The test checks the merchant, goods and accounts, then reopens
the city and advances 100 updates.

On this map the farmhouse at (72,56) can serve wheat at (75,56).
The player may import millet but cannot grow it locally. A separate
mission construction test checks the failed planting leaves cash and
revision unchanged, then reopens a paid wheat farm and runs 102 updates.

### Feed and settle an elite lot in Xia V

`python3 -B scripts/app_map_surface.py xia-meals-playthrough-test`
adds the mill, market and first elite residents. Use the earlier entry
options or pass `--xia-import-entry PATH` for a copy of the N64837
receipt. The route uses the modeled fishing and homage behavior.

| Update | Observed result |
|---:|---|
| 65949 | The mill at (69,60) collected millet from the depot and received fish from the quay at (75,61). |
| 72993 | A staffed farmhouse supplied wheat to the same mill. It held 400 millet, 600 fish and 100 wheat. |
| 74311 | A grade-3 buyer supplied the market at (49,72) with quality-60 food. The entrance at (49,75) belongs to the active road network. |
| 74441 | With a peddler active and the market's food stock falling, the vacant elite lot at (54,71) received 10 food at quality 60. |
| 74969 | A migrant reached the lot. The type-13 home held six residents. |
| 75069 | A new process advanced the occupied city another 100 updates. The level-14 housing goal remained unmet. |

For the market, use food bounds 3/3, raise commerce priority to 4
and pause the two weavers at (59,66) and (61,66). The occupied lot's
desirability was 4 against an upgrade threshold of 50. Hemp, ceramics,
silk, herbalist, music, acrobat and ancestor service were still missing.

### Develop the Xia V estate district

Run `python3 -B scripts/app_map_surface.py xia-six-playthrough-test`
with the same data root. To replay only the last stretch, pass
`--xia-elite-entry PATH` with the first move-in checkpoint from
`xia-meals-playthrough-test` (N74969 in the recorded run). The shortcut
copies that file and assumes the same lots, priorities and open ground.
It cannot establish how an arbitrary input save was created.

The route spends 2863 and keeps the market's three-food setting.

* Pause the two silkworm sheds. Open pottery, hemp and silk stalls in the
  existing market. The clay pit at (72,66), kiln at (63,66) and warehouse
  at (65,60) share the mill's road network. The hemp farm at (62,60)
  has 20 fields on its south side.
* Add 30 common homes on connected streets to the north and west.
  Use stored food while the workforce grows. After 131 updates raise
  priorities for inspectors and services, industry, entertainment and
  religion. Restart the fishery and wheat farm before the year turns.
* Add five elite lots along the road at x=58. Plant gardens around
  the lots and keep the performers' route to the market stage open.
  The music and acrobat schools are at (59,93) and (55,96).
  Their route runs past the homes before turning west at y=75.

At N76704 the occupied homes at (54,81) and (59,81) had quality-60 food,
silk and active music, acrobat and ancestor service. The first pottery
delivery reached homes by N80376. At N81600 all five new lots held
pottery, but the occupants had fallen to one per house while waiting
for hemp. The farm started after the planting season, so its first
crop needed the next year.

The warehouse held 200 hemp at N84864. By N85680 the market held 180
and two homes had received 10 each. The five new homes reached level 14
by N86496 with nine residents between them. At N87312 each had ten.
The goal check counted **50/40**, retained the best silk year of
**1400/500** and offered Proceed. This is a native playthrough with
the normal player settings. Original update timing is still unverified.

**Optional patrol.** The automated route lost its first elite lot at
(54,71) before the harvest. In a separate run, reopen the occupied
city at N81600 and place an inspector tower at (44,73) for 16.
With this change both original lots survived. All five new homes
again held ten residents each at N87312. The city reached 707 residents
and had 2141 in the treasury before proceeding.

### Return from Xia V to Xia VI

The campaign package points Xia VI to Xia V. After a settled victory
the App can reuse the active city when its identity matches that link.
The map browser uses the source MAP while the live goals and campaign
label follow VI. For other links, choose the requested earlier city's
checkpoint. The explicit saved-city command remains available.

`xia-six-playthrough-test` saves the earned victory and reopens it in
a new process. After Proceed and Enter City, the test compares terrain,
buildings, figures, goods, orders and construction with the outgoing
city, then cold-loads VI and advances 100 updates. The N87312 route
carried 671 residents into 1876 BCE with a treasury of 6000. VI has
two new goals, 1500 population and 2000 annual production of resource 21.
The alternate patrol run carried 707 residents and all seven estate lots
through the same window and cold-load checks. VI initially displays zero
progress on its new goals. Its first monthly check updates the population
counter, so compare the actual population on entry to verify continuity.

In the 707-person city, the first month without new construction ended
with 623 residents. Twelve common homes lost water service and each went
from 14 residents to seven. To keep this neighborhood supplied, place
wells at (39,69) and (38,66) on entry to VI. The two wells cost 50.
The first two monthly counts in this run were 679 and 701. All twelve
homes had water at the second check, and the five level-14 homes still
held 50 residents. VI's annual production goal remained at zero.

Run `sh game_lab/app/build.sh --campaign-window-test --xia-five-earned-return PATH`
on the pre-Proceed victory. It counts qualifying residents independently,
compares goals with the package, clicks both buttons without choosing
a file, checks the camera and construction permissions, and saves VI
through the window. It reopens both saves and advances VI by 100 updates.
An unfinished V save must fail this check. The separate
`--xia-five-seeded-return PATH` control sets a temporary victory flag
to test the transition in isolation.

### Settle the final Xia mission

The later 671-person route had 35 qualifying residents at N86496 and
50 at N87312. Xia V ended with 2158 cash and peak annual silk production
of 1400. Check the new 6000 treasury on entry to VI. At N97920 the city
held 1339 residents and recorded 1700 annual weapons. Population reached
1527 at N102816, then fell to 1417 at N104448. Both goals were satisfied
at N107712 with 1586 residents and 3200 annual weapons. The treasury
showed −344 at settlement.

Run `sh game_lab/app/build.sh --campaign-window-test --xia-six-earned-complete PATH`
on the earned, unsettled VI victory. The HUD and banner both offer
“结算本关”. The test clicks the banner, checks “战役完成”, saves the
settled state and reopens it. Clicking “返回主菜单” on the restored
banner must show the title screen. This tests native controls. The
original end screen still needs a paired comparison.

### Empire city identity and map selection

Campaign Creator pp. 6–7 distinguishes the four map backgrounds, city
name choice, placement and visibility. The player manual (pp. 63–65)
selects a city before sending a gift or requesting trade. Use the active
package and mission, not the opening mission or a global faction-name
lookup. Grid14/15 +7 selects a name from both matching Chinese
`EmperorText.txt` lists (zero-based 743 and 7119); +42 selects the Empire2
place. Its +28 must point back to that same live faction. A hidden,
ambiguous, unbound or mismatched place cannot create a named marker.
Mission entry assigns even blank grids a non-player kind. Drop one only
with an empty authored identity, no city place even if hidden, and an
inactive, non-visible live record. This is not a trade-permission test.
In particular the pre-existing 通商 label uses enabled; it does not prove
that an agreement was reached or a shipment delivered.

`empire-map-art` is a presentation hypothesis: the Empire3 trailer
(1–4), place coordinates and SG3 reference are consistent with the
installed China_MapOfChina backgrounds and China_Interface city sprites.
Match bitmap pixel dimensions, not JPEG print size. There is no claim of
pixel registration against a live original. Missing art leaves the list
usable. The player marker is informational only; no rules are changed.

Run the AppKit window harness with `--empire-places-world PATH` on an
earned Xia IV checkpoint. Click original city markers for 河姆渡 (place
3, faction 13) and 大汶口 (place 2, faction 3); separately select each
named row through NSTableView. Both paths open the actual gift alert,
check the intended recipient, and cancel without a revision or treasury
change. Also check the non-selectable home marker, dormant grid 4,
blank grid 5, mismatched locale, invalid or ambiguous bindings and the
list fallback. This does not test a successful long-distance dispatch.

### Outgoing envoys (partial E28)

The manual (pp. 64, 76, 78) and the Chinese EmperorText line 1951
support showing an outgoing envoy and its destination. They do not
establish a position, a map sprite binding or a rule for two concurrent
trade applications. Show a text suffix on the destination, not a
fabricated moving sprite. Click that city for the selected-row summary;
the original city status remains in the status cell tooltip. No new
eligibility rule, countdown, duplicate suppression or diplomacy effect.

Recompute from the committed state, not a notification. For the player's
type 44, count living actions 6–8, distinguishing trade (linkedBuilding
4) from gifts (1). After exit, count only active generated records
matching the same sender and live recipient, with positive counter,
subtype 40 / +96=1 for trade or 1 / +96=10 / +48=3 for gifts. Completed
or disabled records cannot contribute. A reply clears that indicator;
its absence alone is not proof of an agreement.

Run the AppKit harness twice from a clean, earned N36720 Xia IV
checkpoint before dispatch: `--trade-envoy-world PATH` and
`--gift-envoy-world PATH`. In separate runs select 大汶口, pay tribute
of 500 and request trade, or confirm a 500 cash gift. Both use the normal
controls, verify the 100 dispatch fee, check every update for a gap or
double count until the reply, and check the map, list and 河姆渡 control
at the phase boundaries. The trade test uses the live agreement flag;
the gift test uses the recipient's cash-gift timer, not the display.
On this fixture both switch to pending at N38000 and clear at N39168.
These are observed native ticks, not a hard-coded original travel time.

### Read-only annual tribute (Empire → 贡品信息)

The selected, named vassal's current Grid15 annual terms are separate
from the one-off 500 cash controls. Only show cash (29), positive and
representable in a signed notice word, for a visible live partner in
its own slot. Require reciprocal vassal states, war 1 toward the player
and 2 back, and no block or annual flag on the incoming relation. The
latest matching **generated** notice is a separate status, not a receipt
inferred from the terms or the save's history. Do not enable the
opposite direction, material tribute, or editing from this evidence.

Run the AppKit harness with `--zhou-annual-tribute` and the original
preferences' annual response mode 2. On Zhou I, 曲阜 and 安阳 each
show 100 cash due per year; 蜀 has the same default field but no such
relation. At N102 the normal cycle generates two distinct notices.
Rejecting 曲阜 in Messages leaves 安阳 pending. Opening and closing
the viewer changes neither the notices, treasury, revision nor tick.
Blocked, reversed and invalid inputs are detached negative controls,
not a claim to have observed a naturally occurring rebellion.

### Government crossings

The manual's Government diagram (p. 68) places Bridge and Ferry at the
left and centre of the second row. Use the existing China_Interface
faces 1575 and 1578; the Infrastructure shortcut no longer duplicates
them. These are tools 123 and 210, not new placement operations. The
two-step ferry placement and multiple candidate shores in the manual
(pp. 71–72) remain distinct from the current automatic straight-across
pairing hypothesis. This change does not alter how either tool builds.
The [original manual, pp. 71–72](https://sierrachest.com/gfx/games/Emperor/box/02_manual2.pdf#page=71)
allows an offset second landing and shows all valid opposite-bank sites
before placement; leaving without a mate removes the first landing.
A placement-parity trial needs one start with two plausible candidates,
including a non-straight option, and must choose the non-straight one.
Compare with cancelling from the same start and choosing no second site.
Observe actual original range and eligibility; do not extend the existing
straight-line 30-tile check sideways by assumption.
The [original 1.0.1.0 patch README](https://www.gamefront.com/games/emperor-rise-of-the-middle-kingdom-1/file/emperor-rise-of-the-middle-kingdom-v1-0-1-0-patch-english)
also records a ferry-deletion fix for lost walkers. In a deletion trial,
identify a traveller before the crossing, delete the landing mid-crossing
on a disposable copy, and check the same traveller survives. Record the
original patch version; the note does not identify the recovery shore.

Run the AppKit harness with `--government-crossings`. Confirm Xia I
locks both entries under mission permission. On the Warring States
opening, click the Government tab and each original face. Inland clicks
must leave revision and treasury unchanged. The bridge at (88,21)
adds two traversable water-road cells for 12; the ferry at (66,29)
creates two reciprocal landings with (66,35) for 40. Save via File,
advance five updates and reload the disposable checkpoint; check the
same crossing cells and reciprocal links again.

### Government and city finances

The Options → 税/薪 alert, Game menu and 大臣 → 人口与财政 controls
preview one band at a time. The manual (pp. 50–51 and 68–69) describes
the wage and tax settings and distinguishes forecasts from receipts.
Numeric candidates come from the existing `originalCityWages` and
`originalCityTaxRates` tables, not the manual's approximate revenue
ratios. The alert pauses the host timer while open. Choosing a direction
commits one change; cancelling does not write. The menu and advisor
buttons commit the displayed step directly. At a limit only the outward
direction is disabled. The accounting handlers still decide whether the
change can be applied.

Set `EMPEROR_TEST_RATES=1` on the no-argument AppKit window harness for
the dedicated Xia opening test. It checks paused and running cancellation,
one change per setting in the alert and the reverse via Game, then visits
every band through advisor mouse events. At all four limits it checks the
menu, alert and stepper states and clicks the disabled stepper three times.
Every step checks both settings, treasury, simulation time and revision.
No monthly collection or payout is simulated by this test.

Select Industry with no building armed to see wages, projected annual
wages, employment and vacancies. Unemployment appears when positive.
A dash means the input is unavailable. The two buttons use the same wage
bands and accounting action as the advisors. The rates test also checks
that the forecast includes wages paid to date, the two clicks restore the
original band, and neither click advances time or spends cash.
Use `--industry-world PATH` on a staffed, nonterminal checkpoint with room
to raise and lower wages to repeat the checks with a positive forecast.

Manual pp. 68–69: select Government for this year's collected vs uncollected
tax and the share of residents in recently visited homes. Click the title
for a last-year / year-to-date comparison. The report lists selected
verified categories, not an exhaustive breakdown. The uncollected amount
comes from the two missed-tax buckets in originalBuildingMonthlyTaxes,
not the tax forecast minus receipts. Coverage weights the current residents
of live houses with an active tax visit; no residents means no percentage.
A partial administrative staff can leave missed tax even at a visited home.

The live current totals use originalCityRefreshActualBudget on a copy
because a cold save may have a stale summary. originalBuildingAnnualFinance
puts last year's income and expenses in incomeReceived and expensesPaid.
Unavailable detail in older checkpoints is shown as a dash, not zero.

For the focused AppKit test, run the window harness with
`--government-world PATH` on the read-only N=2 checkpoint derived from
the second original sample (572 residents). It checks the actual balances
and 516 uncollected with zero receipts. A disposable second checkpoint
seeds one visited home and distinct received, missed and forecast values
to exercise the display, not to demonstrate naturally collected taxes.
The standard window run covers the empty city and detached missing-ledger
and stale-summary cases. This does not verify the original display's exact
rounding, tax overlays or a tax-rate control in the sidebar.

### Religion: offering goods

Select Religion and click its heading (manual pp. 79, 84–86). Choose
a scenario-enabled hero with a staffed, connected sanctuary. Then pick
a good, select a size and click 举行祭祀. Closing the panel cancels the
selection. The question mark opens help topic 107. The city needs 100
residents and may make one offering per month. Hero and commodity names
come from the local Chinese tables (EmperorText lines 5191–5202 for heroes).

The Xia III panel displays mill food and warehouse goods in loads.
The native preview checks physical stock at eligible connected stores,
including permitted trade depot bays, even on the first paused frame of
a save. The debit repeats that check. One load is 100 units. Small,
medium and large take two, four and eight loads in the observed cities.
Quantities outside that population range and the favor gain remain
hypotheses.

Run the window harness with `--homage-world XIA_III_PORCELAIN XIA_III_MILL`.
Both inputs are earned cities with an active shrine. The current route
uses N=27540 with 400 porcelain and N=25032 with game meat and no
porcelain. The harness checks mill selection, disabled oversize offers,
cancellation, a 400-unit debit and the same-month guard. Separate
copies check empty bays against a stale ledger, population 99/100,
a disabled hero and an unstaffed sanctuary.

### Market food quality

Right-click a market or its food shop. The food row shows the stock of
its bound bay and the parent market's current quality (manual p. 62;
EmperorText lines 3853–3854). The 0–100 score is the native delivery
value, not an estimate based on mill variety. A known zero stays zero;
missing or invalid scores and unbound bays show 未知. This is a read-only
native presentation, not a claim about original quality labels, thresholds
or controls for desired/minimum quality.

Run the AppKit harness with `--market-world PATH` on the earned Xia II
millet route at N=18768, or a continuation at N=20677 immediately before
the mixed pickup. The fixture uses normal city updates, not edited stock.
The food shop's score stays 20 during transit despite the pickup of 200
millet and 200 game meat. The first delivery at N=20875 takes the shop
from 339 to 439 units and quality 25. After the other loads, house 28
receives ten units at N=21332 (34 → 44, quality 31), while the shop drops
from 739 to 729. The harness opens the native market alert at six points
and checks that inspection changes neither simulation revision nor scene.
The default window suite covers an empty newly placed shop and detached
missing/invalid values.

#### Shop slots and unavailable inventory

Right-click the market or a linked stall to see the shops in layout order
(manual pp. 61–62). An ordinary market has four positions, not the six
entries of its inventory table. A grand market has six. Each position
is checked against the placement layout for this orientation, the unique
child ID, the parent link and the actual 2×2 footprint. Only a live
type-62 child reads 空铺位. Missing or ambiguous positions read 铺位信息未知.
The numbers identify native layout order, not verified original labels.
A mounted shop with no usable parent inventory, bay or matching resource
reads 库存未知 rather than zero.

The default window regression opens real alerts on a rotated common
market before any conversion and again after placing bronze, tea and
food shops. It checks three known zero stocks and a remaining vacancy.
`EMPEROR_TEST_MARKET_MISSING=1` extends `--market-world` with an isolated
copy of the stocked market after N=21332: only its inventory table is
omitted. File → Load and a food-stall right-click must show unknown
inventory for both food and linen, not zeros, with no procurement toggle.
Detached checks cover a missing child and duplicate IDs.

#### Capacity of an occupied stall

The number next to 库存 comes from the matching bay's capacity, using
the child's saved bay index. It is not a per-resource policy total, a
warehouse limit, or the market buyer trigger. Two of six local SAV
samples contained markets: food 707/800 and 479/800, linen 0/400 in
both. These are two snapshots, not a guarantee for every market. The
earned Xia II checkpoint at N=20677 instead shows 359 of 800 food and
70 of 400 linen in the same alert. The default placement regression
also checks 0 of 800 for food versus 0 of 400 for bronze and tea.
Vacancies and absent inventory have no capacity label. A capacity
outside the signed native range reads 未知 without hiding known stock.
The missing-record run also checks a detached nondefault 925-unit bay
and an invalid capacity, without modifying the loaded simulation.

#### Shop procurement status

The market lists a separate buyer for each shop (manual pp. 61–62;
EmperorText lines 3837–3847). Only a live type-24 buyer registered by
that stall in both building and figure state, and pointing back at it,
can be shown outbound or returning. Returning does not promise cargo.
The stall dispatch hook skips a stocked bay at 400 food or 200 other
units. With no buyer and less stock, the panel checks mill storage for
food, or warehouse and trading depot storage for the specific commodity.
A road warning means **every stocked source** failed the supplier's
road-access or positive-distance gate. The market's own access byte,
old stall failure flags and a previous supplier miss are not proof.
A source passing this gate does not establish a path, permission, grade,
range or dispatch time. In that case the panel says only that no buyer
has set out. This is a read-only diagnosis, not a policy switch.

`EMPEROR_TEST_BUYER=1` adds three File → Load trials to `--market-world`.
The earned run shows shop 9's buyer en route to the mill at N=20677
and returning at N=20678. At N=20874 that buyer is gone even though
delivery helpers have not finished. Isolated copies of this frame
exercise empty mill, stocked mill without road access, then the unedited
connected supply state. These are input substitutions, not an in-game
road removal/rebuild. The adjacent linen shop still has no linen at a warehouse
or trading depot. Detached checks reject a missing storage table,
mismatched registration, another owner's buyer, and a cart.

#### Minimum food quality: baseline and native scope

Manual pp. 48 and 62 distinguish a purchase floor from the desired upper
grade. The default floor is bland in both markets, while the common
market aims for appetizing and the grand market for delicious.
EmperorText lines 925–929 give the five localized meal names; lines
3853–3858 distinguish current, desired and minimum quality. Those
defaults are consistent with the native market fields but do not
identify a changed field in a non-default original save. Of six local
original SAV samples inspected at load, only samples 2 and 3 contained
a live market, one common market each, both at grade 1 / policy 3.

At the earned N=20677 checkpoint above, an **offline diagnostic** set
only market 8's `marketFoodGrade` in both its figure link and building
context mirror, then encoded, decoded and reopened independent v2
copies. The policy stayed at 3. The buyer was already at the mill,
so this checks pickup, not initial supplier selection. On the next
update the same buyer returned in every copy:

| Grade field after reopen | Game meat at mill | Millet at mill | Purchased units |
| --- | --- | --- | --- |
| 1 | 800 → 600 | 500 → 300 | 400 |
| 2 | 800 → 800 | 500 → 500 | 0 |
| 3 | 800 → 800 | 500 → 500 | 0 |

This was a limitation at `709115d`, **not** an original behavior oracle. The old
`originalBuildingStallSupplier` food path checks a single eligible mill
for a basic food of at least 100 units. `originalFigureMarketFoodPickup`
explicitly rejects non-default grades; the normal buyer fallback then
returns empty. Even the two-food pickup above stops at grade field 2.
The pure v2 codec test checks only independent preservation of the
three fields (including unknown values). The new
`HYPOTHESIS(common-market-food-floor)` uses the manual's minimum and the
two default pairs, not a non-default original save, to interpret the
grade field as a lower bound. It does not reinterpret the shop's current
0–100 score. An ordinary market with a food shop allows
1 ≤ 最低品质 ≤ 要求品质 ≤ 3, published together or not at all. The editor is native,
not a reproduction of the original widget. Closing cancels a pending
selection, and stopping or resuming procurement does not apply one.
A floor can be reset even after supply conditions change.

See the [original desired-grade click sequence](MARKET_DESIRED_REFERENCE.md) for the distinction between selectable grades and confirmed purchases.

**Saved food orders.** The two supplied SAVs with a common market
both have market 32, food shop 33, mill 31 and Goods1 policy 2. Only indices
19 and 28 among 0–28 are zero in that policy; the other 27 are four. These
are resource indices, not bay indices: food occupies bay 0 (479 or 707/800),
ramie bay 2 (0/400). Before the first update the loader has populated the
figure links and the saved goods records. The editor checks these, the
shop layout and the parent. It also checks both building-pass copies when
present. Inspecting the market leaves the zero byte and city clock intact.
The main panel groups occupied shops by commodity. The question mark opens
the separate capacity, staffing and procurement details for each bay.

At the shared Xia III save, DATA1024 switched the ramie and food orders
independently. Mode 1 prevents new trips. Resume sets 0. Native markets
created with 4 also allow purchases. Changing the entertainment square
updates the type 71 child independently. A common market can edit either
bound within 1–3 before its first simulation update. Grades 4 and 5 in the
original UI have no confirmed common-market pickup here.

Use the AppKit harness with `--saved-market-bounds` and the original data
root for both SAVs. On the 479-unit source, compare the N287 dispatch,
N346/347 debit and N409/412 credits against the paired DATA1024 captures
linked above. The native `--market-buying-world` case separately exercises
an initial mode 4, stopped mode 1 and resumed mode 0.

With one stocked mill and no seasoning, dispatch counts distinct available
basic foods with at least 100 units each (including split bays); arrival
re-evaluates the live stock. Selection starts at the floor, without
changing the original native preference among feasible higher offers.
The existing all-or-nothing companion path handles withdrawal. Lack
of a feasible offer returns an already-dispatched buyer empty in normal
play. Multiple competing mills retain their strict ranking refusal.
No new support for seasoning or grand-market orders is implied.
`HYPOTHESIS(common-market-food-cap)` interprets policy as an upper
bound (manual p.62), not a lower one. With a single food available,
a buyer with minimum 1 and desired 2 can still purchase grade 1.
An empty extra mill does not affect the food order. Stocked seasoning
prevents changing to non-default bounds. Restoring 1/3 remains available.

Run `--market-buying-world PATH` on the earned N=20677 fixture above.
The real market panel test selects a floor, saves to a disposable path,
reopens, checks that the floor survived independently of the current
score, desired grade and food buying mode, and observes the very next
pickup. Compare a changed original save against a default one and
repeat the dispatch/arrival sequence there to retire this hypothesis;
source ranking and exact retry timing are still unmeasured.


Native save/reopen at Xia II N=20677, same buyer 1232, current score
20, ordinary market 8, mill 14. The two right-hand columns are amounts
withdrawn on N=20678, not the food shop's current inventory.

| Minimum | Desired | Game meat | Millet |
| --- | --- | --- | --- |
| 3 | 3 | 0 | 0 |
| 2 | 3 | 200 | 200 |
| 1 | 1 | 400 | 0 |
| 1 | 2 | 200 | 200 |

The same harness checks the Commerce name column and independent food holds.
At desired 3, toggle while buyer 1232 is outbound, save, clear the flags,
load from disk, and check the mill's physical debits on the next step.
The source starts with game meat 800 and millet 500. The food shop stays
enabled and its mixed-food order is unchanged.

| Held on reload | Minimum | Game meat | Millet |
| --- | --- | --- | --- |
| Game meat | 1 | 0 | 400 |
| Millet | 1 | 400 | 0 |
| Both | 1 | 0 | 0 |
| Game meat | 2 | 0 | 0 |
| Millet | 2 | 0 | 0 |
| Both released | 2 | 200 | 200 |

These are App observations, not original timing measurements. The extra
mill and seeded seasoning trials check refusal to place a new hold and the
ability to clear the existing one, not selection in those situations.

The cap changes composition even when both orders yield 400 units.
Stock below the desired grade but at the minimum is separately
exercised by authored dispatch and arrival tests. The guard tests use
an actual second-mill placement and a separate seeded seasoning
snapshot, not natural seasoning production.

### Camera motion and radar bounds (U09, flat diagnostic)

`flatMapPanDelta` converts the requested camera movement in image pixels
(right, down) to a world displacement. Dragging the surface negates that
movement; AppKit converts its Y origin at the call site. `flatMapZoomDelta`
takes offsets from both image midpoints in that same basis: an odd-sized
resize can change the midpoint by half a pixel. These deltas apply before
the existing active-square clamp. Near the edge the clamp can legitimately
move the world point away from the cursor.

`flatMapViewport` returns **unclipped**, continuous world corners in screen
TL, TR, BR, BL order, not four click targets. The existing minimap still
takes the axis-aligned bounds and clamps them to the radar. This rectangle
cannot identify a quarter turn. For example, the 798×720 map at ×1 has
top-left offset (−13.9875, −4.0125) when north, (−4.0125, +13.9875) when
clockwise. Both have identical X and Y extrema ±13.9875. In contrast a
23 px right scroll at ×1 requires (+0.2875, −0.2875) when north and
(−0.2875, −0.2875) when clockwise. Keeping the north scroll would reveal
the wrong terrain even if the radar rectangle looked correct.

The standalone map tests use independent projected world-axis vectors,
not the production inverse as their oracle. They cover 798×720, 1054×752,
1214×852 map areas (1024×768, 1280×800, 1440×900 content), all four
turns and all seven live scale settings. They check corner order, cardinal
edge-scroll, diagonal and fractional motion, both directions of adjacent
zoom steps, a shifted midpoint and unchanged north formulas. The AppKit
adapters **only request North**. Neither this test nor native window
regression verifies a rotated original city or an original radar shape.

### Isolated SG3 base layer (U09, not the city camera)

`renderOriginalStaticBaseSlice` in `original_static_base_slice.hpp` takes an
explicit list of independent world footprints. It accepts **only** residential
wall (231, one cell), well (72, 2×2), and mill (53, 5×5) static bases. These
have separate evidence in [SAV.md](SAV.md): 0x4153B0 selects the residential
wall from a world-neighbour mask and one of four view columns, 0x51BAC0
selects the well by two condition fields, and 0x5566C0 writes the fixed mill
base. The random bit on straight wall runs belongs to the **world** coordinate,
not its projected location. A gate, defensive wall, market, or warehouse
cannot be substituted for these families.

For square side s the leftmost projected cell is the draw corner. The
documented 0x4B72B0 corners therefore associate displayed north, clockwise,
half and counterclockwise with columns 0, 6, 4 and 2 respectively. This
follows from the projected basis; it does not say which compass click or
save transition the original application uses. The adapter maps the active
mask and camera into a temporary square display grid, restamps the selected
bases there, then calls the same `renderMapImageGridViewport` compositor and
`renderOriginalSceneOverlays` nontransparent-pixel picker as the city.
Owner slots stay in world identity. The temporary grid never replaces the
simulation terrain or any persisted draw bytes.

The tests in `original_building_scene_tests.cpp` use the **footprint centre**
and independent physical SG3 indices, not the production draw-corner
calculation, as the pixel oracle. A deliberately overlapping pair of authored
roofs tests opposite draw orders; this tests **native** picking, not whether
the original preferred a person or a roof. The optional real-corpus check
starts from north-facing saves, never from original rotated screenshots.
`scripts/building_scene.py` runs the authored test alone if the data root is
unset. The slice requires integer cameras; it neither emits a complete rotated
city nor handles ground rebuilding, elevation, animation, objects, walkers,
zoom resampling or camera persistence. The live compass remains disabled.

This is a C++ diagnostic entry only, called by the building-scene test.
There is no player or command-line camera toggle and no new save field.
The caller supplies world footprints, not a full scene. Unknown families,
duplicate/zero owners, conflicts between stamps, out-of-bounds samples,
missing artwork and unsupported turns fail the entire slice. Unspecified
buildings and terrain graphics are absent by design and cannot occlude it.
The real-data Release run checked 126 residential wall occurrences, two
wells and four mills from the six-save corpus. Each of the 132 isolated
stamps was checked at four display orientations (528 whole-image comparisons
and 528 opaque-pixel owner checks at 1×). The two overlapping roofs and 2×
clipping comparisons use authored fixtures only. No original rotated input
event, screenshot, or city-wide painter agreement was measured.

### Playback walker plane (U09, partial, read only)

`AppMapSurface::renderCityWalkerPlane` consumes the **current installed
scene** and its corresponding live playback records. This is a transparent
CPU layer, not the Walkers ministry overlay: no north-facing road texture
or unrelated building can leak into it. It accepts an integer camera, an
explicit display turn and an optional pixel query. It does not advance
time, replace the world view, invalidate construction undo or alter the
global renderer. There is no player control to select this layer.

Evidence: [SAV_FIGURES.md](SAV_FIGURES.md) documents the 8-way image
selectors (0x408170 / 0x5CFDF0), walking progress and height (0x46BA96),
offsets (0x46BC1C) and score / slot ordering (0x469690). A candidate must
match the installed north slot, cell, image and independently reconstructed
8-way group, frame and heading. The display view column is the same as
for the square base layer above. Re-select in that column **without**
advancing the animation. Apply the resulting relative heading to ordinary
subcell movement and depth; use the selected record's offsets even if its
pixels come from a mirror. Preserve the existing scan baseline. The
compositor and alpha picker both consume the resulting command list.

Unsupported commands are counted, not left facing north. The count refers
to **installed sprite commands**, not population: hidden/zero-image records
have no command and some carts have two. Exclusions include unverified
classes, non-walking directions, death/attack, linked and cargo carts,
free movement and effect paths. This does not prove original turn-event
timing, elevated occlusion, interactions with buildings, fractional
resampling, or the original's hit priority.

Run `python3 scripts/app_map_surface.py walker-turn-test` with the read-only
data root. The test starts the six saved cities through normal App playback
and samples N=0,1,20,100. For nonempty samples the oracle takes the
installed north image word, independently shifts the heading within that
eight-record frame, decodes the physical SG3 sprite, projects world axes
and progress, then composites and resolves owners without using production
draw commands as its geometry. At N=0 the installed image must also match
the source SAV. Subsequent frames are native simulation, not original
screen captures. No actor is fabricated or inserted into the city.

Release observed 109 eligible north commands across the four samples
(5 at N=0, 37 at N=1, 34 at N=20, 33 at N=100) and 719 excluded commands.
This is not a count of unique figures. Types 11, 13, 23, 26, 28, 30, 35,
36 and 39 contributed, with six distinct world headings. Across the
11 nonempty source/update pairs, four orientations gave 44 complete
plane comparisons and 44 pixel picks, 436 commands including 211 mirrored
records. Sixty consecutive eligible observations of the same slot and
type had both a changed progress byte and a changed image word. This
tests dynamic updates, not a complete rotated city or a rotated SAV.

### Mixed road, static base and walker cut (U09; no compass)

`AppMapSurface::renderCityTurnSlice` is a read-only **partial** input
to the same CPU depth compositor and alpha picker as the city. It is
not an alternate full city renderer. It does not replace a north frame
or change camera, placement, playback, undo or save state. The result
reports roads by **world storage cell**, omitted road flags (a subset
of terrain flags, not necessarily drawn commands), omitted installed
nonzero base cells and omitted installed overlay commands separately.
Transparent portions are not evidence of an empty map.

* Road placement's 53EC90 → 540300 → 4B6F90 branch is the starting
  point. Reconstruct with the ordinary road descriptor and signed
  material split of the seeded city rebuild. Require an unowned,
  one-cell draw whose installed north word agrees exactly. For a display
  turn read the same N, NE, E, … ring in the new basis (CW starts at
  world W), including full neighbour flags for the 623 corner test.
  Keep the cell's material fixed. Do not treat river crossings, ramps,
  bridge heads, owner cells or other unmatched images as ordinary roads.
  No road sprite or direction table is added to the repository.
* Validate installed north stamps and owner cells before reusing the
  independent static-base preparation above. Reuse the installed walker
  selection, frame and offsets; **do not** paste the isolated walker
  picture on top. The surface and figures are ordered in one display
  grid. At an opaque base pixel, a private owner tag outside the
  building range maps back to the original storage index, including
  fringes where a geometric floor pick would select a neighbour.
  Figures and static bases retain the original slot.
* Integer cameras only. An inconsistent owner-grid length or differing
  installed terrain and map arrays refuses the slice. Exploratory N=0
  calls on three other saves returned no slice; the first stopped at
  that consistency gate. Do not infer N=0 coverage of all six saves.
  A missing ground layer, unsupported composite or unverified direction
  is **not** patched by a north-facing background. A rotated original
  screenshot comparison, full floor reconstruction, elevation, composite
  animations, other figure classes and original click priority remain
  separate work.

The mixed part of `python3 scripts/app_map_surface.py walker-turn-test`
uses two of the six real saves with 65 supported static stamps each:
197 of 205 and 191 of 199 marked road cells. It checks the seven
snapshots with qualifying walkers (N=1,20,100 on both; also N=0 on the
second). The oracle cycles the descriptor offsets against the installed
north IDs, projects centres from world coordinates, directly decodes
the SG3 records and builds a separate painter list and per-pixel source
mask. It queries the production alpha picker at cross-class overlaps
and at the same world sources visible in all four directions. No
AppKit interaction, injected actor or original-turn capture is claimed.

Release: **28/28** complete *slice* rasters; **5,420/5,420** road words.
Cross-class pixel picks **54/54**: figure/base 4, figure/road 33,
base/road 15, all three 2. There were 24 distinct winning
(save, source-class, source-ID) tuples; all three classes won somewhere.
One sample per present (class mask, winning class) per frame, not an
exhaustive census of overlap pixels. Same-source four-way picks: 28/28
road centres with a connected neighbour on each side, 28/28 walkers,
16/16 static bases (four snapshots with a common visible stamp).
These are native regression checks, not original overlap priority.

### Original DATA1024 compass: separating a press from a redraw

Use a four-turn pixel round trip only as a native invariant with a pinned
camera. For the original anchor, pick at least three known ground tile
contacts (road corners or crossroads, not roof or walker pixels). For each
bearing subtract the projected world tile from the observed screen point.
If all controls share one offset within rounding, distinguish that camera
translation from the bearing before choosing a pivot. Repeat with an
interior camera and near an edge; park the pointer off the edge and include
a held frame before each press. For later AppKit shortcut acceptance, check
Page Up / Page Down / Home separately from plain arrow panning; on compact
Mac keyboards also check Fn–Up / Fn–Down / Fn–Left.

Use the documented [isolated reference setup](ORIGINAL_GAME_OPERATIONS.md)
and the canonical six-save order. Confirm the **zoom3** save path in
both logs. With the reference Python environment and the legitimate
DATA1024 executable, prepare and capture outside the checkout:

```sh
tmp=$(mktemp -d /tmp/emperor-compass.XXXXXX)
python3 -B emu_spike/scripts/compass_reference.py prepare "$tmp/inputs"
python3 -B emu_spike/run.py --exe "$EXE" --data-root "$EMPEROR_GAMEDATA_ROOT" \
  --out "$tmp/output" --seconds 1200 --quiet --frames 0 --until-screen 60 \
  --fixed-clock --find-filter emu_spike/scripts/reference_find_filter.json \
  --fork-experiments "$tmp/inputs/experiments.json"
python3 -B emu_spike/scripts/compass_reference.py audit "$tmp/output/exp_running"
python3 -B emu_spike/scripts/compass_reference.py audit "$tmp/output/exp_paused"
```

The screen counter restarts in each fork. The recorded city begins at
screen 50. Move two presentations before pressing. Issue left-button
presses at **screens** 53/59/65 (not guest wall-clock deadlines), y=748,
x=861/872/885. Stop after frame 22: a longer running trial opened the
N=24 notice during a hold. On return the screen counter had advanced
through several input gates and multiple actions fired together. Reject
such a trace. The paired fork presses P at screen 50 and releases it at
51, then uses 55/63/71/79 for x=861/872/885/872.
Do not silently accept a different corpus, missing frames, or a paused
fork whose update count advances. Each explicit hold requests 850
guest milliseconds. A delayed poll can post the release later. Audit the
actual poll and both window-message dispatches. Neither a post nor a
dispatch proves the game performed the action. Inspect the resulting
primary surfaces. This is original code under the reference host, not
a Wine or native AppKit run.

#### Observations, distinct from the sampling recipe

Original DATA1024 at 1024×768, zoom3, fixed clock. The paused fork
completed 38 frames at update 1 with a visible pause banner. Each
press/release was isolated: down after F6/14/22/30 respectively, up
after F8/16/24/32. In each case the first captured surface after the
release retained the prior layout. The **next** surface carried the
new layout; this does not identify the internal event handler. Input
deadlines were not used as observations.

| First changed frame | x at y=748 | Visible result | Red box TL | A | B |
| --- | --- | --- | --- | --- | --- |
| F6 reference | — | North | 866,566 | 236,245 | 302,285 |
| F10 | 861 | clockwise | 910,550 | 636,285 | 582,345 |
| F18 | 872 | North | 868,564 | 156,285 | 222,325 |
| F26 | 885 | counterclockwise | 880,610 | 236,525 | 262,505 |
| F34 | 872 | North | 870,566 | 76,245 | 142,285 |

A/B are the top-lefts of two distinct 14×9 patches in the rock area
that matched uniquely, byte for byte, across the full frame. As a
separate check, a 14×9 crop-field patch started at (611,517), was
at (531,557) on F18, (571,257) on F26, and (451,517) on F34; no
exact match on F10. The road layout and the river on the radar
changed orientation together. The pure red box measured **20×37**
inclusive in all five samples. A retrospective check against the F6
111×111 radar region at (853,542), testing four quarter turns and
integer translations ±4 on each axis, found 8,636 / 12,105 / 8,521 /
12,165 exact RGB matches of 12,321 at the four listed orientations;
no competing orientation exceeded 2,165. This is directional evidence,
not exact minimap reproduction.

The first and second returns to North left net content translations
of **(−80,+40)** and **(−160,0)** relative to F6, with radar box
shifts **(+2,−2)** and **(+4,0)**. North is not a guarantee of the
same screen position. Do not infer the camera pivot, rounding, general
drift, zone boundaries or hit priority from these observations.

In a separate longer running trial, only the isolated prefix before
the notice is evidence: F10 and F18 showed the same first two results,
including A, B and the red box, with updates advancing. The third
release coincided with the N=24 dialog; the subsequent inputs overlapped.
The full trace fails the shorter recipe's audit and contributes **no**
running counterclockwise result. A different attempt that timed out
before the warmup target also fails audit and contributes no result.
No source frames, local input logs or asset derivatives are checked in.

#### Short running repeat, isolated before N=24

A fresh 60-screen warmup and the generated **running** entry alone
gave 22/22 surfaces, city updates 1 through 22. All three distinct
holds passed dispatch audit. Down after F4/10/16, up after F6/12/18.
F7/13/19 retained the previous orientation. F8/14/20 showed clockwise,
North, counterclockwise respectively. The 20×37 red outline and both
unique A/B patches landed at the same coordinates as on paused
F10/18/26. The independent crop-field patch was also at (531,557)
on F14 and (571,257) on F20. Using the running F6 as baseline, the
same radar check gave 8,632 / 12,066 / 8,492 matches out of 12,321
respectively; every competing orientation had at most 2,164. Thus this
particular city can turn while running **and** while paused.
This does not establish a general two-frame delay, a preserved centre,
an arbitrary camera formula or full native rotation readiness.
