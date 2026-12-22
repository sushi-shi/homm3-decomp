# HD fixes

The HD branch corrects the bugs below in every build. Unlike the
[optional fixes](optional-fixes.md) they do not depend on
`HOMM3_FIX_BUGS`. Where an optional fix covers part of the same bug,
the table says which part stays optional.

Several fixes change game state or the computer's decisions. All
players of a network game, and anyone comparing saves, should use the
same build.

## Combat

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Unknown creatures | A computer hero [weighs an attack](../src/Game/ai_combat.cpp) on an army holding a creature id past the Arrow Tower, from a map made for another edition or damaged data. | Simulates the battle with creature tables read past their end. | Values the attack at −2,000,000,000, so the computer never makes it. Empty slots are ignored. |
| Water background | A battle on water that is not between two boats, not on a ship deck and not on the coast, for example a hero on water without the boat flag. See [GetBackgroundName](../src/Game/cmbtmgr.cpp). | Asks for a background picture with no name. | Shows the ship deck, `CmBkDeck.pcx`. |
| Pit Lord resurrection | A Pit Lord's side has a stack in all 20 places and a friendly corpse lies on an empty hex. See [find_demonic_resurrection_target](../src/Game/spells.cpp). | Removes the corpse, fails to add the Demons and uses the missing stack. | Offers no target. The ability can be used again once a place is free. |
| Computer Clone | A computer side with 20 stacks [considers Clone](../src/Game/ai_tactical.cpp). | Values and casts the spell although the copy has no place. A human player is refused. | Values Clone at zero for a full side, as the human player's spell book refuses it. |

## Adventure map

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Hero without a boat | A hero marked as sailing whose boat is missing from the boat list, from an inconsistent save or replay. Draw the map, view the world, move or dismiss the hero. See [get_boat](../src/Game/hero.cpp). | Draws, moves and frees through the missing boat. | Draws the hero on foot, lands without leaving a boat behind and frees nothing. |
| Positions off the map | A hero or boat whose position, or saved covered cell, lies off the map, for example (−1, −1, −1), is placed on or lifted from the map. See [obscure_cell and restore_cell](../src/Game/hero.cpp). | Writes outside the map cells. | Placing does nothing; lifting only marks the object as off the map. |
| Shipyards after loading | [setup_shipyards](../src/Game/game.cpp) meets a hero cell whose hero saved a covered cell off the map. | Writes outside the map cells and saves the hero's own cell as the covered one. | Lifts the hero from the cell it covers there, so the shipyard scan and the hero's covered record stay correct. |
| Whirlpools on the edge | Start a map with a whirlpool hanging over the map edge. See [RandomizeEvents](../src/Game/game.cpp). | Reads the shared id from a cell outside the map. | Reads it from a cell moved back onto the map: first the anchor, then the shared tile. In-map whirlpools are unchanged. |
| Dig button | Press Dig in the adventure options with no hero selected. See [the options commands](../src/Game/advmgr.cpp). | Digs with the missing hero. | Does nothing, as the D key already did. |
| First hero on opening | The adventure map opens for a player whose hero list is empty but whose first slot still names a hero. See [advManager::Open](../src/Game/advmgr.cpp). | Selects that hero. | Selects a hero only from the list. |
| Day change in a network game | A network game ends during the day change, for example on the time limit. See [NextPlayer](../src/Game/game.cpp). | Leaves player 8 current, past the end of the player table. | Makes the local player current. |

## Turn replay

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Records without a player | Replay the opponents' turns after a network day change that produced records, for example a player removed for holding no town for seven days. See [has_valid_player](../include/Game/event_record.h). | Undoes and replays records of player 8 and indexes the player table past its end. | Leaves those records out of both passes. |
| Player with nothing | Replay while the current player has neither heroes nor towns. See [play_recorded_events](../src/Game/event_record.cpp). | Selects the town of the empty list afterwards. | Selects nothing. |
| Erased objects | Replay a turn in which an object was removed. See [type_record_erase::replay](../src/Game/event_record.cpp). | Lifts the current hero through `MobilizeCurrHero`, which centres the view on that hero and, without one, selects the replayed player's next hero or town. | Lifts the selected hero off its cell around the erase and puts it back, changing neither the view nor the selection. |
| Garrison deaths | Replay the death of a hero who stood in a town's garrison. See [type_record_hide_hero::replay](../src/Game/event_record.cpp). | Writes the cell the hero last covered back over the town entrance. | Only marks the hero as off the map. |
| Objects put back | Undo the removal of an object that overlaps a neighbour missing from part of its area. See [StampObject](../src/Game/mapcell.cpp). | Searches past the end of a cell's object list. | Places the object below that neighbour. |

