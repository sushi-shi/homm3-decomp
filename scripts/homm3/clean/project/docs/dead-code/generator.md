# Map objects and random generation

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

A failed path still returns early. Only the diagnostic that reports its coordinates disappears. The list also includes terrain checks, unused placement trials and the routine that could undo a treasure placement.

## [src/Editor/objecttype.cpp](../../src/Editor/objecttype.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TObjectType::setBCellPassable` | Never called | SoD 3.1 | Sets one passability bit in the object footprint. Cells outside it already count as passable. |
| `TObjectType::setBCellTrigger` | Never called | SoD 3.1 | Edits one trigger bit and finds the first trigger cell again. |
| `operator<<` | Never called | SoD 3.1 | Writes the object definition as text, omitting the rock bit from both terrain masks. |

## [src/Editor/random_object_placer.cpp](../../src/Editor/random_object_placer.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `_DEBUG` | Debug only | SoD 3.1 | Formats an obstacle placement message for the debugger. Nothing in this file sends one. |
| `is_inside_obstacle` | Never read | SoD 3.1 | Starts the first blocking flag at false. The test only reads the other flag. |

## [src/Editor/rmg.cpp](../../src/Editor/rmg.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `rmgTrace` | Debug only | SoD 3.1 | Sends zone sites and unconnected cells to the debugger. Release builds omit the calls. |
| `canPlaceObject` | Never read | SoD 3.1 | Zeros local x and y coordinates left over from a footprint walk. They never influence placement. |
| `type_zone_def::find_connection` | Never called | SoD 3.1 | Finds a connection by zone on a read-only definition. The generator uses the mutable overload. |
| `type_object_type_link::update_perimeter` | Redundant | SoD 3.1 | Starts facing east, then sets a new direction before making a turn. |
| `type_treasure_block::unusedMember` | Never called | SoD 3.1 | Returns immediately without changing the block. Its intended use is unknown. |
| `type_treasure_block::update_perimeter` | Redundant | SoD 3.1 | Overwrites the initial east direction before starting the boundary walk. |
| `obstacle_fits` | Never called | SoD 3.1 | Checks for at least one passable tile and rejects a footprint that blocks a path or crosses the wrong terrain. |
| `place_obstacle` | Unused | Complete | Constructs and destroys an empty list of object types. Selection uses the other candidate lists and their weights. |
| `paintZoneTerrain` | Redundant | SoD 3.1 | Checks the islands setting twice before shrinking a surface zone. |
| `openConnectionPath` | Debug only | SoD 3.1 | Would print the coordinates of a tile the flood failed to reach. The early return still runs. |
| `openConnectionPath` | Never read | Complete | Records the costs before and after each step. The path follows predecessors without comparing those copies. |
| `countObstacleFill` | Never called | SoD 3.1 | Counts cells still requesting an obstacle, then discards the total. |
| `write_header` | Never read | Complete | Reserves an extra per-player flag array. No header field comes from it. |
| `remove_block` | Never called | SoD 3.1 | Rolls back a treasure placement using the saved tile flags. |

## [src/Editor/rmg_voronoi.cpp](../../src/Editor/rmg_voronoi.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `type_triangle_map::insert` | Never read | SoD 3.1 | Saves the previous edge on the reverse side as well as the neighbor the walk actually follows. |
