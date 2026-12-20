# Combat, spells and AI

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

A stack can call a live attack routine with an unused argument. A separate, uncalled overload can also survive beside an active estimator. The individual rows distinguish those cases.

## [src/Game/ai.cpp](../../src/Game/ai.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `ChooseBallistaTarget` | Never read | Complete | Receives the attack skill. Both targeting passes estimate the hits from average damage instead. |
| `choose_shooter_target` | Unused | Complete | Reserves an empty target list. Each aim point gets its own list in get_area_attack_value. |
| `DoCompAI` | Never read | Complete | Receives a side in whichGroup. The combat manager already knows the active stack and side. |
| `DoCompAI` | Never read | SoD 3.1 | Sets a starting action, then assigns one on every path before acting. |

## [src/Game/ai_combat.cpp](../../src/Game/ai_combat.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `type_AI_combat_data` | Never read | SoD 3.1 | Initializes specialTerrain. The estimate uses the terrain of the map cell. |
| `get_enchantment_value` | Never read | SoD 3.1 | Initializes a value for Dispel that neither scoring pass uses. |
| `cast_enchantment` | Never read | SoD 3.1 | Initializes the same spare value while simulating Dispel for both sides. |
| `inflict_catagory_damage` | Never called | SoD 3.1 | Spends damage on a single speed band. The simulation uses a range of bands. |
| `AI_value_of_combat` | Never called | SoD 3.1 | Builds a one-stack defense for a combat estimate. Callers already supply the defending army. |

## [src/Game/ai_player.cpp](../../src/Game/ai_player.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `do_best_purchase` | Redundant | SoD 3.1 | Resets bestSource and best_slot to -1 when both already hold -1. |
| `mark_destinations` | Never read | SoD 3.1 | Multiplies the cell count by the number of levels. The search needs only the stride of one level. |
| `mark_destinations` | Never read | SoD 3.1 | Fetches a starting cell that the next lookup immediately replaces. |
| `find_all_destinations` | Redundant | SoD 3.1 | Initializes levelCells to zero before assigning the map's cell count. |
| `build_path` | Never read | Complete | Accepts a search array but gets every step from the global search array. |
| `attempt_teleport` | Redundant | SoD 3.1 | Clears the mana-source flag before determining its value from the target type. |
| `get_full_value` | Never read | SoD 3.1 | Creates an empty artifact that the slot loop immediately replaces. |

## [src/Game/ai_tactical.cpp](../../src/Game/ai_tactical.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `consider_chain_lightning` | Never read | SoD 3.1 | Starts a local bestValue at zero. The choice object actually tracks the best cast. |
| `get_mirth_value` | Never read | SoD 3.1 | Saves the friendly stack's side without using it to value the morale gain. |
| `get_sorrow_value` | Never read | SoD 3.1 | Saves the enemy's side without using it to value the morale loss. |
| `get_fortune_value` | Never read | SoD 3.1 | Saves the friendly stack's side without using it to value the luck bonus. |
| `get_prayer_value` | Never read | SoD 3.1 | Starts a local estimate at zero before the defense calculation replaces it. |
| `get_misfortune_value` | Never read | SoD 3.1 | Saves the enemy's side without using it to value the luck penalty. |
| `get_backlash_value` | Never read | Complete | Makes and destroys a whole stack copy. The estimate uses the original stack. |
| `consider_enchantment` | Never read | SoD 3.1 | Copies the spell flags before a mass-spell loop that never reads the copy. |

## [src/Game/army.cpp](../../src/Game/army.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `DrawToBuffer` | Never read | SoD 3.1 | Initializes selected before the draw path supplies the effective selection state. |
| `range_attack` | Never read | SoD 3.1 | Saves the first facing and two vertical coordinates that the ranged animation never consults. |
| `do_post_attack` | Unused | Complete | Creates a local string in the Rust Dragon branch without using it. |
| `get_defense_damage_modifier` | Never called | Other | Returns a neutral multiplier, leaving the damage unchanged. |
| `Strength` | Never called | SoD 3.1 | Returns the raw fighting strength of the stack before bonuses. |
| `attack_wall` | Never read | SoD 3.1 | Keeps a flag for leftward missile flight. The wall attack never reads it. |
| `can_cast_resurrect` | Redundant | SoD 3.1 | Checks the remaining spell count a second time after requiring one cast. |

## [src/Game/armygrp.cpp](../../src/Game/armygrp.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `GetHomogeneityMoraleAdjust` | Never called | SoD 3.1 | Returns two minus the number of alignments. GetMorale also accounts for the Angelic Alliance. |
| `DamageGroup` | Never called | SoD 3.1 | Rolls casualties troop by troop. Below 99.9 percent it spares the last unit in the first stack. |

## [src/Game/cmbtmgr.cpp](../../src/Game/cmbtmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `leftCell` | Never read | Complete | Lists the first visible hex of each battlefield row, starting with 1, 18 and 35. |
| `g_combatSeed` | Never read | Complete | Stores the incoming seed. The obstacle generator takes its seed from adventure map coordinates. |
| `g_combatUnreadTime` | Never read | Complete | Reserves a word between the grass and sand masks. No use of its contents is known. |
| `g_combatUnreadZero` | Never read | Complete | Keeps a zero word after the sand mask. No use is known. |
| `SetupCombat` | Never read | SoD 3.1 | Saves each side's hero in sideHero but does not use this copy. |
| `InitNonVisualVars` | Redundant | SoD 3.1 | Clears the selected stack pointer again before using it. |
| `KeepAttack` | Never read | SoD 3.1 | Obtains an attack skill for the arrow tower. The damage calculation no longer applies it. |
| `ShotIsNotOptimal` | Never read | SoD 3.1 | Defines maxShotRange as 10. The range checks use the ten-hex cutoff directly. |

