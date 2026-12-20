# Enum and constant cleanup

This review follows the HoMM1/HoMM2 constant-reuse pass: values are merged
only when their producers and consumers represent the same quantity. Equal
integers alone do not establish one domain. Native spellings and the Windows
ABI remain authoritative. This is a scoped review, not a claim that every
HoMM3 domain or literal has been audited.

## Tracing a value across files

Run `homm3 enums --resolve --by-value --summary` after a source edit.
Then use `homm3 enums --value 5` to see the names, integer spellings and
source lines together. `homm3 enums --cross-file --value 5` narrows the
list to shared destinations in at least two files. Start with
`homm3 enums --min-files 5 --mixed` to see where several files use a
number and some already have a name for it. The [value map guide](enum-census.md)
describes the reports and their limits.

Start with a producer and its consumers. `townManager::SetupTown` fills
`MonPix` and `currentDwellingIDOff` in the same loop over the creature
tiers. Both arrays and the loop use `kNumCreatureTypesPerTown`. A troop
roster also has seven slots, with its own limit in `armyGroup`.

Choose a name that preserves the relationship. `HERO_BOAT_PARTS` is the
product of the sprite's three columns and two rows. The last part is
`HERO_BOAT_PARTS - 1`. The adventure and world views both use
`HERO_BOAT_SOURCE_X` and `HERO_BOAT_SOURCE_Y` to reverse the anchor
offsets. The [drawing code](../../src/Game/advmgr.cpp) shows the grid.

Keep a local explanation where it reads more clearly. In
[`army.cpp`](../../src/Game/army.cpp), the sample volume of 64 is about
half the Miles range. In the campaign window destructor, the literal
six records how many preview handles the game actually closes. Using
the number of campaigns there would change the behavior.

Check all affected translation units with VC6. A declaration in a
shared header can change register allocation in another function.
For example, the slider frame numbers use ordinary preprocessor
definitions in [`slider.h`](../../include/Game/slider.h). A class enum
changed code in the army and campaign briefing units. The definitions
preserve the frame names and the original instructions in both.

The two hull choices in [`advmgr.h`](../../include/Game/advmgr.h) work the
same way. Adding both to the enum changed `recruitUnit::Update` at
`0x5503a0` from 100% to 97.60%. Using `#define` for the two choices
restored the original bytes. Both builds still read the same header.
The type stored in the save remains a signed byte.

