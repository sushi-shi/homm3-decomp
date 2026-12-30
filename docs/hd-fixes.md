# HD fixes

The HD branch corrects the bugs below. Unlike the
[optional fixes](optional-fixes.md) they do not depend on
`HOMM3_FIX_BUGS`. Where an optional fix covers part of the same bug,
the table says which part stays optional.

A fix is in every build unless its row says **HD only**: those need the
`_HD3_Data` folder beside the executable, and without it the game does
what the original column says, short of writing outside its own data.

The rule behind the mark: a fix that only stops the game from reading or
writing outside its data, using a missing object or deleting something
twice is in every build. A fix the player can see, or that changes the
game's state, its random draws or its saves, needs the folder.
The editors never have the folder, so they keep the original of every
**HD only** row.

Several fixes change game state or the computer's decisions. All
players of a network game, and anyone comparing saves, should use the
same build and, for the **HD only** rows, should all have the folder or
all lack it.

## Combat

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Unknown creatures | A computer hero [weighs an attack](../src/Game/ai_combat.cpp) on an army holding a creature id past the Arrow Tower, from a map made for another edition or damaged data. | Simulates the battle with creature tables read past their end. | Values the attack at −2,000,000,000, so the computer never makes it. Empty slots are ignored. |
| Water background | A battle on water that is not between two boats, not on a ship deck and not on the coast, for example a hero on water without the boat flag. See [GetBackgroundName](../src/Game/cmbtmgr.cpp). | Asks for a background picture with no name. | Shows the ship deck, `CmBkDeck.pcx`. |
| Pit Lord resurrection | A Pit Lord's side has a stack in all 20 places and a friendly corpse lies on an empty hex. See [find_demonic_resurrection_target](../src/Game/spells.cpp). | Removes the corpse, fails to add the Demons and uses the missing stack. | Offers no target. The ability can be used again once a place is free. **HD only**; without the folder a side with no place for the Demons raises none, and the place of a dead summoned stack still counts as free. |
| Computer Clone | A computer side with 20 stacks [considers Clone](../src/Game/ai_tactical.cpp). | Values and casts the spell although the copy has no place. A human player is refused. | Values Clone at zero for a full side, as the human player's spell book refuses it. **HD only**; without the folder the spell fails when the copy has no place. |
| Faerie Dragons without a hero | Press F, or the Cast button, with a Faerie Dragon in an army without a hero, such as a garrison's. See [InitiateSpell](../src/Game/spells.cpp). | Asks the missing hero for the magic skill and crashes. | Takes the skill as advanced, as the HD edition does; the optional fix of the same name takes it as none. The dragon's spells are the same either way. |
| Mouse hex after a quick battle | Fight any battle with quick combat (or finish one with Q) while "Show Combat Mouse Hex" is on. See [combatManager::Open](../src/Game/cmbtmgr.cpp). | Switches the option off for good and saves it so; later battles lose the shaded hex under the pointer. | The battle leaves the option alone. **HD only.** |
| T on an arrow tower | Defend a castle with a hero who has Artillery and press T while a tower is to shoot. See [combatManager::ViewArmy](../src/Game/cmbtmgr.cpp). | Looks the tower's hex up past the battlefield's cells and opens a creature window for it: a crash. | Shows the towers' report, as a right click on the keep does. |

