# Towns, trading and army management

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

Several marketplace windows compute both sides of a transaction. What a window omits from its caption varies with the direction of trade.

## [src/Game/castle.cpp](../../src/Game/castle.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`THallWindow::WindowHandler`](../../src/Game/castle.cpp#L524) | Unused | Complete | Scans the town objects before buying. BuyBuild takes the building ID without the search result. |

## [src/Game/overview.cpp](../../src/Game/overview.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`SetupDynamicStuff`](../../src/Game/overview.cpp#L397) | Never read | SoD 3.1 | Reads the creature's base growth. The overview label uses the town's adjusted growth. |
| [`UpdateArtifacts`](../../src/Game/overview.cpp#L1172) | Never called | SoD 3.1 | Redraws the nine equipped items in one row. The window now rebuilds all rows together. |

## [src/Game/quicktownwindow.cpp](../../src/Game/quicktownwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TQuickTownWindow`](../../src/Game/quicktownwindow.cpp#L46) | Never read | Complete | Builds the town size name. The preview shows only the hall icon. |

## [src/Game/recruit.cpp](../../src/Game/recruit.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`recruitUnit::Open`](../../src/Game/recruit.cpp#L394) | Never read | Complete | Clears errorExit on entry. No failure path tests it. |

## [src/Game/resourcedisplay.cpp](../../src/Game/resourcedisplay.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TResourceDisplay::Clear`](../../src/Game/resourcedisplay.cpp#L133) | Never read | SoD 3.1 | Keeps a slot ordering table. Clearing all seven resource amounts needs no lookup. |
| [`TResourceDisplay::Clear`](../../src/Game/resourcedisplay.cpp#L138) | Never read | SoD 3.1 | Fetches the watched player's record. Neither the date nor the background color needs it. |

## [src/Game/sacrifice_window.cpp](../../src/Game/sacrifice_window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`all_creatures`](../../src/Game/sacrifice_window.cpp#L1379) | Never read | SoD 3.1 | Clears a flag and never tests it while moving creatures for sacrifice. |
| [`type_skeleton_window::unselect`](../../src/Game/sacrifice_window.cpp#L1722) | Never called | SoD 3.1 | Hides the selection border and clears the choice. The click handler also refreshes both slots and hover state. |

## [src/Game/swapmgr.cpp](../../src/Game/swapmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DrawSelector`](../../src/Game/swapmgr.cpp#L1009) | Never read | SoD 3.1 | Stores slot coordinates and width. The drawing code uses their numeric values directly. |
| [`SwapMons`](../../src/Game/swapmgr.cpp#L2082) | Unused | Complete | Obtains an army count and then calls GetNumArmies again for the actual checks. |
| [`GetOurHero`](../../src/Game/swapmgr.cpp#L2292) | Never called | SoD 3.1 | Returns our side of the swap. The trade messages need the other hero's owner. |

## [src/Game/town.cpp](../../src/Game/town.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CalcNumLevelArchers`](../../src/Game/town.cpp#L1060) | Never read | SoD 3.1 | Names the archer level 10. The assignment uses that value without reading a separate stored constant. |
| [`check_shipyard_square`](../../src/Game/town.cpp#L1385) | Never read | SoD 3.1 | Copies the terrain and then reads GroundSet again to test for water. |
| [`town::is_disabled`](../../src/Game/town.cpp#L1689) | Never called | SoD 3.1 | Tests whether the map disables a building the town could normally construct. |

## [src/Game/townmgr.cpp](../../src/Game/townmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`multiWin`](../../src/Game/townmgr.cpp#L786) | Unused | Complete | Reserves a global window pointer. The manager uses its own member with the same name. |
| [`g_townUnreadX`](../../src/Game/townmgr.cpp#L835) | Unused | Complete | Reserves four words of town state. Their purpose is unknown. |
| [`g_townUnreadZeroFirst`](../../src/Game/townmgr.cpp#L842) | Unused | Complete | Keeps three zero values next to the town cheat flag. |
| [`SetupTown`](../../src/Game/townmgr.cpp#L1707) | Unused | SoD 3.1 | Fetches the local player's record. The palette change needs only a player number. |
| [`townManager::Main`](../../src/Game/townmgr.cpp#L4281) | Never read | SoD 3.1 | Assigns boatBuilt only on a failed boat creation. Nothing tests the result flag. |
| [`DoCommand`](../../src/Game/townmgr.cpp#L4814) | Redundant | SoD 3.1 | Checks the source and destination strips twice before acting. |
| [`BuyBuild`](../../src/Game/townmgr.cpp#L5189) | Never read | SoD 3.1 | Clears two spare integers around the building cost lookup, then clears the second again. |
| [`DoTavern`](../../src/Game/townmgr.cpp#L5798) | Never read | SoD 3.1 | Clears a local before opening the tavern. No subsequent test uses it. |
| [`MoveHero`](../../src/Game/townmgr.cpp#L5982) | Unused | SoD 3.1 | Looks up the hero owner's record before teleporting without using the pointer. |
| [`SetupWell`](../../src/Game/townmgr.cpp#L6839) | Never read | SoD 3.1 | Retains control IDs for a panel that fills in creature text and icons without updating the borders. |
| [`SetupThievesGuild`](../../src/Game/townmgr.cpp#L6994) | Unused | SoD 3.1 | Constructs a message but never sends it. |
| [`SetupThievesGuild`](../../src/Game/townmgr.cpp#L7032) | Never read | SoD 3.1 | Restates the rank strips' x coordinates after the constructor has already placed them. |

## [src/Game/tradpost.cpp](../../src/Game/tradpost.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TTradeResourceWindow::Update`](../../src/Game/tradpost.cpp#L1683) | Never read | SoD 3.1 | Clears a spare value while updating the exchange between resources. |
| [`TGiveResourceWindow::Update`](../../src/Game/tradpost.cpp#L1897) | Never read | SoD 3.1 | Clears a spare value while updating a gift to another player. |
| [`TGiveResourceWindow::Update`](../../src/Game/tradpost.cpp#L1902) | Never read | SoD 3.1 | Calculates quantities the caption omits. It shows the resource and recipient. |
| [`TBuyArtifactWindow::Update`](../../src/Game/tradpost.cpp#L2102) | Never read | SoD 3.1 | Clears a spare value when refreshing an artifact purchase. |
| [`TBuyArtifactWindow::Update`](../../src/Game/tradpost.cpp#L2110) | Never read | SoD 3.1 | Calculates both quantities, but the purchase caption shows only the one on the left. |
| [`TSellArtifactWindow::Update`](../../src/Game/tradpost.cpp#L2306) | Never read | SoD 3.1 | Clears a spare value when refreshing an artifact sale. |
| [`TSellArtifactWindow::Update`](../../src/Game/tradpost.cpp#L2314) | Never read | SoD 3.1 | Calculates both quantities, but the sale caption shows only the one on the right. |
| [`TSellCreatureWindow::Update`](../../src/Game/tradpost.cpp#L2478) | Never read | SoD 3.1 | Clears a spare value when refreshing a creature sale. |

## [src/Game/university_window.cpp](../../src/Game/university_window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`skill_click`](../../src/Game/university_window.cpp#L304) | Never read | Complete | Constructs an empty help string. The purchase button takes its text from new_text. |
