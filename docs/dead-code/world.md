# Game state, heroes, campaigns and scores

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The game can load and replay a player's elimination from a save. The routine that creates a new replay record for this event has no caller.

## [src/Game/campaignbrief.cpp](../../src/Game/campaignbrief.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`message_handler`](../../src/Game/campaignbrief.cpp#L771) | Unreachable | Complete | Only conquered and enabled regions write to the hit map. Their help IDs range from 0 to 31, so the fallback for IDs of 100 or more never runs. |

## [src/Game/campaignmovie.cpp](../../src/Game/campaignmovie.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`InitializeCampaignMovieTraitsTable`](../../src/Game/campaignmovie.cpp#L120) | Never called | SoD 3.1 | Loads the movie table for the campaign editor. The game has no caller for this loader. |

## [src/Game/customcampaign.cpp](../../src/Game/customcampaign.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`t_campaign_state::read`](../../src/Game/customcampaign.cpp#L2849) | Unreachable | SoD 3.1 | Would clear the secret campaign flag for older saves. Versions before 28 already returned. |

## [src/Game/event_record.cpp](../../src/Game/event_record.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`type_record_hide_hero::replay`](../../src/Game/event_record.cpp#L579) | Redundant | Complete | Restores the cell under a hidden hero twice. The second call finds nothing left to restore. |
| [`type_record_player_death`](../../src/Game/event_record.cpp#L700) | Never called | SoD 3.1 | Makes a replay record from a player ID. Only the unused recording path calls this constructor. Loading uses another one. |
| [`record_player_death`](../../src/Game/event_record.cpp#L904) | Never called | SoD 3.1 | Appends a player elimination to the replay. Previously saved replays can still play such records. |

## [src/Game/game.cpp](../../src/Game/game.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`DebugOut`](../../src/Game/game.cpp#L156) | Never called | Complete | Sends a formatted diagnostic and its newline separately to the debugger. Release builds drop the calls. |
| [`generator`](../../src/Game/game.cpp#L211) | Redundant | SoD 3.1 | Sets playerOwner to -1 a second time in the constructor body. |
| [`playerData::GetNetInfo`](../../src/Game/game.cpp#L1009) | Never called | SoD 3.1 | Copies the player's name and DirectPlay ID back to a lobby record. |
| [`playerData::BuildingsOwned`](../../src/Game/game.cpp#L1444) | Never called | SoD 3.1 | Counts a specified building in the player's towns. A mage guild must match the requested level exactly. |
| [`Scan`](../../src/Game/game.cpp#L1697) | Never called | SoD 3.1 | Finds the first free slot in a range of signed bytes. |
| [`RandomScan`](../../src/Game/game.cpp#L1708) | Never called | SoD 3.1 | Tests slots in random order without replacement until it finds a free one. |
| [`GetStartingHeroId`](../../src/Game/game.cpp#L1772) | Redundant | SoD 3.1 | Repeats a campaign player test whose result has no effect after scenario setup. |
| [`GetGarrisonId`](../../src/Game/game.cpp#L1960) | Never called | SoD 3.1 | Finds a garrison by matching its entrance coordinates. |
| [`GenerateStandardFileName`](../../src/Game/game.cpp#L1972) | Never called | SoD 3.1 | Converts the base of a dotted name to at most eight uppercase letters, digits or underscores and restores its extension. |
| [`RandomizeArtifact`](../../src/Game/game.cpp#L3644) | Unreachable | Complete | Rolls for a price, then forces the artifact to be free. Ordinary random placement cannot select a skill test, seller or guard. |
| [`TPlayerSlotAttributes::read`](../../src/Game/game.cpp#L5361) | Unused | Other | Declares a temporary hero identity. The loop writes into the resized list directly. |
| [`NewSMapHeader::Read`](../../src/Game/game.cpp#L5432) | Unused | SoD 3.1 | Creates a spare string. Each player-slot reader has its own storage. |
| [`HoleSpriteFilenames`](../../src/Game/game.cpp#L7408) | Never read | Complete | Lists digging graphics in terrain order. Water and rock lack a digging sprite. |
| [`SetupTowns`](../../src/Game/game.cpp#L7880) | Never called | SoD 3.1 | Has an empty body. Town processing occurs elsewhere. |
| [`HeroIDToHeroPos`](../../src/Game/game.cpp#L8837) | Never called | SoD 3.1 | Converts a hero ID to a slot in a player's hero list, or returns -1. |
| [`TownIDToTownPos`](../../src/Game/game.cpp#L8847) | Never called | SoD 3.1 | Converts a town ID to a slot in a player's town list, or returns -1. |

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
| [`GetSpecificAbilityText`](../../src/Game/hero.cpp#L464) | Never called | SoD 3.1 | Returns the long specialty text. The hero screen reads the same member directly. |
| [`get_obscured_mine`](../../src/Game/hero.cpp#L565) | Never called | SoD 3.1 | Returns the mine under a hero standing at its entrance. |
| [`loadUnversioned`](../../src/Game/hero.cpp#L736) | Never called | SoD 3.1 | Reads an older hero layout in member order without the map ID, biography or locked-slot counts. |
| [`hero::GetStandSequence`](../../src/Game/hero.cpp#L1278) | Redundant | SoD 3.1 | Handles east and west exactly as the default standing animation. |
| [`boat::GetStandSequence`](../../src/Game/hero.cpp#L1300) | Redundant | SoD 3.1 | Gives an east- or west-facing boat the same sequence as the default case. |
| [`HeroScreenUpdate`](../../src/Game/hero.cpp#L1509) | Never read | SoD 3.1 | Declares a message for status updates. The active overload accepts the fields as arguments. |
| [`remove_artifact`](../../src/Game/hero.cpp#L4732) | Never read | SoD 3.1 | Sets slot to a starting value which the search immediately overwrites. |
| [`GiveRandomArtifact`](../../src/Game/hero.cpp#L4865) | Never called | SoD 3.1 | Draws from the first three artifact classes, with 1,000 gold as the fallback when the pool is empty. |
| [`IsInIdentifyRange`](../../src/Game/hero.cpp#L5725) | Never read | SoD 3.1 | Makes room for minRange without using it to decide what the hero can identify. |
| [`reset_artifacts`](../../src/Game/hero.cpp#L5877) | Never called | SoD 3.1 | Removes the hero's artifacts except the spellbook and catapult. |

## [src/Game/herodefs.cpp](../../src/Game/herodefs.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`_DEBUG`](../../src/Game/herodefs.cpp#L237) | Debug only | SoD 3.1 | Includes the diagnostic headers needed by the hero probability checks. |
| [`InitializeHeroClassTraitsTable`](../../src/Game/herodefs.cpp#L266) | Debug only | SoD 3.1 | Checks three probability rows per class and one hero selection column per town. |

## [src/Game/hillfortwindow.cpp](../../src/Game/hillfortwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`convertID2HelpID`](../../src/Game/hillfortwindow.cpp#L189) | Never called | SoD 3.1 | Maps Hill Fort controls to help entries. The handler switches on control IDs directly. |

## [src/Game/hiscore.cpp](../../src/Game/hiscore.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`g_highScoreCreatureTableDescending`](../../src/Game/hiscore.cpp#L164) | Never read | Complete | Pairs creatures with descending cutoffs from 9999 down to 0. No caller identifies a mode that would use the table. |

## [src/Game/newgame.cpp](../../src/Game/newgame.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`SetupNetPlayerNames`](../../src/Game/newgame.cpp#L119) | Never called | SoD 3.1 | Has an empty body. The selection window has already supplied the names. |
| [`GetVictoryConditionText`](../../src/Game/newgame.cpp#L253) | Never read | SoD 3.1 | Constructs a point for the target town but passes the original coordinates to the lookup. |
| [`GetSideDesc`](../../src/Game/newgame.cpp#L271) | Never called | SoD 3.1 | Describes an alliance and reports whether the local player belongs to it. |

## [src/Game/singleselectionpopups.cpp](../../src/Game/singleselectionpopups.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CTownDlg::CreateWin`](../../src/Game/singleselectionpopups.cpp#L260) | Redundant | SoD 3.1 | Starts iconX at 35. The first row places it relative to the center instead. |

## [src/Game/singleselectionwindow.cpp](../../src/Game/singleselectionwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`create_random_map_widgets`](../../src/Game/singleselectionwindow.cpp#L2431) | Debug only | SoD 3.1 | Creates a button to generate a map immediately with the current options. |
| [`setup_random_map`](../../src/Game/singleselectionwindow.cpp#L2867) | Debug only | SoD 3.1 | Reveals that button when the random map panel opens. |
| [`SetupScenarioOptions`](../../src/Game/singleselectionwindow.cpp#L3026) | Unused | SoD 3.1 | Constructs a message for an update routine that now takes no arguments. |
| [`turn_off_random_map`](../../src/Game/singleselectionwindow.cpp#L3373) | Debug only | SoD 3.1 | Hides the immediate generation button when the panel closes. |
| [`setMapHeaders`](../../src/Game/singleselectionwindow.cpp#L3670) | Never read | SoD 3.1 | Starts a flag at false, then replaces it with the result of HighlightFile on both paths. |
| [`GetHeader`](../../src/Game/singleselectionwindow.cpp#L3757) | Unreachable | SoD 3.1 | Would show a corrupt-file title. No path sets the problem flag guarding that branch. |
| [`OnDurationSlider`](../../src/Game/singleselectionwindow.cpp#L6596) | Unused | SoD 3.1 | Constructs a message even though the redraw no longer takes one. |

## [include/Game/campaignbrief.h](../../include/Game/campaignbrief.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`RolloverWidget`](../../include/Game/campaignbrief.h#L181) | Unused | Complete | Reserves a pointer for briefing help. The window neither reads nor sets it. |

## [include/Game/savegame.h](../../include/Game/savegame.h)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`addCrossoverHeroPool`](../../include/Game/savegame.h#L182) | Never called | Complete | Appends an empty hero list in this reconstruction. The active set_won path creates the hero and artifact pools directly. |
