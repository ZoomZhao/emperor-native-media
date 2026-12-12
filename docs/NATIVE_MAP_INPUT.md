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


### Warehouse and mill

The supplied manual pp. 58–60 and 63 describes per-resource stock, limit
and orders in these buildings' own right-click dialogs. The native panel is a
functional subset: it reads the building's eight bays, live staffing, stored
quantities and storage policies; food rows are shown in the mill, and the
warehouse can also list non-food commodities. A player can set Accept or
Do Not Accept and the 100/400-unit stock limit. Dismissing the panel makes no
change. Do Not Accept does not delete existing stock. Confirming applies one
policy transaction to the selected building, not the city's aggregate stock.

Existing Get and Empty orders are displayed but cannot be newly issued here.
The simulation has separate Get source-selection, dispatch and warehouse
cart-arrival paths, but the right-click panel has not been verified through
a complete player-issued transfer. Empty still has an unhandled positive
withdrawal path. The original all-commodities button, exact appearance and
cart-status detail are not yet reproduced. The Developer warehouse policy command is unchanged. Use the AppKit
suite's `--storage-world PATH` with a disposable populated checkpoint containing
100 units of game meat in a mill; it also constructs an empty warehouse and
tests both real right-click dispatches and guards.

The mill illustration on p. 59 shows stock in units and a separate limit in
loads on each row. It does not establish the exact Chinese warehouse layout
or threshold for Get. The storage dialog's bottom X refuses all resources at
that building; it is not the Commerce screen's citywide stockpile setting.
Archived original market-buyer pickup (100 units left the mill) is a control,
not evidence for a mill-owned cart. To accept Get and Empty in native play,
test a stocked mill and warehouse with two resources: verify which building
owns the cart, source and destination stock, and stock plus cargo conservation.
For Empty, also test that a loaded cart does not discard cargo when there is
no accepting destination.

The figure suite checks that an intake edit leaves the other resource,
the other building and existing goods untouched. With all eight warehouse
bays occupied it also checks that space in a bay reserved for another
commodity cannot receive a ninth bay's cargo. For future cart tests, assert
stock and cargo independently of the delivery function's return: physical
exhaustion can return zero after writing part of a delivery.
