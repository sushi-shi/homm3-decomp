# Combat, spells and AI

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

A stack can call a live attack routine with an unused argument. A separate, uncalled overload can also survive beside an active estimator. The individual rows distinguish those cases.

## [src/Game/ai.cpp](../../src/Game/ai.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`ChooseBallistaTarget`](../../src/Game/ai.cpp#L26) | Never read | Complete | Receives the attack skill. Both targeting passes estimate the hits from average damage instead. |
| [`choose_shooter_target`](../../src/Game/ai.cpp#L309) | Unused | Complete | Reserves an empty target list. Each aim point gets its own list in get_area_attack_value. |
| [`DoCompAI`](../../src/Game/ai.cpp#L1848) | Never read | Complete | Receives a side in whichGroup. The combat manager already knows the active stack and side. |
| [`DoCompAI`](../../src/Game/ai.cpp#L1851) | Never read | SoD 3.1 | Sets a starting action, then assigns one on every path before acting. |

## [src/Game/ai_combat.cpp](../../src/Game/ai_combat.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`type_AI_combat_data`](../../src/Game/ai_combat.cpp#L114) | Never read | SoD 3.1 | Initializes specialTerrain. The estimate uses the terrain of the map cell. |
| [`get_enchantment_value`](../../src/Game/ai_combat.cpp#L583) | Never read | SoD 3.1 | Initializes a value for Dispel that neither scoring pass uses. |
| [`cast_enchantment`](../../src/Game/ai_combat.cpp#L632) | Never read | SoD 3.1 | Initializes the same spare value while simulating Dispel for both sides. |
| [`inflict_catagory_damage`](../../src/Game/ai_combat.cpp#L810) | Never called | SoD 3.1 | Spends damage on a single speed band. The simulation uses a range of bands. |
| [`AI_value_of_combat`](../../src/Game/ai_combat.cpp#L1276) | Never called | SoD 3.1 | Builds a one-stack defense for a combat estimate. Callers already supply the defending army. |

## [src/Game/ai_player.cpp](../../src/Game/ai_player.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`do_best_purchase`](../../src/Game/ai_player.cpp#L1996) | Redundant | SoD 3.1 | Resets bestSource and best_slot to -1 when both already hold -1. |
| [`mark_destinations`](../../src/Game/ai_player.cpp#L2390) | Never read | SoD 3.1 | Multiplies the cell count by the number of levels. The search needs only the stride of one level. |
| [`mark_destinations`](../../src/Game/ai_player.cpp#L2408) | Never read | SoD 3.1 | Fetches a starting cell that the next lookup immediately replaces. |
| [`find_all_destinations`](../../src/Game/ai_player.cpp#L2522) | Redundant | SoD 3.1 | Initializes levelCells to zero before assigning the map's cell count. |
| [`build_path`](../../src/Game/ai_player.cpp#L3062) | Never read | Complete | Accepts a search array but gets every step from the global search array. |
| [`attempt_teleport`](../../src/Game/ai_player.cpp#L3174) | Redundant | SoD 3.1 | Clears the mana-source flag before determining its value from the target type. |
| [`get_full_value`](../../src/Game/ai_player.cpp#L4745) | Never read | SoD 3.1 | Creates an empty artifact that the slot loop immediately replaces. |

## [src/Game/ai_tactical.cpp](../../src/Game/ai_tactical.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`consider_chain_lightning`](../../src/Game/ai_tactical.cpp#L798) | Never read | SoD 3.1 | Starts a local bestValue at zero. The choice object actually tracks the best cast. |
| [`get_mirth_value`](../../src/Game/ai_tactical.cpp#L937) | Never read | SoD 3.1 | Saves the friendly stack's side without using it to value the morale gain. |
| [`get_sorrow_value`](../../src/Game/ai_tactical.cpp#L955) | Never read | SoD 3.1 | Saves the enemy's side without using it to value the morale loss. |
| [`get_fortune_value`](../../src/Game/ai_tactical.cpp#L989) | Never read | SoD 3.1 | Saves the friendly stack's side without using it to value the luck bonus. |
| [`get_prayer_value`](../../src/Game/ai_tactical.cpp#L1090) | Never read | SoD 3.1 | Starts a local estimate at zero before the defense calculation replaces it. |
| [`get_misfortune_value`](../../src/Game/ai_tactical.cpp#L1208) | Never read | SoD 3.1 | Saves the enemy's side without using it to value the luck penalty. |
| [`get_backlash_value`](../../src/Game/ai_tactical.cpp#L1581) | Never read | Complete | Makes and destroys a whole stack copy. The estimate uses the original stack. |
| [`consider_enchantment`](../../src/Game/ai_tactical.cpp#L1788) | Never read | SoD 3.1 | Copies the spell flags before a mass-spell loop that never reads the copy. |

## [src/Game/army.cpp](../../src/Game/army.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DrawToBuffer`](../../src/Game/army.cpp#L480) | Never read | SoD 3.1 | Initializes selected before the draw path supplies the effective selection state. |
| [`range_attack`](../../src/Game/army.cpp#L1105) | Never read | SoD 3.1 | Saves the first facing and two vertical coordinates that the ranged animation never consults. |
| [`do_post_attack`](../../src/Game/army.cpp#L1339) | Unused | Complete | Creates a local string in the Rust Dragon branch without using it. |
| [`get_defense_damage_modifier`](../../src/Game/army.cpp#L1869) | Never called | Other | Returns a neutral multiplier, leaving the damage unchanged. |
| [`Strength`](../../src/Game/army.cpp#L2422) | Never called | SoD 3.1 | Returns the raw fighting strength of the stack before bonuses. |
| [`attack_wall`](../../src/Game/army.cpp#L3107) | Never read | SoD 3.1 | Keeps a flag for leftward missile flight. The wall attack never reads it. |
| [`can_cast_resurrect`](../../src/Game/army.cpp#L3585) | Redundant | SoD 3.1 | Checks the remaining spell count a second time after requiring one cast. |

## [src/Game/armygrp.cpp](../../src/Game/armygrp.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`GetHomogeneityMoraleAdjust`](../../src/Game/armygrp.cpp#L614) | Never called | SoD 3.1 | Returns two minus the number of alignments. GetMorale also accounts for the Angelic Alliance. |
| [`DamageGroup`](../../src/Game/armygrp.cpp#L691) | Never called | SoD 3.1 | Rolls casualties troop by troop. Below 99.9 percent it spares the last unit in the first stack. |

## [src/Game/cmbtmgr.cpp](../../src/Game/cmbtmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`leftCell`](../../src/Game/cmbtmgr.cpp#L74) | Never read | Complete | Lists the first visible hex of each battlefield row, starting with 1, 18 and 35. |
| [`g_combatSeed`](../../src/Game/cmbtmgr.cpp#L113) | Never read | Complete | Stores the incoming seed. The obstacle generator takes its seed from adventure map coordinates. |
| [`g_combatUnreadTime`](../../src/Game/cmbtmgr.cpp#L667) | Never read | Complete | Reserves a word between the grass and sand masks. No use of its contents is known. |
| [`g_combatUnreadZero`](../../src/Game/cmbtmgr.cpp#L670) | Never read | Complete | Keeps a zero word after the sand mask. No use is known. |
| [`SetupCombat`](../../src/Game/cmbtmgr.cpp#L1106) | Never read | SoD 3.1 | Saves each side's hero in sideHero but does not use this copy. |
| [`InitNonVisualVars`](../../src/Game/cmbtmgr.cpp#L1248) | Redundant | SoD 3.1 | Clears the selected stack pointer again before using it. |
| [`KeepAttack`](../../src/Game/cmbtmgr.cpp#L2045) | Never read | SoD 3.1 | Obtains an attack skill for the arrow tower. The damage calculation no longer applies it. |
| [`ShotIsNotOptimal`](../../src/Game/cmbtmgr.cpp#L2648) | Never read | SoD 3.1 | Defines maxShotRange as 10. The range checks use the ten-hex cutoff directly. |

## [src/Game/combatcontrolsubwindow.cpp](../../src/Game/combatcontrolsubwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TCombatCreatureSubWindow::Update`](../../src/Game/combatcontrolsubwindow.cpp#L561) | Never read | SoD 3.1 | Saves base attack and clears a second integer. Neither local determines the displayed statistics. |

## [src/Game/combatoptionswindow.cpp](../../src/Game/combatoptionswindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CombatOptionsWindowHandler`](../../src/Game/combatoptionswindow.cpp#L272) | Never read | Complete | Keeps a previous hover ID at -1 throughout the options window. |

## [src/Game/combatresultswindow.cpp](../../src/Game/combatresultswindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`g_combatResultsWnd`](../../src/Game/combatresultswindow.cpp#L27) | Never read | Complete | The constructor records the window here and the destructor clears it. Nothing consults the pointer. |
| [`CombatResultsWindowHandler`](../../src/Game/combatresultswindow.cpp#L343) | Never read | Complete | Keeps a previous hover ID at -1 throughout the results window. |

## [src/Game/command.cpp](../../src/Game/command.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`SetCombatDirections`](../../src/Game/command.cpp#L340) | Never read | SoD 3.1 | Saves the address of the previous target as oldTarget. The new direction never depends on it. |
| [`SetCombatDirections`](../../src/Game/command.cpp#L342) | Redundant | SoD 3.1 | Sets second_is_valid to false before the next test assigns it unconditionally. |
| [`ProcessCombatMsg`](../../src/Game/command.cpp#L632) | Never read | SoD 3.1 | Initializes result to zero. Every path consumes the message without reading result. |
| [`show_looted_artifacts`](../../src/Game/command.cpp#L1426) | Never read | Complete | Constructs and destroys an empty message string alongside the reward list. |

## [src/Game/drawing.cpp](../../src/Game/drawing.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CombatMessage`](../../src/Game/drawing.cpp#L341) | Never read | Complete | Calculates the target's hit points and an AI damage estimate. The tooltip gets its estimate separately. |
| [`SetupGridForArmy`](../../src/Game/drawing.cpp#L447) | Never read | SoD 3.1 | Requests an attack mask and ignores the return value. |
| [`DrawWallAt`](../../src/Game/drawing.cpp#L1014) | Never read | SoD 3.1 | Binds a reference to the cell under the wall without consulting that reference. |
| [`CycleCombatScreen`](../../src/Game/drawing.cpp#L1741) | Never read | Complete | Reads the clock and computes time since the last cycle, then drops the elapsed value. |

## [src/Game/findpath.cpp](../../src/Game/findpath.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`TestPossibleDirections`](../../src/Game/findpath.cpp#L346) | Never read | SoD 3.1 | Copies the source road alongside the terrain. The direction checks never use the saved road. |
| [`valid_move_adjacent (hex)`](../../src/Game/findpath.cpp#L655) | Never called | SoD 3.1 | Checks the six neighbors for a legal move. Only the unused enemy overload calls this one. |
| [`valid_move_adjacent (enemy)`](../../src/Game/findpath.cpp#L676) | Never called | SoD 3.1 | Tries both occupied hexes of a wide enemy when looking for somewhere to stand next to it. |

## [src/Game/path.cpp](../../src/Game/path.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`army::FindPath`](../../src/Game/path.cpp#L9) | Unused | Complete | Accepts maxMoves and bLiteralTarget but ignores them. Stack speed and effects such as Bind govern movement. |
| [`army::GetBestDirection`](../../src/Game/path.cpp#L160) | Never called | SoD 3.1 | Tries open directions toward the destination, breaking vertical ties with the row parity. |

## [src/Game/philai.cpp](../../src/Game/philai.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CheckDoMain`](../../src/Game/philai.cpp#L74) | Redundant | SoD 3.1 | Changes visibility settings and restores them before any draw can observe the change. |
| [`move_hero`](../../src/Game/philai.cpp#L637) | Never read | SoD 3.1 | Tracks a movement flag, previous target and distance. Their saved values never affect the next step. |
| [`move_hero`](../../src/Game/philai.cpp#L711) | Never read | SoD 3.1 | Looks up a town by ID and discards the returned town. |
| [`GetTurnAIVars`](../../src/Game/philai.cpp#L1741) | Never read | SoD 3.1 | Clears a spare integer alongside the two artifact totals. |
| [`value_of_idol`](../../src/Game/philai.cpp#L2126) | Unreachable | SoD 3.1 | Would value a distant idol at morale plus half luck. Trips longer than the remaining movement have already returned zero. |
| [`value_of_town`](../../src/Game/philai.cpp#L2899) | Never read | SoD 3.1 | Estimates the fight against a visiting hero, then discards that estimate. |

## [src/Game/spellbookwindow.cpp](../../src/Game/spellbookwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`g_spellbook`](../../src/Game/spellbookwindow.cpp#L29) | Never read | Complete | Holds the window pointer between opening and closing the book. Code only writes the pointer. |

## [src/Game/spells.cpp](../../src/Game/spells.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CastSpell`](../../src/Game/spells.cpp#L1351) | Never read | Complete | Saves the original target hex before finding space for a wide stack. |
| [`CastSpell`](../../src/Game/spells.cpp#L1433) | Never read | Complete | Formats the old Disrupting Ray message into gText. The combat log displays a separate Acid Breath message. |
| [`HandleCastWallSpell`](../../src/Game/spells.cpp#L1751) | Never read | SoD 3.1 | Copies the spell targeting flags before placing the wall. The saved flags do not affect placement. |
| [`DrawBolt`](../../src/Game/spells.cpp#L2646) | Never read | Complete | Draws a random thickness offset from 7 to 12, then ignores it. The random sequence still advances. |
| [`DoBolt`](../../src/Game/spells.cpp#L2887) | Never read | SoD 3.1 | Clears two spare integers. Their intended meaning is unknown. |
| [`MirrorImage`](../../src/Game/spells.cpp#L3312) | Never read | SoD 3.1 | Calculates a speed-adjusted delay. Frames use the base period. |
| [`DoLuck`](../../src/Game/spells.cpp#L3451) | Never called | SoD 3.1 | Animates a rainbow toward the stack from above or a screen edge. CheckLuck plays the Fortune effect. |
| [`g_waveColumnOffsets`](../../src/Game/spells.cpp#L3864) | Never read | Complete | Stores 51 vertical offsets describing the moving wave's profile. |

## [include/Game/creaturetype.h](../../include/Game/creaturetype.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`GetBaseCreature`](../../include/Game/creaturetype.h#L65) | Never called | Other | Reads one of seven base creatures from a dwelling row, returning zero outside that range. The popup indexes the table directly. |
