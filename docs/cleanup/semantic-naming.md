# Semantic naming audit (lane S)

This audit checks project-chosen names against everything the program does
with them. It follows the HoMM2 naming pass. Each entry gives the old
reading, the actual meaning, the evidence (every writer and reader, strings,
native evidence) and what changed in the source. Retail behaviour that looks
like a bug stays as it is, and the source says so in a comment.

[Coverage of the names we chose](#coverage-of-the-names-we-chose-lane-naming-2026-12-19)
at the end says how to list every name without a native spelling, with
its decision and what would settle an open one.

Only names without a proven native spelling are in scope. A Dreamcast, Mac,
Loki or retail-symbol spelling is kept even where its meaning is narrower or
different, and the source gets a comment instead. Anchors are function and
member names, because line numbers move.

Leads come from reading and from a libclang scan of the game's translation
units. The scan flags three patterns:

- an enumerator compared with, or assigned to, an expression typed with
  another enum;
- a cast of an enumerator to another enum;
- a loop bounded by one count constant that indexes an array sized by
  another count of the same value.

Text resources were read from the Loki release's `h3bitmap.lod`.

## Heroes

### The +50 movement personality is the Explorer
- **Old reading:** `hero::AI_PERSONALITY_AGGRESSIVE` (2). Its comment said
  the spelling followed "the h3m roster (0 pacifist, 1 friendly,
  2 aggressive, 3 explorer)".
- **Actual:** `playerData::personality` is not read from the map.
  - Game setup gives every human personality 3 and every computer
    `Random(0, 2)`.
  - The thieves guild prints it through `g_personality`, which loads
    ARRAYTXT's `cPersonality` rows: Warrior, Builder, Explorer, Human.
  - So `hero::getMobility`'s extra +50 for an AI player on hard
    difficulty goes to Explorers.
  - The map file's behaviour roster (the editor's
    `TPlayerInfo::TBehaviorType`: Random, Warrior, Builder, Explorer) is
    a different domain. The roster the comment quoted is neither.
- **Changed:** `AI_PERSONALITY_EXPLORER`, with the evidence in its comment.
  The enum-reuse row follows.
- **Later (lane S2):** game setup's `personality = 3` became
  `hero::AI_PERSONALITY_HUMAN`. `game::newMap` was exact.

### `m_artifactSlotCounts` counts locked positions
- **Old reading:** a per-slot-class count of artifacts. The comment said
  "UI asks whether a slot is reserved".
- **Actual:** for each slot class, the positions that assembled
  combination artifacts lock.
  - Equipping a combination adds one for every component except the
    first one of the combination's own class, and `remove_artifact`
    subtracts the same.
  - `canEquipArtifactInEmptySlot` refuses a class whose free positions
    the locks already fill.
  - `THeroScreenWindow::update_slot` and `swapManager::UpdateSlot` draw
    that many empty positions of the class with artifact frame 0x91, the
    lock.
  - The member is retail-only: the Dreamcast build has no combination
    artifacts.
- **Changed:** `m_lockedSlotCounts`, and `canEquipArtifactInEmptySlot`'s
  `worn` became `locked`.
- **Native, kept:** `TArtifactTraits::m_allowableSlotMask` is the
  Dreamcast spelling of what Complete made a slot-class index. Its
  comment already says so.

### Resource specialties read through the skill view
- **Old reading:** `game::calculate_production` and `hero::getEstatesBonus`
  compared a resource specialty's subject as `m_skill` (a
  `TSecondarySkill`) with `WOOD..GEMS` and `GOLD`. The second one needed
  a cast to do it.
- **Actual:** `THeroSpecificAbility`'s union holds a skill, creature,
  resource or spell according to `m_type`. Its raw view is `m_subject`.
- **Changed:** both read `m_subject`.
- **Not changed:** the specialty table's resource literals (`{ 6 }`) are
  lane C's.

### Specialty kind 5 is the speed specialty
- **Old reading:** `eHeroAbilityKind5`, an ordinal placeholder. Its
  comment called the role unattested.
- **Actual:** the Speed specialty.
  - `hero::get_combat_speed_bonus` adds +2 to every creature's speed when
    the hero's specialty is kind 5, and never reads the subject.
  - The specialty table has one kind-5 row, hero 144: Sir Mullich, whose
    specialty is +2 speed to all units.
  - The Dreamcast and Loki rosters end before the Shadow of Death heroes,
    so no native name exists.
- **Changed:** `eHeroAbilitySpeed`, and the enum-reuse row follows.

### `canEquipArtifactInEmptySlot` only tests
- **Old reading:** hero.h called it "the actual equip attempt
  hero::canReplaceArtifactInSlot wraps".
- **Actual:** it changes nothing and returns whether the artifact fits the
  slot (or any slot, for -1), counting locked positions.
  `canReplaceArtifactInSlot` does the removing and re-equipping around
  it.
- **Changed:** the comment only. The name already fits.

## Combat

### The victory dialogs' rows are `RES_ARTIFACT` and `RES_SPELL`
- **Old reading:** command.h's `EVictoryDialog` had
  `VICTORY_DIALOG_ARTIFACT_ROW` (8) and `VICTORY_DIALOG_SPELL_ROW` (9),
  described as row kinds continuing `EGameResource` past `NUM_RESOURCES`.
- **Actual:** they are the native `EGameResource` picture kinds that every
  `type_dialog_resource` carries.
  - `showLootedArtifacts` stores `RES_ARTIFACT`, and `showEagleEye`
    stores `RES_SPELL`.
  - `type_dialog_icon::set` draws both kinds, as it does for every other
    caller.
- **Changed:** both sites spell `RES_ARTIFACT` and `RES_SPELL`.
  `EVictoryDialog` keeps only its page size, and the ledger rows follow.

### The stack facings are left and right
- **Old reading:** army.h's `EFacing` had `FACING_ATTACKER` (0) and
  `FACING_DEFENDER` (1), "bootstrap inventions".
- **Actual:** 0 faces left and 1 faces right, so each name sat on the
  other side's facing.
  - `army::initialize` stores `facing = 1 - side`: the attacker (side 0)
    starts at 1.
  - `army::Turn` plays `cs_turn_lf` then `cs_turn_fr` going from 0 to 1.
  - `Attack`, `fly` and `path` turn a stack whose target lies on the
    other side: to the right of a stack facing 0, to the left of one
    facing 1.
  - The archer record's `Facing` is 0 when its target lies to the left.
  - `code-review-b.md` had already noticed that `spells.cpp`'s
    `MirrorImage` read the names the other way round.
- **Changed:** `FACING_LEFT` and `FACING_RIGHT`, with the evidence on the
  enum. The enum-reuse row follows. `MirrorImage`'s `m_facing == 0/1`
  literals stay lane C's.

### `ATTACK_CRITERIA_SELF` accepts the chosen target
- **Old reading:** `army::ValidAttack`'s criterion 0 "accepts only this
  army's own cell".
- **Actual:** it accepts the cell whose army is the stack's chosen target,
  `groupToAttack`/`indexToAttack` (Dreamcast members). Criteria 1 and 2
  (enemy, any army) were right.
- **Changed:** `ATTACK_CRITERIA_TARGET`, and the enum-reuse row.

### The "last moved army" is the selector
- **Old reading:** `combatManager::m_lastMovedArmy`, "the stack that most
  recently finished a move", a provisional name.
- **Actual:** the stack wearing the selector, the outline drawn around
  the acting stack.
  - `CheckChangeSelector` puts it on the current stack and
    `TurnOffSelector` takes it off (both Dreamcast names).
  - `army::DrawToBuffer` outlines the stack it names in colour 0x60,
    and `CycleCombatScreen` marks it as `selectorGroup`/`selectorIndex`.
  - `army::simple_move` lifts it while a stack moves and puts it back on
    the mover afterwards. That is where the "last moved" reading came
    from.
  - Dreamcast's `combatManager` holds the same state as `selectorOn` and
    `selectorIndex` (+0x12994/+0x12998), the eight bytes between
    `autoCombatOn` and `highlighterOn`. Complete keeps one `army*` in
    that place.
  - HoMM2 has `m_selectorHex` and `m_selectorVisible`.
- **Changed:** `m_selectorArmy`, with the Dreamcast pair in its comment.

### The artifact-cast latch is pending, not done
- **Old reading:** `combatManager::m_artifactCast[2]`, which reads as "the
  side's artifact has cast".
- **Actual:** the opposite. `SetupCombat` raises it for both sides, and
  `SetNextArmy` casts the Angelic Alliance's Prayer and the Armor of the
  Damned's four curses at the side's first turn while it is set, then
  clears it.
- **Changed:** `m_artifactCastPending`, with a comment.

### Mirror Image's facing tests
- **Old reading:** `combatManager::MirrorImage` compared the source
  stack's `facing` with the literals 1 and 0.
- **Actual:** the two `EFacing` values. The search turns its direction
  scan (`dir` or `5 - dir`) and skips the hexes beside the source by
  which way the stack faces.
- **Changed:** `FACING_RIGHT` and `FACING_LEFT`. The function was exact
  and stays so.

## AI

### The hourglass test compares a phase
- **Old reading:** `IncrementHourGlass` tested
  `iCurHourGlassPhase != philAI::ONE_ACTIVE_HERO`.
- **Actual:** `ONE_ACTIVE_HERO` (1) belongs to the hero counts the same
  function compares `numHeroes` with. Here the value is the hourglass
  phase, beside `THIRD_HOURGLASS_PHASE` and `SIXTH_HOURGLASS_PHASE`.
- **Changed:** a `FIRST_HOURGLASS_PHASE` enumerator for the compare. Both
  callers, `buyArtifacts` and `philAI::doAI`, were exact.

### `tradePlayerResources` forwards a multiple
- **Old reading:** `tradePlayerResources(playerId, costs, flag)`.
- **Actual:** the third argument goes straight to
  `type_AI_player::trade_resources(cost, number)`, whose Dreamcast name
  is `number`: `check_trade_supply` multiplies the cost by it.
  `town::buy_building`, the only caller, passes 1.
- **Changed:** `number`.

## Map and events

### The timed-event reader takes the map format version
- **Old reading:** `NewfullMap::readTimedEventList(infile, saveVersion)`
  and `TTimedEvent::Read(infile, saveVersion)`. The comment said the
  apply-to-human flag was gated "at save version 28, the same boundary
  game::LoadGarrisonPool uses".
- **Actual:** the h3m format version.
  - `NewfullMap::Read` passes its `mapVersion`.
  - 28 is `MAP_FORMAT_SHADOW_OF_DEATH`.
  - The save-game twin, `TTimedEvent::Load`, gates the same flag at save
    version 42.
  - The equality with `LoadGarrisonPool`'s 28 is only a coincidence of
    values.
- **Changed:** `mapVersion` in both, the gate is spelled
  `MAP_FORMAT_SHADOW_OF_DEATH`, and the comments are corrected.

### The quest constructors take the seer-hut flag
- **Old reading:** `type_quest(bool flags)` and the same parameter in the
  nine leaves, `createQuest` and the map reader now named
  `read_quest_definition`.
- **Actual:** one flag. `type_quest` stores it in `m_seerHut`;
  `TSeerHut::read_definition` passes true, the quest guard's readers false.
- **Changed:** `seerHut`.

## Towns and markets

### The market selections are the left and right panes
- **Old reading:** `g_selectedArtifact`, and `g_leftResource` as "the left
  resource". The comment called `g_selectedArtifact` the right resource.
- **Actual:** in every market window, `g_selectedArtifact` is the left
  pane, what the player gives up:
  - a resource in the trade, give and buy-artifact windows;
  - an equipment or backpack position in the sell-artifact window;
  - an army slot in the freelancer's guild.

  `g_leftResource` is the right pane, what the player takes or whom he
  gives to:
  - a resource;
  - the `m_slotPlayerColor` recipient slot in the give window;
  - the `g_marketArtifacts` index in the buy-artifact window.

  The evidence:
  - Every `SetupNewTrade` passes them as `ComputeTradeRatios`'
    `inLeftResource` and `inRightResource`, in that order.
  - The trade deal subtracts the first from the player's resources and
    adds the second.
  - Lane N's census finds no native name for either global.
- **Changed:** `g_leftSelection` and `g_rightSelection`.
  - `TSellCreatureWindow::Update`'s `resource` loop index walks army
    slots on the creature side and resources on the other, so it is
    now `row`, with a comment on its bound.
  - The Dreamcast parameter names `inLeftResource` and `inRightResource`
    stay. The sell-artifact and sell-creature `ComputeTradeRatios` say
    what they carry there.

