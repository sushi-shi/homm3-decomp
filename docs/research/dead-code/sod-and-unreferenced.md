<!-- Full working notes behind ../dead-code.md: SoD-vs-Complete and unreferenced-function sections (lane DC, 2026-12-10). -->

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
  50 to the default) and no code anywhere. High.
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
| Artifacts 141 Diplomat's Suit, 142 Mired in Neutrality, 143 Ironfist of the Ogre | artraits.txt: description "This is a kick-ass artifact.", no cost; disabled by `g_disabledArtifacts` (0x63b98c) in `InitializeArtifactTraitsTable` (0x44cd50); skipped by every random path and editor list; in no combination recipe (`g_combinationArtifactTable` 0x6938d8 has the twelve real ones); no map sprite (Objects.txt artifacts stop at 140); artevent.txt still has pickup lines ("You trip over the Diplomat's Suit...") | three cut combination artifacts; high |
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
  Corrupted", 528 "Unknown player left the game!", 672 "Do you wish to play
  a saved game?".
- Serial.txt ("test", "test 2", "test 3") is loaded by nothing.

Checked and working, so not listed above: Crystal Dragon crystals, Rogue
spying, Nomad sand walking, Troll regeneration, Azure Dragon fear, the
Admiral's Hat, the pendants, Sir Mullich's speed bonus, all dwellings and
creature banks, every hero specialty kind and every creature spellcaster.