## Heroes

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Hero screen without a hero | Call [HeroView](../src/Game/hero.cpp) with no hero. | Opens the hero screen on the missing hero. | Returns at once; nothing is dismissed. |
| Hero widgets | Open the [hero screen](../src/Game/hero.cpp). | Calls `back()` on the empty widget vector. Formerly the optional fix of the same name. | Sets the unused pointer to null. |
| Backpack gaps | [Add an artifact](../src/Game/hero.cpp) to a backpack with a gap and an artifact in the last place, from damaged data. | Shifts from the last artifact and writes past the backpack. | Closes the gaps first and inserts at the chosen place, or at the end for a place past the last artifact. A packed backpack is unchanged. |

## Towns and markets

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Split with nothing selected | Release the Split button in the [town screen or the garrison window](../src/Game/townmgr.cpp) while no stack is selected. | Reads the army of the missing strip. | Does nothing. |
| Town list quick view | In a network game, right-click a town of the town screen's list during another player's turn. See [townManager::Main](../src/Game/townmgr.cpp). | Looks the entry up in the current player's list: shows that player's town, or builds the view on an empty entry. | Shows the local player's town that the list displays. |
| Market arrows | Open the [artifact sale pane](../src/Game/tradpost.cpp) with more than five backpack artifacts and press an arrow before choosing one. | Prices the artifact in slot −1. | Scrolls without pricing until an artifact is chosen. |
| Dwelling icons | Open [Kingdom Overview](../src/Game/overview.cpp) while owning a Golem Factory or Elemental Conflux. | Overwrites the dwelling class and shows a single-creature icon. Formerly an optional fix. | Keeps the class and shows the dwelling's own icon. |

## Campaigns

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Starting hero choice | Start a campaign scenario that offers a choice of starting hero before a bonus is clicked, or one without bonuses. See [t_start_hero_options](../src/Game/customcampaign.cpp). | Reads the entry before the choice list for the player and the hero. | Uses the first choice, as the crossover list already did. |

## Scenario selection and network

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| More than 5000 files | Open the scenario, load or save list with more than 5000 matching files. See [GetHeaders](../src/Game/singleselectionwindow.cpp). | Overruns a fixed array of 5000 entries. | Lists every file. |
| File dates | Select a file in the scenario, load, save or saved random map list. See [DrawBasicMapInfo](../src/Game/singleselectionwindow.cpp). | Shows dates only for saves and saved random maps, taken from the unsorted scenario list: the wrong file's date, or a read past that list. | Shows the selected file's own date in every list, scenarios included. A generated map not yet saved has none. |
| Empty seat | In Advanced Options of a network or hot-seat game, cycle a player into a seat, let that player leave and click the seat again. See [SetNextPlayer](../src/Game/singleselectionwindow.cpp). | Writes through the missing player. | Skips both writes. |
| Messages during popups | A network message arrives while a dialog is open over the selection window. See [CheckHandleNet](../src/Game/singleselectionwindow.cpp). | Handles chat, town and hero changes and pings inside the dialog, and leaks a copy of every compressed packet it peeks at. | Leaves the messages queued until the dialog closes; the window then handles them. |
| Trade messages | During a network hero trade, receive a message the trade window does not handle. See [CSwapMgrNetMsgHandler](../src/Game/swapmgr.cpp). | Deletes the message twice, or frees a host change kept pending by a popup. | The base handler alone deletes or keeps it. |
| Popup messages | [Poll a popup](../src/Game/remote.cpp) with a pending abort message and no status pointer. | Writes the flag through a null pointer. Formerly an optional fix. | Keeps the message pending and returns without writing a flag. |

## Sound and video

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Missing music stream | A music track fails to open (a missing MP3) and is asked for again; lose a scenario or play a campaign movie with no music stream. See [MusicStreamStatus](../src/Game/soundmgr.cpp), [LostGame](../src/Game/kb.cpp) and [the campaign movie](../src/Game/customcampaign.cpp). | Passes the missing stream to Miles, outside the sound lock. | Asks Miles only under the sound lock and only with a stream. A track that failed to open is not retried; the defeat screen does not wait; the movie starts its music. |
| First-run video test | Start the game for the first time with the Bink test video missing or interrupted. See [oldmain](../src/Game/kb.cpp). | Divides by the video's zero frame rate. | Plays the test video and prefers Bink without timing it. |

## Text and graphics

| Fix | Trigger | Original | Now |
| --- | --- | --- | --- |
| Glyph widths | Wrap text containing byte `0xee` from MEDFONT.FNT, or a Cyrillic letter, with [DrawBoundedString](../src/ResourceManager/font.cpp). Applies to the editors too. | A negative bearing adjustment uses a signed, negative glyph index. Formerly an optional fix. | Looks up the same unsigned byte for the test and the adjustment. |
| Darkened rectangles | [Darken](../src/ResourceManager/bitmap16.cpp) a rectangle that starts left of or above the bitmap. | Writes before the bitmap. | Clips at all four edges. |
| Tavern rumours | In [SetCannedRumour](../src/Game/game.cpp) roll 256, or use a text table with fewer than 256 rows. | Reads past the table. | Shows an empty rumour. The optional fix still decides which row is shown for other rolls. |
