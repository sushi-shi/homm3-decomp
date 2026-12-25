<!-- Full working notes behind ../dead-code.md (lane DC, 2026-12-10). -->

# Unused data: traits and text tables (survey item 3)

Sources: Complete's `H3bitmap.lod` text tables (complete-us-platinum, byte-identical
to the EU 2000 disc; extracted with `homm3-orig/data/lod.py`), our reconstructed
game/editor C++ (retail-exact for nearly every function cited), the Dreamcast
symbol evidence (`homm3 dreamcast`). "No code reads it" means: no reference in
`src/` or `include/` of the game, map editor or campaign editor, checked by
enumerator and by numeric index. Indices below are 0-based table rows as the
game indexes them.

## Player-relevant highlights

| What | Where | Status | Confidence |
| --- | --- | --- | --- |
| **Bad luck never happens.** "Bad luck descends on the %s" exists, the AI prices bad luck as halving damage, but the combat roll only ever fires for positive luck | GENRLTXT 45; `army::CheckLuck` (DC 0x0475ec, inlined); `AI_value_of_luck` 0x435960, `type_AI_spellcaster::get_fortune_value` 0x438490 | cut mechanic (text + AI model survive) | high |
| **Market of Time** (object type 50): a name, an enum value and a picture, no behaviour | ObjNames.txt 50; `MARKET_OF_TIME = 50` (adventureobjecttype.h, Dreamcast roster) | cut object | high |
| **Two- and three-creature dwellings** (Creature Generator 2/3, types 18/19): no templates; a map containing one pops a developer message box | `game::RandomizeEvents` 0x4c0cc0: "CREATURE_GENERATOR_2 found at X:.. Please replace it with the appropriate single generator." / "Invalid Generator" | cut object, debug leftover | high |
| **Three placeholder artifacts** 141 Diplomat's Suit, 142 Mired in Neutrality, 143 Ironfist of the Ogre: description "This is a kick-ass artifact." | artraits.txt rows 141-143; `g_disabledArtifacts` 0x63b98c in `InitializeArtifactTraitsTable` 0x44cd50 | cut combination artifacts | high |
| **Four empty creature slots** 122, 124, 126, 128 ("NOT USED (1)".."(4)", sprites `bad1`..`bad4`, level -1) between the Conflux upgraded elementals | CRTRAITS rows 122-128; `g_creatureTypeTraitsStorage` 0x6703b8 | placeholders | high (meaning: likely) |
| **A tenth town's building text** ("Level 1 Creature Horde", "Level 1 Creature Generator", ... "Grail", "Resource Silo") is loaded for a faction that does not exist | BldgSpec rows 99-109, Dwelling rows 126-139; `InitializeSpecialBuildingText` 0x5b94e0, `InitializeDwellingText` 0x5b9570 | template/placeholder data | high |
| **Unused hero biographies**: "Sir Christian is a notorious sissy boy...", Ordwald the old warlock; General Morgan Kendal (a cut RoE hero) only appears for a campaign's custom portrait | HeroBios rows 156-162; `hero::get_biography` 0x4d8fb0 | joke/cut text | high |
| **Guarded and for-sale map artifacts** (hermit wants Wisdom, soldier wants Leadership, leprechaun sells for 2000-3000 gold, Cerberi guard it) cannot occur in Complete | advevent 3-7, 9-10; `RandomizeArtifact` (inlined in RandomizeEvents) always sets the price to free | SoD feature removed in Complete (see item 4) | high |
| The six Armageddon's Blade neutrals (Azure/Crystal/Faerie/Rust Dragon, Enchanter, Sharpshooter) are never chosen for a random monster | `game::GetRandomMonster` 0x4c92c0 | design rule (data the roll cannot produce) | high |

## Creatures (CRTRAITS.TXT, `akCreatureTypeTraits[150]`)

