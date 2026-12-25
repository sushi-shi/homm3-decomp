# Editor cleanup

This pass follows HoMM1/HoMM2's constant-domain and source-readability cleanup:
reuse an existing domain only when the operation has that meaning, preserve
native names and ABI, and compare the affected Windows translation units.
The starting revision is `eb0115861`.

## Tile-neighbour directions

`include/Editor/TilePoint.h` owns `ETileDirection`: eight adjacent cells, clockwise
from north. Its evidence comment records the game and editor offset tables
and the boundary-mask builder. `TWorldDirection` in
`include/Editor/WorldDirections.h` describes map regions and includes the
centre; it remains a separate domain despite its overlapping values.

The editor's `GameMap.cpp` beach-border and coastline checks and
`MapValidation.cpp` reachability check still spell these same adjacent-cell
indices and array extents as numbers. Reuse of `TILE_DIR_*` and
`kNumDirs` replaces 17 bare numeric occurrences. The five-direction
approach subset
retains the literal `5`: it counts the first five entries in `akDirOrder`,
not the enum value for southwest. The table remains `const int[]`; this
pass does not infer a new original local type.

## Nested search exits

Two source `goto`s remain in the editor trees at the starting revision:

| Function | Retail VA | Search exit |
| --- | --- | --- |
| `TGameMap::_TImpl::setVersion` | `0x00421319` | Stop searching both map layers after migrating the first matching hero. |
| `TMapValidationFunc::_checkForUnreachableObjects` | `0x0047dac4` | Stop the direction, column and row searches after finding one reachable trigger. |

Both functions start at MAX 100%. The probes preserve first-match behavior,
iteration order, object lifetimes and the post-search work, but neither has
native evidence establishing its new flag/test structure:

- A `heroMoved` flag propagated through nested breaks changes the layer-loop
  branch polarity. Testing that flag in the outer `for` condition instead
  scores 89.675% in the fresh targeted build.
- Propagating the existing `bReachable` flag through direction/column/row
  breaks changes 44 retail blocks to 48 and scores 89.9647% in the focused
  comparison.

Both probes were reverted. The two shared exits remain; concise failed-probe
notes sit beside their owning functions. This records investigated cleanup
rather than claiming that absence of a `goto` proves better original source.

## Retained behavior and follow-up

- `computeAdjacentDirs` continues receiving map width for both dimensions in
  the Complete validator. Its existing comment documents the Loki difference;
  enum cleanup is not a change to that retail behavior.
- Hero IDs `4` and `144` in version migration are retained. Naming them needs
  an evidence-backed shared hero-ID owner; a same-valued unrelated enum does
  not establish reuse.
- `kArtifactVialOfDragonBlood = 127` remains editor-owned for now because
  the shared artifact enum at the starting revision lacks that member. The
  serialized `bitset<127>` and version cutoffs are not automatically the same
  semantic constant.
- The campaign-editor source has no `goto` at this revision. This pass does
  not claim that all its constants, declarations or names have been reviewed.

## Validation

The worktree, outputs, VC6 SP3/RTM compiler copies and staged MFC files are on
NVMe SSD. Existing receipts were checked rather than overridden. Most editor
cache receipts failed because the unit manifest differed; a fresh editor
object pass and retail delink therefore initialized valid comparison state.

The final targeted command is:

```sh
homm3 --image h3maped build --fast GameMap MapValidation -j2
```

The final build passes and reports no source MAX change in either unit:
`GameMap` retains 815/839 exact functions and `MapValidation` 29/29. The
three enum-edited functions and the restored `setVersion` retain MAX 100%.
The temporary probe failures are not retained source MAX losses. Scores and
README are refreshed with `homm3 --image h3maped status update --write-readme`.

No campaign-editor source was changed. The accepted source work uses the
already evidenced tile enum; it adds no new helper, signature, ABI change,
compiler pragma or duplicate enum domain.

# Round 2 (2026-11-29)

Base `0304cb3dd`, branch `cleanup/editors`. Every change was compared with
`homm3 --image K build --fast` in each image that compiles the file; a
change that lowered any MAX was reverted. Scores are not banked here.

