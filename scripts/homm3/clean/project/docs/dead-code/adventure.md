# Adventure map and encounters

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The adventure window asks for more information than it displays. Some queries still run even though the window discards their results. The puzzle solver also repeats a few tests while comparing candidate map squares.

## [src/Game/adventuremapwindow.cpp](../../src/Game/adventuremapwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `SleepAllWidgets` | Never called | SoD 3.1 | Puts the whole widget list to sleep or wakes it. The executive uses the nesting count in heroWindow::Sleep. |
| `TAdventureMapWindow` | Never read | Complete | Creates an empty string that stays empty while the adventure widgets are built. |
| `ProcessRightSelect` | Never read | SoD 3.1 | Sets the hero preview height to 186. Only the width is needed to place it. |
| `ProcessRightSelect` | Never read | SoD 3.1 | Does the same for the town preview. Its position also depends on the width. |
| `UpdateHeroLocator` | Unused | SoD 3.1 | Leaves a local message unused because both icon updates go through BroadcastMessage. |

## [src/Game/advmgr.cpp](../../src/Game/advmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `g_unnamed65f688` | Never read | Complete | Holds -1 beside the animation counters. No surviving reader explains its purpose. |
| `g_unnamed65f68c` | Never read | Complete | Holds 1 in the same group of counters. Nothing consults it. |
| `TAdvMenu` | Unused | Complete | Reserves a console menu pointer and two vertical limits. The adventure UI never uses them. |
| `g_advManagerUnreadFlag` | Unused | Complete | Reserves two more words of manager state. Their original purpose is unknown. |
| `advManager` | Redundant | SoD 3.1 | Clears radarIcons twice during construction. |
| `Open` | Redundant | SoD 3.1 | Temporarily selects the watched player, then restores the previous one before anything reads the new selection. |
| `DoAdvCommand` | Never read | SoD 3.1 | Looks up the town cell. Opening the town screen clears the result before use. |
| `DoAdvCommand` | Never read | SoD 3.1 | Fetches the current hero even though the hero screen takes the ID directly. |
| `LogHeroLocations` | Debug only | SoD 3.1 | Limits the surface hero diagnostic to debug builds. |
| `LogHeroLocations` | Never called | SoD 3.1 | Scans the surface for heroes and logs where it finds them. Even the debug path has no caller. |
| `SetShrineHelpText` | Never read | Complete | Computes a player bit for the shrine tooltip. The position lookup runs but its bit is ignored. |
| `SetRolloverText` | Never read | SoD 3.1 | Asks for general Fountain of Fortune knowledge. Only this fountain's visit state determines the tooltip. |
| `ProcessWaitingHover` | Unreachable | SoD 3.1 | The switch handles the hover first. The older fallback would open a local town or hero even without a current selection. |
| `USMsg` | Never read | Complete | Constructs a message at startup that no handler reads. |
| `DrawAdvObj` | Never read | SoD 3.1 | Initializes both scan results to false before the object scan assigns the values it needs. |
| `DrawAdvObjShadow` | Never read | SoD 3.1 | Does the same before the shadow scan. |
| `DrawArrowShadow` | Never read | SoD 3.1 | Looks up the map cell after finding the base coordinates. Drawing ignores the returned pointer. |
| `DrawArrow` | Never read | SoD 3.1 | Looks up the cell before finding the base coordinates. The arrow needs no result from the lookup. |
| `DrawShroud` | Never read | SoD 3.1 | Fetches a cell without using it to draw the shroud. |
| `QuickInfo` | Never read | SoD 3.1 | Initializes the current hero, test cell and test flag before the branches supply their own values. |
| `QuickInfo` | Never read | SoD 3.1 | Reads the general fountain information level, then uses the individual fountain's state. |
| `OverrideBottomView` | Never read | SoD 3.1 | Copies the delay constants to locals that the view switch never consults. |
| `MonsterQuickView` | Never read | Complete | Looks up the local player's position without using the answer in the monster preview. |
| `DemobilizeCurrHero` | Never read | Complete | Fetches the cell after restoring the hero to the map. The pointer goes unused. |
| `SetHeroContext` | Never read | SoD 3.1 | Records whether the screen was redrawn. No later decision uses that flag. |
| `SaveGame` | Never read | SoD 3.1 | Clears the result before opening the save window. The window supplies its own result. |
| `ShowRoute` | Never read | Complete | Computes the hero's native terrain without using it to draw the route. |
| `SetInitialMapOrigin` | Unreachable | Complete | Tries to fall back to the current player after the earlier cases have already handled local humans. |

