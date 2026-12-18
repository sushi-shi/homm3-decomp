# Removed helpers and members

Removing a function is a claim that the original source had no such function.
Every removal made from SoD 3.1 `/Od` evidence is listed here with its
evidence and the commit to restore it from (`git show <commit>^:<file>`), so
any of them can be reviewed again.

## How to read a missing SoD body

At `/Od` nothing is inlined: a function the source defines and calls appears as
its own body, and its callers call it. When SoD has no body for one of our
helpers, one of these is true:

- the developers wrote the code at each call site;
- it was a **macro** (common logic, period practice) — no body, but the same
  expansion at every site;
- the function exists under another name or signature (renamed, `const`,
  access, linkage), so it is not a removal;
- it is a version difference (Complete added it after SoD).

If the removed code is common logic that SoD shows expanded identically at
several call sites, a macro is the likelier original than code pasted by hand
at each site. Those cases are marked "macro?" below and need review with the
user before more of them are expanded; rows marked "Reviewed" have had it.

## Helpers and members removed (no SoD body)

| Removed | Unit | Commit | Evidence | Callers now | Review |
| --- | --- | --- | --- | --- | --- |
| `VictoryConditionStruct::IsGrailTarget` | victorylossconditions | 91599720e | No SoD body; the checks write both comparisons in place | comparisons written at each site | Reviewed (era lane R2): not a macro; a two-term comparison written twice in adjacent functions, each with its own points; Dreamcast attributes both `operator==` calls to the caller's line. Removal stands. |
| `LossConditionStruct::recordLoss` | victorylossconditions | 91599720e | No SoD body | store written in place | Reviewed (R2): the `playerLoser = x; GameLost = true; return GameLost;` idiom, mirrored by the win checks with other values; not a macro. Removal stands. |
| `SCampaign::isCurrentScenario` | customcampaign | b34a232c3, d8eafc9a8 | No SoD body; SoD callers test the campaign and map getters | two getter tests at each site (hero, swapmgr, customcampaign) | Reviewed (R2): not a macro; the sites vary (campaign alone, two maps, `!=`, map non-zero); the two proven getters are the abstraction. Removal stands. |
| `nextArchive` | resourcemanager | 2ea9b6179 | No SoD body; SoD writes each archive step out | `NEXT_ARCHIVE` macro at all six walks | Restored as a macro (the user, 2026-12-14): SoD expands the identical step at six sites with no body; the macro is byte-identical in the game, both editors and SoD. |
| `addPal16`, `addPal24` | resourcemanager | a3b959ddd | No SoD bodies; SoD's GetSprite calls `CSprite::SetPalette(const TPalette16&)` and a 24-bit overload | the two `SetPalette` members (restored as members, not removed logic) | Reviewed 2026-12-14: right as is. SoD has both bodies (0x4d7dc0, 0x645950) and only `CSprite::SetPalette(const TPalette16&)` / `(const TPalette24&)` hash into their jumps (6220 in 6218..6221, 6200 in 6198..6200); Loki mangles the same two. Renamed members, no macro |
| `CSpriteFrame::DrawCombatHero` (out-of-line definition in cspriteframe.cpp) | cspriteframe | a3b959ddd | No SoD body between 0x4e0980 and 0x4e1730 and no unpaired SoD body in the cspriteframe or csprite objects (41 and 59 rows pair, equal spans); nothing calls it in any image (`CSprite::DrawCombatHero` calls `DrawCreature` itself); Dreamcast declares it and emits no body; Loki keeps it among the header wrappers behind `DrawHeroAlpha` (0x081a4c0c) | header inline wrapper in cspriteframe.h, uncalled | Reviewed 2026-12-14: a moved definition, not removed logic; not a rename (no spare body), not a version difference (Complete has no body either), not a macro (one unused wrapper) |
| `CHeroSessions::CHeroSessions()` (declaration and empty `inline` body) | multiplayerwindow | this commit (era lane R3) | Dreamcast attributes the constructor (dc 0x102fcc) to multiplayerwindow.cpp:1000, the closing line of the window's constructor (889..1000), as it does every implicit member; SoD 3.1 /Od emits it (0x5bf830) behind the window's deleting destructor, where a compiler-generated constructor goes. Not a rename (the SoD body pairs with the implicit one), not a version difference, not a macro | the compiler's own constructor at `new CHeroSessions` | the user-declared form was ours; restore from this commit's parent if a declared constructor is ever evidenced |
| `getRmgShipyardWaterPosition` | rmg | 34c078dfd | No SoD body; `canPlaceShipyard` computes the position itself | written in `canPlaceShipyard` | |
| `hero::setPrimarySkills` | remote | 6520e78f9 | No SoD body; SoD copies the bytes itself | byte copy in place | |
| `TSeerHut::DoEmptyDialog` | seerhut | c9cd2c971 | Dreamcast has it (DC_ADDRESS 0x12d158), but SoD 0x663cc5..0x663d6d has the code inside `DoSeerEvent` and Mac 0x169bfc calls rand/format_string/NormalDialog directly | written in `DoSeerEvent` | Reviewed (R2): correct removal, single site. Its declaration (with `DoCompletionDialog`, `GetRewardType`, `SetRandomName`) is still in seerhut.h; lane P13 checks them. |
| `TViewArmyWindow::getMorale`, `getLuck` | viewarmywindow | 7c295748f | Inferred getters with no native record; SoD reads the fields | field reads | |
| `applySavedGameHeader` (free function) | game | ad5f8b62b | SoD applies the snapshot through a thiscall member (0x53fe60) | `SavedGameHeader::applyToGame` (restored as a member) | |
| `hero::isLevelUpCampaignOverride` (member) | hero | f7299b5f7, d8eafc9a8 | SoD links it file-local with no jump | file-local function | |
| `GetBaseCreature` calls | singleselectionpopups | b463c2311 | [Seven-entry dwelling table](#seven-entry-dwelling-table) | Both popup loops index `gDwellingType` directly | The older function has a range check. The two later loops have bounded indices and no check or macro expansion. |
| `TObjectType::isRecommendedTerrain` | rmg | 17e75f4a2 | No SoD body | written in place | Incomplete (R2): both overloads are still declared in objecttype.h, with a comment claiming SoD uses them; the only caller is a `HOMM3_RMG_HOTFIX` line in rmg.cpp. Lane P13 finishes or restores it. |
| `TRmgMapPosition::operator-=(const TRmgPoint&)` | rmg | 51038e9d2 | No SoD or Mac body; no Dreamcast counterpart | | |
| `game::getHeroReference` | singleselectionwindow | 83fefaca4 | No SoD body; SoD indexes `heroPool` directly at both sites | direct indexing | Reviewed 2026-12-14: right as is, not a macro. An invented accessor ("original helper spelling is unknown"); SoD 0x677430 indexes `heroPool` at both sites, as the SoD-exact `GetHeroName` does |
| `zlibBytes` | gzinflatebuf | 7081078e2 (lane P12) | No SoD body; SoD's deflate constructor casts and calls the three-argument `setp` (0x568270) | cast in place | |
| `ddBlitOpaque` (Windows copy) | wingraph | 474a1476f (lane P12), 5b585ec61 (lane P9; same removal with RobAppBlit's SoD shape) | A Mac-only helper (Mac 0x20ca9c); SoD's RobAppBlit calls `DDBlit(..., DDBLT_WAIT)` directly for both cursor copies (0x72bf8a, 0x72c147), and nothing else in SoD has such a body | `DDBlit` calls | not a macro: the two copies pass different surfaces and Mac's helper is a port function |
| `advManager::cacheGraphic` | advmgr | 826055a35 | No SoD body; `advManager::Open` (0x425732, 0x425768) converts each sprite or bitmap pointer to a temporary `resource*` and calls `push_back` itself, which also removes one excess jump (od-structure.md) | `push_back` at each site | |
| `TSeerReward::TSeerReward` (in-class `m_rewardType(0)`) | seerhut | f96ecadcb | No SoD body; the hut initializes the reward type word itself | store in the hut's constructor | |
| `TSeerHut::SetRandomName`, `DoCompletionDialog`, `GetRewardType` declarations (and `DoEmptyDialog`'s, whose body went in c9cd2c971) | seerhut.h | lane P13 | Dreamcast declarations with no body or call in any Windows build: `TSeerHut::read` writes the name selection in place, `DoSeerEvent` holds the offer and reads `TSeerReward::getRewardType` (SoD 0x663c80, Mac 0x169e00); the Dreamcast procedures stay accounted in dc_only.tsv. They were kept only for army::do_attack's compiler state, which no longer depends on them | nothing calls them | |
| `ResourceManager::del_Spr_from_Cache` (empty inline) | resourcemanager | lane P13 | Dreamcast's sprite-cache sweep (resourcemanager.cpp:2280); no SoD body or call, nothing in Complete calls it | the selection window destructor keeps its empty `if (!saveGameMode)` statement | |
| `TObjectType::isRecommendedTerrain` (both overloads, rest of 17e75f4a2) | objecttype.h | lane P13 | No SoD body; SoD indexes `getRecommendedTerrainMask()` at 0x61a0ae/0x61a0b5 | the random map hotfix's selector indexes the mask | |
| `textWidget::SetBackColor`, `iconBackedTextWidget::SetBackgroundFrame` bodies | textwdgt.h | lane P13 | Dreamcast declares both (types 0x3dfa, 0x357f) and never calls them; no build has a body (Loki has no game widgets) | declarations kept, nothing calls them | |
| `game::getGameVersion` (most callers) | hero, sacrifice_window | 617218d19, c5cc8984b | No SoD body; SoD reads `iGameType` | direct reads; the accessor stays for the TQuickHeroWindow constructor as a flagged lever | |
| `CampaignScenarioPreview::isAvailable` | game.h (campaignbrief) | e2f30f15d (lane R1) | An inferred accessor with no native record and no caller: campaignbrief.cpp reads `m_available` at all nine sites, and its comments record the accessor as a rejected probe. Nothing to expand, so no macro question | field reads (unchanged) | removal of dead code; restores with `git show e2f30f15d^:include/Game/game.h` |
| `type_elixir_of_life_artifact()` and `type_statue_of_legion_artifact()` as written constructors | ai_player | b2a98524e (lane R1) | The source had them as out-of-class `inline` empty bodies at the foot of ai_player.cpp. SoD emits both `??0` behind `initialize_artifact_effects` (0x468a60, 0x468a90), then both `??_G`, then both `??1`: where implicit constructors come out, not ahead of each class's `get_value` like the written constructors of the other effect classes. Mac's `initialize_artifact_effects` calls the effect base constructor directly for the two | the compiler's implicit constructors (same bodies, pair exact at /Od; Complete expands them as before) | not removed logic; an in-class `{}` would compile the same in both builds, so only the out-of-class spelling is ruled out |

### Seven-entry dwelling table

Dreamcast places `GetBaseCreature(TTownType, int)` in CreatureType.cpp
at line 202 (0x718dc). Loki's editor exports the function at 0x813a104
and reports assertions from CreatureType.cpp lines 201 and 202. Android
also exports it immediately before `IsBaseCreature` (Thumb 0xf5efc).
All three reject a slot outside 0 through 6 by returning zero. The lookup
uses a 28-byte row. Loki's second assertion names the upper bound
`kNumCreatureTypesPerTown`. That spelling is retained for the seven
base slots. Applying it to the later upgrade offset is an inference.

The newer table contains seven base slots followed by seven upgrades.
Chinese SoD 3.1's unoptimized `CTownDlg::CreateWin` (0x667ab0) directly
indexes this wider row twice. Complete 0x575e60 and Mac 0x16c924 and
0x16ca40 agree. The two loops visit slots 0 through 2 and 3 through 6.
The older guard is absent. SoD's first creature query at 0x4d6130 now
runs the other way, looking up a creature's slot in either half of the
row. The lowercase `get_base_creature(TCreatureType)` also uses both
halves. It remains a separate operation.

The game header preserves the older query and both assertions. Its
placement and inline linkage in the reconstruction are inferences. There
is no known Windows caller. A separate definition in CreatureType.cpp
adds a discarded body and takes the Complete stock replay from one swap
to 108. Omitting the header definition alters code generation in the
campaign briefing, army combat and sacrifice window even though no call survives. These
effects cannot establish the exact text of the header.

## Helper families replaced by the original's helpers

These were not removed logic: the invented family was replaced by the helper
the original calls.

| Removed family | Replaced by | Commits | Evidence |
| --- | --- | --- | --- |
| `cppMin` / `cppMax` templates (Dreamcast port's substitute header) | by-value `min`/`max` wrappers in includes.h over VC6's `std::_cpp_min`/`_cpp_max` | 2133ef72b and call sites | SoD jump buckets fit `_cpp_min`/`_cpp_max`, not `cppMin`; every SoD site calls the four wrappers |
| `readLittleEndianValue`, `writeLittleEndianCopy`, `writeLittleEndianValue`, `writeScalar`, `readValues`, reference `readValue` | one `readValue<T>` and one `writeValue<T>` per type, `writeValue` returning bool | 6a3905585 | SoD has one body per type; `write(...) == sizeof value` |
| `quotient` template and `checked_quotient` macro | direct division with grouped casts | b2ffc4767, 9d933a4a4 and `AICheckRetreat` | [VC6 x87 load order](../vc6/regalloc.md#parentheses-on-floating-operands-2026-12-18) and the absence of calls in Chinese SoD |
| `combatManager::ScrollTo` / `UpdateCombatArea` facades | direct `gpWindowManager->UpdateScreen` | 0cbb76668, 35a98f449 | SoD has neither; its callers call UpdateScreen |
| `TConstBitsetIterator` members (`!=`, `position`) | free `==`/`!=`/`-`, `bitset_begin`/`bitset_end` | 9cf50ce32 | SoD bodies are free functions |

## Not removals

- **Renamed:** `TQuestGuard` is `type_quest_guard` with SoD's member names
  (3dc950eab); 29 members respelled from jump buckets (lane P12); further
  renames by lane P18.
- **Signature changes** (decorated name changed, function kept): `writeValue`
  returns bool, `const`/access/linkage changes (static versus external from
  the incremental-link jump), parameter types (`getZoneGuardValue`,
  `hasPlayerSlots`, `initializeZones`, the line painters' overrides).
- **Template instances no longer instantiated:** element types corrected
  (`vector<unsigned char>` to `vector<bool>` in the generator, the hero-info map
  types) or the call they served was replaced.
- **Invented macro use written out:** `playerData::Init` filled `heroes` through
  va.h's `MEMSET(destination, value, byteCount, index)` marker (a project macro
  that expands to a counted loop). Dreamcast records the loop itself (local
  `hc`, game.cpp:1309-1310, between the two real memsets), so the loop is
  written (e435f3195, lane R1). One site in one function: no macro question.

## Rule for new removals

Every lane that removes a helper or member adds a row to the first table (or
the families table) in the same commit: the evidence, what the callers do now,
and whether repeated logic makes a macro more likely. Repeated identical
expansions at several SoD sites are reviewed as macro candidates before the
code is pasted at each call site.