## Adopted

- **Casts.** C-style value and class casts became named casts where a
  `static_cast` or `const_cast` expresses them: MFC document, view, frame
  and `CCmdUI` downcasts, `free()` of the `CWinApp` strings, numeric
  conversions in scroll, wheel, ruler, section and stream code, the
  `Format` vararg conversions and `VerQueryValue`'s `void*`. Board counts:
  h3ccmped 17 -> 3, h3maped 70 -> 47 (floors in `config/cleanliness/` are
  the coordinator's). `VerQueryValue` fills a `void*` in both editors,
  which drops two map-editor `reinterpret_cast`s (7 -> 5). Retained: `NMHDR`/`TOOLTIPTEXT` prefix views,
  `RGNDATA` buffers, pixel-row byte arithmetic (all would need
  `reinterpret_cast`), Loki assert texts (`assert((int)_m_size >= (int)0
  ...)`), and casts inside non-exact or lever-flagged bodies (`tintRect`,
  `TTileVRuler::OnPaint`, the primary-skill bonus name formatter).
- **Campaign editor constants.** `TScenarioCrossover` sizes its planes
  with `kNumCreatureTypes` and `ARTIFACT_COUNT` (the game's crossover reader
  defines its planes the same way) and owns the older plane counts that
  Campaign.cpp kept file-local (`kNumOldCreatures` 138, `kNumOldArtifacts`
  129, `kNumOriginalArtifacts` 127); the crossover page uses them.
  `TCampaignScenarioMap::kNumPlayers` is the editor's `kNumPlayers`; the
  map window's region images are sized by it. `TCampaignScenarioMap::
  kNumHeroes` stays 156: `Editor/Hero.h` would pull the map editor's
  `RawStream.h` ahead of the campaign copy. Primary-skill handlers pass
  `ePriSkill*`; the starting options page names its three type indices;
  the record default difficulty is `TScenario::eDifficultyNormal`; version
  radios count from `eCampaignVersionArmageddonsBlade`; check states are
  `BST_CHECKED`/`BST_UNCHECKED`.
- **Map editor constants.** Ground tilesets and terrain colours are sized
  by `kNumTerrainTypes`. The duplicated "artifacts per edition" domain
  (`TMapSpecsArtifactsPage::s_kNumRoEArtifacts/s_kNumABArtifacts` and two
  file-local copies) has one owner beside `kNumArtifacts` in
  `Editor/GameMap.h`; the artifact page's `s_kSpecialClass` is
  `ArtifactClassSpecial`; the victory page's `kNumCreatures` is
  `kNumCreatureTypes`. `computeAdjacentDirs` spells `TILE_DIR_*` as the
  game copy does.
- **Control flow.** Assignments moved out of conditions in `TMapView`'s
  window allocations, `_TObjectLink::operator=` and `_TPVector::construct`.
- **Comments.** The lever-flagged functions' notes said their kept forms
  "were not kept" or described the replaced form; each now says what the
  kept spelling reproduces. Wrong counts fixed (eight bonus type dialogs,
  not nine); `GameMap.h`'s "ported so far" progress note removed; the
  general page's inferred-getter note covers both getters.
- **Headers.** Declaration and definition parameter names were compared
  for every member function matched between `include/Editor`,
  `include/CampaignEditor` and their sources (about 2,230 pairs, a lexical
  scan): no disagreement.

## Rejected probes

| Site | Probe | MAX before -> after |
| --- | --- | --- |
| `TCampaignMapWnd::initialUpdate` (h3ccmped) | colour loop bound `kNumPlayers` for `8` | 90.41 -> 89.00 (non-exact body; reverted) |
| `TCampaign::_TImpl::importText` (h3ccmped) | unsigned scenario index (signed/unsigned compare) | 100 -> 99.99 |
| `THero::read` (h3maped) | eleven `if (_m_bCustomX = flag != 0)` as store-then-test | 100 -> 95.22 |

The last two have notes beside their functions.

## Retained and leads

- Levers left as they are: `TScenarioPropsGeneralPage::OnOK`, the three
  option writers, `TEditCrossoverScenarioOptionDlg::OnInitDialog`, the
  starting options page's `prepare`, `OnOK`, `OnSetActive`, the primary
  skill name formatter, `TCampaign::_TImpl::_TImpl`, `TScenarioCrossover::
  TScenarioCrossover`, and the map editor's flagged writers and dialogs
  (Monster, Town, Hero, HeroPropsGeneralPage, HeroPrototypePropsGeneralPage,
  MonsterPropsTreasurePage, MapEditWnd `_drawMap`, GameMap `_TImpl`
  constructor and `_placeNewObject` visitor, `writeContainer`).
- `TCampaignVersion` (RoE/AB/SoD 0..2) has `EGameVersion`'s values; whether
  it is one domain is for the game-lane owner of `gameversion.h`.
- Main-town type `-1` (no main town) is left as a number; `eTownNeutral`
  names the unassigned town type, and the main-town meaning differs.
- The campaign default music `0x22`, the AB movie count `57`, spell flag
  `0x2000` (the editors' and game's "not offered" spell test) and the
  `kArtifactVialOfDragonBlood`/version artifact counts have no shared
  owner yet (game-lane headers).
- `THero::read`'s assigned-flag conditions and the PRISON hero search's
  `while ((heroID = ...) == eHeroNone)` stay.
- `EditRewardDlg`'s page indices `m_apDlg[0..10]`, `_showPage(1..10)` and
  `s_kNumRewardTypes` are SeersHut.cpp's file-local `TRewardType`. Merging
  them means moving that enum out of the anonymous namespace, which renames
  the reward writer's `writeType(TRewardType)` parameter type; it needs a
  `homm3 delink --unit` pass and was not attempted.
- `TGameMap::TDifficulty` has no recovered enumerators besides its count,
  so `TDifficulty(1)` in the map properties stays.
- Retail bugs marked at their sites: `auto_ptr<char>` frees `new char[]`
  data with `delete` (map editor `TProductVersion`, campaign `TFileContent`).

## Coverage

Fully read and reviewed (all passes): every campaign editor source
(`src/CampaignEditor/`, 18 files) and header (`include/CampaignEditor/`,
17 files; `resource.h` only skimmed), and the shared sources the campaign
editor also compiles: `Army`, `DIBSection`, `GameResource`, `MemoryDC`,
`Player`, `PrimarySkillTraits`, `SkillMasteryTraits` (`MFCFileBuf` in part,
`TownTypeTraits` not read). Map editor files read in full: `TilePoint`,
`Tile`, `Colors`, `MapSpecsArtifactsPage`.

Map editor, tree-wide targeted passes only: C-style casts, assignments in
conditions, redundant Boolean spellings (none found), self-assignments
(none), declaration/definition parameter names, lever and residual notes,
`.cpp`-local enums, and literals ranked score >= 3 by `homm3 constants
--literals`. The other ~140 map editor files have not had a file-by-file
review; the next round should start there, with literals at score 2.

## Round 2, batch 2 (after the first landing)

Base: `cleanup/editors` as landed (`f7fd311ec`). Same rules and checks.

Adopted:
- Writers take the edition: eight `version >= 1` / `< 1` tests in the
  creature, black box, link id, garrison, witch hut, seer and quest
  writers are `GAME_VERSION_AB`.
- Check states: 48 `SetCheck(…, 1/0)` sites are `BST_CHECKED` /
  `BST_UNCHECKED` (CCmdUI and the lever-flagged prototype page excepted).
- Sentinels and indices: `LB_ERR` for list-box selections; `eSecSkillNone`
  for the skill slots' empty skill; `ARTIFACT_NONE` and `ARTIFACT_SPELLBOOK`;
  resource and primary-skill enumerators in the mine and skill handlers;
  the artifact pickers use `kNumArtifacts`/`kNumABArtifacts`/`kNumRoEArtifacts`;
  the quest deadline uses TimedEvent.h's calendar; `SOptions` owns the
  special tile frequency's maximum 8 and default 4.
- One domain: SeersHut.cpp's file-local `TRewardType` moves to SeersHut.h;
  the reward editor's page table, `_showPage` calls and
  `s_kNumRewardTypes` use it (no compared symbol changes name).
- Names proven by Loki asserts: `_m_disableOKCtr` (THeroPropsSheet, also
  given to the two sheets with the same counter) and `_m_intPlayers`
  (TMapSpecsPlayerSpecsPage).
- Casts: `LockResource`'s `void*`, `static_cast<BOOL>(wParam)`, three
  CString-to-LPCTSTR comparisons.
- Nine mixed `&&`/`||` conditions are parenthesised.
- Campaign editor: `kFirstRadioCampaignVersion` replaces the five
  radio/version offsets.

Rejected probe: `TTreasurePropsGuardiansPage::OnInitDialog`, plain
`_m_bCustomize = _m_bCustomGuardians` for the `? TRUE : FALSE`: 100 ->
89.96 (note beside the statement).

Retail bugs marked: `isspace` on sign-extended chars (Rumor, Town,
MapValidation, `_isspace`). THeroPrototypePropsSheet checks the artifacts
page twice and never the spells page, which is harmless: a failed `new`
throws before that.

Leads, not applied: the editor writers' file-format versions 14/21/28 stay
immediates (retail compares immediates; `akMapFileVersion` is a data
load). Assert-only Loki names without a Windows counterpart (`_m_vAdjust`,
`_m_heroClassListBox`, `_m_pTown`, `kMaxUndoQueueSize`,
`TTown::s_kMaxTimedEvents`, `_s_kNumModes`) are not adopted. GameMap.cpp's
old-format disabled-artifact planes `bitset<129>`/`<127>` sit in non-exact
bodies. River/road type literals in MapView's radios and ArmyDlg's 7 stacks
have no owner.

Fully read in this batch (map editor): MapEditingWnd, MapViewingWnd,
T16bppPalette, QuestGuard, FormattedStdString, ObjectTypeTable, TeamInfo,
PlayerInfo, QuestGuardPropsDlg, LinkableObject, ResourceQuantities,
GameObject, BlackBoxPropsGeneralPage, River/Road/Erase/Obstacle/Terrain
toolkits, ToolkitBase, ToolkitWnd, the HeroPrototypeProps Pri/Sec/Spells/
Artifacts/Biography pages and sheet, RandomCreatureTraits, the Resource,
Artifact, SpellScroll, Monster, BlackBox, Event, Town and EditTownEvent
sheets, ArtifactPropsGeneralPage, ObjectHelp, SignPropsDlg,
SpellScrollPropsGeneralPage, EditTimedEventResourcesPage, WorldDirections,
WitchHutPropsDlg, Rumor, GameMapMask, SelectHeroClassDlg, EditRumorDlg,
Event, MapSpecsSecSkillsPage, SelectArtifactDlg, HolyGrailPropsDlg,
ObjectSprites, FlaggablePropsDlg, SpellsDlg, TreasurePropsGuardiansPage,
the HeroProps Artifacts/SecSkills/Biography/Spells/PriSkills/Creatures
pages, EditTownEventCreaturesPage, EventPropsGeneralPage,
ResourceQuantitiesDlg, MapSpecsSpellsPage, MonsterPropsGeneralPage,
ShrinePropsDlg, GarrisonPropsDlg, OptionsDlg, Options,
MapSpecsAvailableHeroesPage, EditTownEventBuildingsPage,
EditCreatureStackDlg, ScholarPropsDlg, MapSpecsSheet, MapSpecsRumorsPage,
SecondarySkillsDlg, AbandonedMinePropsDlg, HeroPlaceholderPropsDlg,
SeersHutPropsDlg, Quest, MFCFileBuf, TownTypeTraits, TownPropsSpellsPage,
TownPropsGarrisonPage, PrimarySkillsDlg, VictoryCondition, Monster.
Partly read: Generator, Town, SeersHut, EditRewardDlg,
QuestLocationPropsDlg. Not yet read file by file (targeted scans only):
ArmyDlg, BlackBox, BlackBoxPropsContentsPage, EditQuestDlg,
EditTimedEventGeneralPage, FindDlg, HeroPropsSheet, HeroPrototypePropsGeneralPage,
MapEditor, MapEditorText, MapFrameWnd, MapSpecsGeneralPage,
MapSpecsLossCondPage, MapSpecsPlayerSpecsPage, MapSpecsTeamsPage,
MapSpecsTimedEventsPage, MapSpecsVictoryCondPage, MapValidation, MapView,
MiniMapWnd, NewMapDlg, ObjectPaletteWnd, ObjectSpecializations,
PannerCtrl, QuestLocation, TileHRuler, TownPropsBuildingsPage,
TownPropsGeneralPage, TownPropsTimedEventsPage, and the units with
non-exact functions (GameMap, MapDoc, MapEditWnd, GUIGameObject, Hero,
HeroPropsGeneralPage, ArtifactsDlg, EditArtifactDlg, MainFrame,
RandomGeneratorPropsDlg, TileVRuler, TimedEvent, random_object_placer,
DIBSection).

## Round 2, batch 3

Base: `cleanup/editors` at `8a14d08c3` (not rebased).

Adopted:
- One domain: QuestLocation.cpp's file-local `TQuestType` moves to Quest.h;
  the quest editor's page table, `_showPage` calls, first page and
  `s_kNumQuestTypes` use it, and the bring-resources edits pass their
  resource types (as the seer's reward kinds did in batch 2).
- Owners for editor values: `kNumArmyStacks` (Army.h; TArmy and the army
  dialog's stack table and count), `kNumPlayerColors` (Colors.h: the
  neutral entry and each player), `TQuestLocationPropsDlg::
  _s_kMaxDeadlineMonths` (99), `TObjectPaletteWnd::_s_kNumColumns` (3),
  river and road kinds `eRiverNone..eRiverLava` / `eRoadNone..
  eRoadCobblestone` in GameMap.h's Loki-named TRiverType/TRoadType (the
  map view's tool commands, radios and placement tests), the mini map's
  obstacle-mask states, and `TTown::s_kMaxNameLen` for the town page's AB
  name limit. None has a game-side owner (`homm3 constants`; the game's
  river and road values are object types).
- Comments: narration of how functions became exact ("Exact since",
  "(a -> 100.00)", "With it … are exact") is rewritten as the reason and
  the failed probe's score; residual notes above exact functions (FindDlg's
  pattern table, THero::read, the crossover constructor, the primary skill
  name formatter) no longer describe resolved differences; "ported so
  far" / "declared so far" progress notes go (GameMap.cpp, Hero.h,
  GUIGameObject.h, T16bppPalette.h, random_object_placer.h).
  `THeroPropsGeneralPage::_m_unused` says it only holds its layout slot.

Rejected probes: `TObjectPaletteWnd::OnPaint` with the row start or the
column bound spelled `_s_kNumColumns` (either: 100 -> 99.96), kept as 3
with a note.

Header pass: free-function declarations in `include/Editor` and
`include/CampaignEditor` have one declaration each and are all used;
parameter names agree (batch 1); no TU-local copies of header
declarations remain apart from the game-owned traits-table initializers
(pending on the game lane). Member-level dead declarations and unused
includes were not audited mechanically.

Leads, not applied: HeroPropsGeneralPage's `g_akLevelExperience` and
HeroPrototypePropsGeneralPage's `akLevelExperience` are two retail data
copies of one table (both DATA-claimed); naming them alike needs a delink.
BlackBoxPropsContentsPage's ten category indices and EditQuestDlg's
`s_kMaxStacks` / BlackBox's `s_kMaxCreatureStacks` (7) are left as they
are: the stack limits are their own named constants, equal to
`kNumArmyStacks` but not proven to be it. MapEditWnd's `_drawMap` (lever)
keeps the obstacle states as numbers.

Non-exact bodies, comments only (what would change if they were free):
TileVRuler::OnPaint's `(uword*)((ubyte*)pDest - pitch)` and `(int)toY`
casts; T16bppBitmap.h `tintRect`'s cast; GameMap's header reader/writer
and `_TImpl` stream constructor `bitset<129>`/`<127>` -> the per-edition
artifact counts, `0xff` -> named no-hero / no-portrait sentinels;
CampaignMapWnd::initialUpdate's `8` -> kNumPlayers (probe lowered it);
TScenarioOptionsBonusDlg::OnSelChangePlayerCombo's `-1` main town.

## Round 2, batch 4

Base: `cleanup/editors` at `c8148cf5f` (not rebased).

Read line by line in this batch (map editor): BlackBoxPropsContentsPage,
EditQuestDlg, EditTimedEventGeneralPage, FindDlg, HeroPropsSheet,
HeroPrototypePropsGeneralPage, MapEditor, MapFrameWnd, MapValidation,
MapView, MiniMapWnd, NewMapDlg, MapSpecsGeneralPage, MapSpecsLossCondPage,
MapSpecsPlayerSpecsPage, MapSpecsTeamsPage, MapSpecsTimedEventsPage,
MapSpecsVictoryCondPage (and again MapSpecsArtifacts/SecSkills/Spells/
AvailableHeroes/Rumors and MapSpecsSheet), ObjectPaletteWnd,
ObjectSpecializations, PannerCtrl, QuestLocation, TileHRuler,
TownPropsBuildingsPage, TownPropsGeneralPage, TownPropsTimedEventsPage,
Generator, Town, SeersHut, EditRewardDlg, ArmyDlg, BlackBox,
QuestLocationPropsDlg, ResourcePropsGeneralPage, EditTimedEventSheet,
and every function (exact and not) of the units
with non-exact functions: GameMap (in five sections), MapDoc, MapEditWnd,
GUIGameObject, Hero, HeroPropsGeneralPage, ArtifactsDlg, EditArtifactDlg,
MainFrame, RandomGeneratorPropsDlg, TileVRuler, TimedEvent,
random_object_placer, DIBSection. MapEditorText: its code (the ellipsis
helpers and SText::initialize) read; the string-reference table only
scanned for shape.

Adopted (comments and names, byte-neutral):
- GUIGameObject's mini-map obstacle list names Complete's second obstacle
  set and hills/foliage (`TERRAIN_*_2`, `TERRAIN_DESERT_HILLS`..
  `TERRAIN_SWAMP_FOLIAGE` from retailobjecttype.h) for the 27 numbers; its
  comment no longer claims the names are unrecorded.
- MapSpecsTeamsPage::OnEnableTeamsCheck: the inner radio loop's `team`
  shadowed the distribution's `team`; renamed `radio` as OnNumTeamsRadio
  spells it; the `0xffff` control-ID test says it re-enables the labels.
- Comments that said the wrong thing: MapSpecsLossCondPage's time limits
  (2..6 days, not 2..7), MapDoc::_autosave ("an unchanging document"),
  FindDlg's `MAX_EVENT_TYPE` (TERRAIN_BRUSH_2's value), PannerCtrl::_track's
  east offset (retail subtracts the height; the two-way case the width),
  ObjectPaletteWnd's `<= kNumHeroClasses` (the random hero's row),
  TileVRuler's text-width-as-height, TGUITown::_hasCastle (any fort), the
  shared expansion flag in Hero's traits table, the RoE portrait renumbering
  in THero::read, the isspace sign-extension note in Hero and TimedEvent
  importText, MapView's abandoned-mine subtype.
- Unused members kept with a note: MapSpecsAvailableHeroesPage::
  `_m_disabledHeroes`, MapSpecsLossCondPage::`_m_pLossCondition`.
- Named values (each measured, no MAX change): getRequiredVersion's first
  AB hero class, creature and town (`classPlanesWalker`, `CREATURE_PIXIE`,
  `TOWN_CONFLUX`); streamObject's clipboard edition `GAME_VERSION_SOD`;
  MapView's abandoned-mine subtype `kNumGameResourceTypes`.

Rejected probes (reverted, noted at the site where useful):
- FindDlg's general pair `TERRAIN_BRUSH, MAX_EVENT_TYPE` spelled
  `TERRAIN_BRUSH_2` (same value 165): `TPatterns::TPatterns` 100 -> 99.42.
- The duplicated level-experience table (HeroPropsGeneralPage 0x5372d8
  `static g_akLevelExperience`, HeroPrototypePropsGeneralPage 0x538370
  anonymous-namespace `akLevelExperience`). Neither Loki nor any symbol
  names it, and the two files follow the editor's two conventions (file
  `static` with `g_`, anonymous namespace without). Both unifications drop
  an exact function after the owners' delink: `g_akLevelExperience` in the
  prototype page lowers its OnInitDialog (lever) 100 -> 99.98; the hero
  page's copy as anonymous-namespace `akLevelExperience` lowers
  `THeroPropsGeneralPage::OnInitDialog` 100 -> 99.96. Both spellings stay
  (VC6 spelling sensitivity, behaviour catalogue C12).

Findings not applied (retail behaviour or Loki text; file, reason):
- Original bugs: MapSpecsRumorsPage/MapSpecsTimedEventsPage/
  TownPropsTimedEventsPage double-click handlers edit without the LB_ERR
  test the other lists make (GetItemData(LB_ERR) indexes the vector);
  random_object_placer `find_link` uses `placementRule` uninitialised when no
  prototype of the type/terrain/subtype exists; PannerCtrl `_track`
  horizontal east offset subtracts the height (the bitmaps are square); MainFrame refuses
  restore/maximize below 16 bpp but OnDisplayChange/OnQueryOpen test 15;
  MainFrame::ActivateFrame frees GetProfileBinary's array with delete.
- Clumsy but retail: EditRewardDlg experience/mana kill-focus tests
  `>= s_kMaxBonus`; ArtifactsDlg OnRemoveButton `index >= count - 1`;
  MapEditWnd OnCaptureChanged invalidates the unclipped rectangle;
  GameMap createObject(PRISON) throws the hero-cap failure when no class
  has a hero, and canCreate(PRISON) checks only the cap; _placeObject-
  WithExceptionHandlingImpl always shows the AB-or-SoD message.
- Shared values without an owner: the grail's nine-cell edge (GameMap,
  MapView message), the per-player hero cap 8 (`s_kMaxHeroesPerPlayer` is
  private to GameMap.cpp; MapView formats 8), RoE's 128 heroes in save.
- Loki assert texts that disagree with the Windows code (compiled out):
  TContents::setArtifacts `size() < s_kMaxArtifacts`, MapEditWnd's
  `khArrowCursor == NULL`, duplicated asserts in MapEditWnd::OnMouseMove
  and ArmyDlg::OnEnable, TownPropsTimedEventsPage's GTK list names.
  2026-12-19: ArmyDlg::OnEnable's two copies stood before the loop and read
  `stackNum` unset; they are now Loki's four quantity asserts inside the
  loops. The `khArrowCursor == NULL` assert carries a note (this editor
  loads the cursor at startup).
- MapSpecsSpellsPage, EditRewardDlg, TShrine and Town now read the native
  `TSpellTraits::m_school` field. The 0x2000 flag remains a separate item.
- Header Loki object numbers collide: 56 (MapFrameWnd, MiniMapWnd), 90
  (SelectHeroClassDlg, TownPropsSheet); no Loki object list in the tree.
  Corrected 2026-12-19: the numbers count the editor's objects in Loki's
  link order (.text), so MapFrameWnd is 54, TownPropsSheet 94, RoadToolkit
  64 and RiverToolkit 65 (swapped before), HeroPropsSheet 83 and its
  creatures, artifacts and secondary-skill pages 85, 86 and 87.
- HeroPropsSheet's derived sheets redeclare the base's map, layer and
  object members (layout); no evidence for distinct names.

Member audit (`include/Editor`, `include/CampaignEditor`): every declared
method has a definition or inline body and a use (nested classes checked
by hand). Data members never read: the two noted above,
HeroPropsGeneralPage `_m_unused`/`_m_unknown440` (already noted), and
layout-only fields (Array.h `_m_aRestStorage`, DialogTemplate's
`m_menu`/`m_windowClass`, Tile.h `m_scale`, set through initializers). No
member was removed. Include candidates from a name-overlap scan (noisy;
not removed, each needs a per-TU build in both images): GameMapHeader.h's
va.h/artifact.h/BitsetIterator.h/VictoryCondition.h, MapValidation.h's
creaturetype.h, Monster.h's creaturetype_fwd.h, ObjectSpecializations.h's
va.h/artifact_type.h, Quest.h's artifact.h, QuestLocationPropsDlg.h's
resource.h, GameResource.h's va.h, the stdafx.h includes of terrain.h and
exceptions.h.

Coverage: every map editor and campaign editor source file has now been
read file by file except MapEditorText's string-reference table (shape
only). The headers in `include/Editor` (159 files) were covered by the
header and member passes, not read line by line.

## Round 2, batch 5

Reads: every remaining `include/Editor` header line by line (the compact
listing from MapView.h on: MemoryDC through WorldDirections), both
`resource.h` files, MapEditorText.h, and MapEditorText.cpp's table. The
table was also checked mechanically: 77 groups plus the general one, 810
references in the header's order, each group's indices consecutive from 0,
no repeated data address, `kNumStrings` equal to each group's count, and
`INITIALIZE_TEXT` called once per group in namespace order (78 destructor
VAs for 78 buffers).

Adopted:
- MapEditorText.cpp: one misaligned macro continuation (whitespace only).
- Unused includes removed: GameMapHeader.h `va.h` and
  `Editor/BitsetIterator.h`, MapValidation.h `creaturetype.h`,
  ObjectSpecializations.h `va.h` and `artifact_type.h`,
  QuestLocationPropsDlg.h `Editor/resource.h`, GameResource.h `va.h`.

Kept (each with its reason):
- GameMapHeader.h `Editor/VictoryCondition.h`: removing it breaks the
  campaign editor's GameMapHeader.cpp, which reads the `eVC*`/`eLC*` kinds
  through this header (restored).
- GameMapHeader.h and Quest.h `artifact.h`: both use `TArtifact`. Narrowing
  them to `artifact_type.h` was not tried.
- Monster.h `creaturetype_fwd.h`: `GetArmyName` reads `g_creatureTypeLast`.
- stdafx.h `terrain.h`: deliberate (its comment: every editor object's
  static initializer builds the terrain masks). stdafx.h `exceptions.h`:
  the common header; more than 20 editor sources use
  `TRuntimeError`/`TAllocationFailure` without their own include.

Findings not applied:
- SeersHut.h `TRewardSpell` takes and stores `SpellID`. Since
  2026-12-06 that is the enum every other editor spell field uses (Loki
  `setSpell(SpellID)`); the game's `typedef int SpellID` is gone.
- Loki object 15 is claimed by both Hero.h and HeroPropsArtifactsPage.h (a
  third collision, with 56 and 90). Corrected 2026-12-19 (86, see above).
- resource.h: ids shared across dialogs, as resource editors assign them
  (for example `IDC_ADD_HERO_BUTTON`/`IDC_MASTERY_COMBO4` 1142,
  `IDC_EXPERT_RADIO` = `IDC_DIFFICULTY_EXPERT_RADIO` 1058,
  `IDH_BLACK_BOX_CONTENTS` = `IDD_BLACK_BOX_PROPS_CONTENTS` 244). The
  campaign editor's command and string ids are spelled in hex while the map
  editor's are decimal. Neither was changed.

Validation: all-units fast builds of h3maped (6208/6271) and h3ccmped
(1596/1606), no per-function MAX change; the first h3ccmped build failed
on the VictoryCondition.h removal, which was then restored and both images
rebuilt.

Coverage: every map editor and campaign editor source and header file has
now been read line by line. That includes both resource headers,
MapEditorText.h and MapEditorText.cpp's reference table (also checked
mechanically, above).
