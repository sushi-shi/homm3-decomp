# What a player can notice

Moving a mechanic to the rule interface must not change the game. Where
it did, the difference is listed here with the commit that brought it,
so that it can be judged and, if unwanted, undone.

| Mechanic | Difference | Why | Commit |
| --- | --- | --- | --- |
| Gifts and loans in a town | With both on, the gift list ends with a row "Loans and credit". Before, one list held both. | The two menus now belong to two rules. | ad134938e4 |
| Pass garrisons | The question about the passes is a plain list. "A few passes" is no longer marked at first. | The list dialog has no preselected row. | see `git log -- era/rules/economy` |
| Pass garrisons | The defenders of a pass cast before the effects of the ground in a round, not after them. | Both now run on the round hook, in the order of their priorities. | see `git log -- era/rules/economy` |
| Town investments | A computer town's free income investment may pay from the day it is made. Not measured. | `DayStarted` runs after the day's production. | ad134938e4 |
| Metamorphs | A Metamorph takes its new shape right after the blow, before the effects that other features still apply after a blow in C++. | The rule runs on `Attacked`. | bd56fc597b |
| Catapults among the troops | Every Catapult in the open shoots, scores critical hits and sets fire. Before, only the first one of a hero did. | The rules look at the creature, not at one marked stack. | 6e21bbe60c, `git log -- era/rules/battle/machine_combat.luau` |
| Marksman's bolt | The battle log names the stack in front before the one behind it. | The second hit is a command after the first. | fa3c218e91 |
| Enhanced Devils | The creature window shows their reach as speed during their own turn. | The reach is a change of the speed. | 4222e97569 |
| Machines of a wild leader | They come after the other stacks of the army, which can decide between stacks of equal speed. | A rule summons them when the armies stand on the field. | see `git log -- era/rules/battle/machine_combat.luau` |
| Machine workshop | A right click on the machine in the question for an upgrade shows its ordinary description. The next level is in the question itself. | Dialogs take captions but no descriptions for pictures. | see `git log -- era/rules/battle/machine_shop.luau` |
| Machine workshop | With upgrades but without counted machines, a computer hero in a town may improve machines a second time on the same day, within the daily limit, if gold came in since the morning. | The hero's stay in a town is now a visit for every rule. | see `git log -- era/rules/battle/machine_shop.luau` |
| Saved games | Games saved by earlier builds of this branch lose the state of moved mechanics. | State moved from the save enum to named fields without a conversion. | every move |
| Arcane Tower | A list with more than eleven trades continues behind "More...". Before, it had "Next page" and "Previous page". | Every list of a rule is the same dialog now. | see `git log -- era/rules/adventure/arcane_tower.luau` |
| WoGification | The mouse pointer no longer turns into an hourglass while the map is converted. | The rules have no command for the pointer. The conversion takes no time that a person could notice. | see `git log -- era/rules/world` |
| Neutral towns | The question which factions neutral towns may have starts with all of them marked, once. | The remembered answer moved to the numbers that rules keep in the profile. | see `git log -- era/rules/world` |
| Aid for computer players, troop training | A game saved before the move loses the aid and the training that were chosen for it. | State moved to named fields. | see `git log -- era/rules/world` |
| Help among computer allies | In a network game where the next player sits at another computer, the help comes with the next turn of this computer. | The help comes when the next turn starts, and that hook runs only where the turn is played. | see `git log -- era/rules/world` |
| Limit on raised Skeletons | Skeletons that an enemy Commander lured away for a battle count among those from before it. Before, they counted as raised when they came back. | `HeroFought` tells the army from before the lure. | see `git log -- era/rules/scenario/battle_options.luau` |
| April shuffle | Whether a Sacrifice returns a single hit point is drawn when the spell is aimed, not when it works. | A hook for a number cannot draw. | see `git log -- era/rules/scenario/creature_variants.luau` |
| Guards of a Santa Gremlin | Their health and shots are cut before the first round, not at its end. | `BattleStarted` comes before the round's own effects. | see `git log -- era/rules/scenario/battle_options.luau` |
| First Aid Tents | A tent casts no Cure on a target that resists it. Before, the picture of the spell could still play. | `stack:cast` refuses such a target. | see `git log -- era/rules/scenario/battle_options.luau` |
| Menu for quick combat | A player who wants to be asked is asked after the troops that a Commander bribes, not before. | `Engaging` joins two moments. | see `git log -- era/rules/scenario/combat_defaults.luau` |
| Bounties | A right click on the captive's portrait explains it. Before, it showed the hero. The hints of the buttons come with a right click too, not in a line below the window. | Windows of a rule have a text for a right click and no line of hints. | see `git log -- era/rules/adventure/outlaw_bands.luau` |
| Bounties | A person who beats an outlaw during another player's turn gets the ordinary dialog for the reward, not the sheet of paper. | Windows of a rule are for the player whose turn it is. | see `git log -- era/rules/adventure/outlaw_bands.luau` |
| Bounties | The reward comes after everything else a battle brings, such as a ransom for Assassins. | `HeroBeaten` runs last. | see `git log -- era/rules/adventure/outlaw_bands.luau` |
| Mortal Heroes | If the next map of a campaign forbids a successor's specialty, a restart of that map can draw another replacement than the first time. | The draws travel with the hero's career, which a new map does not write back. | see `git log -- era/rules/adventure/reborn_specialties.luau` |
| Living Skull | With a full backpack the skull says "Your pack is full." Before, the game's own line about a full backpack appeared. | The message belongs to the rule now. | see `git log -- era/rules/adventure/living_skull.luau` |
| Market of Time | WoGification picks the markets in a pass of its own, so the same random start gives another map than before. The odds are the same. | The rule runs on the finished map, not between the other rules that scan it. | see `git log -- era/rules/adventure/market_of_time.luau` |
| Advanced Classes, introductions | They appear on the map on the first day, not before the map is drawn, and once more for a player who has read them. | They run on `TurnStarted`, and the mark that they were read moved to another file of the profile. | 901385b6f9 |
| Balanced Army with Mortal Heroes | A hero who fled and is then replaced gets a new army. Not tried. | The mark of one who fled belongs to the hero, and the successor is another one. | 5befef37ce |
| Advanced Classes, scouts | The find of a scout comes after the finds of other features at the same step. | Both run on `Stepping`, in the order of their priorities. | see `git log -- era/rules/heroes/class_scouting.luau` |
| Mana Seal | Its message comes after the messages of troops that join for the battle. | `ArmiesMeet` comes when both armies are complete. | see `git log -- era/rules/heroes/mana_seal.luau` |
| Disarm | The light on the disarmed stacks and the line in the log come after the tactics phase. | They run on `BattleStarted`. | see `git log -- era/rules/heroes/disarm.luau` |
| Specialization in battle | Extra mana, wings and opening spells come after the tactics phase. The free signature spell is drawn before other effects of the same turn. | They run on `BattleStarted` and `StackTurn`. | see `git log -- era/rules/heroes/signature_spells.luau` |
| Nobility | The message of an Adventurer who conquers a town comes before the flag changes. | `TownCaptured` comes before the town changes hands. | see `git log -- era/rules/heroes/nobility.luau` |
| Nobility | A click in a town that another feature takes, such as a demolition, does not bring the offer of recruits. The next click does. | The offer runs on `Clicked`, which such a click does not reach. | see `git log -- era/rules/heroes/nobility.luau` |
| Freelancers' Guild | The enemy heroes in sight stand in one list. Before, a page held ten of them. | Every list of a rule is the same dialog now. | see `git log -- era/rules/adventure/guild_contracts.luau` |
| Freelancers' Guild | A company without a battle cry says nothing to its prey. Before, an empty message appeared. | The rule shows a message only if there is one. | see `git log -- era/rules/adventure/guild_contracts.luau` |
| Special weeks | More of the week's bands and piles appear than in earlier builds of this branch, as many as in the original. | Since the weeks moved, `Square.place` refused a square if only the picture of a band covered a tree or a building. | see `git log -- src/Game/era_world_contents.cpp` |
| Guards of skeletons | The skeletons rise as the guard's turn begins, not when it gets its order. | The rule runs on `StackTurn`. | see `git log -- era/rules/adventure/grave_treasure.luau` |
| Guards of skeletons | The guard's numbers are set after the bonus for its rank, so a bonus that is a percentage counts from the ordinary Skeleton Warrior. | `BattleSetup` comes when the ranks have been added. | see `git log -- era/rules/adventure/grave_treasure.luau` |
