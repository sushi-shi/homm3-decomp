# Game state, heroes, campaigns and scores

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

In particular, writing a replay record and replaying one are separate paths. Loading a record still works even if no live sender creates one from scratch.

## [src/Game/campaignbrief.cpp](../../src/Game/campaignbrief.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`AddBonusIcons`](../../src/Game/campaignbrief.cpp#L205) | Unused | SoD 3.1 | Copies the current campaign and selected scenario before laying out bonuses. Neither copy is used. |
| [`UpdateBonusIcons`](../../src/Game/campaignbrief.cpp#L303) | Never read | SoD 3.1 | Saves the current campaign index without referring to it again. |
| [`update_difficulty`](../../src/Game/campaignbrief.cpp#L356) | Never read | SoD 3.1 | Fetches the scenario index and scenario. The difficulty buttons need neither. |
| [`TCampaignBrief`](../../src/Game/campaignbrief.cpp#L437) | Never read | SoD 3.1 | Saves the current scenario in currentMap but never reads that snapshot. |
| [`message_handler`](../../src/Game/campaignbrief.cpp#L716) | Never read | Complete | Initializes two hover IDs. The handler never checks either one. |
| [`message_handler`](../../src/Game/campaignbrief.cpp#L722) | Unused | Complete | Reserves static x and q alongside the flash timer. Neither changes the display. |
| [`message_handler`](../../src/Game/campaignbrief.cpp#L784) | Unreachable | Complete | Only conquered and enabled regions write to the hit map. Their help IDs range from 0 to 31, so the fallback for IDs of 100 or more never runs. |

## [src/Game/campaignmovie.cpp](../../src/Game/campaignmovie.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`InitializeCampaignMovieTraitsTable`](../../src/Game/campaignmovie.cpp#L120) | Never called | SoD 3.1 | Loads the movie table for the campaign editor. The game has no caller for this loader. |

## [src/Game/campaignwindow.cpp](../../src/Game/campaignwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CampaignWindowHandler`](../../src/Game/campaignwindow.cpp#L244) | Unused | Complete | Retains x and q as unused window state. |

## [src/Game/customcampaign.cpp](../../src/Game/customcampaign.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`rehomeCampaignHeroSetup`](../../src/Game/customcampaign.cpp#L982) | Never read | SoD 3.1 | Looks up the hero class's home town. Replacement depends on the class itself. |
| [`t_scenario::start`](../../src/Game/customcampaign.cpp#L1587) | Never read | SoD 3.1 | Stores a campaign pointer that plays no part in selecting the starting player. |
| [`t_campaign_movie::play`](../../src/Game/customcampaign.cpp#L1844) | Never read | SoD 3.1 | Saves 60 next to the movie rectangle. No later calculation explains the number. |
| [`t_campaign_movie::play`](../../src/Game/customcampaign.cpp#L1851) | Never read | SoD 3.1 | Clears a spare integer beside the scrolling state. |
| [`t_campaign_state::read`](../../src/Game/customcampaign.cpp#L2370) | Unreachable | SoD 3.1 | Would clear the secret campaign flag for older saves. Versions before 28 already returned. |

## [src/Game/event_record.cpp](../../src/Game/event_record.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`type_record_hide_hero::replay`](../../src/Game/event_record.cpp#L558) | Redundant | Complete | Restores the cell under a hidden hero twice. The second call finds nothing left to restore. |
| [`type_record_player_death`](../../src/Game/event_record.cpp#L672) | Never called | SoD 3.1 | Makes a replay record from a player ID. Only the unused recording path calls this constructor. Loading uses another one. |
| [`record_claim_mine`](../../src/Game/event_record.cpp#L815) | Never read | SoD 3.1 | Builds the mine's coordinates. The ownership change uses just the mine ID and new owner. |
| [`record_claim_town`](../../src/Game/event_record.cpp#L826) | Never read | SoD 3.1 | Fetches the town. Its ID and new owner already suffice to record the claim. |
| [`record_player_death`](../../src/Game/event_record.cpp#L876) | Never called | SoD 3.1 | Appends a player elimination to the replay. Previously saved replays can still play such records. |

## [src/Game/game.cpp](../../src/Game/game.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DebugOut`](../../src/Game/game.cpp#L134) | Never called | Complete | Sends a formatted diagnostic and its newline separately to the debugger. Release builds drop the calls. |
| [`generator`](../../src/Game/game.cpp#L185) | Redundant | SoD 3.1 | Sets playerOwner to -1 a second time in the constructor body. |
| [`playerData::GetNetInfo`](../../src/Game/game.cpp#L976) | Never called | SoD 3.1 | Copies the player's name and DirectPlay ID back to a lobby record. |
| [`playerData::BuildingsOwned`](../../src/Game/game.cpp#L1409) | Never called | SoD 3.1 | Counts a specified building in the player's towns. A mage guild must match the requested level exactly. |
| [`CreateBoat`](../../src/Game/game.cpp#L1627) | Unused | Other | Requests the cell at the new boat's position and discards the pointer. |
| [`Scan`](../../src/Game/game.cpp#L1652) | Never called | SoD 3.1 | Finds the first free slot in a range of signed bytes. |
| [`RandomScan`](../../src/Game/game.cpp#L1663) | Never called | SoD 3.1 | Tests slots in random order without replacement until it finds a free one. |
| [`GetStartingHeroId`](../../src/Game/game.cpp#L1727) | Redundant | SoD 3.1 | Repeats a campaign player test whose result has no effect after scenario setup. |
| [`GetGarrisonId`](../../src/Game/game.cpp#L1908) | Never called | SoD 3.1 | Finds a garrison by matching its entrance coordinates. |
| [`GenerateStandardFileName`](../../src/Game/game.cpp#L1920) | Never called | SoD 3.1 | Converts the base of a dotted name to at most eight uppercase letters, digits or underscores and restores its extension. |
| [`LoadGame`](../../src/Game/game.cpp#L3023) | Never read | SoD 3.1 | Saves the result of Load but reports success if the file opened, even when decoding failed. |
| [`RandomizeArtifact`](../../src/Game/game.cpp#L3484) | Unreachable | Complete | Rolls for a price, then forces the artifact to be free. Ordinary random placement cannot select a skill test, seller or guard. |
| [`RandomizeEvents`](../../src/Game/game.cpp#L3921) | Unused | Other | Leaves monolith counters unused because the game assigns indices through separate lists for each color. |
| [`TPlayerSlotAttributes::read`](../../src/Game/game.cpp#L5128) | Unused | Other | Declares a temporary hero identity. The loop writes into the resized list directly. |
| [`NewSMapHeader::Read`](../../src/Game/game.cpp#L5197) | Unused | SoD 3.1 | Creates a spare string. Each player-slot reader has its own storage. |
| [`NextPlayer`](../../src/Game/game.cpp#L6036) | Never read | SoD 3.1 | Counts surviving humans. Autosave no longer depends on that count. |
| [`NextPlayer`](../../src/Game/game.cpp#L6054) | Never read | SoD 3.1 | Copies the week number. The solo prompt can appear at the change of day within the same week. |
| [`PerWeek`](../../src/Game/game.cpp#L6567) | Never read | SoD 3.1 | Zeros iAlign before the weekly update. No subsequent calculation reads it. |
| [`PerWeek`](../../src/Game/game.cpp#L6570) | Redundant | SoD 3.1 | Loads the same growth bonus again after selecting the week's name. |
| [`GetRandomArtifactId`](../../src/Game/game.cpp#L6904) | Never read | SoD 3.1 | Counts every artifact in the class, including earlier draws. Availability depends only on the unallocated count. |
| [`HoleSpriteFilenames`](../../src/Game/game.cpp#L7094) | Never read | Complete | Lists digging graphics in terrain order. Water and rock lack a digging sprite. |
| [`SetupTowns`](../../src/Game/game.cpp#L7531) | Never called | SoD 3.1 | Has an empty body. Town processing occurs elsewhere. |
| [`ProcessOnMapTowns`](../../src/Game/game.cpp#L7599) | Never read | SoD 3.1 | Copies the town owner out of the map record. The local copy never affects setup. |
| [`TransmitSaveGame`](../../src/Game/game.cpp#L7681) | Never read | SoD 3.1 | Saves terrain music and queue counters on the sending side. Only the receiver needs its old music to resume playback. |
| [`TransmitSaveGame`](../../src/Game/game.cpp#L7771) | Never read | SoD 3.1 | Reserves a confirmation pointer separate from the message pointer the reply loop uses. |
| [`HeroIDToHeroPos`](../../src/Game/game.cpp#L8484) | Never called | SoD 3.1 | Converts a hero ID to a slot in a player's hero list, or returns -1. |
| [`TownIDToTownPos`](../../src/Game/game.cpp#L8494) | Never called | SoD 3.1 | Converts a town ID to a slot in a player's town list, or returns -1. |

## [src/Game/global.cpp](../../src/Game/global.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`gfSSLogisticsMod`](../../src/Game/global.cpp#L116) | Never read | Complete | Keeps older Logistics, Archery, AI Archery and Navigation multipliers. Live sea movement comes from movement.txt. |
| [`giDeferObjDrawX`](../../src/Game/global.cpp#L138) | Never read | Complete | Reserves coordinates for deferred object drawing. |
| [`giMapSizes`](../../src/Game/global.cpp#L180) | Never read | Complete | Lists the four map widths in tiles from small through extra large. |
| [`cOverrideMIDIDriver`](../../src/Game/global.cpp#L197) | Unused | Complete | Reserves audio driver overrides, playback state, a filename and connection settings. The active audio and network code leaves these fields alone. |

## [src/Game/hero.cpp](../../src/Game/hero.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`GetSpecificAbilityText`](../../src/Game/hero.cpp#L429) | Never called | SoD 3.1 | Returns the long specialty text. The hero screen reads the same member directly. |
| [`get_obscured_mine`](../../src/Game/hero.cpp#L530) | Never called | SoD 3.1 | Returns the mine under a hero standing at its entrance. |
| [`loadUnversioned`](../../src/Game/hero.cpp#L689) | Never called | SoD 3.1 | Reads an older hero layout in member order without the map ID, biography or locked-slot counts. |
| [`initialize`](../../src/Game/hero.cpp#L956) | Never read | SoD 3.1 | Reads class traits before the later lookups use the class stored on the hero. |
| [`hero::GetStandSequence`](../../src/Game/hero.cpp#L1215) | Redundant | SoD 3.1 | Handles east and west exactly as the default standing animation. |
| [`boat::GetStandSequence`](../../src/Game/hero.cpp#L1237) | Redundant | SoD 3.1 | Gives an east- or west-facing boat the same sequence as the default case. |
| [`HeroScreenUpdate`](../../src/Game/hero.cpp#L1432) | Never read | SoD 3.1 | Declares a message for status updates. The active overload accepts the fields as arguments. |
| [`CheckLevel`](../../src/Game/hero.cpp#L1784) | Never read | SoD 3.1 | Computes how many levels the hero gained. The loop compares against the new level directly. |
| [`CheckLevel`](../../src/Game/hero.cpp#L1853) | Never read | SoD 3.1 | Clears a local timeout. The dialog uses the global timeout. |
| [`THeroScreenWindow::WindowHandler`](../../src/Game/hero.cpp#L3057) | Never read | SoD 3.1 | Copies the creature from an army slot. Both tests read it again. |
| [`UpgradeCreatures`](../../src/Game/hero.cpp#L4009) | Never read | SoD 3.1 | Clears a spare integer before the loop over creatures. |
| [`remove_artifact`](../../src/Game/hero.cpp#L4290) | Never read | SoD 3.1 | Sets slot to a starting value which the search immediately overwrites. |
| [`GiveRandomArtifact`](../../src/Game/hero.cpp#L4404) | Never called | SoD 3.1 | Draws from the first three artifact classes, with 1,000 gold as the fallback when the pool is empty. |
| [`IsInIdentifyRange`](../../src/Game/hero.cpp#L5243) | Never read | SoD 3.1 | Makes room for minRange without using it to decide what the hero can identify. |
| [`reset_artifacts`](../../src/Game/hero.cpp#L5383) | Never called | SoD 3.1 | Removes the hero's artifacts except the spellbook and catapult. |

## [src/Game/herodefs.cpp](../../src/Game/herodefs.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`_DEBUG`](../../src/Game/herodefs.cpp#L237) | Debug only | SoD 3.1 | Includes the diagnostic headers needed by the hero probability checks. |
| [`InitializeHeroClassTraitsTable`](../../src/Game/herodefs.cpp#L266) | Debug only | SoD 3.1 | Checks three probability rows per class and one hero selection column per town. |

## [src/Game/hillfortwindow.cpp](../../src/Game/hillfortwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`convertID2HelpID`](../../src/Game/hillfortwindow.cpp#L184) | Never called | SoD 3.1 | Maps Hill Fort controls to help entries. The handler switches on control IDs directly. |

## [src/Game/hiscore.cpp](../../src/Game/hiscore.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`g_highScoreCreatureTableDescending`](../../src/Game/hiscore.cpp#L163) | Never read | Complete | Pairs creatures with descending cutoffs from 9999 down to 0. No caller identifies a mode that would use the table. |
| [`CHighScoreEdit::OnKeyPress`](../../src/Game/hiscore.cpp#L263) | Never read | SoD 3.1 | Reads Shift as a multi-field edit would, but this name field has no Tab handling. |
| [`CHSInputDlg`](../../src/Game/hiscore.cpp#L317) | Never read | SoD 3.1 | Clears a spare local before creating the score entry controls. |
| [`THighScoreWindow`](../../src/Game/hiscore.cpp#L588) | Never read | SoD 3.1 | Fetches a scenario score record. The icon helper looks it up a second time. |
| [`THighScoreWindow`](../../src/Game/hiscore.cpp#L598) | Never read | SoD 3.1 | Repeats the redundant lookup for the campaign list. |
| [`HighScoreWindowHandler`](../../src/Game/hiscore.cpp#L752) | Never read | Complete | Initializes the last hover ID to -1 and never updates it. |

## [src/Game/newgame.cpp](../../src/Game/newgame.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`initialize_new_game`](../../src/Game/newgame.cpp#L57) | Never read | SoD 3.1 | Leaves a second counter at zero and counts computer-only slots without using that total. |
| [`SetupNetPlayerNames`](../../src/Game/newgame.cpp#L138) | Never called | SoD 3.1 | Has an empty body. The selection window has already supplied the names. |
| [`GetVictoryConditionText`](../../src/Game/newgame.cpp#L296) | Never read | SoD 3.1 | Constructs a point for the target town but passes the original coordinates to the lookup. |
| [`GetSideDesc`](../../src/Game/newgame.cpp#L314) | Never called | SoD 3.1 | Describes an alliance and reports whether the local player belongs to it. |

## [src/Game/scenarioinfo.cpp](../../src/Game/scenarioinfo.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CScenarioInfoDlg`](../../src/Game/scenarioinfo.cpp#L401) | Never read | SoD 3.1 | Makes a second copy of the starting hero ID for the player row. |

## [src/Game/singleselectionpopups.cpp](../../src/Game/singleselectionpopups.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CTownDlg::CreateWin`](../../src/Game/singleselectionpopups.cpp#L260) | Redundant | SoD 3.1 | Starts iconX at 35. The first row places it relative to the center instead. |

## [src/Game/singleselectionwindow.cpp](../../src/Game/singleselectionwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`create_random_map_widgets`](../../src/Game/singleselectionwindow.cpp#L2346) | Debug only | SoD 3.1 | Creates a button to generate a map immediately with the current options. |
| [`setup_random_map`](../../src/Game/singleselectionwindow.cpp#L2769) | Debug only | SoD 3.1 | Reveals that button when the random map panel opens. |
| [`SetupScenarioOptions`](../../src/Game/singleselectionwindow.cpp#L2922) | Unused | SoD 3.1 | Constructs a message for an update routine that now takes no arguments. |
| [`turn_off_random_map`](../../src/Game/singleselectionwindow.cpp#L3238) | Debug only | SoD 3.1 | Hides the immediate generation button when the panel closes. |
| [`setMapHeaders`](../../src/Game/singleselectionwindow.cpp#L3540) | Never read | SoD 3.1 | Starts a flag at false, then replaces it with the result of HighlightFile on both paths. |
| [`GetHeader`](../../src/Game/singleselectionwindow.cpp#L3628) | Unreachable | SoD 3.1 | Would show a corrupt-file title. No path sets the problem flag guarding that branch. |
| [`Update`](../../src/Game/singleselectionwindow.cpp#L3961) | Unused | SoD 3.1 | Takes a pointer to the game setup without using it to update the window. |
| [`WindowHandler`](../../src/Game/singleselectionwindow.cpp#L5396) | Never read | Complete | Reserves a lastIMHoverID. The mouse handler uses another static with the same name. |
| [`OnDurationSlider`](../../src/Game/singleselectionwindow.cpp#L6234) | Unused | SoD 3.1 | Constructs a message even though the redraw no longer takes one. |

## [include/Game/campaignbrief.h](../../include/Game/campaignbrief.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`RolloverWidget`](../../include/Game/campaignbrief.h#L181) | Unused | Complete | Reserves a pointer for briefing help. The window neither reads nor sets it. |

## [include/Game/game.h](../../include/Game/game.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`NewSMapHeader`](../../include/Game/game.h#L379) | Never read | SoD 3.1 | Writes -1 and false to two locals. Neither value initializes a header field. |

## [include/Game/savegame.h](../../include/Game/savegame.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`addCrossoverHeroPool`](../../include/Game/savegame.h#L171) | Never called | Complete | Appends an empty hero list in this reconstruction. The active set_won path creates the hero and artifact pools directly. |