- **Rows 122, 124, 126, 128, "NOT USED (1)".."NOT USED (4)".** All stats 0; the
  static half of the row (`g_creatureTypeTraitsStorage`, creaturetype.cpp)
  gives them `TOWN_CONFLUX`, level **-1**, sound prefix and sprite `bad1`..`bad4`.
  Every consumer that enumerates creatures filters `level >= 0`
  (map editor `ArmyDlg`, `EditCreatureStackDlg`, `EditRewardDlg`,
  `MapSpecsVictoryCondPage`, `rmg.cpp` 4480/4601/7028; campaign editor
  `ScenarioPropsCrossoverPage`, `EditStartingBonusDlg`), and
  `game::GetRandomMonster` drops any id whose level is outside the requested
  range, so -1 is never rolled. No dwelling (`gCreatureGenerator1Types`
  0x63d570) or town (`gDwellingType`) names them. Reading: each slot sits just
  before one Conflux upgrade (123 Ice, 125 Magma, 127 Storm, 129 Energy), where
  every other creature has its base form. The Conflux base elementals are the
  RoE neutral Air/Earth/Fire/Water Elementals at 112-115, so the reserved base
  slots stayed empty. Cut content, not a cut creature: nothing else (name,
  text, art) exists for them. Confidence high (data), likely (interpretation).
- **Random monsters never include the six AB neutrals.** `GetRandomMonster`
  strikes 0x84..0x89 (Azure, Crystal, Faerie, Rust Dragon, Enchanter,
  Sharpshooter) on every expansion map, and everything from Pixie (0x76) up on
  a RoE-format map; in a SoD campaign from Crag Hack's onward it also strikes
  the ten Conflux-only creatures. These creatures appear only when a map maker
  places them, from their dwellings, or from banks/events. Intentional design,
  high confidence.
- **Row 149, Arrow Tower**: no sprite or sound name in the static row
  (`""`), and its CRTRAITS row is a copy of the Ammo Cart's (cost 1000, the
  ability text "Unlimited ammunition."). The tower is built by the siege code,
  never recruited; the text is not shown for it in play as far as the
  creature-info path goes. Trivia, medium confidence on "not shown".
- Data reuse (trivia): the Rogue's sound prefix is `agrm` (the Gremlin's) and
  the Sharpshooter's is `hcrs` (the Marksman's).

## Artifacts (artraits.txt, `akArtifactTraits[144]`)

- **141 Diplomat's Suit, 142 Mired in Neutrality, 143 Ironfist of the Ogre.**
  Class R, no cost, a single slot each (torso / torso / right hand), the
  description "This is a kick-ass artifact." for all three; artevent.txt keeps
  pickup lines for them ("You trip over the Diplomat's Suit, dust it off..."),
  so they were meant to be findable. `InitializeArtifactTraitsTable`
  (0x44cd50) marks exactly these three `m_disabled` from `g_disabledArtifacts`
  (0x63b98c). Every random path skips disabled artifacts
  (`game::GetRandomArtifactId` 0x4c94d0, `philai.cpp` 2670, the random map
  generator `rmg.cpp` 11593/11604/11829), and the map and campaign editors
  hide them from every list (`EditArtifactDlg`, `SelectArtifactDlg`,
  `MapSpecsArtifactsPage`, `MapSpecsVictoryCondPage`, `EditRewardDlg`,
  `MapValidation`, `ScenarioPropsCrossoverPage`, `EditStartingBonusDlg`).
  They are in no combination recipe (`g_combinationArtifactTable` 0x6938d8
  lists only the twelve real ones, 129..140), have no ability code, and
  Objects.txt has no adventure-map sprite for them (artifact templates stop at
  subtype 140). Names suggest three more combination artifacts (diplomacy, a
  neutrality/alignment one, an Ogre weapon set) that were cut before SoD
  shipped. High confidence.
- Spell Book (0), Spell Scroll (1), Grail (2) and the four war machines (3-6)
  are class S, reached only through their own mechanics; not dead.
- Titan's Lightning Bolt (spell 57) is the only spell with the
  disabled-by-default flag 0x2000 (`spelldefs.cpp` row 57) and a 0% chance in
  every town, so it comes only from Titan's Thunder. Intentional.

## Spells (SPTRAITS.TXT, `akSpellTraits[81]`)

- **Row 77 "Thunderbolt"** (a creature-ability row, sample `LightBlt.wav`):
  nothing references id 77. The Thunderbird's strike in `army::do_post_attack`
  (0x440bc0) uses **Lightning Bolt (17)** for the work check, the damage
  modifier, the name in the combat log, and loads `LightBlt.wav` itself. So
  the creature-effect row meant for it is never used. Medium-high confidence
  (searched by enumerator, literal and hex).
- Rows 70-80 (Stone Gaze .. Acid Breath) carry non-zero town chances (12/13 or
  1) and levels 0-5, but `town::initialize_spells` (0x5be600), the Pyramid,
  scholar and shrine randomizers all loop `spell < kNumSpells` (70), so those
  weights are never read. Harmless leftover, high confidence.

