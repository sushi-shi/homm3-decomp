# Fixes of the original rules

ERA, the WoG scripts and the mods that this pack rebuilds have mistakes of
their own. The three presets keep them, so that a game plays as people know
it. The feature `original_fixes` repairs all mistakes in the tables below
together. It is off in every preset. Switch it on in the launcher or pack
with `--enable original_fixes`.

Two other kinds of mistakes are not listed here:

- Mistakes of Heroes III itself are repaired when the game is built with
  [`HOMM3_FIX_BUGS`](../docs/optional-fixes.md).
- Mistakes that this version alone has are repaired without a switch.

A fix belongs to the rule that it repairs, and does nothing when that rule
is off. [PORTING.md](PORTING.md#mistakes-of-the-original) says how to add
one. Changing the switch changes the rules, so a saved game needs the
setting it began with.

## Adventure map and towns

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Haunted house | Pull down all buildings of a town. When the ghosts have left the haunted house, [restore the town](rules/world/demolition.luau) with a right click on it. | The people ask you to get rid of the house and then demand 500 gold for it, and more if you pulled down other buildings that day. | They ask for no money. Experience, army and the limit of the day still count. |
| Mithril of an estate | Bring a hero with Expert Estates to level ten, or let the hero [order Mithril](rules/economy/estates.luau). | One point of Luck finds a bar on 18% of the days, two points on 27%. The original's text promises 10% for each point. The list of this version tells the real chance. | 10% a day for each point of Luck. |
| Troops left behind | [Leave troops](rules/world/left_behind.luau) on the map with Ctrl and a right click beside the hero and wait for the next week. | They grow by a tenth every week like a wild band. | Their number stays the same. |
| Window of troops left behind | Cast Visions and right-click your own troops that you left on the map. | The window says that they are in the mood for a fight, although they ask to come back when you visit them. | It says that they are willing to join, or that they will flee if they were left without Loyal Troops. |
| Boarding with Advanced Classes | Switch [Land Navigation](rules/heroes/hero_sailing.luau) on together with Advanced Classes and board or leave a boat. | The hero loses the movement of the whole day. | It costs the 600 points of a hero without the skill Navigation. |

## Heroes, artifacts and spells

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Commander's spell | With Advanced Classes choose another spell for a Commander who is an Archmage or a Warden, and open the [sheet of the Commander](rules/heroes/commander_sheet.luau). | The picture and the text of the second class skill show the spell of the class. | They show the chosen spell with the mastery of the Commander. |
| Skills of an artifact | With Advanced Classes right-click a Precious Longsword, or a Centaur's Axe while you wear that sword. | The [line with the primary skills](../src/Game/era_repairs.cpp) knows only the artifact's own row. It is missing for the sword, and the axe promises 2 more Attack. | It counts what [Advanced Classes](rules/heroes/career_gear.luau) gives to single artifacts and to sets: 6, -3, -3, -3 for the sword, and 4 less Attack with the axe. |
| Collar, ring and cape of Conjuring | With Advanced Classes switch Alternative Spell Duration on and right-click one of them. | The text promises 1, 2 or 3 more rounds. With this option they add less. | A [second line](rules/heroes/career_gear.luau) says as how much Power the artifact counts: 5, 10 or 15. |
| Elementals on the map | With Advanced Classes and Summon Elementals, right-click such a spell in the [book](rules/heroes/class_spell_book.luau) of a Grandmaster outside of battle. | The book promises upgraded elementals. Plain ones come. | It promises elementals. |
| Clone | With Advanced Classes right-click Clone in the [book](rules/heroes/class_spell_book.luau) of a hero without Water Magic. | It promises creatures of level 1 to 5. The hero can clone those of level 1 to 4. | The text has the level that the hero can clone. |

## Armies

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Banners in the Skeleton Transformer | Change a stack that carries a Warlord's Banner in the [transformer](../src/Game/sacrifice_window.cpp). | The banners are gone. | The skeletons carry them. Their experience still begins at zero, as with every change into other creatures. |
| Making room for new troops | With a full army accept troops as a reward. In the [window that opens](../src/Game/townmgr.cpp) put a stack into the upper row and take it back. | Its experience is gone. A stack with a banner cannot be moved. | The stack keeps both. Whoever stays in the upper row is dismissed with all it has. |

## Battles

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Damage in the log | Wear a Ring of the Magi with Enhanced Artifacts and hit several stacks with [one spell](../src/Game/spells.cpp), such as Armageddon. | The battle log names the damage without the bonus of the artifact. The stacks lose more. | It names the full damage. |
| Spells on a stack | Open the window of a stack that is under a spell and [right-click the spell](../src/Game/viewarmywindow.cpp). | A box repeats the pictures and rounds. Nothing tells what the spell does at its mastery. The original describes it as a hero without the skill casts it. | The box describes the spell with the mastery with which it was cast. |

## Computer players

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Warlord's Banners | A computer player with [Human AI's equipment](rules/world/rival_gear.luau) finds several banners. | The strongest hero keeps one and hands the others to the second. | Every hero keeps up to seven, one for each stack, and the strongest hero is served first. |
| Forbidden spells | Forbid Town Portal, Fly or Slow on a map and give the computer its [travel spells](rules/world/rival_schooling.luau) or [daily lessons](rules/world/computer_aid.luau). | Its heroes learn them all the same. | They only learn what the map and the options allow. |

## Screens and settings

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Muted messages | Save a game, mute a report under [Messages](rules/scenario/player_controls.luau) in the System Options and load the saved game. | The report is back until you open that window again. | The report stays muted, whatever the saved game says. |
| Texts of the System Options | Right-click Quit and Save in the [System Options](../src/Game/era_system_options.cpp). | "Quit to Deskop", no line break before the hotkey, and a stray letter before "Save the current game". | The texts are in order. |
