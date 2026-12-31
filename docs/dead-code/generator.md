# Map objects and random generation

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

When a flood fails to reach a tile, the generator returns early. Only debug builds report the coordinates. The list also covers terrain checks, obstacle selection and a routine that could undo a treasure placement.

## [src/Editor/objecttype.cpp](../../src/Editor/objecttype.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TObjectType::setBCellPassable`](../../src/Editor/objecttype.cpp#L220) | Never called | SoD 3.1 | Sets one passability bit in the object footprint. Cells outside it already count as passable. |
| [`TObjectType::setBCellTrigger`](../../src/Editor/objecttype.cpp#L232) | Never called | SoD 3.1 | Edits one trigger bit and finds the first trigger cell again. |
| [`operator<<`](../../src/Editor/objecttype.cpp#L297) | Never called | SoD 3.1 | Writes the object definition as text, omitting the rock bit from both terrain masks. |

## [src/Editor/random_object_placer.cpp](../../src/Editor/random_object_placer.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`_DEBUG`](../../src/Editor/random_object_placer.cpp#L19) | Debug only | SoD 3.1 | Formats an obstacle placement message for the debugger. Nothing in this file sends one. |

## [src/Editor/rmg.cpp](../../src/Editor/rmg.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`rmgTrace`](../../src/Editor/rmg.cpp#L461) | Debug only | SoD 3.1 | Sends zone sites and unconnected cells to the debugger. Release builds omit the calls. |
| [`type_zone_def::find_connection`](../../src/Editor/rmg.cpp#L1476) | Never called | SoD 3.1 | Finds a connection by zone on a read-only definition. The generator uses the mutable overload. |
| [`type_object_type_link::update_perimeter`](../../src/Editor/rmg.cpp#L1659) | Redundant | SoD 3.1 | Starts facing east, then sets a new direction before making a turn. |
| [`type_treasure_block::update_perimeter`](../../src/Editor/rmg.cpp#L3120) | Redundant | SoD 3.1 | Overwrites the initial east direction before starting the boundary walk. |
| [`obstacle_fits`](../../src/Editor/rmg.cpp#L3322) | Never called | SoD 3.1 | Checks for at least one passable tile and rejects a footprint that blocks a path or crosses the wrong terrain. |
| [`place_obstacle`](../../src/Editor/rmg.cpp#L3570) | Unused | Complete | Constructs and destroys an empty list of object types. Selection uses the other candidate lists and their weights. |
| [`paintZoneTerrain`](../../src/Editor/rmg.cpp#L5598) | Redundant | SoD 3.1 | Checks the islands setting twice before shrinking a surface zone. |
| [`openConnectionPath`](../../src/Editor/rmg.cpp#L6367) | Debug only | SoD 3.1 | Would print the coordinates of a tile the flood failed to reach. The early return still runs. |
| [`write_header`](../../src/Editor/rmg.cpp#L10078) | Never read | Complete | Reserves an extra per-player flag array. No header field comes from it. |
| [`remove_block`](../../src/Editor/rmg.cpp#L10768) | Never called | SoD 3.1 | Rolls back a treasure placement using the saved tile flags. |
