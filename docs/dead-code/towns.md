# Towns, trading and army management

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The hall window searches the town's objects before calling `BuyBuild`. The purchase uses the building ID directly. The quick town view also looks up a name when the hall icon alone shows the level.

## [src/Game/castle.cpp](../../src/Game/castle.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`THallWindow::WindowHandler`](../../src/Game/castle.cpp#L523) | Unused | Complete | Scans the town objects before buying. BuyBuild takes the building ID without the search result. |

## [src/Game/quicktownwindow.cpp](../../src/Game/quicktownwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TQuickTownWindow`](../../src/Game/quicktownwindow.cpp#L45) | Never read | Complete | Builds the town size name. The preview shows only the hall icon. |

## [src/Game/recruit.cpp](../../src/Game/recruit.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`recruitUnit::Open`](../../src/Game/recruit.cpp#L393) | Never read | Complete | Clears errorExit on entry. No failure path tests it. |

## [src/Game/sacrifice_window.cpp](../../src/Game/sacrifice_window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`type_skeleton_window::unselect`](../../src/Game/sacrifice_window.cpp#L1717) | Never called | SoD 3.1 | Hides the selection border and clears the choice. The click handler also refreshes both slots and hover state. |

## [src/Game/swapmgr.cpp](../../src/Game/swapmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DrawSelector`](../../src/Game/swapmgr.cpp#L1011) | Never read | SoD 3.1 | Stores slot coordinates and width. The drawing code uses their numeric values directly. |
| [`GetOurHero`](../../src/Game/swapmgr.cpp#L2293) | Never called | SoD 3.1 | Returns our side of the swap. The trade messages need the other hero's owner. |

## [src/Game/town.cpp](../../src/Game/town.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CalcNumLevelArchers`](../../src/Game/town.cpp#L1062) | Never read | SoD 3.1 | Names the archer level 10. The assignment uses that value without reading a separate stored constant. |
| [`town::is_disabled`](../../src/Game/town.cpp#L1687) | Never called | SoD 3.1 | Tests whether the map disables a building the town could normally construct. |

## [src/Game/townmgr.cpp](../../src/Game/townmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`multiWin`](../../src/Game/townmgr.cpp#L785) | Unused | Complete | Reserves a global window pointer. The manager uses its own member with the same name. |
| [`DoCommand`](../../src/Game/townmgr.cpp#L4669) | Redundant | SoD 3.1 | Checks the source and destination strips twice before acting. |

## [src/Game/university_window.cpp](../../src/Game/university_window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`skill_click`](../../src/Game/university_window.cpp#L303) | Never read | Complete | Constructs an empty help string. The purchase button takes its text from new_text. |
