# Adventure map and encounters

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The adventure window asks for more information than it displays. Some queries still run even though the window discards their results. The puzzle solver also repeats a few tests while comparing candidate map squares.

## [src/Game/adventuremapwindow.cpp](../../src/Game/adventuremapwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`SleepAllWidgets`](../../src/Game/adventuremapwindow.cpp#L90) | Never called | SoD 3.1 | Puts the whole widget list to sleep or wakes it. The executive uses the nesting count in heroWindow::Sleep. |
| [`TAdventureMapWindow`](../../src/Game/adventuremapwindow.cpp#L373) | Never read | Complete | Creates an empty string that stays empty while the adventure widgets are built. |
| [`UpdateHeroLocator`](../../src/Game/adventuremapwindow.cpp#L833) | Unused | SoD 3.1 | Leaves a local message unused because both icon updates go through BroadcastMessage. |

## [src/Game/advmgr.cpp](../../src/Game/advmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TAdvMenu`](../../src/Game/advmgr.cpp#L159) | Unused | Complete | Reserves a console menu pointer and two vertical limits. The adventure UI never uses them. |
| [`advManager`](../../src/Game/advmgr.cpp#L503) | Redundant | SoD 3.1 | Clears radarIcons twice during construction. |
| [`Open`](../../src/Game/advmgr.cpp#L643) | Redundant | SoD 3.1 | Temporarily selects the watched player, then restores the previous one before anything reads the new selection. |
| [`DoAdvCommand`](../../src/Game/advmgr.cpp#L971) | Never read | SoD 3.1 | Looks up the town cell. Opening the town screen clears the result before use. |
| [`DoAdvCommand`](../../src/Game/advmgr.cpp#L983) | Never read | SoD 3.1 | Fetches the current hero even though the hero screen takes the ID directly. |
| [`LogHeroLocations`](../../src/Game/advmgr.cpp#L1143) | Debug only | SoD 3.1 | Limits the surface hero diagnostic to debug builds. |
| [`LogHeroLocations`](../../src/Game/advmgr.cpp#L1146) | Never called | SoD 3.1 | Scans the surface for heroes and logs where it finds them. Even the debug path has no caller. |
| [`SetShrineHelpText`](../../src/Game/advmgr.cpp#L1938) | Never read | Complete | Computes a player bit for the shrine tooltip. The position lookup runs but its bit is ignored. |
| [`SetRolloverText`](../../src/Game/advmgr.cpp#L2394) | Never read | SoD 3.1 | Asks for general Fountain of Fortune knowledge. Only this fountain's visit state determines the tooltip. |
| [`ProcessWaitingHover`](../../src/Game/advmgr.cpp#L3053) | Unreachable | SoD 3.1 | The switch handles the hover first. The older fallback would open a local town or hero even without a current selection. |
| [`USMsg`](../../src/Game/advmgr.cpp#L3378) | Never read | Complete | Constructs a message at startup that no handler reads. |
| [`DrawAdvObj`](../../src/Game/advmgr.cpp#L3950) | Never read | SoD 3.1 | Initializes both scan results to false before the object scan assigns the values it needs. |
| [`DrawAdvObjShadow`](../../src/Game/advmgr.cpp#L4153) | Never read | SoD 3.1 | Does the same before the shadow scan. |
| [`DrawArrowShadow`](../../src/Game/advmgr.cpp#L4376) | Never read | SoD 3.1 | Looks up the map cell after finding the base coordinates. Drawing ignores the returned pointer. |
| [`DrawArrow`](../../src/Game/advmgr.cpp#L4427) | Never read | SoD 3.1 | Looks up the cell before finding the base coordinates. The arrow needs no result from the lookup. |
| [`DrawShroud`](../../src/Game/advmgr.cpp#L4477) | Never read | SoD 3.1 | Fetches a cell without using it to draw the shroud. |
| [`QuickInfo`](../../src/Game/advmgr.cpp#L5169) | Never read | SoD 3.1 | Initializes the current hero, test cell and test flag before the branches supply their own values. |
| [`QuickInfo`](../../src/Game/advmgr.cpp#L5453) | Never read | SoD 3.1 | Reads the general fountain information level, then uses the individual fountain's state. |
| [`OverrideBottomView`](../../src/Game/advmgr.cpp#L6142) | Never read | SoD 3.1 | Copies the delay constants to locals that the view switch never consults. |
| [`MonsterQuickView`](../../src/Game/advmgr.cpp#L6509) | Never read | Complete | Looks up the local player's position without using the answer in the monster preview. |
| [`DemobilizeCurrHero`](../../src/Game/advmgr.cpp#L6636) | Never read | Complete | Fetches the cell after restoring the hero to the map. The pointer goes unused. |
| [`SetHeroContext`](../../src/Game/advmgr.cpp#L6716) | Never read | SoD 3.1 | Records whether the screen was redrawn. No later decision uses that flag. |
| [`SaveGame`](../../src/Game/advmgr.cpp#L6823) | Never read | SoD 3.1 | Clears the result before opening the save window. The window supplies its own result. |
| [`ShowRoute`](../../src/Game/advmgr.cpp#L7237) | Never read | Complete | Computes the hero's native terrain without using it to draw the route. |
| [`SetInitialMapOrigin`](../../src/Game/advmgr.cpp#L7513) | Unreachable | Complete | Tries to fall back to the current player after the earlier cases have already handled local humans. |

## [src/Game/advspells.cpp](../../src/Game/advspells.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TeleportTo`](../../src/Game/advspells.cpp#L501) | Never read | Complete | Fetches the cell the hero left. The lookup runs even though the caller ignores the result. |

## [src/Game/bottomviewsubwindow.cpp](../../src/Game/bottomviewsubwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TBottomViewHero`](../../src/Game/bottomviewsubwindow.cpp#L205) | Never read | SoD 3.1 | Advances x by 28 pixels per slot alongside the table that actually places the icons. |
| [`TBottomViewTown`](../../src/Game/bottomviewsubwindow.cpp#L302) | Never read | Complete | Builds the hall name even though the panel displays only its icon. |

## [src/Game/cursor.cpp](../../src/Game/cursor.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DrawCursorAlpha`](../../src/Game/cursor.cpp#L207) | Never read | SoD 3.1 | Copies the cursor sequence before drawing. The draw calls never use the copy. |
| [`MoveHero`](../../src/Game/cursor.cpp#L434) | Never read | SoD 3.1 | Fetches the starting cell and its terrain. Neither saved value affects the move. |
| [`MoveHero`](../../src/Game/cursor.cpp#L473) | Never read | SoD 3.1 | Looks up the cell where the hero leaves the boat. The pointer goes unused. |
| [`MoveHero`](../../src/Game/cursor.cpp#L504) | Redundant | SoD 3.1 | Sets sendMove to true. Nothing in the move clears it. |
| [`CheckAdjacentMon`](../../src/Game/cursor.cpp#L718) | Never read | SoD 3.1 | Clears unusedZero and fetches the hero's cell a second time. Neither value decides whether to fight. |
| [`OnRecruitHero`](../../src/Game/cursor.cpp#L927) | Never read | SoD 3.1 | Fetches a cell before looking up the hero. The notification needs only the hero. |

## [src/Game/events.cpp](../../src/Game/events.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DoEventCreatureBank`](../../src/Game/events.cpp#L1041) | Never read | SoD 3.1 | Zeros a short before evaluating the encounter, then ignores it. |
| [`DoEventMysticalGarden`](../../src/Game/events.cpp#L1813) | Never read | SoD 3.1 | Copies the cell's type before showing the resource reward. The dialog already knows which event it is. |
| [`DoEventSurvivor`](../../src/Game/events.cpp#L2213) | Redundant | SoD 3.1 | Resets the artifact's spell to none after the constructor has already done so. |
| [`DoEventStables`](../../src/Game/events.cpp#L2440) | Never read | SoD 3.1 | Stores constants for movement and upgrades. The actual rewards use neither local copy. |
| [`DispatchEvent`](../../src/Game/events.cpp#L3300) | Never read | SoD 3.1 | Copies the hero's map level. The dispatch switch uses the cell type. |
| [`CombatMonsterEvent`](../../src/Game/events.cpp#L4553) | Never read | SoD 3.1 | Weights the hero's army value by primary skills. The getters run, but this estimate has no consumer. |
| [`DoCombat`](../../src/Game/events.cpp#L4911) | Unreachable | SoD 3.1 | Would test both heroes for defeat after a draw. Quick combat always picks a winning side. |
| [`SendHeroTownData`](../../src/Game/events.cpp#L5153) | Never read | SoD 3.1 | Clears an integer after constructing the network message. Its value never goes into the packet. |

## [src/Game/mapcell.cpp](../../src/Game/mapcell.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`update_shipyards`](../../src/Game/mapcell.cpp#L2021) | Never read | SoD 3.1 | Copies the terrain, then reads GroundSet again to test for water. |
| [`read_string`](../../src/Game/mapcell.cpp#L2770) | Never called | SoD 3.1 | Reads a length-prefixed string and leaks the temporary buffer. The map readers use NewSMapHeader::readString. |
| [`saveObjectType`](../../src/Game/mapcell.cpp#L3304) | Never read | SoD 3.1 | Initializes temporary text even though saveString writes the object name directly. |
| [`StampObject`](../../src/Game/mapcell.cpp#L3694) | Never read | SoD 3.1 | Prepares an intersection flag and coordinates. The old object's height comes from the cell list. |

## [src/Game/puzzlewindow.cpp](../../src/Game/puzzlewindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`convertID2HelpID`](../../src/Game/puzzlewindow.cpp#L181) | Never called | SoD 3.1 | Maps puzzle controls to help entries. CAdvPopup already handles mouse-over help. |
| [`TPuzzleWindow::WindowHandler`](../../src/Game/puzzlewindow.cpp#L197) | Never read | Complete | Reserves the previous hover ID for the older help handler. |
| [`create_AI_puzzle_map`](../../src/Game/puzzlewindow.cpp#L418) | Never read | SoD 3.1 | Computes the player's bit. The tile comparison computes it again. |
| [`check_match`](../../src/Game/puzzlewindow.cpp#L451) | Redundant | SoD 3.1 | Starts y at the first row before the loop sets it to the same value. |
| [`match_puzzle`](../../src/Game/puzzlewindow.cpp#L483) | Never read | SoD 3.1 | Copies the first tile when only its coordinates are needed. |
| [`match_puzzle`](../../src/Game/puzzlewindow.cpp#L515) | Never read | SoD 3.1 | Builds a player mask even though check_match supplies its own. |
| [`match_puzzle`](../../src/Game/puzzlewindow.cpp#L546) | Redundant | Complete | Tests whether twice the candidate count is below the best after already requiring the count to equal or exceed the best. |

## [src/Game/viewwrld.cpp](../../src/Game/viewwrld.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`iVWPlayerColor`](../../src/Game/viewwrld.cpp#L49) | Unused | Complete | Reserves a single color for the world view. Each object's owner determines its actual color. |
| [`eVWLevel`](../../src/Game/viewwrld.cpp#L59) | Unused | Complete | Reserves a mastery level. ViewWorld uses the level passed by its caller. |
| [`VWDrawAdvObj`](../../src/Game/viewwrld.cpp#L508) | Never read | SoD 3.1 | Saves an object type index that the sprite and type lookups already use directly. |
| [`VWDrawShroud`](../../src/Game/viewwrld.cpp#L858) | Never read | SoD 3.1 | Fetches the cell even though visibility depends only on the coordinates. |
| [`VWDrawGround`](../../src/Game/viewwrld.cpp#L1005) | Unreachable | Complete | Would draw a border for off-map positions. The entry guard has already rejected those coordinates. |