## Adventure map

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Hero without a boat | A hero marked as sailing whose boat is missing from the boat list, from an inconsistent save or replay. Draw the map, view the world, move or dismiss the hero. See [get_boat](../src/Game/hero.cpp). | Draws, moves and frees through the missing boat. | Draws the hero on foot, lands without leaving a boat behind and frees nothing. |
| Positions off the map | A hero or boat whose position, or saved covered cell, lies off the map, for example (−1, −1, −1), is placed on or lifted from the map. See [obscure_cell and restore_cell](../src/Game/hero.cpp). | Writes outside the map cells. | Placing does nothing; lifting only marks the object as off the map. **HD only**; without the folder the object counts as placed, and nothing is written outside the map cells. |
| Shipyards after loading | [setup_shipyards](../src/Game/game.cpp) meets a hero cell whose hero saved a covered cell off the map. | Writes outside the map cells and saves the hero's own cell as the covered one. | Lifts the hero from the cell it covers there, so the shipyard scan and the hero's covered record stay correct. **HD only.** |
| Whirlpools on the edge | Start a map with a whirlpool hanging over the map edge. See [RandomizeEvents](../src/Game/game.cpp). | Reads the shared id from a cell outside the map. | Reads it from a cell moved back onto the map: first the anchor, then the shared tile. In-map whirlpools are unchanged. **HD only** while the cell the sum gives is another one of the map, such as the far side of the next row; without the folder only a cell past the map's data is moved. |
| Dig button | Press Dig in the adventure options with no hero selected. See [the options commands](../src/Game/advmgr.cpp). | Digs with the missing hero. | Does nothing, as the D key already did. |
| First hero on opening | The adventure map opens for a player whose hero list is empty but whose first slot still names a hero. See [advManager::Open](../src/Game/advmgr.cpp). | Selects that hero. | Selects a hero only from the list. **HD only.** |
| Day change in a network game | A network game ends during the day change, for example on the time limit. See [NextPlayer](../src/Game/game.cpp). | Leaves player 8 current, past the end of the player table. | Makes the local player current. |
| Other players' hero lists | In a network game another player recruits a hero, frees a prisoner or moves a visiting hero into a garrison. See [OnRecruitHero and OnHideHero](../src/Game/cursor.cpp). | Updates only the map; this machine's copy of that player's hero list, and of the town's garrison hero, stays stale until the next full game transfer. | Adds the hero to, or removes it from, that player's list and updates the player's selected hero; the town's garrison hero follows too. All peers need the same build. **HD only.** |
| Set-up records | Start a new map or campaign scenario and replay or save on the first turn. See [start_map](../src/Game/game.cpp). | Keeps the events recorded while the map was set up (random objects, events, starting heroes). | Drops them before play starts. **HD only.** |

## Computer players

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Angelic Alliance and neutral creatures | A computer hero carrying the Angelic Alliance weighs an army holding neutral creatures. See [normalizeAlignment](../src/Game/ai_player.cpp). | Indexes the alliance's towns with alignment −1; the check throws and the game ends. | Neutral creatures count as not allied. |
| Stack split by zero | A computer hero arranges its army before a battle against an army worth nothing after the heroes' ratio. See [split_army](../src/Game/ai_player.cpp). | Divides by zero. | Splits the stack as far as the slots allow. |

## Turn replay

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Records without a player | Replay the opponents' turns after a network day change that produced records, for example a player removed for holding no town for seven days. See [has_valid_player](../include/Game/event_record.h). | Undoes and replays records of player 8 and indexes the player table past its end. | Leaves those records out of both passes. |
| Player with nothing | Replay while the current player has neither heroes nor towns. See [play_recorded_events](../src/Game/event_record.cpp). | Selects the town of the empty list afterwards. | Selects nothing. **HD only.** |
| Erased objects | Replay a turn in which an object was removed. See [type_record_erase::replay](../src/Game/event_record.cpp). | Lifts the current hero through `MobilizeCurrHero`, which centres the view on that hero and, without one, selects the replayed player's next hero or town. | Lifts the selected hero off its cell around the erase and puts it back, changing neither the view nor the selection. **HD only.** |
| Garrison deaths | Replay the death of a hero who stood in a town's garrison. See [type_record_hide_hero::replay](../src/Game/event_record.cpp). | Writes the cell the hero last covered back over the town entrance. | Only marks the hero as off the map. **HD only.** |
| Objects put back | Undo the removal of an object that overlaps a neighbour missing from part of its area. See [StampObject](../src/Game/mapcell.cpp). | Searches past the end of a cell's object list. | Places the object below that neighbour. |