## Adventure objects (ObjNames.txt / Objects.txt / `adventureobjecttype.h`)

- **50 Market of Time.** In the Dreamcast-era roster (`MARKET_OF_TIME = 50`),
  named in ObjNames.txt, but: no Objects.txt template (the editor cannot place
  it), no case in `advManager::DispatchEvent` (0x4a84f0, the visit switch),
  no randomizer, no text in any table, no Dreamcast function (`homm3
  dreamcast find Market` lists only marketplaces/black markets). The name is
  all the code keeps. Its picture ships, and one stands on the map "Titans
  Winter" ([more](../unused-mechanics.md#5-the-market-of-time-stands-on-a-shipped-map)).
  Heroes II has no object of this name, and nothing in this
  code says what it did. Cut object, high
  confidence that nothing implements it.
- **18/19 Creature Generator 2/3** (multi-creature dwellings): no templates.
  `game::RandomizeEvents` (0x4c0cc0) shows a `MessageBoxA` "Invalid
  Generator" with "CREATURE_GENERATOR_2 found at X:%03d - Y:%03d - Z:%03d
  Please replace it with the appropriate single generator." (and the same for
  _3). Only type 17 (single) and type 20 (four-creature: Elemental Conflux,
  Golem Factory) exist. Cut object type with a developer-facing error.
- **Obstacle types without templates**: 114 Brush, 115 Bush, 122 Hedge,
  123 Hill, 138 Plant, 152 Stalagmite, 154 Tar Pit, 156 Vine, 157 Volcanic
  Vent, 159 Willow Trees, 160 Yucca Trees, and of Complete's second obstacle
  set 165-205 every type except 177 (Lake) and 199 (Trees). Their names exist
  (ObjNames) and the editor's find patterns pair them, but no map object uses
  them. Plumbing, high confidence.
- 1 and 40 have empty names (unused ids); 3 Anchor Point is a runtime marker
  (set by `mapcell.cpp` on coast squares), not a placeable object.

## Town buildings (Building.txt, BldgSpec.txt, Dwelling.txt)

- **A tenth faction.** `InitializeSpecialBuildingText` and
  `InitializeDwellingText` load 10 x 11 and 10 x 14 rows into
  `gSpecialBuildingNames[10][11]` / `gDwellingNames[10]...`, but
  `kNumTownTypes` is 9 (Castle..Conflux; TownType.txt and TownName.txt's 144 =
  9 x 16 names agree), and `town::InitializeBuildingCostsTables` (0x5c14c0)
  reads costs for 9 towns only. The tenth block is a generic template: "Level
  1..5 Creature Horde", "Shipyard", "Grail", "Resource Silo - additional
  resource ore each day", "Level 1..7 Creature Generator" / "Upg. Level N
  Creature Generator". No town type 9 exists, so nothing ever shows it.
  Placeholder data, high confidence.
- Building.txt's "reference only" name column (not read by the game) keeps
  developer names: Castle "Tavern Upgrade" (Brotherhood of the Sword), Rampart
  "Mystic Garden" and "Rainbow" (Fountain of Fortune), "Treefolk Horde",
  Tower "Watchtower", "Wall of Glyphic Knowledge", Stronghold "Ballista
  Works", Fortress "Defense Cage", "Siege Defense", "Siege Attack"; Conflux's
  special slots 3 and 5-8 are labelled "never used"/"unused". Trivia; these
  are renames, not cut buildings.

## Heroes (HOTRAITS, HeroBios, HeroSpec)

