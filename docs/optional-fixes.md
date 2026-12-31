# Optional engine fixes

[`HOMM3_FIX_BUGS`](../CMakeLists.txt) enables the fixes below together
in everything this branch builds. Its default is `OFF`.

In `nix develop` or with the [toolchains configured](../README.md#build-without-nix),
use two build directories to compare the same trigger with fixes off and on.

```sh
cmake -S . -B build/original -G Ninja
cmake -S . -B build/fixed -G Ninja -DHOMM3_FIX_BUGS=ON
cmake --build build/original
cmake --build build/fixed
```

To switch back, configure with `-DHOMM3_FIX_BUGS=OFF` and rebuild. The
earlier per-fix flags no longer select any behavior.

Use separate copies of the same save for a comparison. All peers should
use the same setting because fixes can change game state and AI decisions.

The [ERA and WoG rules](../era/README.md) have switches of their own. While
they run, the game also makes the
[repairs of ERA and its plugins](../era/engine-fixes.tsv), whatever this
setting is. The mistakes of the rules themselves have
[another list](../era/FIXES.md). Without a profile neither applies.

## Heroes and towns

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Tavern portrait | [Tavern](../src/Game/townmgr.cpp) with only the second offer left. Hover over Hire, click the empty portrait, then hover again. | The portrait can be blank and the hint uses the empty slot. | Both show the remaining recruit when hiring is available. Clicking the empty slot keeps the selection. |
| Tavern rumours | In [SetCannedRumour](../src/Game/game.cpp), mark rows 0 and 1 used and roll 1. Also try a fresh table and roll 256. | Marks row 2 but shows row 1. A roll of 256 shows row 255, where the original reads past the table. While the ERA rules run, the marked row is shown. | Shows the marked row, 2 or 255 respectively, with one draw. |
| Dwelling icons | Open [Kingdom Overview](../src/Game/overview.cpp) while owning a Golem Factory or Elemental Conflux. | Opening the window overwrites the dwelling class and uses a single-creature icon. | Keeps the four-creature class and shows its own icon. |
| Unowned prisons | [Load a map](../src/Game/mapcell.cpp) containing a prison with a fixed hero and owner −1. | Reads the four bytes before `startingHero` and overwrites them if they encode −1. | Leaves the player array and preceding bytes untouched. The prisoner stays reserved. |
| Hero widgets | Open the [hero screen](../src/Game/hero.cpp) and inspect the first widget access. | Calls `back()` on an empty vector. | Initializes the unused pointer to null. |
| Town screen | Click Split for a stack in a [town](../src/Game/townmgr.cpp), then click another town. | Reads the stack through a null pointer and crashes. | Cancels the split. |
| Town cheat | Enter the cheat for complete towns, then [load a game](../src/Game/game.cpp) or start another scenario and open a town. | The cheat is still on. The town gets every building, and the game does not count as cheated. | Loading or starting a game turns the cheat off. |
| New day | Start a turn on any day but the first of a week. The [day panel](../src/Game/bottomviewsubwindow.cpp) comes up. | Its sound is started twice, because selecting the first hero or town builds the panel again. The two copies play over each other, and a slow screen can pull them apart. | The sound is started once. Clicking through the panels still plays it. |
| Artifact Merchants | Put one artifact into the third backpack slot and leave the first two empty. Open the [Artifact Merchants](../src/Game/tradpost.cpp) and point at it. | Looks up the wrong slot and crashes, or names and sells another artifact. | Closes the gaps in the backpack when the window opens. The order stays. |
| Forbidden artifacts | Start a map that forbids every artifact a random draw can give ([GetRandomArtifactId](../src/Game/game.cpp)). | Never stops searching. | Draws from the forbidden artifacts. |

## Armies and AI

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Disguise | [Quick view](../src/Game/quickherowindow.cpp) a hero under Basic Disguise with a gap between stacks. | Compares the empty slot's creature at index −1. | Chooses the strongest occupied stack by AI value. |
| Hill Fort | Visit a [Hill Fort](../src/Game/hillfortwindow.cpp) with empty slots and an upgradeable stack. Use Upgrade All. | Can consult uninitialized upgrade states. | Marks empty slots unavailable. |
| Hero recruitment | [AI hiring](../src/Game/ai_player.cpp) when only the first offer remains and the AI meets the hiring limits. | A stale second score can skip the first hero. | Evaluates the first hero for hire. |
| Reserve ranking | Inspect [calculate_reserve](../src/Game/ai_player.cpp) with one Castle offering 1 Pikeman, 1 Archer and 4 Archangels. | The Archangels score −30,432 and the AI reserves 160 gold. | Their score is 35,104 and the AI reserves 20,100 gold. |
| Single-stack reserve | Repeat with just 1 Pikeman. | Unsigned subtraction skips the town, reserving zero. | Reserves 60 gold. An empty town still contributes zero. |
| Large stacks | Let a computer hero [take over or put in order](../src/Game/ai_player.cpp) a stack of more than 32,767 troops. | Counts in 16 bits. The stack is worth less than nothing, or its troops become a negative number. Of more than 65,535 the hero keeps the remainder, and the rest is gone. | Counts and values keep their full size. |
| Splitting shooters | The [AI splits its shooters](../src/Game/ai_player.cpp) against a stack worth a multiple of 65,536 when taken five times. | Cuts the value to 16 bits and divides by zero. | Uses the whole value, so the AI also splits differently against strong enemies. |

## Battles

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Removed obstacles | [Remove](../src/Game/cmbtmgr.cpp) a Force Field or Fire Wall with a spell and cast a new one on the same hexes. | The old one still counts down. When its time is up, the new one lets everyone through. | Stops the countdown when the obstacle goes. |
| Pit Lords | Let a side have 20 stacks, none of them a dead summoned one, and [raise Demons](../src/Game/spells.cpp). | Crashes. | Refuses, as with a corpse that cannot be raised. |
| Faerie Dragons without a hero | Press F with a Faerie Dragon in a garrison without a hero ([InitiateSpell](../src/Game/spells.cpp)). | Asks a hero who is not there and crashes. | Checks the targets as without any magic skill, like the rest of the spell. |
| Faerie Dragon sound | Let a Faerie Dragon [cast its spell](../src/Game/army.cpp). | Never loads the sound that belongs to it. | Plays it. |
| First Aid Tent | Point at an enemy beside a [First Aid Tent](../src/Game/command.cpp) under your control. | Offers a strike the tent has no pictures for. | Offers nothing. |
| Defending twice | Raise a stack that defended last round and died before its turn, while others still wait ([Defend](../src/Game/command.cpp)). | Defend does nothing, and the computer orders it forever. | Ends the old defence first. |
| Huge stacks | Let a stack with more than 2,147,483,647 [hit points](../src/Game/army.cpp) fight, such as 2,200,000 Azure Dragons. | The total turns negative. The computer takes the stack for dead, Vampire Lords who bite it are hurt instead of healed, and [raising](../src/Game/spells.cpp) its fallen leaves a negative number of troops. | The total stops at 1,073,741,823. Raising the fallen counts exactly. |
| Expert Cure | Cast [Cure](../src/Game/spells.cpp) at Expert level while the enemy controls one of your stacks with Hypnotize. | Skips the stack. Basic and Advanced Cure free the stack they are cast on. | Cures the stack and gives it back to you. |
| Ending Hypnotize | The [AI rates](../src/Game/ai_tactical.cpp) Dispel, Cure or Anti-Magic on a hypnotized stack beside Unicorns. | The neighbours keep a pointer to a temporary copy. | Unlinks the copy. |

## Names and movies

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Creature names | Pass the table count to [GetArmyName](../include/Game/creaturetype.h) in a release build. | Treats the one-past-end ID as a creature. | Returns an empty string. Applies to the game and both editors. |
| Glyph widths | Wrap text containing byte `0xee` from MEDFONT.FNT with [DrawBoundedString](../src/ResourceManager/font.cpp). | For a negative bearing the adjustment can use a negative glyph index. | Looks up the same unsigned byte for the check and the adjustment. |
| Measuring lines | Pass text with a newline to [LineWidth](../src/ResourceManager/font.cpp). | Never returns. | Skips the newline and returns the width of the other characters. |
| Team lists | [Show a team](../src/Game/kb.cpp) of three surviving players. | Lists `A, & B, & C`. | Lists `A, B, & C`. One- and two-person teams keep their wording. |
| Monster locations | Read a [defeat-monster objective](../src/Game/newgame.cpp) with the target near the top or bottom center of the map. | Always describes the middle column as central. | Uses the target's row to distinguish north, center and south. |
| Grail rumours | Get a [Grail location rumour](../src/Game/game.cpp) for the northeast corner. | Uses the column twice, so it says southeast. | Uses both coordinates and says northeast. The roll sequence is unchanged. |

## Multiplayer

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Save comparison | Compare equal eight-byte buffers in [CountSameBytes](../src/Game/diff.cpp). Also try one shorter buffer. | Reads one byte beyond the shorter buffer or both equal buffers. | Stops at the first end, keeping the run length and diff format. |
| Player 1's gold | Fight a network battle involving the first player and let the peer send back the result ([ReceiveHeroTownData](../src/Game/events.cpp)). | The first player's gold from the message is ignored, so the machines can disagree on it. | Takes the gold for every player. The message is unchanged. |
| Adventure control | In a network game let every human but one be defeated, with a computer player's turn just before that human's ([ComputeAdvNetControl](../src/Game/advmgr.cpp)). | The search skips the player after the current one and finds nobody. | Finds that human. Every other position gives the same answer as before. |
| Player names | Supply a 21-character [registry name](../src/Game/misc.cpp). | Accepts registry reads up to 31 bytes. | Ends the name after at most 20 characters. The registry write and player fields remain 21 bytes. |
| Chat lines | [Send a chat line](../src/Game/remote.cpp) with at least 127 characters. | The last byte may remain uninitialized. | Terminates each line and includes separators and the final NUL in the display allocation. |
| Popup messages | [Poll a popup](../src/Game/remote.cpp) with a pending abort message and no status pointer. | Attempts to write the flag through a null pointer. | Keeps the message pending and returns without writing a flag. |
| Trade messages | Receive a message that the [trade window](../src/Game/swapmgr.cpp) does not know. | Frees it twice. | Frees it once. |
| Turn replay | Watch a turn in which a hero dies and another hero of the same player then picks something up ([replay](../src/Game/event_record.cpp)). | Can put the dead hero back on the map without an owner. | Forgets the dead hero as the current one. |

The network preference has room for a full read and its terminator in
memory in both builds. That buffer is never written as a whole to a save
or sent to a peer.

## Archive loading

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Archive cleanup | [Open resources](../src/ResourceManager/resourcemanager.cpp) in a disposable install missing the last LOD in its profile. | Keeps previously opened archives open until normal cleanup. | Closes the earlier archives in reverse order. Both paths return the same error to the caller. |

## Campaigns and random maps

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Missing campaign file | [Restart a scenario](../src/Game/kb.cpp), or win one, after its campaign file was removed. | Crashes. | A restart shows an error and returns to the main menu. A win skips the epilogue. |
| Rivers | Generate a map where a river [reaches neither a lake nor the sea](../src/Editor/rmg.cpp). | Can follow a tile it never reached off the map and crash. | Leaves the river out. |
| River mouths | Generate a map with [water at its east edge](../src/Editor/rmg.cpp). | Looks one tile past the edge, at the start of the next row. | Stops at the edge. |
| Starting zones | Choose a number of players for which a template has [too few starting zones with an owner](../src/Editor/rmg.cpp), such as 2SM2i(2) with four. | Counts zones without an owner too. A player can get no town, or the first template is used. | Counts each owner once and picks another template. |
| Roads | Generate a map without any place for a [road](../src/Editor/rmg.cpp) to go. | Reads targets from an empty list. | Draws no roads. |

## Saved games

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Gzip checksum | Start Arrogance and save with empty black market and university lists. Check the [gzip trailer](formats/saves.md#gzip-checksum) with `gzip -t`, then reload in the original game. | A null element buffer restarts the running checksum after the count. | The [game](../src/Game/game.cpp) writes only the count of an empty list. Counts and record layouts stay the same. A game saved with the ERA rules always has the whole checksum. |
| Delete with nothing selected | On the [save screen](../src/Game/singleselectionwindow.cpp), with a saved game in the list, type a name that belongs to none and press Ctrl+Delete. | Asks to delete a file with an empty or garbled name. Yes crashes. | Does nothing. A selected game is deleted as before. |

## Editors

These are in the [map editor and the campaign editor](editors.md).

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Obstacles | Save a map, paint an area with the obstacle tool and [fill it](../src/Editor/MapDoc.cpp). | The map does not count as changed, and closing it asks nothing. | The map counts as changed. |
| Lord Haart | Open the [heroes' page](../src/Editor/MapSpecsAvailableHeroesPage.cpp) in the specifications of an expansion map and press OK. | Heroes who are not listed become available, such as Lord Haart, the Knight of the first game. | They stay as they were. |
| Deleted underground | In a map where a player has everything underground, look at the players' page in the specifications, then [remove the underground](../src/Editor/MapSpecsSheet.cpp) there and press OK. | The player stays without a town or a hero. | Deletes the underground after the pages have stored their settings, so the player goes with it. |
| Computer box | Choose a behavior for a player and [click the gray Computer box](../src/Editor/MapSpecsPlayerSpecsPage.cpp). | Sets the behavior to random. | Keeps it. |
| New rumor | [Add the first rumor](../src/Editor/MapSpecsRumorsPage.cpp). | It is selected, but Edit and Remove stay gray. | Both work at once. |
| Cancelled specifications | Change a hero's properties in the [specifications](../src/Editor/MapViewProperties.cpp), then press Cancel there. | The unchanged map counts as changed. | Nothing happens to the map. |
| Town and hero owners | Give a random town with linked dwellings, or a hero whom a quest wants defeated, [another owner](../src/Editor/GameMap.cpp). | The dwellings lose their link and the quest is cleared. | Both stay. |
| Old owner | Give a main town another owner, [choose the old one again](../src/Editor/TownPropsGeneralPage.cpp), change the name and press OK. | The player has no main town any more. | The player keeps the main town, settings and team. |
| Quantity 0 | Type a message for a [monster](../src/Editor/MonsterPropsGeneralPage.cpp) or a [resource](../src/Editor/ResourcePropsGeneralPage.cpp), enter the quantity 0 and go to another field. | The message is gone, and so is a new disposition or check. | Only the quantity changes. |
| Hero's experience | [Pick another hero](../src/Editor/HeroPropsGeneralPage.cpp) and clear Customize for the experience. | Shows the first hero's experience. | Shows that of the hero picked. |
| Blank entries | Open a hero with a [blank custom name](../src/Editor/HeroPropsGeneralPage.cpp) or an [empty custom army](../src/Editor/HeroPropsCreaturesPage.cpp), a [hero whom no player may hire](../src/Editor/HeroPrototypePropsGeneralPage.cpp) or a [quest with a blank text](../src/Editor/QuestLocationPropsDlg.cpp). Only other programs make such maps. | OK accepts them, and for a hero it stays enabled afterwards whatever is entered. | OK is off until there is an entry, as for the name of a town. |
| Generated hero's bonus | Give a scenario a starting bonus for the generated hero, then [read its map again](../src/CampaignEditor/Campaign.cpp) with Refresh. | Drops the bonus. | Keeps it as long as the map generates a hero for that player. |
| Recovered map | Start the map editor after a crash, let it [recover the autosaved map](../src/Editor/MapDoc.cpp) and close it. | The map does not count as changed. The editor asks nothing and deletes the autosave file, the only one that has the map. | The map counts as changed. |
| Cancel | Open another file while the [map](../src/Editor/MapEditor.cpp) or [campaign](../src/CampaignEditor/CampaignEditor.cpp) has changes, and press Cancel at the question whether to save them. | Asks again. Any answer but a second Cancel opens a new map or campaign, and Cancel takes the chosen file off the list of recent files. | Everything stays as it is. |
| Files that do not open | Open a file that is gone, or that is no map or campaign. | Opens a new map or campaign. A file that is gone stays in the list of recent files. | The open one stays. A file that is gone leaves the list. |

## Always fixed here

The compilers of the other platforms give the original code of these
another result, or it reads outside of an array, so every build of this
branch has the fix. The original's mistakes in drawing are always corrected
too and have [a table of their own](porting.md#corrected-drawing).

| Fix | Trigger | Original | Here |
| --- | --- | --- | --- |
| Necromancy | [AI Necromancy](../src/Game/ai_combat.cpp) after defeating a single stack. | Reads six empty slots at creature index −1. | Uses the defeated stack alone, retaining the usual minimum and cap. |
| Angelic Alliance | Let a computer hero with the Angelic Alliance [weigh up a neutral stack](../src/Game/ai_player.cpp). | Asks for town −1 and crashes. | Leaves neutral creatures out of the alliance. While the ERA rules run they count as troops of the Castle, as in WoG. |
| Hill Fort levels | Visit a [Hill Fort](../src/Game/hillfortwindow.cpp) with empty slots. | Reads the traits of creature −1 for them. | Skips the lookup for empty slots. |
| Inactive players | [Save a map](../src/Editor/GameMap.cpp) with fewer than eight players in the map editor. | Saves unset memory as the town flags of the others. | Saves 0. |
| Blank texts | Import a text file into the map editor in which [a name](../src/Editor/StringUtil.cpp) has only letters above 127, such as an e with a circumflex. | Looks them up in front of the runtime's character table, may take the name for blank and then refuses the file. | Only white space is blank. |
| Video loops | Give [either video decoder](../include/Game/smackmgr.h) an empty stem stored separately from the table's empty literal. | Treats the different address as a loop name. | Checks the first character. The 141 built-in descriptors keep the same behavior. |
| Briefing without a choice | Open the [briefing](../src/Game/customcampaign.cpp) of a custom campaign scenario that starts with a choice of heroes. | Reads the player in front of the list for the flags, whatever is there. | Shows the flags of the first choice's player. |
| Random map seeds | [Generate a random map](../src/Editor/rmg.cpp) with water or an underground twice from one seed. | Never sets the first border guard's color, nor the towns allowed in the water it adds. Leftover memory changes the map. | The first border guard has the first color and the added water allows no town. One seed gives one map. |
| A town's garrison | In the map editor, [edit a town's visiting hero](../src/Editor/TownPropsGarrisonPage.cpp), then open the garrison page for the first time. | Reads the garrison from freed memory. | Reads that of the map as it was. |
| Deleted underground | In the map editor, give a map a main town or a victory or loss condition underground, then [delete the underground](../src/Editor/MapSpecsSheet.cpp) with the same OK. Save the map. | Reads the freed town and crashes or does not save. | The main town and the conditions go with the underground. |
| Restored underground | In the map editor, [undo](../src/Editor/MapView.cpp) the deletion of the underground, then look at it or paint obstacles there. | The view stays empty, and painting crashes the editor. | Shows the underground and paints as before. |
| Biographies | [Trade](../src/Game/events.cpp) with a player whose hero has a biography from the map. | Sends an address in the sender's memory, which can crash the receiver. | Sends an empty biography. The receiver keeps its own copy. The size of the message is unchanged. |
| Campaign filenames | Open a [campaign briefing](../src/Game/campaignbrief.cpp) or [restart a campaign map](../src/Game/kb.cpp). | Takes the filename from a temporary string that expires before the header read. | Keeps the string alive through the read. |
| LOD arrays | Call the unused [LODFile::pack](../src/ResourceManager/lodfile.cpp) on an open archive in a scratch directory. | Frees two arrays with scalar delete. | Frees both arrays with `delete[]`. The shipped programs never call the packer. |

For invalid reads, inspect the index in a debugger or use a bounds
checker. An out-of-range access can appear to work. A crash is unnecessary
to confirm the difference.
