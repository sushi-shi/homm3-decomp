# Towns, trading and army management

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

Several marketplace windows compute both sides of a transaction. What a window omits from its caption varies with the direction of trade.

## [src/Game/castle.cpp](../../src/Game/castle.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `THallWindow::WindowHandler` | Unused | Complete | Scans the town objects before buying. BuyBuild takes the building ID without the search result. |

## [src/Game/overview.cpp](../../src/Game/overview.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `SetupDynamicStuff` | Never read | SoD 3.1 | Reads the creature's base growth. The overview label uses the town's adjusted growth. |
| `UpdateArtifacts` | Never called | SoD 3.1 | Redraws the nine equipped items in one row. The window now rebuilds all rows together. |

## [src/Game/quicktownwindow.cpp](../../src/Game/quicktownwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TQuickTownWindow` | Never read | Complete | Builds the town size name. The preview shows only the hall icon. |

## [src/Game/recruit.cpp](../../src/Game/recruit.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `recruitUnit::Open` | Never read | Complete | Clears errorExit on entry. No failure path tests it. |

## [src/Game/resourcedisplay.cpp](../../src/Game/resourcedisplay.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TResourceDisplay::Clear` | Never read | SoD 3.1 | Keeps a slot ordering table. Clearing all seven resource amounts needs no lookup. |
| `TResourceDisplay::Clear` | Never read | SoD 3.1 | Fetches the watched player's record. Neither the date nor the background color needs it. |

## [src/Game/sacrifice_window.cpp](../../src/Game/sacrifice_window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `all_creatures` | Never read | SoD 3.1 | Clears a flag and never tests it while moving creatures for sacrifice. |
| `type_skeleton_window::unselect` | Never called | SoD 3.1 | Hides the selection border and clears the choice. The click handler also refreshes both slots and hover state. |

## [src/Game/swapmgr.cpp](../../src/Game/swapmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `DrawSelector` | Never read | SoD 3.1 | Stores slot coordinates and width. The drawing code uses their numeric values directly. |
| `SwapMons` | Unused | Complete | Obtains an army count and then calls GetNumArmies again for the actual checks. |
| `GetOurHero` | Never called | SoD 3.1 | Returns our side of the swap. The trade messages need the other hero's owner. |

## [src/Game/town.cpp](../../src/Game/town.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CalcNumLevelArchers` | Never read | SoD 3.1 | Names the archer level 10. The assignment uses that value without reading a separate stored constant. |
| `check_shipyard_square` | Never read | SoD 3.1 | Copies the terrain and then reads GroundSet again to test for water. |
| `town::is_disabled` | Never called | SoD 3.1 | Tests whether the map disables a building the town could normally construct. |

## [src/Game/townmgr.cpp](../../src/Game/townmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `multiWin` | Unused | Complete | Reserves a global window pointer. The manager uses its own member with the same name. |
| `g_townUnreadX` | Unused | Complete | Reserves four words of town state. Their purpose is unknown. |
| `g_townUnreadZeroFirst` | Unused | Complete | Keeps three zero values next to the town cheat flag. |
| `SetupTown` | Unused | SoD 3.1 | Fetches the local player's record. The palette change needs only a player number. |
| `townManager::Main` | Never read | SoD 3.1 | Assigns boatBuilt only on a failed boat creation. Nothing tests the result flag. |
| `DoCommand` | Redundant | SoD 3.1 | Checks the source and destination strips twice before acting. |
| `BuyBuild` | Never read | SoD 3.1 | Clears two spare integers around the building cost lookup, then clears the second again. |
| `DoTavern` | Never read | SoD 3.1 | Clears a local before opening the tavern. No subsequent test uses it. |
| `MoveHero` | Unused | SoD 3.1 | Looks up the hero owner's record before teleporting without using the pointer. |
| `SetupWell` | Never read | SoD 3.1 | Retains control IDs for a panel that fills in creature text and icons without updating the borders. |
| `SetupThievesGuild` | Unused | SoD 3.1 | Constructs a message but never sends it. |
| `SetupThievesGuild` | Never read | SoD 3.1 | Restates the rank strips' x coordinates after the constructor has already placed them. |

## [src/Game/tradpost.cpp](../../src/Game/tradpost.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TTradeResourceWindow::Update` | Never read | SoD 3.1 | Clears a spare value while updating the exchange between resources. |
| `TGiveResourceWindow::Update` | Never read | SoD 3.1 | Clears a spare value while updating a gift to another player. |
| `TGiveResourceWindow::Update` | Never read | SoD 3.1 | Calculates quantities the caption omits. It shows the resource and recipient. |
| `TBuyArtifactWindow::Update` | Never read | SoD 3.1 | Clears a spare value when refreshing an artifact purchase. |
| `TBuyArtifactWindow::Update` | Never read | SoD 3.1 | Calculates both quantities, but the purchase caption shows only the one on the left. |
| `TSellArtifactWindow::Update` | Never read | SoD 3.1 | Clears a spare value when refreshing an artifact sale. |
| `TSellArtifactWindow::Update` | Never read | SoD 3.1 | Calculates both quantities, but the sale caption shows only the one on the right. |
| `TSellCreatureWindow::Update` | Never read | SoD 3.1 | Clears a spare value when refreshing a creature sale. |

## [src/Game/university_window.cpp](../../src/Game/university_window.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `skill_click` | Never read | Complete | Constructs an empty help string. The purchase button takes its text from new_text. |