## Heroes

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Hero screen without a hero | Call [HeroView](../src/Game/hero.cpp) with no hero. | Opens the hero screen on the missing hero. | Returns at once; nothing is dismissed. |
| Hero widgets | Open the [hero screen](../src/Game/hero.cpp). | Calls `back()` on the empty widget vector. Formerly the optional fix of the same name. | Sets the unused pointer to null. |
| Backpack gaps | [Add an artifact](../src/Game/hero.cpp) to a backpack with a gap and an artifact in the last place, from damaged data. | Shifts from the last artifact and writes past the backpack. | Closes the gaps first and inserts at the chosen place, or at the end for a place past the last artifact. A packed backpack is unchanged. **HD only**; without the folder the artifact goes into the first gap and one in the last place stays there. |
| Random creatures in map heroes | Load a map whose hero has a custom army naming a random creature of a level (ids −2 to −15). See [hero::initialize](../src/Game/hero.cpp). | Keeps the negative id and reads the creature tables out of range. | Gives the creature of that level, upgraded for odd codes, of the home town of the hero's class. Codes past the seventh level leave the slot empty. Changes the starting army of such a map in every build. |
| Town bonus out of turn | Open your town during another player's turn with a hero in it, or let an allied computer player finish a bonus building (Stables, Mana Vortex, Wall of Knowledge and the like) in the town your hero visits. See [ApplySpecialBuildingEffect](../src/Game/town.cpp). | Gives the hero the bonus at once, on this machine only. | Gives nothing until the hero is in the town in its own player's turn. **HD only.** |
| Garrison hero death | A town's garrison hero dies, usually in a siege. See [hero::Deallocate](../src/Game/hero.cpp). | Mobilizes the current player's hero, moving the view to it, and hides its route. | Leaves the current hero and its route alone. **HD only.** |
| Trading with another player's hero | Right-click the equipment of a hero you cannot change in the [trade window](../src/Game/swapmgr.cpp): an allied computer hero, or the other player's hero in a network trade. | Offers to assemble or take apart that hero's combination artifacts. | Does nothing. **HD only.** |
| Army window | View a visiting or garrison hero's army through its town, for example from [Kingdom Overview](../src/Game/overview.cpp), or another player's hero's army. See [game::ViewArmy](../src/Game/game.cpp). | Trusts the caller: offers to dismiss a visiting hero's last stack, and can offer Dismiss for another player's hero. Ignores the hero's upgrade speciality and Angelic Alliance. | Treats a town's army as its hero's army. Offers Dismiss only for the local player's hero while another stack remains. **HD only.** |
| Two-line specialties | Open the [hero screen](../src/Game/hero.cpp) of a hero whose specialty has a long name, for example in a translation. | The name has one line of 90 pixels beside its picture; the rest is cut. | The label stands 2 pixels higher and the name has two lines of 86 pixels. **HD only.** |

