# Bugs that Horn of the Abyss did not fix

Horn of the Abyss (HotA) repairs many mistakes of the original game. Its
[changelog](https://heroes.thelazy.net/index.php/Horn_of_the_Abyss_(Changelog))
names hundreds of them. This page lists mistakes marked in this source that
the changelog, from 1.1.0 to 1.8.1, does not mention. It has the ones a
player can notice. To see every marked mistake:

```sh
grep -rn "Retail bug:" src include
```

## HotA leaves the code alone

HotA 1.8.1 changes the game while it runs. We compared the places it changes
with our functions. It touches none of the functions below, and neither does
the HD mod that comes with it, except where noted.

| Mistake | Where |
|---|---|
| When a turn runs out while the altar is open, only the artifact on the pointer comes back. The other artifacts on the altar are lost. | [sacrifice_window.cpp](../../src/Game/sacrifice_window.cpp) `ExitDialog` |
| At the altar, the slider for creatures can keep an old limit after you choose all of them. | [sacrifice_window.cpp](../../src/Game/sacrifice_window.cpp) `all_creatures` |
| A quest ends one day before the day its maker chose. HotA has its own map editor, which could make up for it. We did not check that. | [seerhut.cpp](../../src/Game/seerhut.cpp) `deadline_expired` |
| A quest for resources never says that it has a deadline. | [seerhut.cpp](../../src/Game/seerhut.cpp) `do_proposal_dialog` |
| A guarded resource without a message of its own starts the fight without asking. A guarded artifact asks first. | [events.cpp](../../src/Game/events.cpp) `DoCustomResource` |
| When you cannot attack from the side you point at, the game should take the nearest side you can. It can take one further round. | [command.cpp](../../src/Game/command.cpp) `SetCombatDirections` |
| Computer players never use the fifth miscellaneous slot when they rearrange artifacts. | [ai_player.cpp](../../src/Game/ai_player.cpp) `remove_negative_artifacts` |
| When an artifact could replace one of several, the computer takes the price of the last one, not of the cheapest. | [ai_player.cpp](../../src/Game/ai_player.cpp) `AI_get_equip_value` |
| The computer judges Disease by the chance to resist Weakness. | [ai_tactical.cpp](../../src/Game/ai_tactical.cpp) `get_disease_value` |
| The computer sees no value in the luck and morale of a Rally Flag. | [philai.cpp](../../src/Game/philai.cpp) `ValueOfRallyFlag` |
| Random maps for Restoration of Erathia have no Fortress guards. The generator meant to leave out Conflux. | [rmg.cpp](../../src/Editor/rmg.cpp) `readRmgTemplateZones` |
| In the list of custom campaigns, two quick clicks on different rows count as a double click. | [customcampaignwindow.cpp](../../src/Game/customcampaignwindow.cpp) `OnWidgetDeselect` |
| A team of three is listed as "A, & B, & C". | [kb.cpp](../../src/Game/kb.cpp) `GetTeamNames` |
| Go back from the TCP/IP screen and open it again, and your address is missing. | [multiplayerwindow.cpp](../../src/Game/multiplayerwindow.cpp) `OnTCP` |
| The turn replay remembers where a boat was in memory. A new boat can move them all, and the replay then reads freed memory. | [game.cpp](../../src/Game/game.cpp) `get_new_boat_id` |
| A full disk goes unnoticed. The game says that it saved, even when writing failed. (The HD mod changes this function.) | [game.cpp](../../src/Game/game.cpp) `SaveGame` |
| Searching for a network game asks for a password and then does not use it. (The HD mod changes this function.) | [multiplayerwindow.cpp](../../src/Game/multiplayerwindow.cpp) `OnSearch` |

## HotA changes the function, but elsewhere

HotA does change these functions, though not at the mistake as far as we can
tell, and the changelog says nothing about it. Some may be fixed.

| Mistake | Where |
|---|---|
| When a hero gains Knowledge at a new level, the window shows the picture for spell points. | [levelupwindow.cpp](../../src/Game/levelupwindow.cpp) `TLevelUpWindow` |
| A Seer's Hut that should take away more spell points than the hero has doubles them. | [seerhut.cpp](../../src/Game/seerhut.cpp) `GiveReward` |
| Quests for artifacts, creatures and resources leave out the deadline when the hero comes back. | [seerhut.cpp](../../src/Game/seerhut.cpp) `do_progress_dialog` |
| "Defeat this monster" calls the whole middle of the map central, even at the top or bottom edge. | [newgame.cpp](../../src/Game/newgame.cpp) `GetVictoryConditionText` |
| Only Gelu may carry Armageddon's Blade, but the check looks at the item being replaced. Another hero can be given the blade and then cannot swap it. | [swapmgr.cpp](../../src/Game/swapmgr.cpp) `handle_artifact_click` |
| "All Artifacts" at the altar needs something in the backpack, even if the hero wears artifacts. | [hero.cpp](../../src/Game/hero.cpp) `get_equipped_artifacts` |
| With fewer than four heroes or towns, Page Down and End in the Kingdom Overview read in front of the list. | [overview.cpp](../../src/Game/overview.cpp) `WindowHandler` |
| After you scroll the backpack and sell down to five artifacts, the Artifact Merchants sell another one than the one you click. | [tradpost.cpp](../../src/Game/tradpost.cpp) `WindowHandler` |
| A campaign bonus chosen for one region stays chosen when you click another. If that region has fewer bonuses, you get none. | [campaignbrief.cpp](../../src/Game/campaignbrief.cpp) `Select` |
| Hypnotized Familiars can be missed when spell points are channelled. | [spells.cpp](../../src/Game/spells.cpp) `CastSpell` |
| The panel beside the battle shows the damage of a Ballista without the hero's attack skill. | [combatcontrolsubwindow.cpp](../../src/Game/combatcontrolsubwindow.cpp) `Update` |
| On the two highest difficulties computer players move further, except the teal and the pink one. | [hero.cpp](../../src/Game/hero.cpp) `GetMobility` |
| The computer sees no value in a Fountain of Fortune. | [philai.cpp](../../src/Game/philai.cpp) `AI_value_of_event` |
| After a turn replay, tiles that a Cartographer opened can go dark again, and monsters can stop guarding the tiles next to them. | [event_record.cpp](../../src/Game/event_record.cpp) `replay` |
| A hero lost at sea stands on the water in the turn replay. | [hero.cpp](../../src/Game/hero.cpp) `Deallocate` |
| In messages with five or more pictures, long captions run into the pictures or buttons below. | [kb.cpp](../../src/Game/kb.cpp) `CalculateNormalDialogSize` |
| With 64 boats on the map, an outside shipyard still offers a ship. You press Buy and nothing happens. | [events.cpp](../../src/Game/events.cpp) `DoEventShipyard` |
| The cheat that shows the map leaves six tiles of the largest map hidden. | [adventuremapwindow.cpp](../../src/Game/adventuremapwindow.cpp) `CheckAdvCheatCode` |

## How sure this is

All of this comes from reading the code and comparing where HotA changes the
game. Nothing here was tried in either game.

We tested the comparison on repairs that the changelog does name. 221 of them
are in a function we could compare, and HotA changes that function in 213
cases. So a function that HotA never touches is very likely not repaired. It
is no proof: the other repairs sit somewhere else, for example in the code
that calls the function.

We used HotA 1.8.1 and version 5.8 R20 of the HD mod, while HotA itself comes
with an older one. We did not look inside HotA's own code or its map editor.
