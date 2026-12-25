# Dead code, cut features and retail bugs in Heroes III Complete

What the code of `HEROES3.EXE` (Complete 4.0) and the unoptimized Chinese
SoD 3.1 build say about mechanics players never get to see, and about bugs
players do see. This is a research survey: nothing here changes the game
source or its bytes.

## The short version

Tags: **[cut]** a feature that existed and was switched off or removed,
**[hidden]** working code that normal play cannot reach, **[debug]** a
developer leftover, **[bug]** wrong behaviour a player can meet.

- **[cut] Map artifacts used to have a price.** In RoE 1.0 and 1.1, 52% of
  the plain artifacts lying on the adventure map were not free:
  - 6% were kept by a hermit who gives them only to a hero with Wisdom;
  - 6% by a retired soldier who wants Leadership;
  - 20% were sold by a leprechaun for 2000, 2500 or 3000 gold plus resources;
  - 20% were guarded by a random monster stack you had to fight.

  From patch 1.4, Armageddon's Blade and SoD on, the game still rolls the
  dice and then throws the roll away, so every artifact is free. The
  dialogs, the handlers and the computer player's valuation of these
  encounters are all still in Complete, unreachable (section 4.1).
- **[cut] Bad luck does nothing in combat.** Negative luck is shown,
  Misfortune lowers it, and the computer player even values it as "half
  damage", but the combat roll only exists for positive luck. The text "Bad
  luck descends on the %s" is never shown (section 3.1).
- **[cut] A rainbow for good luck.** `combatManager::DoLuck`, an arc in all
  colours from the edge of the screen to a stack, exists in the Dreamcast port
  and in SoD 3.1, but nothing calls it; good luck shows the "fortune"
  spell effect instead (section 1.1).
- **[cut] Market of Time** (object 50), the **two- and three-creature
  dwellings** (objects 18/19), **three combination artifacts** (Diplomat's
  Suit, Mired in Neutrality, Ironfist of the Ogre, "This is a kick-ass
  artifact.") and **four creature slots** ("NOT USED (1)".."(4)") survive
  only as names, data rows, a few pictures or a developer error message
  (section 3). The pictures are in
  [unused and unfinished mechanics](unused-mechanics.md).
- **[hidden] Two victory conditions the map editor cannot make**: "defeat
  every monster on the map" and "survive N days". They work, but only three
  Armageddon's Blade campaign scenarios use them, through hard-coded
  overrides (section 2.3).
- **[cut] A `/P<digit>` debug switch** (SoD 3.1) showed map coordinates in
  every right-click popup and kept the computer players' planned routes on
  screen. Complete removed the switch and kept the code it guarded
  (section 2.1).
- **[debug] Unused developer tools** in the SoD 3.1 build: a screenshot
  counter (`SHOT0000.PCX`, without the image export), a "Hero found at
  [x,y,z]" map scan, a profiler ("%7i msec, %5i hits: %s"), a screen-flash
  transition and palette colorize/hue effects (section 1.2).
- **[bug] The Marketplace's "sell artifact" tab pays for the wrong
  artifact** once the backpack is scrolled: you sell the one you picked, but
  you are paid the price of the one in the same slot before scrolling. You
  can sell a trinket for the price of a relic (section 5.1).
- **[bug] The Grail rumour in the tavern ignores north/south**, so it only
  ever says "northwestern", "southeastern" or "central" (section 5.1).
- **[bug] Enchanters pick their spell by looking only at the first stack**
  of the side they want to affect, and cast nothing if that stack does not
  qualify (section 5.1).
- **[bug] Handicaps vanish on reload**: the save writes the player colours
  twice and never the handicap (section 5.1).
- **[bug] In network games Cover of Darkness reveals the area** on the
  other players' machines instead of hiding it (section 5.1).
- **[bug] Teal and Pink computer players never get the Expert/Impossible
  movement bonus** (`playerOwner < 6`) (section 5.1).

The rest of this page gives the evidence: functions, addresses, why each
path is dead, and a confidence for each claim.

## Sources and method

- **Our reconstructed C++** (`src/`, `include/`), retail-exact for nearly
  every function cited. VA = Complete's `HEROES3.EXE` (fixed base
  0x400000), from the function's `VA(...)` claim.
