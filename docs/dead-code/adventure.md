# Adventure map and encounters

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The adventure window asks for more information than it displays. Some queries still run even though the window discards their results. The puzzle solver also repeats a few tests while comparing candidate map squares.

## [src/Game/adventuremapwindow.cpp](../../src/Game/adventuremapwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`SleepAllWidgets`](../../src/Game/adventuremapwindow.cpp#L87) | Never called | SoD 3.1 | Puts the whole widget list to sleep or wakes it. The executive uses the nesting count in heroWindow::Sleep. |
| [`TAdventureMapWindow`](../../src/Game/adventuremapwindow.cpp#L397) | Never read | Complete | Creates an empty string that stays empty while the adventure widgets are built. |
| [`UpdateHeroLocator`](../../src/Game/adventuremapwindow.cpp#L1054) | Unused | SoD 3.1 | Leaves a local message unused because both icon updates go through BroadcastMessage. |

## [src/Game/advmgr.cpp](../../src/Game/advmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TAdvMenu`](../../src/Game/advmgr.cpp#L199) | Unused | Complete | Reserves a console menu pointer and two vertical limits. The adventure UI never uses them. |
| [`advManager`](../../src/Game/advmgr.cpp#L568) | Redundant | SoD 3.1 | Clears radarIcons twice during construction. |
| [`Open`](../../src/Game/advmgr.cpp#L568) | Redundant | SoD 3.1 | Temporarily selects the watched player, then restores the previous one before anything reads the new selection. |
| [`DoAdvCommand`](../../src/Game/advmgr.cpp#L1067) | Never read | SoD 3.1 | Looks up the town cell. Opening the town screen clears the result before use. |
| [`LogHeroLocations`](../../src/Game/advmgr.cpp#L1310) | Debug only | SoD 3.1 | Limits the surface hero diagnostic to debug builds. |
| [`LogHeroLocations`](../../src/Game/advmgr.cpp#L1313) | Never called | SoD 3.1 | Scans the surface for heroes and logs where it finds them. Even the debug path has no caller. |
| [`SetRolloverText`](../../src/Game/advmgr.cpp#L2715) | Never read | SoD 3.1 | Asks for general Fountain of Fortune knowledge. Only this fountain's visit state determines the tooltip. |
| [`ProcessWaitingHover`](../../src/Game/advmgr.cpp#L3400) | Unreachable | SoD 3.1 | The switch handles the hover first. The older fallback would open a local town or hero even without a current selection. |
| [`USMsg`](../../src/Game/advmgr.cpp#L3748) | Never read | Complete | Constructs a message at startup that no handler reads. |
| [`DrawAdvObj`](../../src/Game/advmgr.cpp#L4572) | Never read | SoD 3.1 | Initializes both scan results to false before the object scan assigns the values it needs. |
| [`DrawAdvObjShadow`](../../src/Game/advmgr.cpp#L4788) | Never read | SoD 3.1 | Does the same before the shadow scan. |
| [`QuickInfo`](../../src/Game/advmgr.cpp#L6250) | Never read | SoD 3.1 | Reads the general fountain information level, then uses the individual fountain's state. |
| [`OverrideBottomView`](../../src/Game/advmgr.cpp#L6953) | Never read | SoD 3.1 | Copies the delay constants to locals that the view switch never consults. |
| [`SetInitialMapOrigin`](../../src/Game/advmgr.cpp#L6953) | Unreachable | Complete | Tries to fall back to the current player after the earlier cases have already handled local humans. |

## [src/Game/bottomviewsubwindow.cpp](../../src/Game/bottomviewsubwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TBottomViewTown`](../../src/Game/bottomviewsubwindow.cpp#L434) | Never read | Complete | Builds the hall name even though the panel displays only its icon. |

## [src/Game/events.cpp](../../src/Game/events.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DoEventSurvivor`](../../src/Game/events.cpp#L2396) | Redundant | SoD 3.1 | Resets the artifact's spell to none after the constructor has already done so. |

## [src/Game/mapcell.cpp](../../src/Game/mapcell.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`read_string`](../../src/Game/mapcell.cpp#L2833) | Never called | SoD 3.1 | Reads a length-prefixed string and leaks the temporary buffer. The map readers use NewSMapHeader::readString. |

## [src/Game/puzzlewindow.cpp](../../src/Game/puzzlewindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`convertID2HelpID`](../../src/Game/puzzlewindow.cpp#L210) | Never called | SoD 3.1 | Maps puzzle controls to help entries. CAdvPopup already handles mouse-over help. |
| [`check_match`](../../src/Game/puzzlewindow.cpp#L487) | Redundant | SoD 3.1 | Starts y at the first row before the loop sets it to the same value. |
| [`match_puzzle`](../../src/Game/puzzlewindow.cpp#L519) | Never read | SoD 3.1 | Copies the first tile when only its coordinates are needed. |
| [`match_puzzle`](../../src/Game/puzzlewindow.cpp#L579) | Redundant | Complete | Tests whether twice the candidate count is below the best after already requiring the count to equal or exceed the best. |

## [src/Game/viewwrld.cpp](../../src/Game/viewwrld.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`iVWPlayerColor`](../../src/Game/viewwrld.cpp#L57) | Unused | Complete | Reserves a single color for the world view. Each object's owner determines its actual color. |
| [`eVWLevel`](../../src/Game/viewwrld.cpp#L67) | Unused | Complete | Reserves a mastery level. ViewWorld uses the level passed by its caller. |
| [`VWDrawGround`](../../src/Game/viewwrld.cpp#L1046) | Unreachable | Complete | Would draw a border for off-map positions. The entry guard has already rejected those coordinates. |