## Towns and markets

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Split with nothing selected | In the [town screen or the garrison window](../src/Game/townmgr.cpp) (also opened by a mine or by creatures joining a full army) select a stack, hold D (Split's key), click another stack and release D. | Reads the army of the missing strip; usually a crash. | Does nothing. |
| Town list quick view | In a network game, right-click a town of the town screen's list during another player's turn. See [townManager::Main](../src/Game/townmgr.cpp). | Looks the entry up in the current player's list: shows that player's town, or builds the view on an empty entry. | Shows nothing for an empty entry. With HD+ (`<HD+> = 1`, the HD default) it reads the local player's list, so it shows the town the list displays; otherwise the current player's, as the original. |
| Market arrows | Open the [artifact sale pane](../src/Game/tradpost.cpp) with more than five backpack artifacts and press an arrow before choosing one. | Prices the artifact in slot −1. | Scrolls without pricing until an artifact is chosen. |
| Market backpack gaps | Open the [artifact sale pane](../src/Game/tradpost.cpp) for a hero whose backpack has a gap, from damaged data. | Shows and sells an empty entry, reads the traits of artifact −1 or skips an artifact. | Packs the backpack first. A packed backpack is unchanged. |
| Dwelling icons | Open [Kingdom Overview](../src/Game/overview.cpp) while owning a Golem Factory or Elemental Conflux. | Overwrites the dwelling class and shows a single-creature icon. | Keeps the class and shows the dwelling's own icon. **HD only**, or with the [optional fix](optional-fixes.md) of the same name. |
| Other players' heroes in a town | Visit a town with an allied hero, or look at a town during another player's network turn. See [IsCommandAllowed](../src/Game/townmgr.cpp). | Lets the town's owner select the other hero's stacks, open its hero screen, put it in the garrison or swap it in; stacks of another player's town can be selected outside the local turn. | Refuses all of these. All peers need the same build. **HD only.** |
| Towns changing hands | In a network game, keep a town screen or Kingdom Overview open while another player captures a town. See [town::Deallocate](../src/Game/town.cpp). | Keeps both open on stale town lists; the town list can draw a missing town's portrait. | Closes both. **HD only**; without the folder the town screen stays open and only an overview of the player who lost the town closes, which would otherwise use the missing town. In every build both lists treat entries past the end as empty. |
| Split across towns | Press Split in the town screen, then switch to another town from the town list. See [SetupTown](../src/Game/townmgr.cpp). | Keeps split mode; the next click splits from a stack of the previous town's strip, usually a crash. | Ends the split. The HD edition also dims Split. |
| Eighth growth icon | Point at or right-click the eighth growth icon of a town with the Portal of Summoning. See [townManager::Main](../src/Game/townmgr.cpp). | Shows no rollover text and no popup. | Behaves like the other seven icons. **HD only.** |
| Garrison window's lower edge | Open a [garrison or creature join window](../src/Game/townmgr.cpp). | The window ends 3 pixels before the edge of its picture. | Shows the whole edge (395 pixels high instead of 392). **HD only.** |
| Garrison hero screen | Open a hero's screen from the garrison window and close it. See [DoCommand](../src/Game/townmgr.cpp). | Redraws the whole adventure screen under the garrison window. | Redraws only the garrison window. **HD only.** |
| Shipyard without water | Open a town that has a Shipyard but no water beside it, as a map can give one, or press that Shipyard. See [update_shipyard](../src/Game/town.cpp) and [townManager::Main](../src/Game/townmgr.cpp). | Looks for the boat in the map cell 255, 255, outside the map, and can build or remove the boat by what it finds there; the Shipyard sells a boat and puts it there. | No boat is looked for, and the Shipyard says that no boat can be built. |
| Hero screen during a move | Move a hero onto creatures that join an army with no free slot (or onto a garrison, or a mine's guards), and open the hero's screen from the window that opens. See [type_garrison_base_window::WindowHandler](../src/Game/townmgr.cpp). | The hero screen takes the hero, still off the map mid-move, for a standing hero and puts it down on its cell; the rest of the move works on a map record that no longer matches: crashes and stray objects. | The current hero is set aside while the hero's screen is open, so the hero is not put down on the map. The HD edition sets it aside for every message the window handles. |

## Campaigns

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Starting hero choice | Start a campaign scenario that offers a choice of starting hero before a bonus is clicked, or one without bonuses. See [t_start_hero_options](../src/Game/customcampaign.cpp). | Reads the entry before the choice list for the player and the hero. | Uses the first choice, as the crossover list already did. |

## Scenario selection and network

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| More than 5000 files | Open the scenario, load or save list with more than 5000 matching files. See [GetHeaders](../src/Game/singleselectionwindow.cpp). | Overruns a fixed array of 5000 entries. | Lists every file. |
| Names outside the code page | Put a map, save or campaign whose long file name has characters outside the ANSI code page into Maps or Games. See [CFindFile](../src/Game/winfile.cpp). | Lists a name with question marks that cannot be opened. | Uses the file's short name, which opens. **HD only.** |
| File dates | Select a file in the scenario, load, save or saved random map list, or press the scenario name heading of the campaign save window before any campaign was saved. See [DrawBasicMapInfo](../src/Game/singleselectionwindow.cpp). | Shows dates only for saves and saved random maps, taken from the unsorted scenario list: the wrong file's date, or a read past that list (the campaign save window crashed). | Shows the selected file's own date in every list, scenarios included. A generated map not yet saved has none. **HD only**; without the folder scenarios show no date, and a row past the end of the old list shows none. |
| Empty seat | In Advanced Options of a network or hot-seat game, cycle a player into a seat, let that player leave and click the seat again. See [SetNextPlayer](../src/Game/singleselectionwindow.cpp). | Writes through the missing player. | Skips both writes. |
| Right arrows | Open Advanced Options. See [the selection window](../src/Game/singleselectionwindow.cpp). | The town, hero and bonus right arrows look pressed until clicked. | They use the same frames as the left arrows. **HD only.** |
| Starting heroes in prisons | Choose a starting hero in Advanced Options and generate a random map with prisons. See [pick_hero](../src/Editor/rmg.cpp). | The chosen hero can also sit in a prison. The draw counts downwards over the first 145 heroes (or the RoE heroes). | No chosen hero is put in a prison. The draw counts upwards over the whole table, so the same seed gives another prisoner. **HD only**; the map editor keeps the original draw. |
| Another map for the same seed | Generate a random map with water or an underground. See [create_zones](../src/Editor/rmg.cpp). | The zones the generator adds itself never get their list of allowed towns. What the memory held before decides whether a number is drawn for them, so one seed could give different maps. | The list is always filled, so one seed gives one map, in the map editor too. For some seeds this is not the map an earlier build made. |
| Generator failures | Generate a random map with a template or settings that make the generator fail. See [MakeMapGuarded](../src/Game/singleselectionwindow.cpp). | An access violation or an exception in the generator ends the game. | Says that an error occurred and goes back to the set-up window. The causes are not known; the unfinished file stays in `random_maps`, and with the HD data folder the [crash report](#crash-report) is written, the seed included. |
| Free disk space | Save on a disk with 4 GiB or more free, or where the free space cannot be read. See [get_available_disk_space](../src/Game/misc.cpp). | Multiplies in 32 bits, which wraps and can refuse the save; a failed query counts as no space. | Computes in 64 bits and caps the result; a failed query does not block saving. A full disk still refuses. **HD only.** |
| System ID | Start the game without a stored system ID on a computer up for more than eight days, or with an ID that holds a character file names cannot have. See [GenerateUniqueSystemID and ReadPrefs](../src/Game/misc.cpp). | Reads the new ID's characters from in front of the table; the files of a network transfer (`RMT<ID>RC.BIN` and the others) may be impossible to make. | The ID always comes from the table. **HD only:** in a stored ID such a character becomes `_` and spaces at the end go. |
| Messages during popups | A network message arrives while a dialog is open over the selection window. See [CheckHandleNet](../src/Game/singleselectionwindow.cpp). | Handles chat, town and hero changes and pings inside the dialog, and leaks a copy of every compressed packet it peeks at. | Leaves the messages queued until the dialog closes; the window then handles them. **HD only**; the copies are freed in every build. |
| Trade messages | During a network hero trade, receive a message the trade window does not handle. See [CSwapMgrNetMsgHandler](../src/Game/swapmgr.cpp). | Deletes the message twice, or frees a host change kept pending by a popup. | The base handler alone deletes or keeps it. |
| Popup messages | [Poll a popup](../src/Game/remote.cpp) with a pending abort message and no status pointer. | Writes the flag through a null pointer. Formerly an optional fix. | Keeps the message pending and returns without writing a flag. |
| Name edits after a network game ends | Open Advanced Options in a network game's scenario window and let the network game end (every other player leaves) while the window stays open. See [the selection window](../src/Game/singleselectionwindow.cpp). | Uses the player name edits, which only a window built for one machine has: a null pointer. | Skips the missing edits. |

## Sound and video

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Missing music stream | A music track fails to open (a missing MP3) and is asked for again; lose a scenario or play a campaign movie with no music stream. See [MusicStreamStatus](../src/Game/soundmgr.cpp), [LostGame](../src/Game/kb.cpp) and [the campaign movie](../src/Game/customcampaign.cpp). | Passes the missing stream to Miles, outside the sound lock. | Asks Miles only under the sound lock and only with a stream. A track that failed to open is not retried; the defeat screen does not wait; the movie starts its music. |
| First-run video test | Start the game for the first time with the Bink test video missing or interrupted. See [oldmain](../src/Game/kb.cpp). | Divides by the video's zero frame rate. | Prefers Bink. The HD edition always does; without the folder a video that played to its end is timed to choose between Bink and Smacker, as in the original. |
| Terrain music on the first map | Start a map. See [advManager::advManager](../src/Game/advmgr.cpp). | Leaves the last terrain unset; a leftover value equal to the first terrain keeps it silent. | Starts with no terrain, so the first terrain always starts its music. |
| Sounds that end while others load | A sound started without waiting ends on its own thread just as the game loads or releases a resource, for example the same sound again. See [Dispose](../src/ResourceManager/resourcemanager.cpp) and [launch_sample](../src/Game/soundmgr.cpp). | The thread releases the sample from the shared resource list without a lock: the game can take a sample that is being deleted, or both can change the list at once, a crash. The original had few such sounds; the HD edition plays nearly every sound this way. | The list and the reference counts have a lock. A sound whose thread cannot start is released at once, and leaving the game also waits for threads that have not begun. |
| Effects volume without a sound device | Start the game on a machine without one. See [soundManager::Open](../src/Game/soundmgr.cpp). | Sets the effects volume to 0 and saves it, so the effects stay off when there is a device again. | Keeps the volume. **HD only.** |
| Volume steps | Set the music or sound volume to each step. See [ConvertVolume](../src/Game/soundmgr.cpp). | Plays step N at N + 1 tenths: the lowest step at two tenths, the top two steps alike. | Plays step N at N tenths; the top step is full volume. **HD only.** |

## Text and graphics

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| University | Open the second page of a [University](../src/Game/university_window.cpp). | The page is in the default colours, the Learn and Cancel frames leave a gap under the buttons, and Enter does nothing. | The page takes the player's colour, the frames fit, and Enter presses Learn. **HD only.** |
| Hill Fort | Visit a [Hill Fort](../src/Game/hillfortwindow.cpp). | No drop shadow; background in the default colours. | Casts the usual shadow; background in the player's colour. **HD only.** |
| Creature popup | Right-click a monster or a stack. See [TQuickCreatureWindow](../src/Game/quickinfowindow.cpp). | The frame is in the default colours. | The frame takes the local player's colour. **HD only.** |
| Glyph widths | Wrap text containing byte `0xee` from MEDFONT.FNT, or a Cyrillic letter, with [DrawBoundedString](../src/ResourceManager/font.cpp). Applies to the editors too. | A negative bearing adjustment uses a signed, negative glyph index. Formerly an optional fix. | Looks up the same unsigned byte for the test and the adjustment. |
| Darkened rectangles | [Darken](../src/ResourceManager/bitmap16.cpp) a rectangle that starts left of or above the bitmap. | Writes before the bitmap. | Clips at all four edges. |
| Tavern rumours | [SetCannedRumour](../src/Game/game.cpp) runs when a map starts and at each new week; roll 256 there, or use a text table with fewer than 256 rows. | Reads past the table, which could crash a map while it loaded. | Shows an empty rumour. With HD's folder every roll shows the row it marks as used, so the first row is seen too and no roll is past the table; without the folder the optional fix decides which row is shown. |
| Wrapped highlighted text | A highlighted run (text in braces) wraps in a bounded text box. See [DrawBoundedString](../src/ResourceManager/font.cpp). | Starts every line unhighlighted. | Lines after the first keep the highlight the braces give them. **HD only.** |
| Missing sprites | A sprite is missing from the archives (a damaged or modded install). See [GetSprite](../src/ResourceManager/resourcemanager.cpp). | Looks the missing name up twice and returns no sprite, which most callers use at once. | Shows the usual message once and uses the fallback sprite `default.def`. |
| Missing frames | A draw asks for a sequence or frame a sprite does not have. See [CSprite](../src/ResourceManager/csprite.cpp). | Draws through whatever lies past the arrays. | Skips the draw. |
| Swapped frames | View the View Earth and View Air spell icons, the small Wight and Wraith portraits (frames 62 and 63 of `CPRSMALL.def`), or the Kingdom Overview's dwelling icons for the Orc Tower and Wolf Pen and the Hell Hole and Fire Lake (frames 19 and 39, 14 and 40 of `FlagPort.def`). See [GetSprite](../src/ResourceManager/resourcemanager.cpp). | Each pair is in the other's place in the game's files. | Puts each pair back when the file is read, unless the file is already right. **HD only.** |
| Translated general texts | Show a text whose translation in `GENRLTXT.TXT` asks for other values (`%s`, `%d`) than the game gives it. See [HDRepairTextFiles](../src/Game/hdtext.cpp). | Reads values that are not there: a crash or nonsense in the text. | Shows the line of HD's own `_HD3_Data\Common\GENRLTXT.RUS` instead. When the game's file is shorter than HD's, the one of Armageddon's Blade, the game says so and stops. **HD only.** |
| Russian creature names | Use a Russian `CRTRAITS.TXT` with two plural names for each creature. See [HDRepairTextFiles](../src/Game/hdtext.cpp). | Takes the second name for the creature's cost in wood and every later column one place off. | Drops the first plural name and uses the second. **HD only.** |
| Hero class aggression | Use an `HCTRAITS.TXT` that writes the aggression with a decimal comma, as some translations do. See [InitializeHeroClassTraits](../src/Game/herodefs.cpp). | Reads only the whole part, so 1,2 becomes 1. | Reads the comma as the decimal point. **HD only.** |

## With the HD data folder

These apply only when the `_HD3_Data` folder is beside the executable;
without it the game behaves as the original.

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Missing archives | Start the game with one of its `.lod` archives missing. See [EarlySetup](../src/Game/kb.cpp). | Refuses to start: "Files from Heroes III are missing" or a disk problem. | Starts without that archive; its files are looked for in the HD resource folders. |

### Crash report

When the game crashes it writes `HD_CRASH_LOG.TXT` beside the executable
and says so: the place of the failure and the calls that led there as
module and offset, the registers, the map, the day and the current player,
the seed of the last random map, the loaded modules and the player's
`sod.ini`. `hd_crash.dmp` beside it is a minidump for a debugger; with
`Sys.FullDump` on it holds the game's whole memory. Nothing is sent
anywhere. Build with `HOMM3_LINK_MAP` to look an offset up. See
[crashreport.cpp](../src/Game/crashreport.cpp).

## With HD+

These follow the HD+ switch (`<HD+>` in the HD settings, on in a new
installation) and are off without the HD data folder. They change game
state, the computer's decisions or random draws: every player of a
network game, and anyone comparing saves or replays, needs the same
setting.

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Remove Obstacle | Remove a Fire Wall or Force Field with the spell and fight on until its duration would have run out. See [RemoveObstacle](../src/Game/cmbtmgr.cpp) and [CastSpell](../src/Game/spells.cpp). | The countdown removes it a second time, clearing cells another obstacle may hold by then, and can crash; the dissolving animation plays at the clicked cell. | The removed obstacle no longer counts down; the animation plays at the obstacle's own cell. |
| Flyers in quick combat | Fight a quick battle in which a flying stack moves. See [army::Fly](../src/Game/fly.cpp). | The stack keeps its old hexes occupied for the rest of the battle, so the result differs from a fought battle. | The stack leaves its old hexes, as a visible flight does. |
| Shooter's attack | Open the creature window of a shooter in battle after a spell that raises only its hand-to-hand attack, such as Bloodlust. See [TViewArmyWindow](../src/Game/viewarmywindow.cpp). | Shows the better of the ranged and the hand-to-hand attack. | Shows the ranged attack. The small panel at the pointer still shows the better one. |
| Clone of a two-hex stack | Cast Clone on a two-hex stack with little or no free room round it. See [MirrorImage](../src/Game/spells.cpp). | Counts the stack's own hexes as free: the copy can stand half on top of the stack, or the stack is taken for its own copy and vanishes with the spell. | The copy stands clear of the stack; without room for it the spell fails with the game's message. |
| Flyers and enclosed enemies | Point a flying stack at an enemy in range that has no free hex round it. See [FindCombatPath](../src/Game/findpath.cpp). | Offers the attack from a hex the flyer can only pass over; it finds nowhere to land and loses its turn. | Offers the attack only when the flyer can stand beside the enemy, and finds the way when that place lies behind it. The computer's flyers follow the same rule. |
| Last survivor | Win or lose a battle in which a side's own stacks hold only creatures raised in the battle while a summoned stack or a clone still stands. See [DoVictory](../src/Game/command.cpp). | Counts the summoned stack and the clone as survivors; they vanish, and the hero's army ends empty. | Only the side's own stacks count, so one raised creature stays. |
| Artifacts after computer battles | A computer hero beats another computer hero, who does not flee. See [do_aftermath](../src/Game/ai_combat.cpp). | The winner's artifacts pass to the loser, and are lost with the loser. | The loser's artifacts pass to the winner's backpack. |
| Luck near the limit | A computer hero whose luck is +2 or +3 weighs a place that raises luck, such as a Faerie Ring. See [get_value_of_luck](../src/Game/philai.cpp). | Values the bonus as if the hero had little or no luck: a hero at +3 still makes the trip. | Values the luck the hero can really gain: nothing at +3. |
| Summon Boat beside a boat | A computer hero who can cast Summon Boat plans a route with a boat already beside the hero. See [check_summon_boat](../src/Game/search.cpp). | Leaves the spell out of the plan and counts the cost of building a ship, or finds no way over the water, although the hero then casts the spell anyway. | Counts on the spell wherever the hero can cast it. |
| Huge computer stacks | A computer army with a stack of more than 32,767 creatures is rearranged. See [AI_arrange_army](../src/Game/ai_player.cpp). | The count passes through 16 bits: 40,000 comes back as −25,536. | Still does in the default build, where the computer counts its troops in 16 bits throughout. The optional fix "Large stacks" ([optional fixes](optional-fixes.md#armies-and-ai)) keeps the whole count. |
| Map's computer behaviour | Start a map whose player settings give a computer player the warrior, builder or explorer behaviour. See [start_map](../src/Game/game.cpp). | Ignores the setting and draws the personality at random. | Uses the map's choice and makes no draw for it; a random or unknown value still draws. |
| Knowledge from the last map | Visit shrines, witch huts or keymaster tents on one map, then start another in the same session. See [SetupOrigData](../src/Game/game.cpp). | Hover texts and border guards remember the earlier map; the tents were forgotten only on a restart, the rest only when the program started. | Every map starts with no object knowledge and no tents visited. |
| Refugee Camp creature | Kill or remove a monster whose picture covers a Refugee Camp's entrance, then visit the camp. See [calc_cell_extra](../src/Game/mapcell.cpp). | The camp offers Pikemen until the next week. | The camp keeps the week's creature. |
| Huge stacks trading places | Drag a stack of more than 32,767 creatures onto another stack in the town, garrison, hero or trade window. See [armyGroup::Swap](../src/Game/armygrp.cpp). | The count passes through 16 bits and can come out negative. | Keeps the whole count. |
| Splitting a lone creature | Split a single creature into an empty slot. See [armyGroup::SplitArmy](../src/Game/armygrp.cpp). | Opens the split window, which can only move the creature. | Opens nothing. |
| Trade out of turn | In a network game open your town during another player's turn, or open your town while an ally's hero visits it, and click a trade building. See [RefusesBuilding](../src/Game/townmgr.cpp). | Trades, and with the ally's hero uses that hero's goods. | Refuses: during another player's turn the Marketplace, Artifact Merchants, Freelancer's Guild, Magic University and Skeleton Transformer, and under another player's visiting hero also the Blacksmith and the Ballista Yard. The Portal of Summoning only shows its creatures out of turn, and the recruit window takes no typed number. |
| Witch huts of old maps | Start a Restoration of Erathia map with witch huts. See [readWitchHutData](../src/Game/mapcell.cpp). | A hut teaches one of the first sixteen skills except Leadership and Necromancy. | A hut can teach every skill but Navigation, Leadership and Necromancy, as on HD+'s own random maps. |
| Computer players after a restart | Restart a scenario whose computer players start with a hero in their town. See [CreateTownHeroes](../src/Game/game.cpp). | They draw new heroes; a starting artifact still goes to the hero of the first game. | They start with the same heroes again, unless one of them was drawn for another place on the map meanwhile. |
| Scrolled backpack price | In the artifact merchant's sale pane, scroll a backpack of six or more artifacts and choose one. See [ComputeTradeRatios](../src/Game/tradpost.cpp). | Prices the artifact that was in that place before scrolling. | Prices the artifact shown and sold. |
| Another player's knowledge | While the computer or, in a network game, another player moves, point at or right-click an object, look at the kingdom panel, the Hall or a recruit window. See [InformedPlayer](../src/Game/advmgr.cpp). | Uses the player on turn: tells which objects that player has visited and knows, counts that player's towns and shows what that player can afford. End Turn and Next Hero look at that player's heroes too. | Uses the player at this screen. |
| Sight that grows | Hire a hero, free one from a prison, learn Scouting at any level, or put on a Speculum or a Spyglass. See [UncoverSurroundings](../src/Game/hero.cpp). | The hero uncovers nothing until the next step. | The map round the hero is uncovered at once, as far as the hero sees. |
| Dimension Door onto forbidden ground | Cast Dimension Door and choose a place the hero cannot stand on: water on foot, land in a boat. See [DimensionDoor](../src/Game/advspells.cpp). | Says so, but takes the spell points, the movement and one of the day's casts. | Says so and takes nothing. |
| Nearest town of Town Portal | Cast Town Portal below Advanced Earth Magic when a town on the other level lies about as near, seen on the map's plane, as one on the hero's level. See [TownGate](../src/Game/advspells.cpp). | Takes the first of the two in the game's list of towns. | A town on the other level counts as a little farther (3 more in the squared distance), so the one on the hero's level is taken. |
| Naga Banks | Clear a Naga Bank. See [initialize_creature_bank_traits](../src/Game/creature_bank.cpp). | Pays gold and sulfur. | Pays gold and as many gems. A changed table (`crbanks.txt`) is left alone. |
| Saves of earlier editions | Look for a game saved by Restoration of Erathia, Armageddon's Blade or an early Shadow of Death. See [t_save_game_header::load](../src/Game/game.cpp). | Lists and loads it. | Does not list it, as HD+ reads only saves of the current version. Turn HD+ off to load it, and save it again. |
| View All in the next game | Switch on View All in the menu of a game started with the cheat menus, then start or load another game. See [advManager::Open](../src/Game/advmgr.cpp). | Stays on for every later game, while its menu mark is gone. | Is off when a map opens. |
| Saves with errors | A disk fills up while a game is saved, or a damaged saved game is loaded. See [SaveGame and LoadGame](../src/Game/game.cpp). | Says nothing: the unfinished save counts as made, the half-loaded game starts. | Names the file in "Save file ... was written with errors" or "... was read with errors", then goes on the same way. |
| Other players' hero screens | Ask for the full hero screen of another player's hero, an ally's included. See [HeroView](../src/Game/hero.cpp). | Opens it. | Opens nothing; heroes the local player owns, or nobody owns, still open. |
| Display rolls in network games | In a network game, play with another frame rate or with the music off than the other machine: battle music, idle animations in battle, the bolt spells' lightning, animated creature icons. See [DisplayRandom](../src/Game/misc.cpp). | These rolls come from the game's shared sequence and run a different number of times on each machine, so the games fall out of step. | They draw from a sequence of their own; single player is unchanged. |
| Network waits after 24.8 days | Join or wait for a network game on a machine running for more than 24.8 days, or after its clock was set back. See [NetElapsedSince](../src/Game/remote.cpp). | The waits compare a signed time difference: the animation freezes, guests stop repeating their ready message and a joining player waits for the map list forever. | A start ahead of the clock counts as long past. |

The town list's quick view also reads the local player's list only with
HD+ (see [Towns and markets](#towns-and-markets)).