- **The Simplified Chinese SoD 3.1 game** (`versions/sod-chs-2000`,
  2000-07-18), linked from `/Od /ZI` objects without `/OPT:REF`: every
  function its source had is present, called or not
  ([od-structure](../reference/od-structure.md),
  [retail-versions](../reference/retail-versions.md#the-simplified-chinese-sod-31-an-unoptimized-build)).
  Addresses in it are written `od:0x...`. It is parsed, never run.
  `homm3 odbuild unreferenced` lists the bodies nothing calls, jumps to or
  stores (code, vtables, data tables through the incremental-link thunks);
  names come from the pairing with our functions (`homm3 odbuild ours`).
- **Older Windows builds** in `homm3-orig/versions` (RoE 1.0 to SoD 3.2),
  searched by byte pattern.
- **Dreamcast** CodeView (`homm3 dreamcast`, addresses `DC 0x...`), the
  game data in `H3bitmap.lod` (text tables), and the `Retail bug:` comments
  in our source.

Confidence: **high** means the code path and the reason it is dead or
wrong are both clear. For "never written" claims about globals, this also
means a scan of retail `.text` for the global's address found no write.
**Medium** means the code is clear but the effect depends on data or memory
not inspected, or the claim rests on source reading of class members only.
**Low** means plausible, not traced end to end.

## 1. Functions nothing calls

`homm3 odbuild unreferenced` finds 1,454 bodies in the SoD 3.1 image with
no caller and no stored address:

| What | Count |
| --- | --- |
| compiler-generated static initializer/destructor stubs (`_$E`, 21-26 bytes) | about 1,180 |
| CRT, STL and library bodies (od:0x74xxxx and up) | about 90 |
| game functions our source has, by name | 152 |
| game-range bodies our source has no name for | about 34 |

Retail Complete links with `/OPT:REF`, so a body no code reaches is not in
`HEROES3.EXE` at all. Of the 152 named ones, none has a retail body except
`force_feedback::t_enclosure::stop` (0x4b6f50), which Complete calls. Our source
keeps the others as ordinary functions without a retail address, from
Dreamcast or `/Od` evidence. Rerun `homm3 odbuild unreferenced` for the
full list.

### 1.1 Gameplay-related

| Function | Where | What it would do | Notes, confidence |
| --- | --- | --- | --- |
| `combatManager::DoLuck(int group, int index)` | od:0x6a5fd0 (348 B), DC 0x1564c4 (spells.cpp:4765); in our source, never called | Draws a rainbow (`DoBolt`, the Lightning Bolt/Chain Lightning renderer, with all colours side by side) from the screen edge or top onto the stack's middle; the start point depends on the stack's facing and screen position, clamped to 0..799 | A luck visual. Complete's `army::CheckLuck` (army.cpp:2071) shows good luck with `SpellEffect(eSpellEffectFortune)` and "goodluck.82m" instead. Cut effect; high that it is unused, high on the purpose (the name, and Heroes II shows good luck as a rainbow). |
| `hero::GiveRandomArtifact()` | od:0x57c430, DC 0xd3e40, hero.cpp:5262 | Gives a random treasure, minor or major artifact; if none is left, 1000 gold | A reward helper left from Heroes II, with no caller here (Pandora's boxes, events and seer huts use their own code). Unused; high. |
| `armyGroup::DamageGroup(float casualtyRate)` | od:0x48b120, DC 0x4ee08, armygrp.cpp:818 | Kills each creature of every stack with probability `casualtyRate`, sparing the last creature of the first stack unless the rate is >= 0.999 | Left from Heroes II, which uses it for the losses in calculated battles of the computer player ([more](unused-mechanics.md#13-functions-nothing-calls)). Unused; high. |
| `combatManager::CombineGroups(src, dest)` | od:0x4b5ab0, DC 0x5f1d0, cmbtmgr.cpp:1466 | Merges one army into another: matching stacks first, then free slots | Unused; high. |
| `hero::reset_artifacts()` | od:0x57f980, DC 0xd5800, hero.cpp:6458 | Strips every equipped and backpack artifact except the spellbook and the catapult | Unused (the campaign carry-over code has its own logic); high. |
| `playerData::BuildingsOwned(townType, building, mageLevel)` | od:0x53cf90, DC 0xa5f30, game.cpp:1622 | Counts a player's towns with a given building (mage guild by level) | Left from Heroes II, where the computer player values a dwelling less for each one it owns. Unused; high. |
| `game::record_player_death(char player)` | od:0x513d40, DC 0x8e2bc, event_record.cpp:1294 | Records a "player eliminated" event for the replay of other players' moves | The record type exists, nothing records it; high. |
| `army::GetBestDirection(cur, dest, mask)` | od:0x5e2c50 (1,951 B), DC 0x10cd50, path.cpp:193 | Picks the best of the six hex directions towards a target, avoiding blocked ones | The combat stepping helper of Heroes II; the path search replaced it. Unused; high. |
| `CNetPlayerHandler::SetComputer(pos)` | od:0x66a7e0, DC 0x1308d8 | Unassigns the human from a seat in the multiplayer setup, handing it to the computer | Unused; high. |
| `CDPlayLobby::SendLobbyMsg`, `SendStandardLobbyMsg`, `ReceiveLobbyMsg` | od:0x50d3e0, 0x50d450, 0x50d4c0 | DirectPlay lobby messaging | Lobby launch is only received (see 2.2); unused; high. |
| `CChatManager::HasChat`, `GetQueueSize`, `playerData::GetNetInfo` | od:0x6379e0, 0x63cf00, 0x53bc40 | Network chat and queue queries | Unused; high. |
| `type_AI_combat_data::inflict_catagory_damage`, `AI_value_of_combat(hero, TCreatureType, size, cell)` | od:0x453ce0, 0x455700 | AI battle-prediction helpers (one speed category; a one-stack overload) | Superseded by `inflict_melee_damage` and the five-argument form; high. |
| `combatManager::DrawCreatureAlpha` | od:0x5074a0, DC 0x85b50, drawing.cpp:1308 | Draws a combat creature translucent | No combat state uses it; medium on whether a feature was planned. |

### 1.2 Debug leftovers

| Function | Where | What it does |
| --- | --- | --- |
| `heroWindowManager::ScreenShot()` | od:0x730ba0, DC 0x19b490, winmgr.cpp:541 | Formats `SHOT%04d.PCX`, bumps a counter and flushes input, but writes no file (the exporter is gone in both builds). |
| (no name) | od:0x427c90 (advmgr) | Walks the whole map and logs "Hero found at [%d,%d,%d]" for every hero object (type 34) through the log object. |
| `dump_profile_markers` | od:0x5ee560 (profile) | Prints markers in descending order of accumulated time, with each hit count and label. No caller identifies a specific subsystem. |
| `heroWindowManager::Flash`, (probably) `FadeBlit` | od:0x731330, od:0x731670 (1,463 B); DC 0x19bc54, 0x19be28 | Screen flash (alternates two images six times) and a cross-fade blit. |
| `TPalette16::Colorize`, `AdjustHue`, `AdjustValue`; `TPalette24::Cycle`, `Colorize`, `Gray`; `Bitmap16Bit::Gray` | od:0x5e0000..0x5e1750, 0x491d90 | Palette and bitmap tinting effects. |
| `LODFile::create`, `deleteItem`, `squishme`, `sort`, `getErrorString` | od:0x59e370..0x59f900 | Writing and compacting `.lod` archives: the archive tool's code, linked into the game. |
| `game::SetupTowns()`, `UpdateDfltMenu(HMENU)`, `game::SetupNetPlayerNames()` | od:0x552970, 0x59a800, 0x5c56a0 | Empty bodies. Dreamcast newgame.cpp line 337 locates the last one between the same two methods as SoD. |

### 1.3 Plumbing

The rest are small helpers whose callers inline the same operation or that
belong to the editors:

- **Lookups:** `game::GetHeroId`, `GetGarrisonId`, `HeroIDToHeroPos`,
  `TownIDToTownPos`, `Scan`, `RandomScan`, `TPickANumber::MarkOut`,
  `GenerateStandardFileName` (8.3 file names).
- **Combat geometry:** `army::RightX`, `LeftX`, `OtherArmyAdjacent`,
  `searchArray::valid_move_adjacent`, and two unnamed `army`/`armyGroup`
  helpers (troops x a traits field; 2 minus the alignment count).
- **UI and drawing:** the help-id converters of the Hill Fort and Puzzle
  windows, `heroWindow::MoveWindow`, `EnableAllWidgets`,
  `RemoveAndDeleteWidget`, `type_skeleton_window::unselect`,
  `swapManager::GetOurHero`, `town::is_disabled`,
  `inputManager::SetKeyCodeType`, `CSprite`'s scaled and alpha draw
  wrappers, sprite-name tables (`GetSequenceID`, `GetSequenceName`), default
  constructors of widgets, bitmaps and palettes.
- **Files:** the `CFindFile` class, `File::Rename`, `SetAttribute`,
  `GetAttribute`, `GetLastError`, `ResourceManager::Report`, the
  `TObjectType` stream operators (editor data).
- **An older hero loader** (od:0x56adf0, 1,354 B, just before
  `hero::load`): reads every hero field, then the army; a superseded
  save-format reader.
- **Audio:** an MP3 stream thread with a volume ramp (od:0x6937e0).
- **Random map generator:** about 20 small `rmg` helpers (counts of
  passable cells, entrances and zone connections, among others). The game
  and editor share the generator. At od:0x622650, `removeTreasureGroup`
  undoes a group placement by removing its objects and restoring the saved
  tile flags. Its name is inferred. No Complete caller is known.
- `InitializeCampaignMovieTraitsTable`: the campaign editor uses it; the
  game copy is never called.

## 2. Branches retail can never take

Found by reading the source and searching for writers of each flag. For
globals, the claim was checked by scanning retail `.text` for the
global's address and telling reads from writes by the opcode.

### 2.1 Debug switches with no way to turn them on

| Flag | Only writer in Complete | What the dead branches would do | Confidence |
| --- | --- | --- | --- |
| `giDebugLevel` (0x6989c8) | `InterpretCommandLine` (0x4f0690) stores 0 | `advManager::QuickInfo` (0x4137c0) adds "X: %3d - Y: %3d - Z: %3d" to every right-click popup; `StartLocalPlayerTurn` (0x419e00) shows GENRLTXT 333 "Someone has their debug level set!" once (the twin of the live 332 "Someone is cheating!"); `HideRoute` (0x419300, expanded in about seven functions) keeps the computer heroes' planned route arrows on screen while philAI moves them; `oldmain` enables a global timer and skips the memory check | high |
| `giLimitPlayer` (0x6994f0) | `InterpretCommandLine` stores 0 | `philAI::DoAI` (0x525e80) would run the turn of only one computer player | high; dead in SoD 3.1 too |
| `gbLowMemory` (0x699560) | none | `DoAdvCommand` (0x407b80) would move the adventure map's environment off screen while the hero screen or kingdom overview is open | high |
| `advManager::DebugShowFPS` | constructor stores `false` | `CompleteDraw` (0x40f3f0) would print "FPS: %10.2f" averaged over 100 frames into the chat line | medium (member, source only) |
| `CLogFile::Log`, `InitLogFile` | empty bodies | every network log line ("We are the MPlayer host.", "We were launched by a DirectPlay lobby!!!") is a no-op | high |

In SoD 3.1, `/P<digit>` on the command line stored the digit in the same
variable (od:0x825bd0), which SoD's `QuickInfo`, `HideRoute`,
`StartLocalPlayerTurn` and `oldmain` read. So `/P` was the debug-level
switch, removed in Complete together with `/K` (section 4.4).

### 2.2 Network and hotseat paths with no trigger

- **Mplayer.com** (high): `gbMPlayer` (0x699550) is only ever set to 0, and
  `gbMPlayerHost` (0x699551) is never written. `HandleMPlayerLaunch`
  (0x555aa0, remote.cpp:1839) never runs. It would force TCP/IP and host an
  "MPlayer Session" for 4-8 players, or find and join one: the hook for the
  Mplayer.com online service. Dead in SoD 3.1 as well.
- **No keep-alive** (high): `gbKeepAlive` (0x681628) is initialized `true`
  and, without SoD's `/K`, never cleared; `HostSession` (0x50fab0) always
  asks DirectPlay for keep-alive.
- **Hotseat without the black screen** (high): `gbBlackoutPlayer`
  (0x6993dc) is written three times, always 1, so `game::WaitForPlayer`
  (0x4ca840) never skips the black "Player X's turn" screen.
- **CD-ROM warning** (high): `giTCPHostStatus` (0x6976dc) is never
  written, so `SetupCDRom` (in `oldmain`) never shows GENRLTXT 249, whose
  text still talks about "a Heroes 2 CD-ROM".
- **Watch computer battles in gosolo** (high): `gbGoSoloTest` (0x691208)
  is never written. Its only reader, in `advManager::DoCombat` (0x4ad470,
  events.cpp:5799), would play battles between two computer sides on the
  combat screen during "gosolo" (the chat command that hands your side to
  the AI) instead of resolving them.
- Every network message handler has a sender; none is orphaned.
- Reachable but one-sided: an allied computer player with a Marketplace
  that runs short asks its human ally for a gift ("%s would appreciate a
  gift of %s", `type_AI_player::make_gift`, 0x429110). Nothing lets the
  human answer.

### 2.3 Victory conditions the editor cannot make (hidden mechanic)

`eVCDefeatAllMonsters` (11) and `eVCSurviveTime` (12)
(conditiontype.h:43) are complete:
`VictoryConditionStruct::CheckForDefeatedMonsterWin` (0x5f2390) wins when no
monster is left on the map, `checkForTimeSurvival` (0x5f2810) wins after N
days, the map reader reads both and the scenario text describes both. The
map editor offers conditions 0-10 only. The game produces 11 and 12 from
hard-coded overrides in `NewSMapHeader::Read` (0x4c4390, game.cpp:6021),
for three Armageddon's Blade campaigns (ordinals 10-12, whose names in our
source are Festival, Fool and Fire):

- Festival, third scenario: defeat all monsters, normal victory off;
- Fool, third scenario: survive 112 days;
- Fire, first scenario: defeat all monsters, normal victory on.

A map file edited by hand to condition 11 or 12 would work. High.

### 2.4 Object and switch arms nothing produces

- **Market of Time** (object 50): named in ObjNames.txt, but no
  Objects.txt template, no arm in the visit switch
  `advManager::DispatchEvent` (0x4a84f0; its index table at 0x4aa95c sends
  50 to the default) and no code anywhere. Its picture ships, and one stands
  on the map "Titans Winter"
  ([more](unused-mechanics.md#5-the-market-of-time-stands-on-a-shipped-map)).
  High.
- **Creature Generator 2 and 3** (objects 18, 19): no templates;
  `game::RandomizeEvents` (0x4c0cc0) would stop on one with a developer
  message box "CREATURE_GENERATOR_2 found at X:%03d - Y:%03d - Z:%03d Please
  replace it with the appropriate single generator." High.
- Checked and **not** dead: the SoD variant templates 219, 220, 221, 223
  and 230 have no arms of their own, but `NewfullMap::readObjectType`
  (0x503780) turns them into garrison, abandoned mine, trading post, cursed
  ground and magic plains.
- **The cheat menu** (`/NWCGRAIL`, single player only;
  `HandleAppSpecificMenuCommands`, 0x4f4350): the handler accepts every
  artifact up to 143, but the menu, which dates from RoE, lists only up to
  126. Vial of Dragon Blood, Armageddon's Blade and all combination
  artifacts are handled but never offered. Command 47006 is an empty case
  with no menu item: a removed combat cheat. High.
- `combatManager::choose_creature_spell` (0x420d20) reads an uninitialized
  value on an arm no caller reaches; `game::ConvertObject` (0x4c9990) has a
  non-trigger arm its only caller never takes. High.

## 3. Data no code or map can produce

From Complete's `H3bitmap.lod` text tables and the traits tables in our
source. Row numbers are 0-based, as the game indexes them.

### 3.1 Bad luck

`army::CheckLuck` (army.cpp:2071, DC 0x475ec; inlined in retail) rolls
only when luck is positive: `if (luck > 0 && SRandom(1, 24) <= min(luck,
3))`. The damage code tests only the good-luck result. Negative luck is
still shown on the hero and creature screens, the Misfortune spell and the
artifacts that reduce enemy luck still lower it, and the computer player
still values it as halving damage (`AI_value_of_luck` 0x435960 with
`g_aiBadLuckValue`; `type_AI_spellcaster::get_fortune_value` 0x438490).
GENRLTXT row 45, "Bad luck descends on the %s", has no reader. The
Dreamcast body is the same one-armed check, so bad luck never had a combat
effect in any build we have. Cut mechanic; high. (Horn of the Abyss later
added it.)

### 3.2 Objects, artifacts, creatures, spells

| Entry | Evidence | Status, confidence |
| --- | --- | --- |
| Artifacts 141 Diplomat's Suit, 142 Mired in Neutrality, 143 Ironfist of the Ogre | artraits.txt: description "This is a kick-ass artifact.", no cost; disabled by `g_disabledArtifacts` (0x63b98c) in `InitializeArtifactTraitsTable` (0x44cd50); skipped by every random path and editor list; in no combination recipe (`g_combinationArtifactTable` 0x6938d8 has the twelve real ones); no Objects.txt entry (its artifacts stop at 140), but yellow placeholder pictures ship (`AVA0142.def` to `AVA0144.def`); artevent.txt still has pickup lines ("You trip over the Diplomat's Suit...") | three cut combination artifacts; high |
| Creatures 122, 124, 126, 128 "NOT USED (1)".."(4)" | zero stats, sprites `bad1`..`bad4`, level -1; every creature list filters level >= 0; no dwelling or town names them | placeholders, each just before a Conflux upgraded elemental (Ice, Magma, Storm, Energy). The base forms became the RoE neutral elementals 112-115, so these slots stayed empty: high on the data, likely on the reason |
| Creature 149, Arrow Tower | no sprite or sound name; its CRTRAITS row is a copy of the Ammo Cart's ("Unlimited ammunition.") | built by the siege code, never recruited; trivia, medium |
| The six AB neutrals (Azure, Crystal, Faerie, Rust Dragon, Enchanter, Sharpshooter) | `game::GetRandomMonster` (0x4c92c0) strikes 0x84..0x89 | never a random monster; they appear only where a map places them, from dwellings or banks; design, high |
| Spell 77 "Thunderbolt" | no code references id 77; the Thunderbird's strike in `army::do_post_attack` (0x440bc0) uses Lightning Bolt (17) and loads `LightBlt.wav` itself | unused creature-ability row; medium-high |
| Spells 70-80 (creature abilities) town chances | `town::initialize_spells` (0x5be600) and the shrine, scholar and pyramid randomizers loop `spell < 70` | weights never read; high |
| Titan's Lightning Bolt (57) | the only spell disabled by default, 0% in every town | comes only from Titan's Thunder; intentional |
| Obstacle names without templates (Brush, Bush, Hedge, Hill, Plant, Stalagmite, Tar Pit, Vine, Volcanic Vent, Willow Trees, Yucca Trees, and most of the 165-205 set) | ObjNames only | plumbing; high |

### 3.3 Towns and heroes

- **Text for a tenth town** (high): `InitializeSpecialBuildingText`
  (0x5b94e0) and `InitializeDwellingText` (0x5b9570) load ten factions of
  building text, but there are nine towns and the cost table
  (`town::InitializeBuildingCostsTables`, 0x5c14c0) has nine. The tenth
  block is a generic template ("Level 1 Creature Horde", "Shipyard",
  "Grail", "Resource Silo - additional resource ore each day", "Level N
  Creature Generator").
- **Unused biographies** (high): HeroBios has 163 rows for 156 heroes;
  `hero::getBiography` (0x4d8fb0) reads rows 0-155 and row 156 for a
  campaign hero with the custom campaign portrait.
  - Row 156 is General Morgan Kendal ("the only ruler of Erathia who
    allowed the capitol city of Steadwick to be captured"). The Dreamcast
    hero enum still has `eHeroGeneralKendal = 129`: a hero dropped from the
    playable roster.
  - Row 157, "Sir Christian is a notorious sissy boy. His father has all
    but given up on his son becoming a great and powerful warlord.", and
    row 158 (Ordwald, "an old, but powerful, warlock") are never shown.
  - Rows 159-162 read "Just a portrait". The seven extra portraits can be
    chosen in the map editor, without these texts.
- **HeroSpec.txt's middle column** (medium-high): the long bonus text
  ("Creature Bonus: Psychic Elementals", "+350 Gold each day") is loaded
  into `THeroSpecificAbility::m_mediumText` and never read.
- Building.txt's unread name column keeps developer names: "Tavern
  Upgrade" (Brotherhood of the Sword), "Mystic Garden" and "Rainbow"
  (Rampart), "Watchtower" and "Wall of Glyphic Knowledge" (Tower),
  "Ballista Works" (Stronghold), "Defense Cage" (Fortress); renames, not
  cut buildings.

### 3.4 Text

- advevent.txt rows 3-7, 9, 10: the priced and guarded artifact
  encounters of section 4.1.
- advevent.txt row 46: "{Dragon Utopia} This text is no longer used. If
  you see it, it is a bug."
- GENRLTXT 711/712 "The %s freezes in fear." replaced by 729 (Azure Dragon
  fear, `applyAzureDragonFear` 0x464d40); 538 (cursed ground) replaced by
  699/748; 670 "%s has failed to complete their quest in time. They have
  lost." unused next to the live 255.
- GENRLTXT rows with no reader found, all minor (medium: a computed index
  could reach one): 106 "%s surrenders, and gains safe passage for %d
  gold.", 236-241 alliance phrases, 465 "Bring %s to %s.", 504 "File
  Corrupted" (named once, in a branch that is never reached), 528 "Unknown
  player left the game!", 672 "Do you wish to play a saved game?".
- Serial.txt ("test", "test 2", "test 3") is loaded by nothing.

Checked and working, so not listed above: Crystal Dragon crystals, Rogue
spying, Nomad sand walking, Troll regeneration, Azure Dragon fear, the
Admiral's Hat, the pendants, Sir Mullich's speed bonus, all dwellings and
creature banks, every hero specialty kind and every creature spellcaster.

## 4. SoD 3.1 and Complete

The SoD 3.1 `/Od` build pairs with 11,508 of our functions, 9,019 of them
byte-equal at `/Od`. Most differences between it and Complete are code
shape (declaration order, accessors, temporaries), not rules. The ones that
matter to gameplay, and some that only look as if they do:

### 4.1 Priced and guarded map artifacts (RoE 1.0/1.1, removed by 1.4)

`RandomizeArtifact` runs once per plain (non-customized) artifact object
when a map starts (`game::RandomizeEvents`, 0x4c0cc0). It sets the price
field (`ArtifactPrices`, mapcell.h:207) that `advManager::DoEventArtifact`
(0x49f7e0, events.cpp:560) switches on.

**RoE 1.0 and 1.1** (US 1.0 at file offset 0xa4f47, US 1.1 at 0xb64d7,
and the German, Italian, Russian (Buka), Japanese 1.1a, Traditional Chinese
and 1999 demo builds) and the **Dreamcast port** (DC 0x0ab9d4, game.cpp:4524)
roll `Random(0, 99)` and use it:

| Roll | Price | What the hero meets (advevent.txt) |
| --- | --- | --- |
| 0-47 | free | the artifact |
| 48-53 | `const_artifact_requires_wisdom` | a hermit who gives it only to a hero with Wisdom |
| 54-59 | `const_artifact_requires_leadership` | a retired soldier who gives it only to a hero with Leadership |
| 60-79 | 2000, 2500 or 3000 gold, by artifact class (treasure, minor, other), plus `Random(0, 5)` as the resource | a leprechaun selling it (`PayForArtifact`: 2000 gold; 2500 gold + 3 of the resource; 3000 gold + 5) |
| 80-99 | `const_artifact_defended` | a guard: a random creature whose AI value is at most the artifact's cost, numbering (cost + value/2) / value; if no creature qualifies, free |

The RoE builds scan 118 creatures (0x76) for a guard; SoD's body scans 145
(0x91) when a game flag (`game+0x1f698`, presumably the expansion map
format) is set.

**RoE 1.4, Armageddon's Blade 2.1 and SoD 3.2** (offsets 0xbe50a, 0xbedca,
0xc0a8a) call `Random(0, 99)` and then only clear the price bits:
`mov eax,[esi]; and al,0xf0; mov [esi],eax`. Every artifact is free. The
1.4 readme, which lists the changes of 1.1 to 1.4, does not mention it.

**SoD 3.1's source still has the whole routine** (od:0x546f30, 682
bytes), with one line added after the roll:

```
00546f59  call   Random            ; Random(0, 99)
00546f61  mov    word ptr [ebp-4], ax
00546f65  mov    word ptr [ebp-4], 0   ; the roll is overwritten with 0
00546f6b  movsx  ecx, word ptr [ebp-4]
00546f6f  cmp    ecx, 0x30          ; 0 < 48: always free
```

With optimization VC6 folds that constant and drops every other arm, which
is the three-line body Complete's bytes show (game.cpp:3977:
`Random(0, 99); price = const_free_artifact;`). So this is not a
SoD-to-Complete change: the developers switched the feature off with one
line between RoE 1.1 and 1.4, and the dead code stayed in the source.
[retail-versions](../reference/retail-versions.md) describes the SoD body as
"a full guard-and-price routine in SoD and three lines in Complete"; the
`/Od` bytes show it was already disabled in SoD.

Dead in Complete as a result (high confidence; no other code writes
`artifact_info.price`):

- the `requires_wisdom`, `requires_leadership` and three `costs_*` arms of
  `DoEventArtifact`, with `DoArtifactSkillRequirement` and
  `PayForArtifact`;
- `FightForArtifact` (0x49ea40, events.cpp:333) for non-customized
  artifacts and its "guarded artifact" prompt;
- the computer player's valuation of priced and guarded artifacts
  (philai.cpp:905-920);
- advevent.txt rows 3-7, 9 and 10 (the hermit, soldier, leprechaun and
  guard texts).

The one way in would be an old saved game: `upgradeCellExtraInfo`
(mapcell.cpp:1041) keeps the guard fields of saves before version 25.
Whether Complete still loads such saves was not checked.

### 4.2 Witch huts: same rule, different code

`config/od_exceptions.tsv` says Complete "filters the witch hut skills
through the map mask" and SoD 3.1 (od:0x547970) "draws from every skill".
Its bytes say otherwise:

- the SoD body starts from the hut's own skill mask (all skills if it is
  empty);
- it drops the skills the map disables (`game+0x4e658`, `m_ssDisabled`);
- it rolls `Random(1, count)` and takes that set bit, or no skill if none is
  left.

That is the rule Complete's `randomize_witch_hut` (game.cpp:4186) has. The
difference is code shape: one counter for both loops, the count overwritten
by the roll. Complete's copy is inlined in `RandomizeEvents`, which is not
yet byte-exact (93.44%), so the comparison rests on our reconstruction.
Same behaviour; medium-high confidence.

### 4.3 Crossover heroes: same rule, reworked code

`SCampaign::findLatestCrossoverScenario` (customcampaign.cpp:2927) and its
caller `t_crossover_options::getText` are written differently in SoD 3.1
(od:0x4f5820, od:0x4eefd0): a const member indexing at every use, an
accessor for the score, the scenario variable reused. Both pick the
completed scenario with the highest completion order for the slot. No
gameplay difference found; high on the selection rule.

### 4.4 Command-line switches

SoD 3.1's `InterpretCommandLine` (od:0x58f330) has `/P<digit>` (debug
level) and `/K` (host network games without DirectPlay keep-alive) beside
`/I`, `/N` and `/S`. Complete keeps `/I`, `/N` (the `NWCGRAIL` cheat menu)
and `/S`. What `/P` controlled is in section 2.1.

### 4.5 Other differences

- **Chinese text:** six `font` functions step over double-byte characters
  (a byte above 0xa0 takes the next byte with it); the localizer's change,
  not Complete's.
- **Debug reports in SoD 3.1:** `widget::widget` reports an off-screen
  rectangle in a message box; `resource::dispose` has an `ostringstream`
  diagnostic; `DDBlit` and `DDRestoreSurfaces` call `OutputDebugStringA`.
  Debug-CRT builds only.
- **Dreamcast-only:** `del_Spr_from_Cache` and its 32 call sites exist only
  on the Dreamcast; no Windows build has them.
- **Not surveyed:** a systematic semantic comparison of every paired body.
  The `/Od` similarity score is low for many retail-exact functions, but the
  cases checked (for example `AI_VisitSirens`, 31.9%) turned out to be
  code shape with identical behaviour. A low score is not evidence of a
  rule change.

## 5. The `Retail bug:` list

Our source marks behaviour it reproduces on purpose although it is wrong
with a `Retail bug:` comment (`grep -rn "Retail bug" src include`: 81
comments, about 70 distinct bugs, since some cover one bug at two sites).
For each, the function and its callers were read to find where a player
meets it. None is labelled as a known community bug, because none could be
matched with certainty.

### 5.1 Visible in the game

| Bug | Function, VA | Where a player sees it | Confidence |
| --- | --- | --- | --- |
| Selling a backpack artifact pays the wrong price | `TSellArtifactWindow::ComputeTradeRatios`, 0x5ecdc0 (tradpost.cpp:2973) | Marketplace or Artifact Merchants, "sell artifacts", a hero with 6 or more backpack artifacts. Scroll the backpack, pick an artifact, pick a resource. The icon, the offer text and the removal use the scrolled slot; the price uses `get_backpack(slot)` without the scroll. You sell artifact A and are paid for whatever sits in that slot unscrolled, so a cheap artifact can fetch a relic's price | high |
| The Grail rumour ignores north/south | `game::SetSpecialRumour`, 0x4cd170 (game.cpp:9810) | Tavern rumour "The Grail may be found in the %s regions". Every test reads `ultimateX`, so only "northwestern" (west third), "southeastern" (east third) and "central" can appear, whatever the Grail's Y | high |
| "Defeat monster" victory text says "central" too often | `game::GetVictoryConditionText`, 0x5139e0 (newgame.cpp:270) | Scenario Information for a "defeat a specific monster" map. The north and south arms repeat X tests and are never reached, so a monster in the middle column is "central" even at the map's top or bottom edge | high |
| The first canned rumour is never told, rumours repeat early | `game::SetCannedRumour`, 0x4ccf20 (game.cpp:9699) | Weekly tavern rumour from randtvrn.txt. The slot marked used is not the one shown (the text is taken by the 1-based roll). Row 0 ("The Black Dragon may be stronger than a Titan, but not even a Titan could defeat an Archangel without help.") never appears, and a roll of 256 reads one entry past the table | high |
| The Speed label shows "Hit points remaining" help | `TViewArmyWindow::convertID2HelpID`, 0x5f46c0 (viewarmywindow.cpp:450) | Creature info window: hover over or right-click the word "Speed" | high |
| Enchanters judge every spell by the first stack only | `enchanterSpellHasTarget`, inlined in `army::castEnchanterSpell`, 0x447fe0 (army.cpp:4501) | Enchanters' turn in combat. The "is there a stack this spell helps" loop never advances, so buffs look only at the first friendly stack and Slow/Weakness only at the first enemy stack. Bloodlust is never chosen if the first friendly stack shoots, Cure only if it is damaged, and if no spell suits that one stack the Enchanters cast nothing | high |
| Cover of Darkness reveals instead of hiding over the network | `CAdvMgrNetMsgHandler::HandleNetMsg`, case `RS_RESET_VISIBILITY`, 0x405e30 (advmgr.cpp:380) | TCP/IP or DirectPlay game, a hero visits a Cover of Darkness. The visitor's machine shrouds radius 20 for the other teams; the other machines handle the message with `SetVisibility`, which reveals the area to the visitor's team, and shroud nothing. The copies of the game then disagree about the shroud. Dreamcast and Mac have the same handler | high |
| Handicaps are lost on reload | `SGameSetupOptions::save`/`load`, 0x4be140/0x4be260 (game.cpp:2944, 2977) | Start with a Mild or Severe handicap, save, load. The save writes the colours twice and never the handicaps, so the 15%/30% cut of mine income stops and Scenario Information shows "None". The reduced starting resources stay | high |
| Saves with 128 or more signs and bottles fail to load | `game::LoadSignPool`/`SaveSignPool`, 0x4b9070 (game.cpp:622) | The count is stored as a signed byte: 128-255 entries make a negative resize and the load fails or crashes; 256 or more wrap. Playing the map fresh works | medium-high |
| "Not enough disk space" on large disks | `get_available_disk_space`, 0x50c7a0 (misc.cpp:963) | Free space is computed in 32 bits, i.e. modulo 4 GiB. Under 5 MiB of remainder the main menu warns and quits; under 1 MiB every save is refused. On a modern disk it fires seemingly at random | high (arithmetic) |
| Kingdom Overview Page Down / End with 1-3 heroes or towns | `TOverviewWindow` handler 0x521960, rows built by `game::SetupDynamicStuff` 0x51bd50 (overview.cpp:2882) | The top row is clamped to `count - 4` with no lower bound and goes negative; rows are read from before the list: wrong rows, garbage or a crash. The scroll bar clamps correctly | medium |
| Teal and Pink computer players get no difficulty movement bonus | `hero::GetMobility`, 0x4e4990 (hero.cpp:5859) | On Expert and Impossible, computer heroes get +75 movement (+50 more for Explorers), but the test is `playerOwner < 6`, so the 7th and 8th colours never do. Possibly intended | high on the code |
| Random-map descriptions name the wrong towns | `type_random_map_generator::writeMapHeader`, 0x549cb0 (rmg.cpp:11027) | "Red town choice is ..." uses `g_rmgTownNames[player]`: Red is always Castle, Blue Rampart, and so on | high |
| Random map generator crash while drawing rivers | `routeRiverBedTowardExit`, 0x548df0 (rmg.cpp:10600) | Generating a random map: the river code tests the target flag of the last tile inspected, which may not have been reached, then walks a missing predecessor. The project's RMG oracle hit it 137 times in 100,000 maps ([rmg-undefined-behavior](../reference/rmg-undefined-behavior.md)) | high |
| Random-map description overflow | `writeMapHeader` (rmg.cpp:10960) | 8 human players, each with a fixed town, need 525 bytes in a 500-byte buffer. Calculated, not run | medium |
| Quick view during a network abort | `CNetMsgHandler::CheckHandleNet`, 0x557860 (remote.cpp:2715) | Network game: right-click quick view while a "player won/lost" abort is pending writes through a null pointer | low |
| TCP/IP address line | `GetIPAddress` in `OnTCP`, 0x5113f0 (multiplayerwindow.cpp:1481) | If UDP port 2000 is taken (a second copy running) the "your IP address" line is missing; if `gethostbyname` fails the game crashes entering TCP/IP | medium |
| Random-map team count | singleselectionwindow.cpp:5420, 0x5860e0 | More computer teams than computer players are clamped to the human count | medium |

**The computer player** (visible only as odd decisions; high on the
code, low on how noticeable):

- the battle predictor never resets `value` per creature, so it overrates
  mass-damage spells (`cast_mass_damage_spell`, ai_combat.cpp:624);
- Fire Wall and moat danger use the lowest attack as both attack and
  defence (`mark_firewalls`, `markMoat`, 0x4214f0, 0x421590);
- teleport attacks on two-hex enemies consider only the front hex
  (`searchArray::mark_teleport`, 0x4b2ff0);
- a town with one creature stack gets no gold reserve (`size() - 2` on an
  unsigned, 0x429ad0);
- shooter splitting passes 5 x the strongest enemy stack's value through a
  `short` (`split_armies`, ai_player.cpp:2766);
- a friendly hero's distance adjustment is tested backwards and wraps
  (0x42f570);
- with the second tavern slot empty, hiring reads an uninitialized value
  (ai_player.cpp:4356);
- the "leave one-use objects to a closer hero" table marks object ids 0-36
  instead of the listed one-use types (`type_AI_initializer`, table
  0x660540), so resources (79), scrolls (93) and treasure chests (101) are
  not treated as one-use;
- a seer hut's luck reward is priced as a resource reward
  (`TSeerReward::getValue`, 0x573a70).

### 5.2 Visible in the editors

- Map editor, 1/4 zoom: player-colour flags step by 2 pixels where the
  other quarter-size loops step by 4, so flags are drawn too wide
  (`CSpriteFrame::DrawAdvObjWithFlagScaled25`, cspriteframe.cpp:3751); a
  partial shadow run does not advance, smearing shadows
  (`DrawAdvObjShadowScaled25`, cspriteframe.cpp:3871). Medium.
- Map editor panner, horizontal-only mode: dragging past the east edge
  subtracts the height instead of the width (`TPannerCtrl::_track`,
  h3maped 0x493d50). Medium.
- "Is this text blank" checks pass `char` to `isspace`, so accented or
  Cyrillic names index before the CRT's table: map validation, rumour,
  town, timed event and hero text import (MapValidation.cpp:64,
  Rumor.cpp:55 and others). The effect depends on the bytes there. Low.
- The random map generator bugs of 5.1 are in the editor's copy too.

### 5.3 Not visible with shipped data

About forty more are latent:

- axis mix-ups that are harmless because maps are square (`InMapArea`,
  `ValidMove`, `setup_shipyards`, Grail placement, the monthly monster
  spawn);
- paths no shipped data reaches (`ShowSpellMessage`'s default arm,
  `get_new_hero` returning 156, `font::LineWidth` on a newline, the MP3
  resume table's 51st track);
- random map generator rules hidden by the shipped templates, and two
  that matter only for an RoE-format random map, which Complete makes only
  in a network game with an RoE player: Fortress guards are banned where
  Conflux was meant, and a Diamond Golem guard can be chosen regardless of
  the zone;
- leaks and double frees (the campaign window's 14 Bink handles,
  `LODFile::clear`, `delete` versus `delete[]` in both editors);
- overruns that need hand-edited input (the registry network name).

The full write-up of every comment, with the situations, is not kept in
the repository; each `Retail bug:` comment in the source explains its own
case.

## Full working notes

The sections above summarise the survey's working notes, kept in full beside
this page:

- [Retail bugs](dead-code/retail-bugs.md): every `Retail bug:` comment, with
  the in-game situation, function and address.
- [Unreachable branches](dead-code/unreachable.md): constant conditions,
  removed command-line switches, debug-level code, victory conditions the
  editor cannot create.
- [Unused data](dead-code/unused-data.md): traits and text rows no code or
  map can produce (the tenth town's building text, placeholder artifacts,
  empty creature slots, unseen biographies, `Building.txt`'s reference-only
  developer names).
- [SoD 3.1 and unreferenced functions](dead-code/sod-and-unreferenced.md):
  the priced map artifacts across releases, `DoLuck`, and the 152 named
  game functions nothing calls.