## [src/Game/combatcontrolsubwindow.cpp](../../src/Game/combatcontrolsubwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TCombatCreatureSubWindow::Update` | Never read | SoD 3.1 | Saves base attack and clears a second integer. Neither local determines the displayed statistics. |

## [src/Game/combatoptionswindow.cpp](../../src/Game/combatoptionswindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CombatOptionsWindowHandler` | Never read | Complete | Keeps a previous hover ID at -1 throughout the options window. |

## [src/Game/combatresultswindow.cpp](../../src/Game/combatresultswindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `g_combatResultsWnd` | Never read | Complete | The constructor records the window here and the destructor clears it. Nothing consults the pointer. |
| `CombatResultsWindowHandler` | Never read | Complete | Keeps a previous hover ID at -1 throughout the results window. |

## [src/Game/command.cpp](../../src/Game/command.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `SetCombatDirections` | Never read | SoD 3.1 | Saves the address of the previous target as oldTarget. The new direction never depends on it. |
| `SetCombatDirections` | Redundant | SoD 3.1 | Sets second_is_valid to false before the next test assigns it unconditionally. |
| `ProcessCombatMsg` | Never read | SoD 3.1 | Initializes result to zero. Every path consumes the message without reading result. |
| `show_looted_artifacts` | Never read | Complete | Constructs and destroys an empty message string alongside the reward list. |

## [src/Game/drawing.cpp](../../src/Game/drawing.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CombatMessage` | Never read | Complete | Calculates the target's hit points and an AI damage estimate. The tooltip gets its estimate separately. |
| `SetupGridForArmy` | Never read | SoD 3.1 | Requests an attack mask and ignores the return value. |
| `DrawWallAt` | Never read | SoD 3.1 | Binds a reference to the cell under the wall without consulting that reference. |
| `CycleCombatScreen` | Never read | Complete | Reads the clock and computes time since the last cycle, then drops the elapsed value. |

## [src/Game/findpath.cpp](../../src/Game/findpath.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `TestPossibleDirections` | Never read | SoD 3.1 | Copies the source road alongside the terrain. The direction checks never use the saved road. |
| `valid_move_adjacent (hex)` | Never called | SoD 3.1 | Checks the six neighbors for a legal move. Only the unused enemy overload calls this one. |
| `valid_move_adjacent (enemy)` | Never called | SoD 3.1 | Tries both occupied hexes of a wide enemy when looking for somewhere to stand next to it. |

## [src/Game/path.cpp](../../src/Game/path.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `army::FindPath` | Unused | Complete | Accepts maxMoves and bLiteralTarget but ignores them. Stack speed and effects such as Bind govern movement. |
| `army::GetBestDirection` | Never called | SoD 3.1 | Tries open directions toward the destination, breaking vertical ties with the row parity. |

## [src/Game/philai.cpp](../../src/Game/philai.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CheckDoMain` | Redundant | SoD 3.1 | Changes visibility settings and restores them before any draw can observe the change. |
| `move_hero` | Never read | SoD 3.1 | Tracks a movement flag, previous target and distance. Their saved values never affect the next step. |
| `move_hero` | Never read | SoD 3.1 | Looks up a town by ID and discards the returned town. |
| `GetTurnAIVars` | Never read | SoD 3.1 | Clears a spare integer alongside the two artifact totals. |
| `value_of_idol` | Unreachable | SoD 3.1 | Would value a distant idol at morale plus half luck. Trips longer than the remaining movement have already returned zero. |
| `value_of_town` | Never read | SoD 3.1 | Estimates the fight against a visiting hero, then discards that estimate. |

## [src/Game/spellbookwindow.cpp](../../src/Game/spellbookwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `g_spellbook` | Never read | Complete | Holds the window pointer between opening and closing the book. Code only writes the pointer. |

## [src/Game/spells.cpp](../../src/Game/spells.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `CastSpell` | Never read | Complete | Saves the original target hex before finding space for a wide stack. |
| `CastSpell` | Never read | Complete | Formats the old Disrupting Ray message into gText. The combat log displays a separate Acid Breath message. |
| `HandleCastWallSpell` | Never read | SoD 3.1 | Copies the spell targeting flags before placing the wall. The saved flags do not affect placement. |
| `DrawBolt` | Never read | Complete | Draws a random thickness offset from 7 to 12, then ignores it. The random sequence still advances. |
| `DoBolt` | Never read | SoD 3.1 | Clears two spare integers. Their intended meaning is unknown. |
| `MirrorImage` | Never read | SoD 3.1 | Calculates a speed-adjusted delay. Frames use the base period. |
| `DoLuck` | Never called | SoD 3.1 | Animates a rainbow toward the stack from above or a screen edge. CheckLuck plays the Fortune effect. |
| `g_waveColumnOffsets` | Never read | Complete | Stores 51 vertical offsets describing the moving wave's profile. |

## [include/Game/creaturetype.h](../../include/Game/creaturetype.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| `GetBaseCreature` | Never called | Other | Reads one of seven base creatures from a dwelling row, returning zero outside that range. The popup indexes the table directly. |