The game uses [`NO_PLAYER`](../../include/Game/playercount.h) for a
missing player. The [editor's `TPlayer`](../../include/Editor/Player.h)
defines `ePlayerNone` from the same signed value. Moving the whole enum
into the common header changed the output of four unrelated functions
at `0x441610`, `0x4590c0`, `0x4a7250` and `0x57cee0`. Sharing just the
value kept all four exact and preserved the editor's typed interface.

When an expression constructs an object, keep the construction visible
to VC6. The two missing points in [`mapcell.h`](../../include/Game/mapcell.h)
have different coordinates. The path search tests for 255, while a
missing puzzle guess has negative coordinates. Each name expands to
the appropriate `type_point` constructor. A function returning a point
changed inlining in `hero::Fly`. In `SeedPosition` and the puzzle searches,
copy initialization also changed the generated code. Those locals keep
direct initialization.

Check the artwork. A [stack icon](../../include/Game/iconwdgt.h) and a
[hero portrait](../../include/Game/border.h) both occupy 58 by 64 pixels.
Their compact versions measure 32 by 32 and 48 by 32 respectively.

Distinguish the sprite from its hit area. In [button.cpp](../../src/Game/button.cpp),
`button::Main` checks the widget dimensions and `button::Draw` uses the
sprite dimensions. The multiplayer Back button uses the same
64 by 32 picture in two layouts. In the transport menu it gets a 64 by 48
hit area like its neighbours. [The tavern](../../src/Game/townmgr.cpp)
does the reverse. Its guild button shows a 64 by 32 picture in a 64 by 30
slot beside Close.

Even the same picture can have a different index. The [hero screen](../../src/Game/hero.cpp)
uses frame 5 for Knowledge in `PSkil42.def`. In `PSkil32.def` frame 5 shows
spell points. The names embedded in the sheets have the same suffixes
in the same order, but the pictures at positions 3 and 5 trade places.
The [level-up window](../../src/Game/levelupwindow.cpp) passes the skill
number through unchanged, so Knowledge gets the spell point picture.

For a run of trailing arguments, put the usual values in the declaration
when their meaning is clear. [`combatManager::DrawFrame`](../../include/Game/cmbtmgr.h)
normally refreshes the background and presents the frame immediately.
The calls that limit the redraw or wait for an animation still specify
those options. A default argument changes neither the parameter type
nor the number of arguments the compiled caller passes.

Check the final link as well. In [`rmg.cpp`](../../src/Editor/rmg.cpp),
reading the terrain placement interface before `gzfile.h` preserves
the order of the map destructor and the vector constructor. Reversing
those headers changed which copy of the constructor LINK kept, even
though the compiled function bodies were byte-identical.

The checked export exercises the link from the published sources as well.
When the exporter strips matching annotations, some lines disappear.
The [exact build restores those line breaks](../vc6/line-records.md)
in temporary copies for VC6. A `#line` directive can itself change the
order of two functions in `rmg.obj`. Both builds keep the same constant
names and expressions in the published files.

The writable [`Bitmap16Bit::GetMap`](../../include/ResourceManager/bitmap16.h)
takes the origin by default. The read-only overload takes explicit
coordinates. Its only call at the origin is in `Grab`. Giving that
overload defaults as well moved `wingdi.obj` behind `winocc.obj` and
`cmdtarg.obj` in the campaign editor link, changing the order of
`abs.obj` and `memcmp.obj`.

## Reviewed domains

| Domain | Decision | Evidence and disposition |
| --- | --- | --- |
| `include/Game/artifact.h`'s `ArtifactClass*` | Canonical | `TArtifactTraits::m_class` stores the ARTRAITS.TXT `S/T/N/J/R` masks. The parser (`0x0044cd50`, DC helper `0x050058`) writes these masks; the sacrifice offering (`0x0055fc30`) reads the same field; `game::GetRandomArtifactId` intersects that field with its class-mask argument. Preserve the existing names, including Loki-proven `ArtifactClassSpecial`. |
| `ESacrificeArtifactClass` | Reuse | Its four members duplicate the treasure/minor/major/relic artifact masks. Retire the enum and use `ArtifactClassTreasure/Minor/Major/Relic` in the offering switch. This is a shared trait encoding, not a window-local classification. |
| Creature-bank level count | Retain separately | The retail constructor at `0x0047aad0` walks four `0x60` level records inside a `0x190` traits record. Name this array extent and use it for the loader's level countdown and the random selection's final-level fallback. Four levels are unrelated to four possible guard types. |
| Creature-bank guard-type table width | Retain separately | Each loader row contains up to four creature types followed by `eCreatureNone`, hence five entries. This is not the seven-slot `armyGroup` capacity or the number of generated guard stacks. |
| `type_creature_bank_guard_shape` | Retain | Its 1/2/3 labels dispatch on the number of occupied army stacks. They are not creature IDs, level ordinals, or resource IDs even where the integer values coincide. |

## Source changes

- Remove four redundant sacrifice-window class enumerators and reuse the
  canonical artifact classes in the four switch arms.
- Replace five numeric class assignments in `InitializeArtifactTraits` with
  the corresponding existing names. Preserve the `R/J/N/T/S` branch order,
  the integer `m_class` field and the helper's signature.
- Replace the four creature-bank reward masks with the same canonical names.
  Preserve `GetRandomArtifactId(int)` and its ability to accept combined masks.
- Give the four-level bank extent one owner and couple its two traversal
  bounds to that declaration. Give the four guard-type spreadsheet entries
  one local count; use that count plus the sentinel for the lookup table and
  its copy loop. Keep arithmetic identities and explicit split recipes as
  numbers where they express quantities rather than domain IDs.

## Artifact masks and creature IDs

`GetRandomArtifactId` accepts a bit mask. Callers now pass the individual
artifact classes or combine them with `|`. The tomb's random selection
chooses one class before the call. Its cutoffs of 30, 80 and 95 are
cumulative probabilities.

The army roster now stores `TCreatureType` directly. Its empty slots use
`eCreatureNone`. Map and save readers decode the signed creature ID at the
file-format boundary. See [the union census](unions.md).

`homm3 constants --name ArtifactClass` also identifies
`g_rmgQuestArtifactClass = 2` in `src/Editor/rmg.cpp`. Both uses mask
`TArtifactTraits::m_class` in `placeSeerHutForArtifact`; the adjacent retail
evidence (`0x0054b4db`, `0x0054b536`) explicitly identifies the treasure
class. This is an actionable reuse of `ArtifactClassTreasure`, deferred to
the RMG owner to avoid overlapping concurrent work. Conversely,
`g_allRandomArtifactClasses = 0x1e` is the combined random-eligible mask;
its role remains distinct even when its initializer is later expressed as
an OR of the four ordinary artifact classes.

The bank loader's minimum spreadsheet row count (`13`) is retained. Its
four-level traversal does not establish a simple relationship between that
guard and `CREATURE_BANK_COUNT`; replacing it with an attractive arithmetic
formula would assert an unproven file-format invariant. The splitter's `5`,
`2+3`, and `2+2` quantities are explicit distribution recipes, not the guard
table's capacity. The `random(1, 100)` endpoints express the percentage roll
used by chance fields. Spreadsheet column offsets remain local format
positions; this pass has not reviewed all of them.

## Existing enum branch

`cleanup/strict-enums` at `388baae83` is separate from this review's starting
commit `eb0115861`. It contains strict-enum audit tooling plus primary and
secondary skill, mastery, spell-school, artifact-slot, town, terrain, ground
shape, road/river, hero-class and resource-type changes. Its resource type
commit reports Dreamcast spellings and unchanged VC6 function code in all
three images. These are recorded claims from that branch, not validation of
this pass. The associated worktree also contains unfinished edits; do not
copy its working tree or describe those changes as landed here.

## Validation

`homm3 build --fast artifact creature_bank sacrifice_window` passed with the
pinned VC6 profiles after the SSD worktree's objects and retail targets were
prepared. All three units reported **no MAX change**:

- `creature_bank`: its three compared functions remain 100%.
- `sacrifice_window`: all 55 compared functions remain at MAX 100%; the
  changed offering helper at `0x0055fc30` also measures CUR 100%.
- `artifact`: nine of ten functions remain at MAX 100%. The existing
  `InitializeArtifactTraitsTable` residual at `0x0044cd50` remains
  MAX 90.2020% (CUR 90.20198%, HIST 91.8812%); no new mismatch is claimed as
  solved by this naming cleanup.

The command log is `build/enum-cleanup-build.log` (ignored). The constant
index (`homm3 constants --name ArtifactClass`) confirms the shared five
class masks and exposes the two follow-up constants discussed above.
The parser's Dreamcast line layout was inspected with
`homm3 dreamcast lines dc:0x050058`; no expression, branch, declaration
lifetime or helper boundary was changed to imitate that layout.

`homm3 status update --write-readme` banked the measurements with no MAX
reset or lost historical peak. The unchanged-source `create_artifact_widgets`
row moved from CUR 100% to 99.5747%; its source hash, MAX 100% and HIST 100%
are unchanged. This is recorded TU/compiler-state noise, not a reason to
introduce source changes to steer that row back.

These are game comparisons. Shared-source editor checks belong to the
coordinator's integration gate; this lane does not claim independently
verified editor or Mac scores.

## Integration ownership check

The full cleanliness gate caught the new guard-count enum in the source file.
It now lives beside the other creature-bank domains in `creature_bank.h`;
its inferred meaning and distinct guard/level domains are unchanged.

## Round 2: game lane

Round 2 (2026-11-29) applied existing domains in the game files reviewed in
[the game code review](code-review.md). No enumerator, constant or enum
was added or changed; every replacement reuses a name whose domain the
callee's parameter or the written field fixes.

| Domain | Decision | Evidence and disposition |
| --- | --- | --- |
| `ArtifactClass*` in `GetRandomArtifactId` | Reuse (round-1 lead, done for exact callers) | Single classes 2/4/8/16 and the combined masks 6/14 in `game.cpp` 0x4bfe70, 0x4c0630, 0x4c9dd0, 0x4ccef0 and `hero.cpp` 0x4e3070 now use the class names and their ORs. `g_allRandomArtifactClasses` is the OR of the four ordinary classes and stays a separate named mask. `game::RandomizeEvents` (0x4c0cc0) now uses the same class names. |
| `g_rmgQuestArtifactClass` | Reuse (round-1 lead, done) | Its initializer is `ArtifactClassTreasure`; the two uses in the non-exact `placeSeerHutForArtifact` still read the file constant. Checked in game and h3maped (h3ccmped does not compile `rmg`). |
| `EWindowFlags` | Reuse | `heroWindow::m_type` bits; the window constructors' `winType` and `university_window`'s `m_type` store. `0x12` = `SAVE_BACKGROUND \| SHADOWED`, `1` = `FIXED_LAYER`, `0` stays 0. |
| `font::EJustify` | Reuse | `textWidget`'s `justify` and `DrawBoundedString`'s `justification`; 5 = `CENTER \| VERT_CENTER`. |
| `iconWidget::EIconStyle` | Reuse | `iconWidget`'s `style` formal; `draw` switches on it. |
| `EMBType` | Reuse | `NormalDialog` takes an integer `iMBType`. No callers or button cases support names for values 8 and 9. |
| `EDialogReturnType` | Reuse | `DIALOG_RETURN_OK/CANCEL` for button ids 0x7802/0x7801 (the handlers already test those names) and `DIALOG_RETURN_TIMEOUT` for the 9999 dialog return. |
| `EWindowDrawIds` | Reuse | `0xffff0001, 0xffff` (and `-0xffff, 0xffff`) draw ranges. Not used for `TSubWindow`'s inverted `m_lowId(0xffff)`/`m_highId(0xffff0001)` empty-range initializer. |
| `EWindowMetrics` | Reuse | `SCREEN_WIDTH` and `SCREEN_HEIGHT` name the 800 by 600 game surface. The 16-bit pixel pitch in `bitmapBorder::zBufferDraw` is `SCREEN_WIDTH * 2`. |
| `creature_seqid` | Reuse | `army::PlayAnimation(sequence, ...)` and `m_currFrameType` in `fly.cpp`. |
| `ECombatDirection`, `EFacing` | Reuse | `path.cpp`'s literal direction and facing values; `(direction + 3) % COMBAT_DIRECTION_COUNT`. The `8`-direction count for two-hex creatures has no name and stays. |
| `SpellID` (then `ESpellId`) for `get_spell_time` | Reuse | `get_spell_time` indexes `m_spellInfluence` by spell id; `72` = `SPELL_BIND` in `path.cpp`. 23 other literal call sites (ai, findpath) are not reviewed. |
| `baseManager::STATUS_*` | Reuse | `exec.cpp` and `inputmgr.cpp` status stores and tests. |
| `ENetMessageRecipient` | Reuse | `TransmitRemoteData(..., 0x7f, ...)` = `NET_MESSAGE_RECIPIENT_ALL` in `systemoptionswindow`; 17 other sites not reviewed. |
| `MUSIC_TYPE_MIDI_ID` as the hero-speed base | Retire use | Unrelated button that happens to be one below `HERO_SPEED_WALK_ID`; the base is spelled `HERO_SPEED_WALK_ID - 1`. |
| Vendor masks | Reuse | `BINKNOSKIP` (bink.h) for the Bink open flag; `FEELIT_FSTIFF_INNERANYWALL/OUTERANYWALL` and `FEELIT_FCLIP_NONE` (FeelitAPI.h, included by the active IFC.h; the `IMM_*` aliases are not visible there). |
| RoE creature count 118 | Canonical (lane RF, 2026-12-04) | `TCreatureType::kNumRoECreatureTypes = eCreaturePixie` in `armygrp.h` beside `kNumCreatureTypes` (DC's own `kNumCreatureTypes`, its `eCreatureCatapult`, is 118). `quickherowindow`'s literal, rmg's `RMG_ROE_CREATURE_TYPE_COUNT` and the map editor's `kNumRoECreatures` take it; the two copies retire. Objects identical in every includer except unchanged-token functions listed in link-layout.md's count-sensitive table. |
| Adventure-object ids in `gQuickViewText[...]` | Reuse | `gQuickViewText` is indexed by object type; `33` = `GARRISON` in `quicktownwindow`. Other literal indices (215, 213, 83) are in unreviewed files. |

That pass left 1,319 leads in other files, including calls to
`get_spell_time` and `TransmitRemoteData`. The current value map
includes those files. Rebuild the map for current counts.

### Round 2, batch 2

| Domain | Decision | Evidence and disposition |
| --- | --- | --- |
| Hero boat flag | Reused | Early attempts to name 0x40000 changed `game::TransmitSaveGame`. The current game uses `hero::HERO_FLAG_IN_BOAT` and matches the original bytes. |
| Walk-speed bases | Canonical (new) | `TSystemOptionsWindow::HERO_SPEED_BASE_ID`/`AI_SPEED_BASE_ID`; retires the `MUSIC_TYPE_MIDI_ID` and `HERO_SPEED_GALLOP_ID` coincidences. |
| Strip, quest-log ids | Canonical (new) | `EStripWidgetIds`; `TQuestLogWindow::QUEST_LOG_VISIBLE_ROWS/SLIDER_ID`. Names invented from the documented layouts. |
| `EGameResource` in `NormalDialog` | Reuse | `resType1/2/3` select the dialog icon; `RES_*` names from `town.h`. `resExtra` operands stay numeric (they are frame or amount values). |
| `NUM_RESOURCES` vs `ARMY_GROUP_SLOT_COUNT` | Separate | hillfortwindow's resource loops used the army-slot count; both are 7, but the arrays are resource-indexed. |
| `WIDGET_CLEAR_STATUS` as a status mask | Retire use | hillfortwindow passed the command value 6 as the cleared status; it is `WIDGET_ACTIVE \| WIDGET_DRAWN`. |
| `TSpellSchool`, `TSkillMastery` | Reuse | spelldefs' school bits (column order Earth, Water, Fire, Air) and mass-spell mastery limits. |
| `TCombatWindow::EWidgetIds` | Reuse | combatcontrolsubwindow's bar ids; `0x7802` stays `COMBAT_PLACEMENT_COMMAND_1_ID`, not `DIALOG_RETURN_OK`. |
| Vial of Dragon Blood | Retain (attempted, reverted) | `ARTIFACT_VIAL_OF_DRAGON_BLOOD = 0x7f` (NH3API) in `artifact_type.h` lowers exact winmgr functions (identifier-table shift); `hero.cpp`'s and `rmg.cpp`'s file constants stay the owners for now, and the editors lane keeps `kArtifactVialOfDragonBlood`. |
| Per-edition artifact counts (127 RoE, 129 AB) | Shared | The game and both editors use the counts in `artifact_type.h`. The campaign crossover reader widens its `kNumABArtifacts` plane when loading a file older than version 6. |
| Spell flag 0x2000 | Canonical (new) | `spelldefs.h` `SPELL_FLAG_DISABLED_BY_DEFAULT`: `game::LoadMap` makes it the default `m_spellDisabledInfo`, the random-map generator (its rmg.cpp-local `RMG_SPELL_DISABLED_BY_DEFAULT`, not aliased because rmg.cpp does not include spelldefs.h) and the editors never offer such a spell. game.cpp's two uses sit in the non-exact `LoadMap` and stay literal. |
| AB movie count 57 | Earlier attempt reverted | Introducing the bound originally shifted game functions through the include chain of `game.h`. The later adoption is recorded in batch 3. |
| Default campaign music 0x22 | Earlier attempt reverted | Adding the default to `campaignmusic.h` affected the same functions. The current declaration is in `campaignmap.h`. |
| `TCampaignVersion` and `EGameVersion` | Retain separately | Each has three edition indices. The campaign editor maps indices 0, 1 and 2 to file versions 3, 5 and 6 through [`kFileVersions`](../../src/CampaignEditor/CampaignDoc.cpp) at 0x487ed0. The game also reads version 4. The editor's names for the indices are inferred. |

### Round 2, batch 3

| Domain | Decision | Evidence and disposition |
| --- | --- | --- |
| Hero boat flag | Canonical (adopted, 226aaba2a) | `hero::HERO_FLAG_IN_BOAT = 0x40000`; the batch-2 reversal is undone under the header-noise rule (CUR dips listed in the code review, max-drops 0). Remaining raw sites are in the second lane's files and in unreviewed or non-exact functions. |
| Vial of Dragon Blood | Canonical (adopted, 226aaba2a) | `ARTIFACT_VIAL_OF_DRAGON_BLOOD = 0x7f` in `artifact_type.h`; hero.cpp's and rmg.cpp's file constants alias it. |
| AB movie count 57 | Canonical | The prologue page offers the first `CAMPAIGN_MOVIE_COUNT_AB` movies for versions before Shadow of Death. |
| Campaign music | Canonical | [`campaignmap.h`](../../include/Game/campaignmap.h) defines both header defaults. A new campaign starts with `CAMPAIGN_MUSIC_DEFAULT_CUE` (0x22, GoodTheme). Format 4 carries no music byte, so the game uses `CAMPAIGN_MUSIC_LEGACY_CUE` (0x25, SecretTheme). A new scenario prologue has its own setting and starts at cue 0. |
| Prison text rows 102..104 | Canonical (new) | `ADV_EVENT_TEXT_PRISON_RESCUE/HERO_LIMIT/EMPTY` in events.h, the alphabetical slot between the power school and the pyramid; DoEventPrison's three local constants retire. |
| `EGameResource` picture types | Reuse | CreatureBankEvent's `0x15`/`8`/`0x24` reward records are `RES_MONSTER`/`RES_ARTIFACT`/`RES_SMALL_GOLD`; DoEventScholar's `primary + 0x1f` is `primary + RES_PRIMARY_SKILL_ATTACK`. |
| Combat victory row kinds | Reuse (lane S) | command.h's `VICTORY_DIALOG_ARTIFACT_ROW`/`VICTORY_DIALOG_SPELL_ROW` (8/9) were the `RES_ARTIFACT`/`RES_SPELL` picture kinds; `showLootedArtifacts` and `showEagleEye` now spell those and `EVictoryDialog` keeps only its page size ([semantic naming](semantic-naming.md)). |
| Cheat menu counts | Reuse (lane S) | kb.h's `APP_MENU_RESOURCE_COUNT` (7) was `NUM_RESOURCES` and `APP_MENU_SECONDARY_LEVELS` (4) `kNumMasteries` (one menu id per skill and mastery); `HandleAppSpecificMenuCommands` spells those ([semantic naming](semantic-naming.md)). |
| `TPrimarySkill` | Reuse | literal skills passed to `AdjustPrimarySkill`/`getPrimarySkill`/`setPrimarySkill` in events, cmbtmgr and command. |
| Combat pending actions | Reuse | command.cpp's own `g_combatAction*` constants (ProcessNextAction's case labels) and `AI_ORDER_*` for every `m_nextAction` literal in command.cpp; cmbtmgr's viewArmy uses `AI_ORDER_CAST_SPELL`/`AI_ORDER_CREATURE_SPELL` (the file constants are command-local). The duplicate pairs (`g_combatActionCastHeroSpell` = `AI_ORDER_CAST_SPELL` = 1, `g_combatActionCastCreatureSpell` = `AI_ORDER_CREATURE_SPELL` = 10) remain a lead to merge at the header owner. |
| `COMBAT_GRID_ROW_STRIDE` in InLineOfSight | Retire use | the 17 there is the samples-per-step count, the same divisor as `stepX /= 17.0f`; coincident with the grid stride. |
| `creature_seqid` | Reuse | `cs_wait` for archers' idle sequence; `cs_range_ur/r/dr` for GetMissileStartingPosition's `*armyDir`. |
| `eArcher*`, `eSpellEffectNone`, `WINDOW_SCREEN_*`, `MESSAGE_WIDGET`, `MESSAGE_EXECUTIVE`, `NUM_PLAYERS`, `HERO_BACKPACK_CAPACITY`, `GOLD`, `CREATURE_*` | Reuse | each at sites where the indexed array, field or callee fixes the domain (see the commit messages). |

### Round 2, batch 5

| Domain | Decision | Evidence and disposition |
| --- | --- | --- |
| Hero-screen widget ids | Canonical (renamed) | `THeroScreenWindow::EHeroScreenWidgetId` placeholders and two wrong names now carry their roles (see the code review); `g_dialogReturnDismissHero` is initialised from `DISMISS_ID`, the id WindowHandler stores as the dialogReturn. |
| `m_formation` bits | Canonical (renamed) | bit 0 `HERO_FORMATION_TIGHT`, bit 1 `HERO_FORMATION_TACTICS` (was `_GROUPED`; the tactics toggle). |
| hero.cpp spell and creature-flag constants | Retire | `g_spellFireWall/MagicArrow/Haste/ScuttleBoat` and `g_creatureAttrDragon` duplicated `SPELL_*` (armygrp.h) and `creatureDragon`; the file uses the header names. `g_ctaSiegeWeapon` (armygrp.h) is replaced by `creatureSiegeWeapon` in hero.cpp; the armygrp.h copy stays for the second lane's users. |
| `eSpellFirstCombatSpell` | Reuse | ai_tactical's cancel and caliph loops start at the first combat spell (DC SpellID range enumerator). |
| `TSpellSchool` | Reuse | `special_terrain_boosts_school`'s school bits. |
| `widget::WIDGET_SET_Y` (53) | Reuse | townmgr and hero locator highlight moves (`m_codeX = 0x35`). |
| `NORMAL_DIALOG_POPUP/DEFAULT` | Reuse | the mage guild's `qualifier ? 4 : 1` dialog type. |
| `GAME_VERSION_AB/SOD` | Reuse | `m_gameVersion`/`getGameVersion()` comparisons in exact hero, mapcell bodies. |
| Recanter's Cloak 0x53 | Reused | The spell and AI checks use `eArtifactRecantersCloak` from `artifact_type.h` and the same level cap from `spell_type.h`. |
| Lighthouse mine type 100 | Lead | mapcell readMineData stores it, hero GetMobility counts it; no name. |

### Round 2, batch 7

| Domain | Decision | Evidence and disposition |
| --- | --- | --- |
| `hero::EHeroFlags` | Canonical (extended) | every bit of `hero::m_flags` that a body sets or tests; `game.cpp`'s `g_heroRecruitReservedFlag`/`g_heroWeeklyVisitFlag` retire into it. |
| Dialog replies 0x7800..0x7802 | Merge | `DIALOG_RETURN_CLOSE` added; `TSplitDialogReturn` and `DIALOG_RETURN_SPLIT_ACCEPT` were second names for `CLOSE/CANCEL/OK`. `kb.cpp`'s `g_dialogReturnClose` retires. Window-local names of 0x7800 (`EXIT_ID`, `kSwapTradeRequestDone`) stay with their windows; townmgr's `EXIT_BUTTON_ID` family was later merged on the evidence that `m_dialogReturn` is stored from and tested against it (see [the enum census](enum-census.md), batch 2). |
| Creature attribute bits | Merge | `creatureFlags` (creature_flags.h) is the one domain; eight `g_cta*` constants in armygrp.h, ai_combat, ai_player and viewarmywindow retire. |
| Spell-trait flags | Canonical (moved) | `ESpellTargetFlags`/`ESpellTraitFlags` beside `TSpellTraits` in armygrp.h; `SPELL_FLAG_DAMAGE` new. `RMG_SPELL_DISABLED_BY_DEFAULT` stays as the generator's alias because tools/homm3-rmg exports the `ERmg*` enums. |
| DirectPlay connection flag | Reuse | the SDK's `DPLCONNECTION_CREATESESSION`; the project enum goes. |
| DirectPlay system messages and player kind | Reuse | `CDPlay::ReceiveSystemMsg` (0x497910) switches on the SDK’s `DPSYS_*` message IDs and casts each packet to the corresponding `DPMSG_*` record. `CDPlayHeroes` tests the create and destroy packets’ `dwPlayerType` against `DPPLAYERTYPE_PLAYER` (0x552b40 and 0x552920). The two project enums had no independent type or encoding. |
| Video ids | Canonical (new) | page turns and the transfer bar, by descriptor row. |
| Spell effect 81 | Canonical (new) | `eSpellEffectAcidBreath`; `eSpellEffectPoof` is Complete's row 82. |
| Window ids | Canonical (new or renamed) | recruit, high score (Dreamcast spellings), bottom view, overview count bands, `NORMAL_DIALOG_ICON_COUNT`. |


## Bare literals (lane C, 2026-12-04)

`homm3 constants --literals` ranks the literals coupled to a named
quantity (score 2 or more: bounds, sizes, template widths and array
dimensions). Each is decided one of three ways: replaced by the existing
name of its domain, kept as a number with a row in
`config/reviews/literals.tsv` (globs over file, context, spelling and
source line, plus the reason; the tool hides kept literals, `--kept` lists
them, `--stale-reviews` finds rows that keep nothing), or left open. Start:
2,114 ranked. At the lane C2 checkpoint: 79 open (all in non-exact functions), 1,865
kept, 170 replaced by names. These counts describe the scan at that checkpoint.

Replaced (each object-identical in every unit of every image that compiles
the file): text tables by primary skill, terrain and town type; the moat
messages by town type; singleselectionwindow's map-format class and player
flag row; game's player bitset, Sunday and the available-hero set;
advmgr's adventure-view clip bounds and river/road tileset extents; RMG
per-town, per-terrain, per-resource and per-player extents; town.h's
per-town-type static tables and spell mask. Lane C2: palette copies by
`sizeof`; Slayer and secondary-skill caps by `TSkillMastery`; skill rows by
`kNumPrimarySkills`/`kNumSecSkillsPerHero`; non-gold resource scans by
`GOLD`; alignment buffers by `kNumTownTypes + 1`; cmbtmgr.h's per-town
tables by `kNumTownTypes`; horde columns and dwelling slots by
`TOWN_HORDE_SLOTS`/`TOWN_DWELLING_SLOTS`; dialog icons by
`NORMAL_DIALOG_ICON_COUNT`; the crossover creature mask by
`kNumCreatureTypes`; the editor's older artifact rosters by
`kNumRoEArtifacts`/`kNumABArtifacts`; the combat grid by
`COMBAT_GRID_ROW_COUNT` (new in drawing.h, cells over stride) and
`COMBAT_GRID_COLUMN_COUNT`; hot-seat edits by `CHotSeatMan::MAX_PLAYERS`;
player rows by `kNumPlayers`.

Kept families, one reason each: struct padding, reserved, unknown and
unused bytes; character buffer capacities; retail data table lengths
(`DATA(...)` definitions, also with the claim on the line above, and the
generator's static tables); retail member extents fixed by the layout
offsets in their comments; text-table row counts and their loader bounds;
file read/write byte counts and packed record sizes; save-format, map- and
campaign-file stream versions (no named versions); percentage rolls (any
`Random(1, 100)` comparison); game rules and AI heuristics (prices,
thresholds, caps, horizons); widget reservations and layout extents;
RMG template and generator layout extents.

The generator's two `m_objectCountByType` arrays now share
`ADVENTURE_OBJECT_TRAIT_COUNT` with the loader of the 232 rows of
`OBJNAMES.TXT`. Both ends use the adventure object ID as an index.

Lane M's 18 were applied as Dreamcast `combatManager::MAX_COMBAT_ARMIES`
and `MAX_WALL_LEVELS`; game.cpp's and rmg.cpp's `bitset<129>` became
`kNumABArtifacts` and ai.cpp's backpack scan `HERO_BACKPACK_CAPACITY`
(objects identical). Widget ids stay with lane M.


### Complete game and shared editor sources, 2026-12-04

The December 4 scan ended with no open sites. Player-count consumers, including
the map editor and the adventure flag sprites, share `playercount.h`.
The keymaster flags use `KEY_COLOR_COUNT`. The two monolith pools follow a
separate eight-colour domain with three variants in old saves. Both shipyards
compare the same boat count against their construction limit.

The combat results window uses the native army capacity. The moat table and
GenerateMap both use the combat manager's grid geometry. The hot-seat player
name array and edit widgets use the same seat count as the other game windows. The random-map serializer uses its player
count, original hero count, spell count and the object's mask dimensions.
The creature animation and trait loaders share spreadsheet section widths.
The animation sheet ends before the arrow tower. The Complete campaign briefing
creates and selects the three bonus borders at 232..234, distinct from
Dreamcast's highlight IDs.

### Revisiting a decision, 2026-12-20

The literal scan ranks numbers with a candidate name or a related array.
Its results change as the index grows. A keep decision can also match a
different loop after an edit. Use `homm3 constants --literals --kept` to
check what the patterns cover and
[`homm3 --image game lint`](../tooling/lint.md) to review numeric clamps
independently of those decisions.

In `philai.cpp`, the last usable cast count follows from the size of
`g_spellValueCurve`. The seven-round limit for an enchantment also sets
the scale for valuing it. Both are now named at the calculation. In
`army.cpp`, keeping the multiplier `0.3` beside a note about the 70%
damage reduction makes the relationship easier to see.

Keep the review pattern narrow. A four-iteration loop in `game.cpp` once
matched a decision about creature dwellings. The Dragon's Blood event
uses four because it halves the population of the first four tiers.
