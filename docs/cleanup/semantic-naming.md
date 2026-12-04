# Semantic naming audit (lane S)

This audit checks project-chosen names against everything the program does
with them. It follows the HoMM2 naming pass. Each entry gives the old
reading, the actual meaning, the evidence (every writer and reader, strings,
native evidence) and what changed in the source. Retail behaviour that looks
like a bug stays as it is, and the source says so in a comment.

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
- **Not changed:** game setup's literal `personality = 3` (Human) still
  has no name.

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
  town and hero army slots, bounded by `TOWN_DWELLING_COUNT`. They are now
  bounded by `armyGroup::ARMY_GROUP_SLOT_COUNT`. All three counts are 7.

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

## Reported but not changed