- **HeroBios rows 156-162** are loaded (`InitializeHeroBioText` 0x5b9680
  reads 163) beside 156 heroes. `hero::get_biography` (0x4d8fb0) indexes the
  table by hero id (< 156), plus row 156 for a campaign hero whose portrait is
  `GENERAL_KENDAL_PORTRAIT` (= 156). EVIL1.H3C map 3 assigns that portrait
  to Gen. Kendal. Dragon’s Blood maps 3 and 4 assign portrait 158 to
  Ordwald. The campaign uses that portrait in `hero::Deallocate`.
  - 156 "General Morgan Kendal ... the only ruler of Erathia who allowed the
    capitol city of Steadwick to be captured" is shown only in that campaign
    case. The Dreamcast hero enum had `eHeroGeneralKendal = 129` (`kNumHeroBios
    = 130`), i.e. a hero dropped from the playable roster;
  - 157 "Sir Christian is a notorious sissy boy. His father has all but given
    up on his son becoming a great and powerful warlord." and 158 Ordwald ("an
    old, but powerful, warlock") are never displayed (the real Christian, id 6,
    has his own frontiersman bio);
  - 159-162 read "Just a portrait".
  The seven extra portrait records (`g_heroTraitsStorage` rows 156-162:
  HPL129Mk, HPL002Sh, HPL132Wl, HPL133Nc, HPL134Nc, HPL135Wi, HPL136Wi) are
  selectable as portraits in the map editor (`kNumHeroPortraits` = 163), but
  their bios are not shown for them. High confidence.