### Army-slot and resource rows bounded by each other's counts
- **`THillFortWindow::totalCost`:** it was declared
  `[armyGroup::ARMY_GROUP_SLOT_COUNT]`, but it is a resource row. The
  window indexes it with `GOLD`, sums it per resource from each slot's
  `m_cost[NUM_RESOURCES]`, prints it in a `NUM_RESOURCES` loop and
  passes it to `CanAfford` with the player's resources. It is now
  `[NUM_RESOURCES]`, with the same layout.
- **`TThievesGuildWindow::SetupThievesGuild`:** the best-monster scans walk
  town and hero army slots, bounded by `kNumCreatureTypesPerTown`. They are now
  bounded by `armyGroup::ARMY_GROUP_SLOT_COUNT`. All three counts are 7.

### The thieves guild's "rank" cells are the best hero's skills
- **Old reading:** `TThievesGuildWindow`'s `RANK_A0`..`RANK_D7`, "the rank
  grid ... four category rows over eight player columns".
- **Actual:** four rows of the best hero's primary skills.
  - `SetupThievesGuild` prints `GetPrimarySkill(0)`..`(3)` of each
    column's best hero into the cells `column + 1`, `+ 10`, `+ 20`,
    `+ 30`.
  - The rollover setter shows `gStatNames[row]` and the right-click
    shows `gStatDesc[row]`: Attack, Defense, Power, Knowledge.
  - The grid's other rows, `HERO_P0` and `CREATURE_P0`, are the best
    hero's and best creature's portraits.
- **Changed:** `BEST_HERO_ATTACK_P0`..`BEST_HERO_KNOWLEDGE_P7`. The
  constructor's fourth row still uses the literal 30 (token changes wait
  for the function's match).

## Campaigns

### `m_heroesStatus` holds the crossover hero counts
- **Old reading:** `ScenarioStruct::m_heroesStatus[8]`, a per-player
  status.
- **Actual:** the per-player count of crossover heroes.
  `ScenarioStruct::applyMapHeader` copies each player slot's
  `m_numPlaceholders` into it. Both `hasCrossover` and
  `getMaxCrossoverHeroes` read the count directly.
- **Changed:** `m_crossoverHeroCounts`, and the padding before it.

