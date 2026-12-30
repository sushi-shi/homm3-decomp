# Combat, spells and AI

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The ballista's target picker receives the attack skill but uses average damage to estimate each hit. The combat simulator also has a separate overload for estimating a fight against one stack. No caller uses that overload.

## [src/Game/ai.cpp](../../src/Game/ai.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`ChooseBallistaTarget`](../../src/Game/ai.cpp#L34) | Never read | Complete | Receives the attack skill. Both targeting passes estimate the hits from average damage instead. |
| [`choose_shooter_target`](../../src/Game/ai.cpp#L337) | Unused | Complete | Reserves an empty target list. Each aim point gets its own list in get_area_attack_value. |
| [`DoCompAI`](../../src/Game/ai.cpp#L1876) | Never read | Complete | Receives a side in whichGroup. The combat manager already knows the active stack and side. |
| [`DoCompAI`](../../src/Game/ai.cpp#L1879) | Never read | SoD 3.1 | Sets a starting action, then assigns one on every path before acting. |

## [src/Game/ai_combat.cpp](../../src/Game/ai_combat.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`inflict_catagory_damage`](../../src/Game/ai_combat.cpp#L810) | Never called | SoD 3.1 | Spends damage on a single speed band. The simulation uses a range of bands. |
| [`AI_value_of_combat`](../../src/Game/ai_combat.cpp#L1316) | Never called | SoD 3.1 | Builds a one-stack defense for a combat estimate. Callers already supply the defending army. |

## [src/Game/ai_player.cpp](../../src/Game/ai_player.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`do_best_purchase`](../../src/Game/ai_player.cpp#L2053) | Redundant | SoD 3.1 | Resets bestSource and best_slot to -1 when both already hold -1. |
| [`mark_destinations`](../../src/Game/ai_player.cpp#L2473) | Never read | SoD 3.1 | Fetches a starting cell that the next lookup immediately replaces. |
| [`build_path`](../../src/Game/ai_player.cpp#L3104) | Never read | Complete | Accepts a search array but gets every step from the global search array. |
| [`attempt_teleport`](../../src/Game/ai_player.cpp#L3218) | Redundant | SoD 3.1 | Clears the mana-source flag before determining its value from the target type. |
| [`get_full_value`](../../src/Game/ai_player.cpp#L4812) | Never read | SoD 3.1 | Creates an empty artifact that the slot loop immediately replaces. |

## [src/Game/ai_tactical.cpp](../../src/Game/ai_tactical.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`get_prayer_value`](../../src/Game/ai_tactical.cpp#L1076) | Never read | SoD 3.1 | Starts a local estimate at zero before the defense calculation replaces it. |
| [`get_backlash_value`](../../src/Game/ai_tactical.cpp#L1574) | Never read | Complete | Makes and destroys a whole stack copy. The estimate uses the original stack. |

## [src/Game/army.cpp](../../src/Game/army.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`do_post_attack`](../../src/Game/army.cpp#L1519) | Unused | Complete | Creates a local string in the Rust Dragon branch without using it. |
| [`get_defense_damage_modifier`](../../src/Game/army.cpp#L2124) | Never called | Other | Returns a neutral multiplier, leaving the damage unchanged. |
| [`Strength`](../../src/Game/army.cpp#L2767) | Never called | SoD 3.1 | Returns the raw fighting strength of the stack before bonuses. |
| [`can_cast_resurrect`](../../src/Game/army.cpp#L3978) | Redundant | SoD 3.1 | Checks the remaining spell count a second time after requiring one cast. |

## [src/Game/armygrp.cpp](../../src/Game/armygrp.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`GetHomogeneityMoraleAdjust`](../../src/Game/armygrp.cpp#L674) | Never called | SoD 3.1 | Returns two minus the number of alignments. GetMorale also accounts for the Angelic Alliance. |
| [`DamageGroup`](../../src/Game/armygrp.cpp#L795) | Never called | SoD 3.1 | Rolls casualties troop by troop. Below 99.9 percent it spares the last unit in the first stack. |

## [src/Game/cmbtmgr.cpp](../../src/Game/cmbtmgr.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`leftCell`](../../src/Game/cmbtmgr.cpp#L107) | Never read | Complete | Lists the first visible hex of each battlefield row, starting with 1, 18 and 35. |
| [`giSeed`](../../src/Game/cmbtmgr.cpp#L146) | Never read | Complete | Stores the incoming seed. The obstacle generator takes its seed from adventure map coordinates. |
| [`InitNonVisualVars`](../../src/Game/cmbtmgr.cpp#L1280) | Redundant | SoD 3.1 | Clears the selected stack pointer again before using it. |

## [src/Game/command.cpp](../../src/Game/command.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`show_looted_artifacts`](../../src/Game/command.cpp#L1596) | Never read | Complete | Constructs and destroys an empty message string alongside the reward list. |

## [src/Game/findpath.cpp](../../src/Game/findpath.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`valid_move_adjacent (hex)`](../../src/Game/findpath.cpp#L675) | Never called | SoD 3.1 | Checks the six neighbors for a legal move. Only the unused enemy overload calls this one. |
| [`valid_move_adjacent (enemy)`](../../src/Game/findpath.cpp#L697) | Never called | SoD 3.1 | Tries both occupied hexes of a wide enemy when looking for somewhere to stand next to it. |

## [src/Game/path.cpp](../../src/Game/path.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`army::FindPath`](../../src/Game/path.cpp#L9) | Unused | Complete | Accepts maxMoves and bLiteralTarget but ignores them. Stack speed and effects such as Bind govern movement. |
| [`army::GetBestDirection`](../../src/Game/path.cpp#L163) | Never called | SoD 3.1 | Tries open directions toward the destination, breaking vertical ties with the row parity. |

## [src/Game/philai.cpp](../../src/Game/philai.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CheckDoMain`](../../src/Game/philai.cpp#L91) | Redundant | SoD 3.1 | Changes visibility settings and restores them before any draw can observe the change. |
| [`value_of_idol`](../../src/Game/philai.cpp#L2160) | Unreachable | SoD 3.1 | Would value a distant idol at morale plus half luck. Trips longer than the remaining movement have already returned zero. |

## [src/Game/spellbookwindow.cpp](../../src/Game/spellbookwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`g_spellbook`](../../src/Game/spellbookwindow.cpp#L33) | Never read | Complete | Holds the window pointer between opening and closing the book. Code only writes the pointer. |

## [src/Game/spells.cpp](../../src/Game/spells.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CastSpell`](../../src/Game/spells.cpp#L1542) | Never read | Complete | Formats the old Disrupting Ray message into gText. The combat log displays a separate Acid Breath message. |
| [`MirrorImage`](../../src/Game/spells.cpp#L3498) | Never read | SoD 3.1 | Calculates a speed-adjusted delay. Frames use the base period. |
| [`DoLuck`](../../src/Game/spells.cpp#L3682) | Never called | SoD 3.1 | Animates a rainbow toward the stack from above or a screen edge. CheckLuck plays the Fortune effect. |
| [`g_waveColumnOffsets`](../../src/Game/spells.cpp#L4131) | Never read | Complete | Stores 51 vertical offsets describing the moving wave's profile. |

## [include/Game/creaturetype.h](../../include/Game/creaturetype.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`GetBaseCreature`](../../include/Game/creaturetype.h#L66) | Never called | Other | Reads one of seven base creatures from a dwelling row, returning zero outside that range. The popup indexes the table directly. |