## [src/Game/advspells.cpp](../../src/Game/advspells.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TeleportTo` | Never read | Complete | Fetches the cell the hero left. The lookup runs even though the caller ignores the result. |

## [src/Game/bottomviewsubwindow.cpp](../../src/Game/bottomviewsubwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TBottomViewHero` | Never read | SoD 3.1 | Advances x by 28 pixels per slot alongside the table that actually places the icons. |
| `TBottomViewTown` | Never read | Complete | Builds the hall name even though the panel displays only its icon. |

## [src/Game/cursor.cpp](../../src/Game/cursor.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `DrawCursorAlpha` | Never read | SoD 3.1 | Copies the cursor sequence before drawing. The draw calls never use the copy. |
| `MoveHero` | Never read | SoD 3.1 | Fetches the starting cell and its terrain. Neither saved value affects the move. |
| `MoveHero` | Never read | SoD 3.1 | Looks up the cell where the hero leaves the boat. The pointer goes unused. |
| `MoveHero` | Redundant | SoD 3.1 | Sets sendMove to true. Nothing in the move clears it. |
| `CheckAdjacentMon` | Never read | SoD 3.1 | Clears unusedZero and fetches the hero's cell a second time. Neither value decides whether to fight. |
| `OnRecruitHero` | Never read | SoD 3.1 | Fetches a cell before looking up the hero. The notification needs only the hero. |

## [src/Game/events.cpp](../../src/Game/events.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `DoEventCreatureBank` | Never read | SoD 3.1 | Zeros a short before evaluating the encounter, then ignores it. |
| `DoEventMysticalGarden` | Never read | SoD 3.1 | Copies the cell's type before showing the resource reward. The dialog already knows which event it is. |
| `DoEventSurvivor` | Redundant | SoD 3.1 | Resets the artifact's spell to none after the constructor has already done so. |
| `DoEventStables` | Never read | SoD 3.1 | Stores constants for movement and upgrades. The actual rewards use neither local copy. |
| `DispatchEvent` | Never read | SoD 3.1 | Copies the hero's map level. The dispatch switch uses the cell type. |
| `CombatMonsterEvent` | Never read | SoD 3.1 | Weights the hero's army value by primary skills. The getters run, but this estimate has no consumer. |
| `DoCombat` | Unreachable | SoD 3.1 | Would test both heroes for defeat after a draw. Quick combat always picks a winning side. |
| `SendHeroTownData` | Never read | SoD 3.1 | Clears an integer after constructing the network message. Its value never goes into the packet. |

## [src/Game/mapcell.cpp](../../src/Game/mapcell.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `update_shipyards` | Never read | SoD 3.1 | Copies the terrain, then reads GroundSet again to test for water. |
| `read_string` | Never called | SoD 3.1 | Reads a length-prefixed string and leaks the temporary buffer. The map readers use NewSMapHeader::readString. |
| `saveObjectType` | Never read | SoD 3.1 | Initializes temporary text even though saveString writes the object name directly. |
| `StampObject` | Never read | SoD 3.1 | Prepares an intersection flag and coordinates. The old object's height comes from the cell list. |

## [src/Game/puzzlewindow.cpp](../../src/Game/puzzlewindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `convertID2HelpID` | Never called | SoD 3.1 | Maps puzzle controls to help entries. CAdvPopup already handles mouse-over help. |
| `TPuzzleWindow::WindowHandler` | Never read | Complete | Reserves the previous hover ID for the older help handler. |
| `create_AI_puzzle_map` | Never read | SoD 3.1 | Computes the player's bit. The tile comparison computes it again. |
| `check_match` | Redundant | SoD 3.1 | Starts y at the first row before the loop sets it to the same value. |
| `match_puzzle` | Never read | SoD 3.1 | Copies the first tile when only its coordinates are needed. |
| `match_puzzle` | Never read | SoD 3.1 | Builds a player mask even though check_match supplies its own. |
| `match_puzzle` | Redundant | Complete | Tests whether twice the candidate count is below the best after already requiring the count to equal or exceed the best. |

## [src/Game/viewwrld.cpp](../../src/Game/viewwrld.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `iVWPlayerColor` | Unused | Complete | Reserves a single color for the world view. Each object's owner determines its actual color. |
| `eVWLevel` | Unused | Complete | Reserves a mastery level. ViewWorld uses the level passed by its caller. |
| `VWDrawAdvObj` | Never read | SoD 3.1 | Saves an object type index that the sprite and type lookups already use directly. |
| `VWDrawShroud` | Never read | SoD 3.1 | Fetches the cell even though visibility depends only on the coordinates. |
| `VWDrawGround` | Unreachable | Complete | Would draw a border for off-map positions. The entry guard has already rejected those coordinates. |