### The start options' untyped arguments
- **Old reading:** `t_scenario_start_options`'s `getIconResourceName(void*
  scenario, ...)` and `getText(void* scenario, ...)`. The overrides
  spelled the same argument `campaign` and `campaignRecord`.
- **Actual:** two different objects.
  - The briefing passes `&gpGame->sCampaign`, the `SCampaign` being
    played, to `getIconResourceName`. The crossover option casts it so to
    find its first hero's portrait.
  - `getBonusText` passes the campaign file's `CampaignHeaderStruct` to
    `getText`. The crossover option reopens a scenario's map header
    through it.
  - `apply` does receive the scenario (`giveCrossoverArtifacts` passes
    `this`).
- **Changed:** `activeCampaign` and `campaignHeader` in every
  declaration, with a comment on the base.

## Engine and UI

### The cheat menu's counts
- **Old reading:** kb.h's `APP_MENU_RESOURCE_COUNT` (7) and
  `APP_MENU_SECONDARY_LEVELS` (4).
- **Actual:**
  - The first bounds the resource cheat loop over the player's resources,
    so it is `NUM_RESOURCES`.
  - The second splits the secondary-skill menu ids into skill and
    `SetSS` level. That is one id per `TSkillMastery`, so it is
    `kNumMasteries`: 0xa410..0xa480 is 28 skills x 4.
- **Changed:** `HandleAppSpecificMenuCommands` spells both, the two
  duplicates are gone, and the ledger rows follow.

### The main menu's "disk space check" is the lobby-launch time
- **Old reading:** `g_lastDiskSpaceCheck`. The source already said
  "despite the name".
- **Actual:**
  - `TMainMenu`'s constructor stamps `GameTime::Get()` into it when the
    game was launched from a lobby.
  - `MainMenuHandler` starts a new game once ten seconds have passed
    since then.
  - The disk-space check has its own static local.
  - Lane N's census finds no native name.
- **Changed:** `g_lobbyLaunchTime`, and the data-extents label.

### The lobby's header lists are the file list and the random-map list
- **Old reading:** `TSingleSelectionWindow::m_headersA` and
  `m_transferHeaders`, with `CTransferHeaderInfoInitMsg` for the
  opcode-1083 count message. Lane S2 reported the ordinal `A`.
- **Actual:** the directories they come from.
  - `GetHeaders` scans `getHeaderDirectory()`: "random_maps" when
    `m_randomMapMode` is set, "games" in load and save mode, "maps"
    otherwise.
  - `SetupScenarioOptions` fills `m_transferHeaders` in random-map mode
    and `m_headersA` otherwise; `getSourceHeaders` and `SortMaps` pick
    between them the same way.
  - The host announces the generated-map count with opcode 1083 before
    `t_map_list_update` sends the file rows to the joining player.
- The two caches are `m_fileHeaders` and `m_randomMapHeaders`.
  The count message `t_random_map_list_msg` follows the names of the
  list sender and receiver. In Chinese SoD, 0x66a9c0 follows the
  TDebugBreak constructor first referenced from objnames. The old name
  `t_begin_random_map_list_message` would put the message before that
  constructor in 5674. The remaining interval is 5675–5676. The vector
  size passed by Go supports unsigned int (5676). The receiver copies it
  to int, which also fits as an argument (5675). Both spellings of the
  parameter type compile identically in Complete. No class string survives.

### The random-map option rows

`TSingleSelectionWindow::create_random_map_widgets` labels the player, team,
water and monster rows with GENRLTXT. The button arrays follow those rows
(`m_humanPlayerButtons`, `m_humanTeamButtons`, `m_computerPlayerButtons`,
`m_computerTeamButtons`, `m_waterContentButtons` and `m_monsterStrengthButtons`).
The click handler stores each selection in the corresponding generator field.

English SoD 3.0 and Complete preserve the widget names in the first column
of Help.txt. `InitializeHelpText` loads 245 rows under Single Scenario Selection.
`TSingleSelectionWindow` passes `gSingleSelectionHelp + 4` to `SetHelpText`
at `HELP_START + 4`, so row 92, counting from zero, belongs to widget 192
(`k_sort_version`). Rows 179 through 235 name widgets 279 through 335
(`const_create_map` through `const_show_saved_random_maps`). Row 242 names
widget 342 `STARTING_TOWN_HEADER_W_CONFLUX_ID`, the heading used when
Armageddon's Blade or Complete is installed. Other rows contain display
text or shortened labels, so the surviving Dreamcast declarations still
supply names such as `HERO_POSITION_1_ID`.

### Miles sample status 2 is "done", not "free"
- **Old reading:** soundmgr.h's `AIL_SAMPLE_SLOT_FREE` (2) and
  `AIL_SAMPLE_RESUMABLE` (8), named as role placeholders because "the
  Miles headers' own spellings are not in evidence".
- **Actual:** the tree vendors Miles 5.0e's Mss.h. `SMP_FREE` is 1;
  2 is `SMP_DONE` ("finished playing, or never started"), which is why
  `MemorySample` can reuse the slot. 8 is `SMP_STOPPED`, the state
  `PauseSamples` leaves for `ResumeSamples`.
  - `CChatManager::PlayChatSound` passed `AIL_SAMPLE_PLAYING` to
    `DigitalReport`, whose argument is the operation
    `SAMPLE_INFO_PLAYING`. Both are 4.
- **Changed:** `AIL_SAMPLE_DONE` and `AIL_SAMPLE_STOPPED`, all
  enumerators bound to the Mss.h macros; `SAMPLE_INFO_PLAYING` in the
  chat call. Lane RF (2026-12-04) then retired the copies: the status
  tests spell Mss.h's `SMP_DONE`, `SMP_PLAYING` and `SMP_STOPPED`. The
  copies had stayed because dropping them moved three exact `winmgr`
  functions (their tokens unchanged) to 99.97%, a declaration-count
  effect, not a reason to keep a copy of an SDK domain.

### The volume and modify-sample codes
- **Old reading:** `VOLUME_TYPE_100`/`VOLUME_TYPE_101` and
  `SAMPLE_MODIFY_1`/`_5`/`_100`, ordinal placeholders.
- **Actual:**
  - `ConvertVolume` scales 101 by the music setting and everything else
    by the sound setting. Its HoMM2 predecessor has the same pair (100
    effect, 101 music).
  - `ModifySample` sets and remembers the sample volume for 1 and 100,
    and starts the sample for 5. `AdjustSoundVolumes` reapplies the
    remembered volume with 100 and mutes with 1. The old comment said
    only 100 remembers the volume; both do.
- **Changed:** `VOLUME_TYPE_SOUND`, `VOLUME_TYPE_MUSIC`,
  `SAMPLE_MODIFY_SET_VOLUME`, `SAMPLE_MODIFY_START`,
  `SAMPLE_MODIFY_RESTORE_VOLUME`.

### The general text rows, read against GENRLTXT
- **Old reading:** lane S read the Loki `h3bitmap.lod`'s GENRLTXT.TXT and
  found its rows out of line with the `GENERAL_TEXT_*` enumerators.
- **Actual:** the rows line up. The reader had split the file on every
  line break, but rows end in CRLF and quoted cells carry bare LF breaks
  inside them. Split on CRLF, rows 1-709 match their enumerators (row 0
  is the file's title). Complete's own file is not staged anywhere in
  the build directory, so the 53 enumerators from 710 on, the rows
  Armageddon's Blade and Shadow of Death appended, are still named from
  their consumers alone.
- **Changed:** eight names that described the wrong row:

  | old | row | text | new |
  |---|---|---|---|
  | `COMBAT_WALL_DESTROYED_FORMAT` | 155 | "The %s is destroyed." (`get_tower_string`) | `COMBAT_TOWER_DESTROYED_FORMAT` |
  | `COMBAT_WALL_STATUS_FORMAT` | 156 | "The %s has an attack skill of %d and does %d-%d damage." | `COMBAT_TOWER_STATUS_FORMAT` |
  | `SPLIT_OTHER_ROLLOVER` | 258 | "Cancel", the split window's `DIALOG_RETURN_CANCEL` rollover | `SPLIT_CANCEL_ROLLOVER` |
  | `SACRIFICE_CREATURES_TITLE` | 479 | "Move artifacts to the Altar", in the artifact page | `SACRIFICE_ARTIFACTS_INSTRUCTIONS` |
  | `SACRIFICE_SOURCE_CREATURES` | 480 | "Altar of Sacrifice", the altar pane's title | `SACRIFICE_ALTAR_TITLE` |
  | `SACRIFICE_OFFERED_CREATURES` | 481 | "To sacrifice creatures, move them from your army on to the Altar..." | `SACRIFICE_CREATURES_INSTRUCTIONS` |
  | `ARMY_SPELL_FOREVER_FORMAT` | 680 | "%s, duration: %s.", with "until binder moves or dies", "until next attack" or "until end of combat" | `ARMY_SPELL_UNTIL_FORMAT` |
  | `GARRISON_ADVENTURE_SPELL` | 685 | "This garrison has a powerful enchantment that suppresses all other magic." | `ANTI_MAGIC_GARRISON` |

  textresource.h records the check. The same reading of ADVEVENT.TXT
  matches every `ADV_EVENT_TEXT_*` enumerator up to row 186; rows 187-190
  are past the Loki file.

## Domain audit of constants (lane ON, 2026-12-11)

The HoMM2 pass found a constant named from the wrong enum because two
enums share a value. This audit looks for the same thing in HoMM3, using
`homm3 enums --resolve`'s libclang facts. Each fact records the
declaration (field, global, parameter, return value or array index) that a
value meets. Three scans ran over those facts; their scripts stayed in
ignored scratch space.

- **Cross-domain feeders:** declarations fed by enumerators of two or more
  blocks. A block that feeds a declaration once or twice, beside a block
  that feeds it dozens of times, is a lead.
- **Odd feeders:** an enumerator meeting a declaration that otherwise
  receives plain literals. This catches a bulk rewrite that spelled the
  number 1 with an unrelated enumerator.
- **Named positions:** literals meeting a declaration that one domain
  enum mostly feeds.

Every lead was read against its callee, field and text before a change.
The pointer frames are the warning case. `SetPointer(1, DEFAULT_SET)`
looks like `ADV_WAIT_POINTER`, but the adventure cursor names belong to
`ADVENTURE_SET`'s frames, so those literals stay numbers.

### Cursed Ground was a "no creature spells" code
- **Old reading:** cmbtmgr.h's `ECombatSpellRestriction`:
  `COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS` (2) and
  `_ALL/WATER/FIRE/EARTH/AIR_EXPERT` (1, 6..9). It was described as a
  per-combat restriction code.
- **Actual:** `combatManager::m_magicTerrain`, armygrp.h's
  `EMagicTerrain`.
  - `DetermineCombatTerrain` stores -1 or 0..9 by the cell's special
    terrain.
  - 2 was named after one reader, `can_cast_spells`, which refuses
    creature casts under it. Every other reader means Cursed Ground:
    - drawing's status line prints
      `GENERAL_TEXT_CURSED_GROUND_SPELL_LIMIT`;
    - `army::Init` withholds the native-terrain bonus;
    - the AI and the spell code allow only level-1 spells;
    - the combat view passes the test as its cursed flag.
  - The `_EXPERT` codes are Magic Plains, Lucid Pools, Fiery Fields,
    Rocklands and Magic Clouds.

  This is the HoMM2 `MONSTER_STRENGTH_FLEE` lesson: a value shared by
  several readers is named for what they share.
- **Changed:** every reader and store spells `MAGIC_TERRAIN_*`, and the
  enum is gone (spells.cpp's level test followed in round 2).

### The number 1 spelled as a dispatch verdict
- **Old reading:** `TSystemOptionsWindow::WindowHandler` used
  `MESSAGE_DISPATCH_CONSUME` in eleven places.
- **Actual:** the value is 1, but only the `return`s are dispatch
  verdicts. The other uses are:
  - `msg.id != 1`, which tests the key-down message;
  - `NormalDialog`'s type 1, the default dialog;
  - six `gConfig` toggles (`^= 1`);
  - the click sample's loop count;
  - the sound manager's play flag.
- **Changed:** `MESSAGE_KEY_DOWN`, `NORMAL_DIALOG_DEFAULT`, and plain 1
  for the rest.

### `slider::enable` set a style bit through the status command
- **Old reading:** `WIDGET_SET_STATUS` / `WIDGET_CLEAR_STATUS` with
  `widget::WIDGET_STYLE_AUTO_REPEAT` (0x1000).
- **Actual:** the operand of those commands is a status bit. 0x1000 is
  Dreamcast's `WIDGET_DIMMED_NODRAW`, set beside `WIDGET_DISABLED`.
- **Changed:** `WIDGET_DIMMED_NODRAW`.

### hero.h's dialog constants were copies named for one caller
- **Old reading:**
  - `hero::PRIMARY_STAT_DIALOG_TYPE` (1) and
    `PRIMARY_STAT_QUICK_DIALOG_TYPE` (4);
  - `PRIMARY_STAT_RESOURCE_FIRST` (31);
  - `PRIMARY_STAT_DIALOG_Y` (28).
- **Actual:**
  - The two types are `NORMAL_DIALOG_DEFAULT` and `NORMAL_DIALOG_POPUP`.
    They are the left- and right-click pair of every hero, swap and
    kingdom-overview dialog: artifacts, skills, specialties, morale, luck,
    experience and mana.
  - 31 is the picture kind `RES_PRIMARY_SKILL_ATTACK`.
  - 28 is the y of all the hero screen's dialogs: `ViewStat`,
    `ViewArtifact` and the dismiss prompts.
- **Changed:** the callers spell the `EMBType` and `EGameResource` names,
  and the copies go. The y is `HERO_SCREEN_DIALOG_Y`.

### drawing.h's archer constants
- **Old reading:**
  - `COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE` (1);
  - `COMBAT_ARCHER_ACTIVE_SEQUENCE` (2).
- **Actual:**
  - The first masks `TCreatureTypeTraits::attributes`, so it is
    `creatureDoubleWide`.
  - The second compares `TArcher::Sequence`, a `creature_seqid`. cmbtmgr
    sets that field to `cs_wait`. The outline is drawn while the current
    archer idles; there is no "active" sequence.
- **Changed:** the native names, and the copies go.

### Literals at typed positions
Each literal below now spells the name its position's domain gives it:
- **Formation masks:** `hero::PlacementFormation` and `GroupedFormation`.
- **Ballistics rows and the trial mastery:** `eMasteryBasic`,
  `eMasteryAdvanced` and `eMasteryExpert`.
- **Primary skills:** `GetPrimarySkill(0..3)` takes
  `ePriSkillAttack`..`ePriSkillKnowledge`.
- **Facing:** `FACING_RIGHT`.
- **Artifact auto-casts:** `combatManager::eCasterArtifact`.
- **Dialog pictures:** `RES_SECONDARY_SKILL`, `RES_ARTIFACT` and
  `NORMAL_DIALOG_YESNO`.
- **Market tabs:** `SPECIAL_BUILDING_ID` and `EXTRA_0_ID`.
- **Network:** `NET_MESSAGE_RECIPIENT_ALL`.
- **Remote combat:** `COMBAT_WINNER_RIGHT`.
- **Magic terrain stores:** `MAGIC_TERRAIN_*`.
- **The mine bound:** `GOLD`.

All of these are byte-neutral. Every game source unit was fast-built with
no MAX change.

### HoMM2 findings checked against HoMM3
Each HoMM2 misreading in `naming-findings.md` and the a7c401fb4 audit was
looked up in HoMM3. HoMM3 keeps the Dreamcast spellings in those places:
- the hero's `occupiedObjVal`;
- `MoveHero`'s `bNoMove`/`bFoughtBattle` outputs, which every caller
  receives in the right order;
- the selector, the moat and the mouse manager.

No HoMM2 misreading carried over.

## Invented names (lane ON, 2026-12-11)

Project-chosen names were checked against their bodies and every caller.
Native spellings come from Dreamcast, the Loki h3maped symbols, and the
December 5 census lists of native names that appear only in comments.

### The terrain and line painters had Loki names
- **Old reading:**
  - `TRmgTerrainFlip`, the terrain painter's flip pair;
  - `clearRmgLineRectangle`, a random-map-generator helper.
- **Actual:** Loki h3maped exports both under other names.
  - The flip pair is `{anonymous}::TFlippedState`. `pickTransitionTile`,
    `computeGroundShape`, `isOutsideDiag` and `isInsideDiag` take it in
    the same positions.
  - The helper is `{anonymous}::eraseLines(TMapLineFilter*, ...)`, the
    map editor's line eraser. Loki's `TLineEraseOp` calls it, as ours
    does.
- **Changed:**
  - `TFlippedState`;
  - `eraseLines`, whose filter parameter is now `pMapFilter`, as Loki's
    `recalcLineShape` spells it.

  rmg_terrain and rmg_support were delinked and built in both images.

### Kingdom overview artifact pages
- **Old reading:** `OVERVIEW_HERO_EQUIPPED_PAGE_1/_2` and
  `OVERVIEW_HERO_ARTIFACT_PAGE_1/2/3_ID`, numbered placeholders.
- **Actual:** the three tabs are labelled `GENERAL_TEXT_EQUIPPED`,
  `GENERAL_TEXT_MISCELLANEOUS` and `GENERAL_TEXT_BACKPACK`.
- **Changed:** the `EQUIPPED`, `MISCELLANEOUS` and `BACKPACK` page names
  and ids.

### Mage guild slot state
- **Old reading:** `MAGE_SLOT_KNOWN`.
- **Actual:** the slot holds a stocked spell, whether or not any hero
  knows it.
- **Changed:** `MAGE_SLOT_STOCKED`. The mage guild window's store of
  that state now spells it. The local's first `state = 0` is a slot
  count and stays a number.

### Round 2: the held renames (2026-12-11)

The user released the lane-owned files for these renames. Each is its own
commit.

| Old | New | Evidence |
|---|---|---|
| `EMBType` `NORMAL_DIALOG_ORDINAL_3/5/6` | `NORMAL_DIALOG_OK_CANCEL`, `NORMAL_DIALOG_WAIT_OK`, `NORMAL_DIALOG_WAIT_CANCEL` | HoMM2's KB.h names for the same values. DoNormalDialog's arms agree: OK beside Cancel; a centred OK, and a centred Cancel, both under `WaitHandler`. 8 and 9 have no arm and stay ordinal. |
| `TCombatWindow::COMBAT_LEFT/RIGHT/PLACEMENT_COMMAND_n_ID` | `COMBAT_SURRENDER_ID`, `_RETREAT_`, `_OPTIONS_`, `_AUTO_COMBAT_`, `_CAST_SPELL_`, `_WAIT_`, `_DEFEND_`, `_PLACEMENT_NEXT_`, `_END_PLACEMENT_ID` | combatManager's WIDGET_DESELECT arms. Dreamcast names none of the ids. |
| `ECombatSpellRestriction` | deleted | spells.cpp's level test was its last reader and now spells `MAGIC_TERRAIN_CURSED_GROUND`. |
| `type_AI_creature_swapper::getAlignments` | `update_alignments` | It refills two members and returns nothing. snake_case because every Dreamcast-proven method of the class is (`add_creatures`, `do_best_swap`, `get_swap_value` ...). |
| `ERmgTerrainShape`, `ERmgTerrainNeighbourKind` | `TGroundShape`, `TTransType` | Loki h3maped's `computeGroundShape(TTransType const (&)[7], TGroundShape*, TFlippedState*)`. |
| `m_transition` (the terrain frame records), and `transition` locals and parameters that hold a shape | `m_groundShape`, `groundShape` | The Loki-named `getTileGroundShape` returns the field. The Rust generator and the data exporter changed with it. |

The comments that called Dreamcast member names provisional or ordinal
are corrected:
- cmbtmgr.h: `bMoatOn`, `moatIsWide`, `currArmyGroup`, `currControl`,
  `autoCombatOn`, `bBattleOver`, `winner`, `turn_number` and the `Debug*`
  flags;
- army.h: `residualDamage`.

`in_second_phase`'s comment had carried the archers' army-slot note,
which moves to `TArcher::m_armySlot`.

### Decision list (still not renamed)

| Name | Reading | Why it waits |
|---|---|---|
| `TRmgTerrainPainter` and `TRmgTerrainTile` | The map editor and generator share this terrain brush and its tiles. | Complete split the painter from the placement operation. The original names remain unknown. |
| `m_disabledKeyTents` (rmg.h) | The key colours already placed. | Roughly right; `m_usedKeyColors` would be clearer. |
| `type_AI_creature_swapper::normalizeAlignment` | A project lowerCamelCase name in a snake_case class. | Respell as `normalize_alignment` with `update_alignments`'s reasoning if wanted. |
| The thieves guild constructor's `+ 30`; the `SetPointer(n, DEFAULT_SET)` frames; castle.cpp's `CASTLE_BUILDING_NONE`, a building sentinel in a widget enum; `SpellScrollPropsGeneralPage`'s `m_nIDHelp = IDD_ARTIFACT_PROPS_GENERAL` | A literal or sentinel kept on purpose. | No native name exists for the default-set frames or the none building. The help id is retail's value, the artifact page's help. |

The `m_fieldNN` members stay, because no reader gives them a role:
- hero.h `m_field64`;
- townmgr.h `m_field60` and `m_field68`;
- tradpost.h `m_field80`;
- swapmgr.h `m_field60`;
- cmbtmgr.h `m_field1c`.

rmg.h's `m_unknownNN` and `m_opaqueNNNN` stay for the same reason.

## Reported but not changed


- **The editors (lane S2):** the same libclang scan ran over `src/Editor`
  and `src/CampaignEditor` through lane M's editor compile databases.
  It found no misread name. Its few cross-enum hits are deliberate: the
  artifact dialogs' `s_kBackpackSlot` sentinel shares `TArtifactSlot`'s
  range, and the quest dialog's `kNumQuestTextRows` is the row stride.
- **`town::initialize_hordes`:** the base-creature scan runs
  `slot <= kNumCreatureTypesPerTown`, one slot into the upgraded dwellings.
  That is retail's bound, not a naming problem.
- **Quest text columns (lane S3):** the Loki `seerhut.txt` is the older
  single-column layout and cannot identify the five fields in Complete's
  `type_quest_text`. GENRLTXT rows from 710 on are past the Loki file.

## Name contracts (lane ON2, 2026-12-11)

A second pass after lane ON, following the HoMM2 categories: names the
code contradicts, names that describe one writer of a wider value, unit
and domain slips, and comments that state the wrong meaning. Lane ON's
items (Cursed Ground, the dispatch verdict, dialog types, combat
buttons, getAlignments, the rmg types) are not repeated.

Method: the scan listed every identifier in a module group whose
spelling, normalised for case, underscores, scope and Hungarian
prefixes, is in neither the native census (Dreamcast, Loki, Mac) nor
the Dreamcast parameter and local inventory. Each such name was then
read against all its writers and readers. Native names were kept; where
a native local fitted a project name, the native spelling came back.
Every edit is a rename or a comment, and every game unit was fast-built
with no MAX change.

### Combat

#### `m_hasSpell` counts casts left
- **Old reading:** `TCreatureTypeTraits::m_hasSpell`, a flag.
- **Actual:** the Complete-only CRTRAITS Spells column, which Dreamcast
  lacks.
  - `army::cast_spell` decrements the stack's copy after a creature
    cast, and `checkRebirth` after each Phoenix rebirth.
  - The readers test it as a count: `> 0`, `<= 0`, `== 0`.
- **Changed:** `m_numSpells`, beside the native `numShots`.

#### Creature flag 0x200000 marks a dead stack
- **Old reading:** `creatureImmobilized`, after NH3API's
  `CF_IMMOBILIZED`.
- **Actual:** these raise it:
  - `ProcessDeath`;
  - `DamageWall` for each destroyed arrow tower;
  - a tower turn whose wall level is 0;
  - quick combat, for stacks left with no troops.

  Only resurrection clears it. Every reader treats it as a corpse:
  auras, berserk targets, Enchanter targets, Phoenix rebirth, and the
  side mass.
- **Changed:** `creatureDead`. The NH3API spelling stays in the
  comment.

#### The Grail test compares the losing side
- **Old reading:** command.h's `ELastAliveSide`: `LAST_ALIVE_ATTACKER`
  (0), `_DEFENDER` (1) and `_NEITHER` (2).
- **Actual:** `DoVictory` compares these values with `1 - winningGroup`,
  which is the loser.
  - Value 0 removes the attacker's Grail when the defender won.
  - Value 2, when nobody won, removes both heroes' Grails.
  - The same value selects the side whose dead stacks feed Necromancy,
    the hero who gets `ApplyBattleLossTemps`, and the results window's
    `my_side`.
- **Changed:** `ELosingSide`, with `LOSING_SIDE_ATTACKER`, `_DEFENDER`
  and `_BOTH`.

#### Smaller combat names
| old | actual | new |
|---|---|---|
| `SPELL_EFFECT_PLACE_OVERHEAD` (0) | Draws the sprite at the stack's feet: `BottomY() - height`, or the hex's lower edge. The over-the-head mode is `ABOVE` (`TopY() - height`). | `SPELL_EFFECT_PLACE_BOTTOM` |
| `TCombatCreatureSubWindow::m_speedText`, local `speedName` | The row is labelled `GENERAL_TEXT_HEALTH_LABEL`, and `Update` writes `hitPoints` into it. The panel shows no speed. | `m_healthText`, `healthName` |
| `SBolt::m_done` | Raised when the bolt comes within 15 px of its end. The bolt keeps drawing; `m_atDestination` ends the segment. | `m_nearDestination` |
| `TCombatWindow::m_combatMessageCount` | The recently posted lines (0..2) shown at the log's foot until `ClearCombatMessages`. The log's length is `m_combatMessages.size()`. | `m_recentMessageLines` |
| `applyMoatDamage(..., playSound)` | Its caller passes `isWalking`. The walk sample pauses around the hit, as in `check_fire_wall` and `check_landmine`, whose parameter is the native `is_walking`. | `isWalking` |
| `army::SetMorale`/`GetMorale`/`GetArmyMorale`/`get_morale_description`/`TViewArmyWindow` `groupAlignments` | Both callers pass `m_hasAngelicAlliance[side]`, and the readers only test it. | `hasAngelicAlliance` |
| `GetArmyMorale`/`GetArmyLuck` `mode` | It is compared only with `MAGIC_TERRAIN_*`. The description siblings already call it `magicTerrain`. | `magicTerrain` |
| `army::do_attack(int)` local `killed` | `do_attack(army*, dir)`'s result: blind, stone or paralysis landed. It only gates the retaliation. | `incapacitated` |
| `ProcessDeath` local `mirror` | `iMirrorSourceIndex` points to the original. The clone is the sibling local, as in spells.cpp's `MirrorImage`. | `original` |
| `army::new_turn` local `heal` | It holds `residualDamage`. The amount healed is `min(wound, 50)`. | `wound` |
| `UpdateArmyLuckAndMorale` local `ownerSide` | It holds `get_controlling_side()`, which Hypnotize flips. | `controllingSide` |
| `GetBackgroundName` local `nearbyTrees` | `MoreTreesNear` returns a scenery column: 0 for dead trees, 1 for mountains, 2 for trees. It indexes `CombatBkgNames`. | `sceneryVariant` |
| `GENERAL_TEXT_COMBAT_LOCAL/REMOTE_PLAYER_DROPPED` (416/417) | "The current player left the game!" is shown when the attacker drops, and "Other player left the game! You won!" when the defender does. Neither row is about the local machine. | `GENERAL_TEXT_COMBAT_CURRENT/OTHER_PLAYER_LEFT` |
| `GENERAL_TEXT_UNDEAD_RISE_MANY/ONE_FORMAT` (117/118) | "%d %s rise(s) from the dead!" is used for the Pit Lord's Demons and for every resurrection. | `GENERAL_TEXT_RISE_FROM_DEAD_*` |

#### Combat comments the code contradicted
- **`in_second_phase`:** it was described as "move order reversed for
  this combat". It is the round's wait phase.
  - `NextArmy` raises it after the first pass and clears every
    `creatureWaiting`.
  - While it is set, `actsBefore` orders by ascending speed.
  - A misplaced paragraph about it belonged to `TArcher::m_armySlot`,
    so it moved there.
- **`currControl`:** it is the side controlling the acting stack.
- **`PlayDoh`/`PlayYeah`:** these are the hero's defeat and victory
  poses.
  - `ProcessDeath` raises them, and `PlayDoh` also follows friendly fire
    (berserk, Chain Lightning).
  - The drawing code plays them.
  - This is the HoMM2 "hero death reaction" lesson.
- **`BattleTacticsAdvantage`:** it is the Tactics level difference, not
  a column inset.
- **`LoadArmies`:** each side reads its own hero's formation, not the
  defender's.
- **`gbRetreatWin`/`gbSurrenderWin`:** these are named, and live in
  global.cpp.
- **army.h:**
  - `facing` was described as attacker/defender; it is left/right.
  - `DrawToBuffer`'s tint list had the clone and Bloodlust swapped.
  - `expected_move_order`, `OnNativeTerrain` and `DefendBonus` have
    writers.
  - Anti-Magic cancels only hostile spells.
- **Combat results:**
  - 0x95 is the Arrow Tower.
  - `combatMusic` is an index.
  - The native `type` local holds a slot.
- **The control panel:** it dims auto-combat when both sides are
  human, not AI.

### AI

#### The AI artifact effects' level words
- **`type_antimagic_artifact::m_bonus`:** the class is forward-only on
  Dreamcast. The word is the constructor's native `_max_level`: 3 for
  Recanter's Cloak, 0 for the Orb of Inhibition. `get_value` tests it
  for 0. Now `m_maxLevel`.
- **`type_creature_growth_artifact`:** `m_bonus` held `new_level` and
  indexed the dwelling, while `m_growthBonus` held `new_bonus`. They are
  now `m_level` and `m_bonus`.

#### Native locals restored
| function | was | Dreamcast | why |
|---|---|---|---|
| `type_monster_data::cast_enchantment` | `previous` | `old_hits` | The same pre-image double. |
| `get_mirth/sorrow/misfortune_value` | `scale` (double), `modifier` (long) | `modifier` (double) | Dreamcast's one double is the duration factor. The long is `get_total_combat_value`, now `combatValue`. |
| `type_spellvalue::get_damage_spell_value` | `byRatio`, `byCount` | `power_limit`, `knowledge_limit` | `get_summoning_value` already spells the times-castable cap `knowledge_limit`. |
| `type_spellvalue::get_mass_damage_spell_value` | `total` | `immune_value` | It sums `AI_value * troops * (1 - work chance)` over our own stacks. |
| `consider_earthquake` | `lowest` | `weakest_wall` | The minimum wall strength. |

#### Retail bugs the names hid
- **`cast_enchantment`:** `old_hits` is
  `total_value * combat_value_per_hit` in both builds (Dreamcast's
  `__muld`, retail's `fmul`). That is not a hit count, so the rewritten
  per-hit value comes out inverted. This is marked `Retail bug:`.
- **`get_protection_value`:**
  - It prices `chance * (damage - damage * amount / 100)`, the damage
    that still passes.
  - Antimagic passes 0 and is priced right.
  - The four elemental protections pass their reduction percentage, so
    a 30% protection is priced as 70%.
  - The local `blocked` is now `passedDamage`, with a `Retail bug:`
    note.
- **`value_of_luck_and_morale`:** retail tests `cmp edx,ecx; jg` at
  0x435899, so the recovery-only arm (`change <= value` with
  `value < 0 < change`) is dead.
- **`get_disease_value`:** its resistance check names Weakness (`push 0x2d`).
  It never runs. The computer only values Disease on a stack that has it.

#### Smaller AI names
| old | actual | new |
|---|---|---|
| `AI_VisitSirens` `sacrifice` | `troops * 0.7` becomes the stack's new count. The experience is paid on the 30% lost. | `survivors` |
| `choose_shooter_action` `actionValue` | `choose_shooter_target` returns a hex, which goes to `giNextActionGridIndex` and the "shooting at hex %d" trace. | `targetHex` |
| `buy_artifacts` `bestArtifact` | An index into `artifact_list`. | `bestSlot` |
| `inflict_melee_damage` `hits` | `total_value`, in the units of `sum`. | `stackValue` |
| `choose_melee` `bestIndex` | It stores `meleeRound` and is compared with `current_round`. | `bestRound` |
| `consider_summon` `power` | `mastery value * power`: the elementals summoned. | `summonedCount` |
| `type_AI_spellcaster::cast_spell` `inhibited` | Only Recanter's Cloak raises it. | `recantersCloak` |
| `do_resource_trade` `cost` | `traded / trade_ratio`, the amount received. | `received` |
| `attempt_teleport` `atManaSource` | It reads the cell at the hero's target. | `targetIsManaSource` |
| `AI_get_value_of_artifact` `bestHero` | It walks every hero. | `currentHero` |
| `AICheckRetreat` `besiegedTownOnly` | It is set when the besieged town has a tavern. "Only" is the separate count test. | `besiegedTownHasTavern` |
| `berserk_attack` `step` | `get_step_cell(1)->x`, a hex. | `stepHex` |
| `fill_prohibited_array` `localGrowth` | `AI_value * growth`, compared with the native `human_strength`. | `ownStrength` |

#### AI comments the code contradicted
- **`AICheckRetreat`:** the difficulty gate applies to a computer side.
- **`get_area_attack_value`:** the "two-hex skip" is an undead rule (the
  Lich's cloud).
- **`choose_creature_spell`:** it handles the Master Genie and the Ogre
  Mage (there is no Dragon Fly). Its 30% abandon tests the caller's
  `best_value`.
- **The moat pass:** it is gated on the game version, not the
  fortification.
- **`set_stack_value`:** its caller is `has_ranged_advantage`.
- **`g_oneUseFlags`:** a one-use object is left to a friendly hero who
  reaches it more cheaply. The old comment had the test backwards.
- **`net_value_of_location`:** it tests the shroud bit, not a visited
  flag.
- **ai_combat.h's layout notes:** they used stale member names. One
  called `wall_speed_limit` a "penalty distance".
- **`enemy_can_attack`:** its writer is `add_enemy`.

### Decision list (ON2)
| name | reading | why it waits |
|---|---|---|
| `DoVictory`'s `iLastAliveSideIndex` (native) | Our local holding `1 - winningGroup` is the losing side. Dreamcast records `iLastAliveSideIndex` only in scope S21 (lines 2551+), after the Grail block. So it may be the survivor loop's last-alive slot, which we call `lastAliveSlot`. | Moving a native name between locals needs a scope-tree reading of S21's extent. |
| `get_protection_value`'s native `amount` | The callers disagree: the protections pass a reduction percentage and antimagic passes 0. | A native parameter name. The retail bug note documents it. |
| `hexcell::front_move` comment ("TAIL hex") | `SeedCombatPosition` sets it on `OffsetToFront(-1)`, the hex `get_second_grid_index` returns. Both native names say "front". | Dreamcast's `back_cell` local in `Init` names the same cell, so the convention is unsettled. |
| `TSplitWindow::m_minimumTransfer`/`m_sourceMustKeep` | The first is a floor on the destination's total, not a transfer. The second is set by either restriction. | Medium confidence; it needs the split dialog's full reading. |
| `DrawArcher(..., colorRow)` | True only for the acting tower archer: the selection palette range 96..103. | Low confidence: `isActive` or `highlighted`. |
| `ONE/TWO/THREE_ACTIVE_HERO(ES)` | Compared with `numHeroes`, every hero rather than active ones. | Low value. |
| `get_cure_value` `mastery`, `ValueOfBlackBox` `primarySkillValue`, `get_fortune_value` `strikes`, `ValueOfStables` `movementValue`, `mark_friendly_armies` `meleeValue`, `AI_arrange_army` `shooter`/`walker` | Vague rather than contradicted: a base heal; a level's worth; luck steps; movement points; friendly breath loss; plain indices. | Low confidence. |
| `GetNextChainLightningTarget` `bestIndex` (spells.cpp) | It returns `gridIndex`, a hex. | Low; spells.cpp is lane-owned. |

### Adventure layer (ON2 round 2)

#### Hero availability 0x40 reserves a hero
- **Old reading:** `hero::HERO_AVAILABILITY_TAVERN_POOL`, said to mean
  that the hero "sits in a tavern recruit pool". The comment also said
  two campaigns "keep one specific hero recruitable after death".
- **Actual:** every allocator accepts only -1, the free pool.
  - 0x40 holds a hero outside that pool. It marks:
    - tavern recruit slots and heroes who fled there;
    - heroes the map disables;
    - heroes past the RoE roster in older games and saves;
    - campaign carry-overs.
  - `Deallocate`'s Blood and Fire arms set it so that one dead hero is
    never offered again, which is the opposite of what the comment said.
- **Changed:** `HERO_AVAILABILITY_RESERVED`, with the comment rewritten.

#### Wandering-monster disposition, not quantity
- **Old reading:** `EMonsterQuantityPreset` (`MONSTER_QTY_UNRESOLVED`,
  `_RANDOM_1_7` and so on), with grade 0's -4 "resolved elsewhere".
- **Actual:** `readMonsterData` stores the roll in
  `monster_info.disposition`; the quantity is the next field.
  - `DoWanderingMonsterResult` compares the value with the like, force
    and diplomacy modifiers. The -4 is used as stored, so the stack
    always offers to join.
  - The five values are the editor's Compliant, Friendly, Aggressive,
    Hostile and Savage.
- **Changed:** `EMonsterDisposition`, `MONSTER_DISPOSITION_*`.

#### Map object identifiers
- **`hero::m_order`:** the comment said "nothing else reads it".
  - `initialize_hero` copies `readHeroData`'s identifier
    (`HeroExtra::m_objRef`) into it.
  - `type_defeat_hero_quest::setDefaultText` finds its target by
    matching it.
  - Now `m_mapIdentifier`.
- **`RandomDwellingData::m_castleId`:** it is a town's map identifier,
  matched against `townExtraPool[i].m_objRef`, with 0 for none. It is
  not a town id. Now `m_linkedTownIdentifier`.
- **`TAdvObjectTypeTraits::m_baseType`**
  - The record name follows the surviving Loki storage and pointer names
    `aAdvObjectTypeTraitsImp` and `akAdvObjectTypeTraits` and the sibling
    `TCreatureTypeTraits`. Its original spelling remains inferred.
  - It holds the base object type the SoD variants (165..205, 219, 220,
    221, 223, 230) map to.
  - `readObjectType` and the editor's placers rewrite every template's
    type through it.
  - The field is now `m_baseType`. The game reads
    `g_adventureObjectBaseTypes` as 46 pairs of integers. Chinese SoD
    0x4441bb advances two elements per pair. The generator exports those
    same pairs without introducing a second record type in the game.
- **`NewfullMap::m_objectTypeIndex[232]`:** the per-class objects.txt
  templates, now `m_objectTypeTemplates`.
- **`CObjectType::m_objectTypeIndex`:** the template's index in this
  map's `ObjectTypes` (0xffff until it is added), now `m_mapTypeId`.

#### Seer huts and quests
- **`type_quest_text::m_text0..4`:** every role is now proven.
  - `setDefaultText` fills the proposal, progress and completion texts.
  - `getQuestDescription` reads the description.
  - The quest-log builders read the log line.
  - Now `m_proposalFormat`, `m_progressFormat`, `m_completionFormat`,
    `m_descriptionFormat` and `m_questLogFormat`.
- **`type_quest_text_set::m_name`/`m_completion`:**
  - Row 1 is shown by `DoEmptyDialog` and by an expired guard; it is
    not a name.
  - Row 47 is `getTimeLimitText`'s deadline format.
  - Now `m_emptyText` and `m_timeLimitFormat`.
  - Locals holding a column record are `column`, not `row`.
  - `textRow` is `textVariant`: it picks a spreadsheet column.
- **Seer rewards.** Dreamcast `TSeerData` (0x266a) names ten alternatives
  sharing one payload. The PC record omits the original `QuestArtifact`.
  SoD 0x664940 saves the remaining twelve bytes. `SecondarySkillReward`
  and `BlackBoxData` use the same `SecondarySkillData` pair `{type, level}`.
  A Seer raises the skill to that mastery. `MoraleBonus` and `LuckBonus`
  are signed eight-bit fields at the same offset.
- **`type_defeat_hero_quest::m_defeatedHero`:** it is the hero to defeat;
  who won is `m_satisfiedMask`. Now `m_targetHero`.
- **`type_monster_quest::m_monsterId`:** a creature type, now
  `m_creatureType`.
- **`TQuestLogWindow::m_seerHutLogList`:** it also lists quest guards.
  Now `m_questLogList`.
- **Pre-SoD load arm:** the bytes are Dreamcast's `QuestCompleted`
  (was `noQuest`) and `playerGivenQuest` (was "reserved").
- **Retail bug:** a negative mana reward that would go below zero
  doubles the hero's mana. The map editor cannot make such a reward.

#### Smaller adventure names
| old | actual | new |
|---|---|---|
| `playerData::m_assembledCombinations` | Set when the assembly is offered, whatever the answer; readers only suppress the offer. | `m_offeredCombinations` |
| `game::m_artifactUsed`/`m_artifactDisabled` | Dreamcast holds `artifactAllocInfo` and `reservedArtifactInfo` in the same place (between `heroAllocInfo` and `InfoFlags`). "Disabled" covered only one of the reserved kinds. | the Dreamcast names |
| `TPlayerSlotAttributes::m_defaultPlaceholders` | A count copied by `applyMapHeader`. Both editors spell it `m_numPlaceholders`. | `m_numPlaceholders` |
| `game::Load` `legacyHeroPoolMap` | Dreamcast reads these 8 bytes into `game::tavern_heroes`. | `legacyTavernHeroes` |
| `read_hero_id`'s `g_mapVersionOldCampaignHeroIds` (14) | Every RoE map. | `MAP_FORMAT_RESTORATION_OF_ERATHIA` |
| `calculate_production` `cornucopias` | It is the bonus, `count * 5`. | `cornucopiaBonus` |
| `MonsterQuickView` `disposition`/`mood` | Dreamcast records `const int creature_join_value` for the cell value and `TDisposition disposition` for the answer. | the Dreamcast names |
| `SetTreeHelpText` `visited`/`heroVisited` | Dreamcast's `visited` is the hero test, inside the hero arm. | `knowsTreeType`, `visited` |
| `ADV_HELP_ID_FIRST/LAST` | The bottom view's widget band (0x7d0 = `BOTTOM_VIEW_BACKGROUND_ID`). | `BOTTOM_VIEW_ID_FIRST/LAST` |
| `CAdvPopup::m_savedPlayerState` | The handler's previous in-popup flag. | `m_wasInPopup` |
| `advManager::Main` `lastFrame` | The next frame's due time. | `nextFrameTime` |
| `CCombatInitMsg::m_leftHero/m_rightTown/m_rightHero` | Presence flags; the payloads are separate members. | `m_has*` |
| `ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT` | The plain `FightForArtifact` uses it too. | `ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT` |
| `loadSeerList` `spriteNum` | A seer-hut index. | `hutIndex` |
| `hero::Deallocate` `freedTownVisitor` | The town's `garrisonHero` was this hero. | `wasTownGarrison` |
| `TSSkillTraits::m_levelNames` | The mastery descriptions; every reader shows them as a dialog body. | `m_levelDescriptions` |
| `CAMPAIGN_BIOGRAPHY_PORTRAIT` | EVIL1.H3C map 3 and HeroBios.txt row 156 identify General Morgan Kendal. | `GENERAL_KENDAL_PORTRAIT` |
| `DEALLOCATE_KEPT_PORTRAIT` | blood.h3c maps 3 and 4 assign portrait 158 to Ordwald. The campaign reserves him by portrait. | `ORDWALD_PORTRAIT` |
| `equip_artifact`/`remove_artifact` `componentSlot` | A slot class. | `componentClass` |
| `set_bonus_display` `legionBonus`/`generatorBonus` | The Statue of Legion's bonus, then a Legion piece's. The real generator bonus is read later. | `statueBonus`, `legionPieceBonus` |
| `TBuyBuildWindow::m_rolloverText` | Widget 5, the prerequisite list. The rollover line is the status bar's widget 7. | `m_prerequisiteText` |
| `type_monster_join_window`/`do_monster_join_dialog` `flags` | `DoEventMine` passes 1 for the owner's own mine, and the title becomes "leave guards". | `leaveGuards` |
| `GENERAL_TEXT_TOWN_GARRISON_MAKE_ROOM_FORMAT` (36) | "Make room for the %s in your army", the join title. | `GENERAL_TEXT_JOIN_MAKE_ROOM_FORMAT` |
| `CalcNumLevelArchers` `level` | The arrow-tower stack count. | `archerCount` |
| `TCastleWindow` `whichTown` | `townType`. | `townType` |

#### Adventure comments the code contradicted
- **`giCurPlayer`/`giCurPlayerBit`:** these are the acting player and
  `giCurWatchPlayerBit` the local viewer. The comments had the pair
  swapped.
- **`gAdvDisposeLevel`:** it is a keep-graphics level from the
  free-memory tier, written by `town::View` and `DoCombat`, not a
  nesting depth.
- **`gTerrainNames`:** its reader is `QuickInfo`, not the refugee camp.
- **`giShowComputerRoute`:** philai writes it and `HideRoute` reads it.
- **`gbArrow`:** it is indexed `[next][incoming]`.
- **`m_immersion`:** it is the force-feedback mouse effect.
- **The 19x17 window:** it is the adventure view at `map_origin`, not
  the radar (the HoMM2 radar-rectangle confusion).
- **townmgr:**
  - Dungeon's Mage Guild 5 moves the Mana Vortex.
  - The blacksmith opens only from the town page.
  - `MoveHeroFromGarrison` refuses a hero who has no troops.
  - The shipyard's +0x60 is the boat frame.
  - The Portal of Summoning picks one of the owner's generators.
- **hero:**
  - `divideStatus` is the split mode.
  - `showAssembleArtifactDialog` describes the component.
  - `getBiography`'s order is spelled out.
  - `GiveArtifact`'s Dreamcast parameters are
    `(artifact, int bCheckEnd, bool equip_it)`.
  - The Yog row holds exactly the magic skills.
- **mapcell/events:**
  - The hero map identifier is read on every format but RoE.
  - The treasure offer belongs only to the chest.
- **quest.h:**
  - The text slot roles are now proven.
  - The quest-log string has two readers.
  - Slots and spreadsheet rows/columns are named the right way round.

#### Decision list (ON2 round 2)
| name | reading | why it waits |
|---|---|---|
| `m_heroLocators`, `HERO_LOCATOR_0..4_ID` | The selected-hero highlight frames over the portraits. They also take the slot's clicks and hover. | Dreamcast's "locator" is the whole hero slot, so the name is arguable. |
| `castleOpen` | Raised by the fort page and the tavern: "a modal town page is up". | It is the native Dreamcast name. HoMM2 has no global of that name. |
| `TQuestGuard`/`TSeerData::m_visitedPlayers` | Behaviour is correct. Dreamcast spells it `playerInfo` (read by `PlayerHasInfo`). | Native-spelling restore, not a contradiction. |
| `type_artifact_quest`/creature/resource `hasExpired` redeclarations | Undefined `unsigned char` redeclarations that hide `type_quest::hasExpired`. | They are declarations, so they need a build check. |
| `get_equipped_artifacts(countWarMachines)` | Always 0 when the flag is true. | A `Retail bug:`, noted at the function. |
| `type_movement_constants::m_seaCaptainsHatBonus` | Loaded but never read; the hat adds `m_lighthouseBonus`. | It needs the movement.txt row labels. |
| `monsters_fight` `survived` | It holds `ECombatWinner` (non-zero means the hero did not win). | It is ambiguous rather than wrong. |
| `InvalidPlacementList` | The `ObjectTypes` indices whose mask fell back to default.msk. | A global symbol; it needs a delink. |
| `give_event_reward` `grantable`/`mask`, `get_buildable_mask` `activeMask`/`mask` | Dreamcast's `reward_mask`/`exclude_mask` and `built_mask`/`result`. | Native-spelling restore for the locals pass. |
| Dreamcast `iGameType` for `m_gameVersion` | The same slot by Load's read order. | Native-spelling restore for the member pass. |

### Native spellings restored (ON2, user decision)

Where a Dreamcast spelling exists for something we named ourselves, it is
restored directly ("proven original spelling wins"):

| was | native | evidence |
|---|---|---|
| `TSeerData`/`TQuestGuard::m_visitedPlayers` | `playerInfo` | Dreamcast `TSeerHut::playerInfo`, read by `PlayerHasInfo`. The guard's mask mirrors it. |
| `game::m_gameVersion` | `iGameType` | Dreamcast `game::Load` reads the byte after `ultimateValid` into `iGameType`. `SavedGameHeader::m_gameVersion` (Dreamcast padding) is unchanged. |
| `give_event_reward` `grantable`/`mask` | `reward_mask`/`exclude_mask` | Dreamcast locals |
| `get_buildable_mask` `activeMask`/`mask` | `built_mask`/`result` | Dreamcast locals |
| `game::record_show_hero(who, owner, point, reset)` | `(current_hero, owner, location, is_boat)` | Dreamcast parameters. The flag is the boat flag, not a reset. |
| `FindCombatPath` `step` (and `move_cost` holding `pc.cost`) | `move_cost` (the step); the copy is `currentCost` | Dreamcast scopes `move_cost` beside `flight_cost` in the direction loop. |
| `TMultiPlayerWindow::Update` `nameBuf`/`userBuf`/`countBuf`/`anySelected`/`shown` | `sessName`/`userName`/`temp`/`selOpen`/`numOpen` | Dreamcast locals. `anySelected` meant "the selected session is open". |
| `kbwin` `WinMain`/`AppInit`/`AppWndProc`/`AppCommand` parameters, `appClass`/`windowRect` | `hInst`/`hPrev`/`szCmdLine`; `hwnd`/`msg`/`wParam`/`lParam`; `cls`/`rectWind` | Dreamcast |
| `winmgr` `target`/`savedColorCycling`/`sourcePalette` | `bmpFizzleTarget`/`iColorCyclingSave`/`spal` | Dreamcast |
| `TGiveResourceWindow::WindowHandler` `color` | `dest` | Dreamcast |
| `ViewPuzzle` `revealed` | `piecesNotFound` | Dreamcast. The old name was inverted. |
| `TCampaignWindow(newGame, newCampaign)` | `(newCampaign, campaignSet)` | Dreamcast's sole `newCampaign` is the reset flag. Our second parameter, the campaign set, had taken its name. |

### UI windows, network and save (ON2 round 3)

#### Contradicted names (renamed)
| old | actual | new |
|---|---|---|
| `TViewArmyWindow::OK_ID` (301) | The Faerie Dragon's cast button. combatManager casts its spell when the dialog returns it. OK is `ACCEPT_ID`. | `CAST_SPELL_ID` |
| `mouseManager::Close` `wasHidden` | It copies `SystemPointerIsOn`. | `systemPointerWasOn` |
| `SoundChannelRange::m_last` | The loop stops before the end index. Dreamcast's `SCS` symbol also supplies the original row type. | `SampleChannelStruct::m_end` |
| `SVideoDescriptor::m_smkAudioStem` | The second, looping clip (rtstart/rtloop...), not an audio track. | `m_loopStem` |
| `SVideoDescriptor::m_fadeOnAbort` | It is read at the abort, at the clip switch and at the natural end. | `m_fadeOut` |
| `g_campaignVideoNoFade` | Campaign movie 100 selects H3x2_UAm. Its comparison controls the loop argument of VideoOpen. | `g_campaignVideoNoLoop` |
| `VIDEO_ID_FIRST_TABLED` (28) | SmackOptions names 3DOLogo. Earlier videos also read the table in BinkManager. | `VIDEO_ID_3DO_LOGO` |
| `VIDEO_ID_OVERLAY_BLIT` (29) | SmackOptions names NWCLogo. The second startup clip also has its own blit path. | `VIDEO_ID_NWC_LOGO` |
| `VIDEO_ID_STATE_GATED` (0x21) | The "Credits" row. Its SoD/Complete test is dead (`m_useBink` is 0). | `VIDEO_ID_CREDITS` |
| `OnSleep(on)` and `on_sleep(on)` | True means going to sleep (it is forwarded to the native `sleep(go_to_sleep)`). | `goToSleep` |
| `OpenBink(..., useDirtyRects)` | `VideoOpen`'s `autoDraw`. | `autoDraw` |
| `type_text_scroller::m_lineImages` | Text widgets. | `m_lineWidgets` |
| `type_record_player_death::m_extra` | The dead player. | `m_deadPlayer` |
| `type_record_move_hero::m_restoreFlag` | The hero's previous facing. | `m_previousFacing` |
| `TGzInflateBuf::m_ok` | The source began with the gzip magic; clearing it is not an error. | `m_isGzip` |
| `FindCombatPath` `siegePressure`, `front`/`tail` | The flag makes the stack avoid moat hexes. Both locals are second hexes. | `avoidMoat`, `currentSecond`/`adjacentSecond` |
| `STRIP_PORTRAIT_FRAME_SET` (0xa1) | The owner-crest set: callers pass the player as the frame. | `STRIP_OWNER_CREST_SET` |
| `m_inFilterOptions` | The random-map options pane flag. There is no scenario filter. | `m_inRandomMapOptions` |
| `TSortMapsByName::m_isNet` | Sort by file name, for the load and save lists. | `m_byFileName` |
| `CGameHeaderInfoInitMsg::m_netGame` | Its native `loadGameMode`. | `m_loadGameMode` |
| The lobby messages' `m_flag` | 1 selects the random-map list. `CNewSetupInfoMsg`'s byte is `m_randomMapSelected`. | `m_randomMapList` / `m_randomMapSelected` |
| `getCommonGameVersion`, `onGameHeaderInfoInitMsgEx`/`RS_GAME_HEADER_INFO_INIT_EX`, `RS_GAME_TRANSMIT_PENDING`, `RS_HEADERS_REQUEST`/`requestMapHeaders` | The Complete random-map protocol. | `getCommonGameContext`, `onRandomMapHeaderInfoInitMsg`/`RS_RANDOM_MAP_HEADER_INFO_INIT`, `RS_RANDOM_MAP_GENERATING`, `RS_RANDOM_MAP_HEADERS_REQUEST`/`requestRandomMapHeaders` |
| `CNetPlayerHandlerPlayer::m_townIndex` | A `TTownType`. | `m_townType` |
| `TCampaignWindow::PREVIEW_FIRST/LAST_ID` | The caption texts. The previews answer 108..127. | `CAPTION_FIRST/LAST_ID` |
| `CAdvancedOption::m_playerPosition` | The display row. | `m_rowIndex` |
| `t_custom_campaign_window::m_selected` | The selected visible row. | `m_selectedRow` |
| `HighScoreRec::m_difficulty` | `iDiffRating`, a percentage. | `m_difficultyRating` |
| `HighScoreWindowHandler` `reset`/`frame` | Creature rows. | `row` |
| `kb.cpp` `nextCampaign` | The campaign set. | `campaignSet` |
| `type_creature_offering::m_iconWidget`/`m_selectionWidget` | The left and right portraits. | `m_sourceIconWidget`/`m_offeringIconWidget` |
| `SetMenus` `disableFlag` | It means "change this item"; enabled items are enabled. | `changeItem` |
| `TGiveResourceWindow::Update` `resource` | Recipient slots on side 1. | `row` |
| `g_sellingHero`, `g_tradeWindowClass`, `g_offeredPerUnit` | The market hero, the `EMarketWindow` pane, and the left-denomination flag. | `g_marketHero`, `g_marketWindow`, `g_leftDenominated` (since `g_dealHero`, `g_tradePane`, `g_dealLeftDenom`: names that also fit the .bss walk) |
| `kSwapNoRefreshWidget` (300) | The chat edit box. | `kSwapChatEdit` |
| `OVERVIEW_HERO_LEVEL_ID`, `OVERVIEW_RESOURCE_TOTAL_ID`, `OVERVIEW_TOWN_VISITING_HERO_LEFT/RIGHT_ID` | The experience icon, the daily-income border, the one visiting-hero portrait (and an id that is never created). | `..._EXPERIENCE_ID`, `..._DAILY_INCOME_ID`, `..._VISITING_HERO_ID`/`_UNUSED_ID` |
| `lastBackpackIndex` (overview, five sites) | Index + 1, a count. | `backpackCount` |
| `TBottomViewNewTurn::m_backdrop` | The "Week N"/"Day N" caption. | `m_caption` |
| `dimensiondoorwindow` `lastFrame` | The next frame's due time. | `nextFrameTime` |
| Text rows 5, 523/524, 54, 359-361, 468, 329, 482/485 | "or"; the setup screen's "Random"/"None"; the system-chat prefix; gifts from any player; the first host connection; any lost connection; "Select %s"/"Sacrifice %s". | `GENERAL_TEXT_OR`, `SETUP_RANDOM`/`SETUP_NONE`, `SYSTEM_CHAT_PREFIX`, `GIFT_RECEIVED_FORMAT`..., `HOST_CONNECT_FAILED`, `CONNECTION_LOST`, `SACRIFICE_SELECT_FORMAT`/`SACRIFICE_CREATURE_FORMAT` |
| remote.cpp `turnDurationLineFormat`, `chatNonHuman*Format` | The system-chat join and the whisper formats. | `systemChatLineFormat`, `chatWhisper*Format` |

#### Comments the code contradicted (fixed)
- **Search:**
  - `enter_trigger` returns whether the search continues through the
    cell.
  - `enter_lith`'s extra cost is per list, and the whirlpool barrier
    penalty accumulates.
  - The enemy-only search blocks on any monster.
  - The no-monster seed applies to every search.
- **Artifacts:**
  - artraits column 7 is the fifth misc slot.
  - +0x18 is a combination index.
  - Artifact 127 is the first Armageddon's Blade id.
- **Network:**
  - `GameMode` is the network game type.
  - `g_weMoved`'s reader is `OnPlayerDropUpdateMsg`.
  - The three-dword resource message is `CGiftMsg`.
  - A stray line on `iCombatControlNetPos`.
- **Toolkit:**
  - `type_text_scroller::setText` wraps narrow first.
  - The system-options rows have enum names.
- **Lobby:**
  - The sliders: +0x1840 is the duration slider, and only the chat slider
    is a `CChatSlider`.
  - `SetHumanSlot`'s 0x69fda4 is `g_wasHuman`.
  - `CalcPosition`'s veto is the dead-player flag in load mode.
  - `iMPExtendedType`'s comment described a removed buffer.
- **Campaign:**
  - The sealed AB row gates its own locked overlay (camp1fwX).
  - The hiscore table is defined.
  - There are seven AI/combat themes.
  - The start-option class names are native Mac RTTI.
  - An orphaned "int return" note sat in victorylossconditions.h.
- **Markets and town UI:**
  - The buy-artifact slots are the right column.
  - The efficiency rows multiply.
  - castle.h has three name tables.
  - `gbCheatMenus` is /NWCGRAIL.
- **Hero and army UI:**
  - The siege-artifact mapping has no swap.
  - The swap window's arrows and receive button.
  - `overview_item_record::m_itemType` is a category code.
  - Stale recruit.h placeholders.
- **Adventure UI:**
  - The hourglass halves were swapped.
  - The hero locators take the hero rollover.
  - The kingdom allies row includes the watching player.

#### CUR moved by a native respelling (for lane OU)
- **`game::TransmitSaveGame`, CUR 100 → 99.98.** Restoring
  `TSeerData::playerInfo` moves it; this was bisected to that commit. The
  function's own source did not change. It is the identifier-spelling
  effect (behavior-catalog C12), a hint that the original spelling hashed
  differently.

#### Decision list (ON2 round 3)
| name | reading | why it waits |
|---|---|---|
| `AI_auto_combat`'s `defenderModifier` | Dreamcast records one float, `attacker_luck`. Ours feeds the defender's data. | The native name sits on a variable with a different use: the evidence conflicts. |
| winmgr fade colour locals (`oldRed`/`red` hold `blue_mask` bits) | The names are swapped against their masks. | Dreamcast names `or`/`og`/`r` here; which of our locals each one is needs the SH4 body. |
| `KEYCODE_KP_0..9`/`KP_DECIMAL` | Every consumer uses them as the grey navigation keys (same scan codes). | NH3API spellings, and both readings are true. |
| `g_saveVersionCompleteHeroRoster` (25), `g_saveVersionWideAlignments` (28) | General format steps (AB, SoD) shared with raw literals. | Which expansion each step belongs to is a guess. |
| `CNetPlayerHandler::m_playerPos`/`m_assignedPos` | The last clicked seat and the vacated seat. | Medium confidence. |
| `g_artMerchantDialog`/`g_buyWindow`, `g_tradeBackpackScroll` | The sell-artifact and buy-artifact dialogs; the backpack start. | Low confidence. |
| `castleOpen`, `MAP_ID`, `MAGNIFY_FULL_ID`, `SINGLE/DOUBLE_RESOURCE_BONUS`, `selectTown`, `m_click`, `GENERAL_TEXT_RECRUIT_TITLE`, `CAMPAIGN_ROW_AB_SEALED`, the music cue `m_track` | Each has a clearer name. | Low confidence. |
| The VW `heroCellX/Y` copies | Row and column swapped, as in the native `HeroCellX/Y`. | It needs a note or the native capitalised spelling. |
| Scenario Info and All Artifacts | An unset option would select AGRText[4] (0x5696e7), but no row is drawn with one. The altar loop stops at 16 (0x5644f4) and skips the fifth miscellaneous slot. | Verified in Complete. See the comments beside each read. |
| RS_PLAYER_ACTIVE | May name the local player. | Check the message handler and the receiving player. |

### Handover (ON2, editors round)

Method for whoever continues:
- Build the native set with the census (`build/mining-m/census.tsv`)
  plus the Dreamcast parameter/local inventory (`homm3 dreamcast
  structure`). Then list each module group's non-native identifiers,
  normalising case, underscores, scope and Hungarian prefixes.
- Read every listed name against all its writers and readers.
- Restore native spellings directly (user rule). Rename contradicted
  names, one small commit each.
- Fast-build every unit in each image that compiles the file. Delink
  owners when a compared symbol name changes, and update the review
  tables that quote the old spelling.
- Bisect any CUR move to the commit that caused it and report it for
  lane OU.

The editors round (h3maped, h3ccmped) follows below once it is done. If
it is not there, the editor groups still need the pass; the rmg*
files belong to the generator lane.

### Editors (ON2 round 4)

#### Renamed
| old | actual | new |
|---|---|---|
| `TMapSpecsSheet`/`TMapSpecsGeneralPage` `terrainStrength` | `TMapDoc::getSpecialTileFrequency()` (a Loki name), passed into the terrain op | `specialTileFrequency` / `_m_specialTileFrequency` |
| `TMapEditWnd::_computeFloatingObjRect(point)` | Every caller passes a tile position, and the result is a tile rectangle. | `tilePos` |
| `drawTransparentBitmap`'s `maskBitmap`/`inverseMaskBitmap` | Each held the other's contents (the DC names were right). | swapped |
| `SHeroPropsGeneralPageText::kCustomizeGenderCheckStr` | Labels `IDC_CUSTOMIZE_EXPERIENCE_CHECK`; gender is a radio group. | `kCustomizeExperienceCheckStr` |

Comments fixed:
- **MapValidation:** the northern neighbours are tried only for objects
  that can be approached from any direction.
- **`TTown::TGeneratorBonuses`:** these are creatures added once, when the
  event fires, not weekly growth.

#### Leads still to apply (handover)
Native (Loki) spellings to restore. These are member functions with
claims, so the owning unit must be delinked and the review and Loki
tables updated:
- Applied 2026-12-19 (lane FIXUPS): `TMapSpecsRumorsPage`'s
  `OnSelChangeRumorListbox`/`OnSelCancelRumorListbox`/`OnDblclkRumorListbox`,
  `TEditTimedEventGeneralPage::OnChangeEventNameEdit`,
  `TTownPropsGeneralPage::OnVisitingAdd/Edit/RemoveButton` and
  `TTownPropsTimedEventsPage`'s `OnSelChangeEventList`/`OnSelCancelEventList`/
  `OnDblClkEventList`; loki-unused.tsv no longer lists them.
- **`THeroPropsArtifactsPage::_m_bCustomize`:** becomes Loki's `_m_bCustom`
  (from the assert in `OnAddArtifactButton`). The strings list is in
  `/tmp/.../ON2/e2-loki-members.txt`; regenerate it with
  `strings h3maped | grep _m_`.
- **`TSecondarySkillsDlg::OnSelChangeSkillCombo1..8`:** possibly Loki's
  `OnSelChangeSkill<N>Combo`. This is medium-low confidence, because in
  Loki those handlers belong to `THeroPropsSecSkillsPage`, a different
  class.

Contradicted names:
- **`TTown::TBuildingTraits::m_building`:** this is the building's
  prerequisite, its tree parent. Rename to `m_requiredBuilding`.
- **`TMapEditWnd::_m_id` and its constructor `id`:** this is the map file
  format version (MapView passes 28, and it is
  `reconstructObject`'s read version). Rename to `_m_fileVersion`. Applied
  2026-12-19 (Loki's MapView passes 14, the RoE version).
- **The editor's `write(..., int version)`:** it receives an
  `EGameVersion` (0..2), while the readers take the file version
  (14/21/28). Rename to `gameVersion` and fix the GameObject.h comment
  that cites "h3maped 0x41f217 passes 2". The campaign editor has the
  same split: `saveCampaign`/`TScenarioRecord::write` take the campaign
  version, the readers the file version (3/5/6). The `kFileVersions`
  comment "the last is written" is wrong: `saveCampaign` writes
  `kFileVersions[version]`.
- **Campaign editor:**
  - `kRecipientBonusFmtStr` ("Receive %d %s") becomes
    `kReceiveBonusFmtStr`.
  - `TCampaignScenarioMap::m_heroes`/`getHeroes()` (the map's available
    heroes) becomes `m_availableHeroes`/`getAvailableHeroes()`.
  - `TStartingBonusPrimarySkillDlg::_m_numSkills` counts the raised
    skills: `_m_numRaisedSkills`.
  - `TPlayerInfo::m_bGenerateHeroAtMainTown`: maybe the map editor's
    Loki `getBGenerateHero`/`m_bGenerateHero` (it is a different class,
    so low confidence).
- **Medium or low confidence:**
  - `_TPlayerBookkeeping::m_numHeroPlaceholders` counts only power-rank
    placeholders. `clearPlaceholderHeroID` never increments it: a
    possible retail bug, so check the bytes.
  - `TArtifactsDlg::_m_slotClassCounts` is the locked-slot counts (the
    game's `m_lockedSlotCounts` contract).
  - `_m_owner` in the flaggable and garrison dialogs is the radio index
    (owner + 1).
  - `TFindDlg` `findType` is a pattern index (`getFindType` is Loki's).
  - `TGameMapMask::_TLayer::m_numTiles` counts marked tiles.
  - `lastRow` in `TObjectPaletteWnd` is an exclusive end (`endRow`).
  - `_m_quantityChoice` is the custom-quantity radio.
  - `_m_numTeams` is the radio index (teams - 2).
- **Comment fixes still open:**
  - The MiniMapWnd "owned objects win" comment: it is ownable
    (flaggable) objects.
  - objecttype.cpp's "unplaced object (category 0)": it is the generic
    category.
  - `TSecondarySkillRecord`'s mastery asserts use Loki's three-mastery
    `kNumMasteries`.
  - TownPropsSheet's "Loki object 90" (probably 94), and the other
    duplicated Loki object numbers (19, 15, 56). Corrected 2026-12-19
    (docs/cleanup/editors.md).
  - `kToughDifficultyStr` ("Hard").
  - `SAddStartingBonusDlgText`: the same group serves editing too.
  - The crossover `kNumOldArtifacts` comment.
  - Possible retail bug, to check: an RoE campaign saved as file
    version 3 writes the 145-creature plane but reads 138.

## Coverage of the names we chose (lane NAMING, 2026-12-19)

Every declaration in the game manifest either has an independent native
spelling or a row in the [review decisions](../../config/reviews/name-review.tsv).
`homm3 name-review` writes the coverage list to
`build/name-review/inferred.tsv`: each spelling no native record supplies,
with its decision, the evidence and rationale, and for an open name the
`Settled by:` condition that would close it. [name-review.md](name-review.md)
describes the columns and how to list one class.

| Decision | Meaning | Names |
| --- | --- | ---: |
| `keep` | Our spelling, from what the declaration stores or does and its neighbours | 18,977 |
| `nh3api` | The NH3API headers' spelling; no native record has one | 131 |
| `unresolved` | Open; the rationale ends with `Settled by:` | 101 |
| `rename` | A proposed change still to apply | 0 |

The other 2,083 reviewed rows are `native`: a native spelling the
automatic join missed, or one of 145 that only optional inputs attest
(the Loki map editor's symbols and class names, the HD Edition's Windows
RTTI, the Chinese build's RTTI), recorded so the review stays complete
where those are not staged. 30,851 further spellings are attested
automatically. The two evidence gaps are the Loki game binary, which is
not staged on the reviewing machine, and the CodeWarrior prefix header,
which no Windows profile parses.

### Refresh after the cleanup

The comment and constant cleanup (`d1084458e`) left 4,036 decisions with
stale fingerprints and 401 whose declarations had moved or gone. Each
stale row was compared with the code at the ledger's previous refresh
(`875a8c565`). For 3,315 the statements that use the name were unchanged
or changed only away from the name, 369 changed only their own type
spelling or array bound, and 320 gained uses where a number became the
name. The remaining 32, whose uses moved or disappeared, were read one by
one. Every game function was byte-identical across the cleanup, so no
role changed and those decisions stand. 133 re-keyed declarations (a new
parameter type, a moved header) carry their decisions, and 268 removed
declarations left the ledger. The 137 new names received decisions.
The generator review that followed changed the statements around 50
names in `rmg.h` and `rmg.cpp` in the same ways, and their decisions
were carried the same way.

### The Codex review groups

Codex's naming pass (19 December) left 25 paired patch groups for
Complete and SoD, with 19 renames and 5 removals among them. All 25 are
in the tree: the cleanup commit applied them, adapting a few hunks to
the code it had already changed. Each hunk was checked against the
current sources:

| Group | State |
| --- | --- |
| newgame, tradpost, overview, kb, army-defaults, unused, spellbook-filter, town-events, screen, screen-calls, movies, combat-music, export-headers, export-game, export-ui | Applied as proposed. |
| ai | Applied. `g_oneUseFlags` and `g_aiArtifactEffectDefinitions` stay external symbols: the stock link depends on them. |
| combat | Applied: `CCombatChatEdit` is defined in `combatwindow.cpp`, where Dreamcast has it, and its forwarding header is gone. |
| creature, spellbook, spells | Applied. `g_creatureTypeTraitsStorage`, `g_spellTraitsImp` and the three bolt colour tables stay external symbols for the same link reason. |
| events | Applied, except that six AI prototypes stay beside their callers in `events.cpp`: moving them into `philai.h` changed register and stack choices in `advManager::DoCombat`, `AI_enter_town` and `CEnterNameEdit::OnKillFocus`. |
| paths, spellcontext | Applied. |
| geometry | Applied through the later screen group: `SCREEN_WIDTH` and `SCREEN_HEIGHT` (Dreamcast's own globals) replace the proposed `WINDOW_SCREEN_*`. |
| screen-owner | Applied: `EWindowMetrics` lives in `screen.h`. |

The 19 renames (`OVERVIEW_END_DIALOG_ID`, `g_waveColumnOffsets` and 17
unread locals now called `unused...`) and the 5 removed padding members
are all present. The unread locals stay `unresolved`: an unused store
gives a type and an initial value, not a purpose.

### Names whose only source is NH3API

NH3API is a modding header library, not a native build. Where its
spelling is all we have, the decision is `nh3api`, so the class can be
listed and shrinks as native evidence turns up. After this pass it holds
131 names:

| Family | Names | Note |
| --- | ---: | --- |
| `EKeyCodes` and its `KEYCODE_` names | 59 | The type, the prefix and the 58 names NH3API's `key_codes.hpp` also has. Our own additions (`KEYCODE_HOME`, `KEYCODE_NUMBER_ROW_2`, ...) are `keep`. |
| `creatureFlags` | 31 | The words of NH3API's `CF_` constants in our spelling. `creatureDead` (NH3API's `CF_IMMOBILIZED`) is ours and `creatureUnused` is open. |
| `ECombatAction` and `COMBAT_ACTION_` | 14 | |
| `MAGIC_TERRAIN_` | 11 | The type `TSpecialTerrainType` fits the SoD jumps. |
| `NORMAL_DIALOG_` | 5 | `DEFAULT`, `YESNO`, `POPUP`, `CHOOSE`, `CHOOSE_OPTIONAL`; the other three modes are ours. |
| `DIALOG_RETURN_` | 4 | `CANCEL`, `OK`, `ACCEPT`, `DECLINE`, with NH3API's values. |
| hero specialty | 4 | `eHeroAbilityCreatureUniversal` and the three `m_creature...Bonus` fields. |
| sound manager | 3 | `m_sampleNum`, `m_currentTerrainMusic`, `m_playSounds`. |

This pass replaced NH3API spellings where native evidence decides:

- **`chs_stand` .. `chs_cast` are native.** Dreamcast's sequence-name
  table (`CSprite::GetSequenceName` 0x73880) spells every `cs_` and `hs_`
  enumerator exactly as its CodeView records do and holds the five
  `chs_` names in order.
- **`eClassPlaneswalker`.** The display label is one word, and
  Dreamcast spells the one-word label as one word (`eClassBeastmaster`);
  the capital W was NH3API's.

Two member families were spelled after their native neighbours:

- **`Bitmap24Bit`'s fields stay `DataSize`, `ImageSize`, `Width`,
  `Height` and `map`.** Dreamcast's `Bitmap8Bit`, `Bitmap16Bit` and
  `Bitmap816` keep the first four at the same offsets and their pixels
  in `map`, which their `GetMap` returns as this class's does. Three
  native classes with the same layout are evidence enough to stand as
  reconstruction in place of the `m_` form.
- **`MemorySampleStructure`'s buffer stays `m_data` and `m_size`.**
  Spelled `memData` and `memSize`, after the record's own `memHSample`,
  `memCindex`, `memVolume` and `memLooping`, they reorder the external
  symbols of four campaign editor objects and break that editor's forced
  link. The words are NH3API's; the rows are `keep` with that reason.

The five header notes that said a family "follows NH3API" now say which
names are NH3API's. Hero, artifact, creature and spell enumerators share
only the game's display names with NH3API and are not in the class.

### Other renames

- **`kNumRandomSigns`** (was `g_randomSignCount`): the file-scope count
  of `randsign.txt` rows. It bounds `cRandomSignText` beside
  `gArtifactEvent[kNumArtifacts]`, and native counts use `kNum`.

### What stays open

101 names are `unresolved`. Each rationale ends with what would
settle it:

| Kind | Names | Settled by |
| --- | ---: | --- |
| Unread locals | 39 | A native local name for the slot, or a reader in another build. |
| Unread globals and data gaps | 24 | A reader in any build, or a data symbol at the paired address. Their suffixes were chosen for the `.bss` name walk. |
| Padding and unread fields | 13 | An access to the offset, or a native type record. |
| Function and record names the SoD jumps reject | 11 | A spelling whose decorated name falls in the recorded jump interval (two rows are the empty treasure-block member, which has a jump but no name). |
| Others | 14 | Named in each row: a caller, a menu caption, a creature row with the bit set. |

The map generator and object type sources are being reviewed separately;
their open rows (`type_monster::m_unknown28`, `type_map_def::m_opaque0020`,
`type_random_map_generator::m_opaque0f04`, `type_treasure_block::unusedMember`,
`write_header::unusedPlayerFlags`, `remove_block::cell` and
`is_inside_obstacle::blocked`) are in the same list.

### The jump-table search

`homm3 odbuild ilt` tests a proposed decorated name against the Chinese
SoD jump that leads to the paired body. Six of the eight rejected names
(eight of the eleven rows) were searched with natural spellings in each
class's style
(Pascal, camel and snake forms of the verbs and nouns their callers
suggest, with the plausible return, parameter and class spellings):

| Name | SoD body | Window | Tried | Result |
| --- | --- | --- | ---: | --- |
| `t_campaign_state::isCampaignCompleted` | 0x4ad0d0 | 3607..3610 | 1,320 | Only `campaignWon(int)` on `SCampaign` fits, a camel-case overload of the class's snake-case `campaign_won()`; expected by chance at this many tries. |
| `t_net_file::get_size` | 0x5c4ae0 | 5564..5565 | 1,280 | `get_index` fits, but only with an `int` or `long` return or without `const`; the `unsigned int ... const` form misses. |
| `ReadTCPAddressArgument` | 0x58f2c0 | 184..186 | 414 | None. |
| `openCampaignVideo` | 0x58ae70 | 3957..3958 | 172 | None. |
| `TSingleSelectionWindow::updateRandomMapOptionWidgets` | 0x673c80 | 4711..4712 | 1,440 | None. |
| `TSingleSelectionWindow::setMapHeaders` | 0x678480 | 1298..1299 | 2,016 | None. |

A window of two to four buckets out of 7,123 admits about one random
spelling in two to four thousand, so a lone fit among a thousand tries
proves nothing unless it is the natural name. None of these is, and no
name changed. `get_index` stays a lead in its row. The other two names
need inputs the search does not have: the record name
`TResourceArchiveContext` sits in a six-argument decorated name whose
SoD argument types (the anonymous-namespace `t_lod_id` and the sound
file type) are themselves uncertain, and the empty treasure-block member
has no caller or body to suggest a name.

### Records that mix native and project member styles

A mechanical check found where our member names clash with their
neighbours: records whose native members (two or more, attested or
`native`) use the original style while members we named carry the
project's `m_` prefix. Most of these members are Complete additions that
Dreamcast's older layout lacks. The rule, decided on 19 December: a
proven native member keeps its native spelling, and a member we name
follows the project's `m_` rule, even beside native neighbours. None of
these members is renamed. `Bitmap24Bit` above is not in the list: it
has no native members of its own, and its spelling rests on its native
siblings. The list records where the two styles meet,
generated from `build/name-review/names.tsv` on 19 December:

| Record | Native members, e.g. | Ours with `m_` |
| --- | --- | --- |
| `CAdvPopup` | `exitId`, `exitCodeX`, `exitCommand` | 1: `m_wasInPopup` |
| `CChatManager` | `msgArray`, `currMsg`, `msgCount` | 1: `m_chatMemSample` |
| `CMapHeaderData` | `iVersion`, `IsPlayable`, `iDifficulty` | 5: `m_maxHeroLevel`, `m_placeholders`, `m_victoryCondition` ... |
| `CMapHeaderData::TPlayerSlotAttributes` | `CanBeHuman`, `CanBeComputer`, `AIStrategy` | 4: `m_hasMainTown`, `m_mainTownType`, `m_numPlaceholders` ... |
| `CNetPlayerInfo` | `dpid`, `sName` | 1: `m_installLevel` |
| `CObjectType` | `ImageName`, `Width`, `Height` | 2: `m_recommendedTerrainMask`, `m_mapTypeId` |
| `HeroExtra` | `Owner`, `id`, `bCustomName` | 9: `m_mapIdentifier`, `m_customExperience`, `m_hasCustomBiography` ... |
| `MemorySampleStructure` | `memHSample`, `memCindex`, `memVolume` | 2: `m_data`, `m_size` |
| `MonsterInfo` | `qty`, `disposition`, `never_flee` | 1: `m_growthRemainder` |
| `NewSMapHeader` | `Name`, `Description` | 1: `m_availableHeroes` |
| `NewfullMap` | `ObjectTypes`, `Objects`, `Sprites` | 5: `m_questGuardList`, `m_heroPlaceholders`, `m_quests` ... |
| `SGameSetupOptions` | `color`, `handicap`, `alignment` | 1: `m_path` |
| `TAdventureMapWindow` | `RadarWidget`, `MapWidget`, `ChatTextWidget` | 3: `m_heroPortraits`, `m_heroLocators`, `m_immersion` |
| `TCampaignBrief` | `zBuffer`, `oldVolume`, `RolloverWidget` | 10: `m_scenarios`, `m_campaign`, `m_selectedScenario` ... |
| `TCampaignWindow` | `lastActive`, `currentCampVideo`, `saveVideoFile` | 2: `m_campaignAvailable`, `m_firstCampaign` |
| `TGzDeflateBuf` | `_m_zstream`, `_m_pInBuf` | 1: `m_crc` |
| `TGzInflateBuf` | `_m_pSrcBuf`, `_m_zstream`, `_m_pInBuf` | 4: `m_crc`, `m_isGzip`, `m_sourceEof` ... |
| `TLinePlacementOp` | `_m_pMapFilter`, `_m_lineType` | 1: `m_position` |
| `TLineTilesetTraits` | `_m_numTiles`, `_m_aLineShapeProps` | 1: `m_framePatterns` |
| `TNormalDialogInfo` | `dialog_text`, `x`, `y` | 1: `m_useTextScroller` |
| `TNormalTerrainTypeTraits` | `_m_specialPercent`, `_m_numTiles`, `_m_akTileProps` | 1: `m_ranges` |
| `TSeerHut` | `NameIndex`, `CompletedByPlayer` | 1: `m_reward` |
| `TSingleSelectionWindow` | `clickTime`, `loadGameMode`, `saveGameMode` | 25: `m_randomMapMode`, `m_versionIcon`, `m_inRandomMapOptions` ... |
| `TSpellbookWindow` | `AllowedContext`, `Hero`, `EnemyGroup` | 1: `m_magicTerrain` |
| `TSpreadsheetResource` | `Spreadsheet`, `Data` | 1: `m_dataSize` |
| `TTerrainPlacementOp::_TImpl` | `_m_terrainType`, `_m_invalidSet` | 5: `m_adapter`, `m_transitionStrength`, `m_size` ... |
| `TTimedEvent` | `Message`, `ResQty`, `PlayerFlags` | 1: `m_applyToHuman` |
| `TViewWorldWindow` | `RolloverWidget`, `origin`, `viewable_width` | 2: `m_surfaceButton`, `m_undergroundButton` |
| `TownExtra` | `playerOwner`, `bCustomBuildings`, `BuildingBuiltMask` | 2: `m_mapIdentifier`, `m_fixedSpells` |
| `VictoryConditionStruct` | `Type`, `AllowNormalVictory`, `AppliesToComputer` | 1: `m_numDays` |
| `army` | `bShowAttackFrames`, `bShowRangeFrames`, `iShowAttackFrameType` | 1: `m_faerieDragonSpell` |
| `button` | `buttonIcon`, `normalFrame`, `selectedFrame` | 1: `m_highlightedFrame` |
| `combatManager` | `netMsgHandlerPause`, `giNextAction`, `giNextActionExtra` | 6: `m_magicTerrain`, `m_artifactCastPending`, `m_hasAngelicAlliance` ... |
| `combatManager::SElevationOverlay` | `terrainMask`, `x`, `y` | 1: `m_specialTerrainMask` |
| `combatManager::TArcher` | `type`, `Sprite`, `Missile` | 1: `m_armySlot` |
| `combatManager::TObstacleInfo` | `height`, `width`, `numSquares` | 2: `m_terrainMask`, `m_specialTerrainMask` |
| `font` | `fs`, `Palette`, `Data` | 1: `m_dataSize` |
| `game` | `newGameWin`, `spellAllocInfo`, `bGrailAsked` | 4: `m_spellDisabledInfo`, `m_heroPoolMap`, `m_ssDisabled` ... |
| `garrison` | `playerOwner`, `garrisonArmy`, `mapX` | 1: `m_removableTroops` |
| `hero` | `mana`, `id`, `playerOwner` | 5: `m_mapIdentifier`, `m_lockedSlotCounts`, `m_sex` ... |
| `heroWindow` | `priority`, `nextWindow`, `prevWindow` | 1: `m_sleepCount` |
| `mine` | `playerOwner`, `type`, `is_abandoned` | 1: `m_guards` |
| `pathCell` | `visited`, `bIsTrigger`, `in_boat` | 1: `m_startAtTrigger` |
| `playerData` | `color`, `numHeroes`, `currHero` | 1: `m_offeredCombinations` |
| `soundManager` | `ds`, `bChangeSounds`, `MP3Playing` | 6: `m_mssHandle`, `m_samplesEnabled`, `m_sampleHandles` ... |
| `t_campaign_state` | `bIsCheater`, `bSecretActive`, `iCurMap` | 2: `m_crossoverArrayIndex`, `m_mapScores` |
| `t_save_game_header` | `id`, `version` | 11: `m_gameType`, `m_mapHeader`, `m_mapSetup` ... |
| `type_AI_combat_data` | `creatures`, `mana`, `can_cast_spells` | 1: `m_magicTerrain` |
| `type_AI_creature_swapper` | `army`, `adjacent_army`, `morale` | 1: `m_hasAngelicAlliance` |
| `widget` | `parentWindow`, `prevWidget`, `nextWidget` | 1: `m_sleepCount` |