- **HeroSpec.txt column 1** ("Bonus (long)", e.g. "Creature Bonus: Psychic
  Elementals", "+350 Gold each day") is copied into
  `THeroSpecificAbility::m_mediumText` (+0x20) by the loader (hero.cpp 469)
  and nothing reads it; the game shows column 0 (short) and column 2 (right
  click). Kalt's truncated "Creature Bonus:" is therefore invisible.
  Medium-high confidence.

## Text tables

- **GENRLTXT 45 "Bad luck descends on the %s"** has no reader.
  `army::CheckLuck` (DC 0x0475ec; inlined) rolls only `if (luck > 0 &&
  SRandom(1, 24) <= min(luck, 3))` and sets `iLuckStatus = 1`; the damage code
  tests only `iLuckStatus > 0` (army.cpp 2524). Negative luck therefore does
  nothing in combat, though the hero/army screens show it, Misfortune and
  the Spirit/Hourglass artifacts change it, and the AI still values it:
  `AI_value_of_luck` uses `g_aiBadLuckValue` (-0.0122) and
  `get_fortune_value` prices "the HALF damage the stack's standing NEGATIVE
  luck is costing it". The Dreamcast `CheckLuck` is the same small one-armed
  body (164 bytes). Cut mechanic, high confidence. (HotA later added it.)
- **GENRLTXT 711/712 "The %s freezes/freeze in fear."**: superseded by 729
  "Fear of the %s causes the %s to freeze.", which
  `combatManager::applyAzureDragonFear` (0x464d40) uses. Old text.
- **GENRLTXT 538** ("Winds from the surrounding 'cursed ground' sap your
  mystical energies...") superseded by 699/748. Old text.
- **GENRLTXT 670** "%s has failed to complete their quest in time. They have
  lost.": the time-limit defeat uses 255; 670 looks like the unused
  other-player variant (cf. the REMOTE_PLAYER_* victory formats 650-654).
- Other GENRLTXT rows with no reader, all plumbing: 0 (table title), 106 "%s
  surrenders, and gains safe passage for %d gold.", 144/145 "resist(s)",
  236-241 alliance phrases ("You and your allies ", "the enemy alliance of
  "...), 340 "%s, Level %d", 349 " (Seeks %s)", 427-429 "artifact(s)", "of
  each resource", 465 "Bring %s to %s.", 504 "File Corrupted", 528 "Unknown
  player left the game!", 602 "Castle", 672 "Do you wish to play a saved
  game?". Medium confidence (a computed index could reach one; none found).
- **advevent.txt 46** "{Dragon Utopia} This text is no longer used. If you
  see it, it is a bug." Self-documenting dead line.
- **advevent.txt 3-7, 9, 10** (hermit gives the artifact to a wise hero,
  retired soldier to a true leader, leprechaun sells for 2000 / 2500 + 3 / 3000
  + 5 of a resource, Cerberi or a named monster guard it): read by
  `advManager::DoEventArtifact` (0x49f7e0) / `FightForArtifact` (0x49ea40),
  but Complete's `RandomizeArtifact` (Mac 0x0d6580, inlined into
  `game::RandomizeEvents`) does `Random(0, 99); price = const_free_artifact;`
  for every non-custom artifact, and no other code sets `artifact_info.price`.
  The Dreamcast/SoD body (DC 0x0ab9d4, 712 bytes) distributes the roll into
  those prices (e.g. < 48 free, < 54 Wisdom, < 60 Leadership, ...). So in
  Complete these encounters never happen; the texts and both handlers' arms
  are dead (GENRLTXT's guarded-artifact prompt too). SoD-to-Complete change;
  details belong to item 4. High confidence.
- **Serial.txt** (22 bytes: "test", "test 2", "test 3") is loaded by no
  program. Debug leftover.

## Checked and not dead

Crystal Dragon crystal generation (game.cpp 521/559), Rogue spying
(`hero::getIdentifyLevel`), Nomad sand walking (findpath/cursor), Troll
regeneration, Azure Dragon fear, Admiral's Hat movement conversion
(`DoEventAnchor`, boat boarding), the eight pendants, Speculum/Spyglass and the
other single-reference artifacts, Sir Mullich's speed specialty (kind 5 in
`get_combat_speed_bonus`), all 80 dwelling subtypes and the seven creature
banks.

## The /Od objects' data against ours (lane FE, 2026-12-11)

Two comparisons of the unoptimized SoD 3.1 image's data with our units
compiled `/Od /ZI` (`build/od-build/obj`), both read-only:

- **Layout.** Each data symbol of ours whose /Od address the pairing knows
  (83 of 261 non-COMDAT `.data` symbols, 68 of 279 `.rdata`, 412 of 1,583
  `.bss`) gives its unit a base address; inside a unit, two located symbols
  that lie further apart in the /Od image than in our object would mean data
  between them that our source lacks. No `.data` or `.rdata` pair differs.
  `.bss` differs in 32 places. Of the eleven gaps of 4 to 64 bytes checked
  for references, six are read by code the pairing knows (static
  initializers, guard variables, `CheckDoMain`, `OpenBink` and
  `NextBinkFrame`), so they are ordering or a variable ours spells
  elsewhere, and five are referenced by nothing in the image (advmgr
  od:0x81d4dc, game od:0x8243a0, townmgr od:0x83b978 and od:0x83b9d8,
  singleselectionwindow od:0x82e904): neither a type nor a name can be
  recovered for those. The 21 larger differences lie among local statics
  and tables whose sizes changed in Complete (creaturetype, herodefs,
  objecttype, rmg, rmg_terrain, resourcemanager) and were not examined one
  by one. The incremental link pads every object's contribution by about a
  fifth, so an object's tail cannot be checked this way.
- **Strings.** Every string a game-range /Od function references and none
  of our objects contains. Apart from the localizer's font code (`HZK12`,
  `HZK24h`, "Init Font Error"), the build date and the two `__FILE__`
  paths, they are:

| /Od function | Strings | What it is | Status |
| --- | --- | --- | --- |
| `CheckTextResource` od:0x6c82a0 (25 calls from the array-text loader od:0x6c7710), `CheckSpreadsheetResource` od:0x6c7460 (24 calls from `InitializeHelpText` od:0x6c64d0) | "Something is wrong with a text resource. Either a row was inserted or deleted, or text that should never change was changed.", "File '", "' - Line ", ", Column ", "Expecting: \"", "Found: \"" | Each loader names its table ("Moat Names", ...) and a line it expects; a mismatch pops a message box. Complete has neither the strings nor the calls | not restored: debug-build validation, 49 call sites |
| od:0x580180, called once from `LoadGameData` | "The numbers under 'Probability of gaining a secondary skill' should add up\nto 112 for the %s, but they add up to %d." and three more | Sums the hero-class probability columns after the traits load | not restored |
| `DoSinglePlayerWindow` od:0x58ec30 | "The map '%s' has an incompatible format. ..." | recorded on the function (kb.cpp) | SoD 3.1, replaced in Complete |
| `DDBlit` callees od:0x72c510, od:0x72ca10; `AppWndProc` callee od:0x72ecf0 | "DDBlitToFront: DDERR_SURFACEBUSY\n", "AppPaint: ps.rcPaint - left = %d, ..." | `OutputDebugString` traces of the debug build | not restored |
| od:0x5ee340..0x5ee560 (profile) | "%7i msec, %5i hits: %s" | The marker, scope timer and report share the vector constructed at 0x5ee2a0. Complete constructs the corresponding vector at 0x52bda0. | restored in [profile.cpp](../../../src/Game/profile.cpp) |
| `File::Rename` od:0x72b070 | "Access to file to rename was denied" | the failure text our body had guessed | restored (winfile.cpp) |
| `createRandomMapOptionWidgets` | "adopb2b.def" | a button sprite Complete's body does not name | open (singleselectionwindow is another lane's) |
