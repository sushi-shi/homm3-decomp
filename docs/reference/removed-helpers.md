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
| `nextArchive` | resourcemanager | 2ea9b6179 | No SoD body; SoD writes each archive step out | archive loop written out (GetSoundFile, GetBitmapResourceSize, find*) | macro? (repeated loop) |
| `addPal16`, `addPal24` | resourcemanager | a3b959ddd | No SoD bodies; SoD's GetSprite calls `CSprite::SetPalette(const TPalette16&)` and a 24-bit overload | the two `SetPalette` members (restored as members, not removed logic) | |
| `getRmgShipyardWaterPosition` | rmg | 34c078dfd | No SoD body; `canPlaceShipyard` computes the position itself | written in `canPlaceShipyard` | |
| `hero::setPrimarySkills` | remote | 6520e78f9 | No SoD body; SoD copies the bytes itself | byte copy in place | |
| `TSeerHut::DoEmptyDialog` | seerhut | c9cd2c971 | Dreamcast has it (DC_ADDRESS 0x12d158), but SoD 0x663cc5..0x663d6d has the code inside `DoSeerEvent` and Mac 0x169bfc calls rand/format_string/NormalDialog directly | written in `DoSeerEvent` | Reviewed (R2): correct removal, single site. Its declaration (with `DoCompletionDialog`, `GetRewardType`, `SetRandomName`) is still in seerhut.h; lane P13 checks them. |
| `TViewArmyWindow::getMorale`, `getLuck` | viewarmywindow | 7c295748f | Inferred getters with no native record; SoD reads the fields | field reads | |
| `applySavedGameHeader` (free function) | game | ad5f8b62b | SoD applies the snapshot through a thiscall member (0x53fe60) | `SavedGameHeader::applyToGame` (restored as a member) | |
| `hero::isLevelUpCampaignOverride` (member) | hero | f7299b5f7, d8eafc9a8 | SoD links it file-local with no jump | file-local function | |
| `GetBaseCreature` | singleselectionpopups | b463c2311 | No SoD body | written in place | macro? |
| `TObjectType::isRecommendedTerrain` | rmg | 17e75f4a2 | No SoD body | written in place | Incomplete (R2): both overloads are still declared in objecttype.h, with a comment claiming SoD uses them; the only caller is a `HOMM3_RMG_HOTFIX` line in rmg.cpp. Lane P13 finishes or restores it. |
| `TRmgMapPosition::operator-=(const TRmgPoint&)` | rmg | 51038e9d2 | No SoD or Mac body; no Dreamcast counterpart | | |
| `game::getHeroReference` | singleselectionwindow | 83fefaca4 | No SoD body; SoD indexes `heroPool` directly at both sites | direct indexing | |
| `zlibBytes` | gzinflatebuf | 7081078e2 (lane P12, not yet merged) | No SoD body; SoD's deflate constructor casts and calls the three-argument `setp` (0x568270) | cast in place | |
| `ddBlitOpaque` (Windows copy) | wingraph | 474a1476f (lane P12, not yet merged) | A Mac-only helper; SoD's RobAppBlit calls `DDBlit` directly (0x72bdc0) | `DDBlit` calls | |
| `game::getGameVersion` (most callers) | hero, sacrifice_window | 617218d19, c5cc8984b | No SoD body; SoD reads `iGameType` | direct reads; the accessor stays for the TQuickHeroWindow constructor as a flagged lever | |
| `CampaignScenarioPreview::isAvailable` | game.h (campaignbrief) | e2f30f15d (lane R1) | An inferred accessor with no native record and no caller: campaignbrief.cpp reads `m_available` at all nine sites, and its comments record the accessor as a rejected probe. Nothing to expand, so no macro question | field reads (unchanged) | removal of dead code; restores with `git show e2f30f15d^:include/Game/game.h` |
| `type_elixir_of_life_artifact()` and `type_statue_of_legion_artifact()` as written constructors | ai_player | b2a98524e (lane R1) | The source had them as out-of-class `inline` empty bodies at the foot of ai_player.cpp. SoD emits both `??0` behind `initialize_artifact_effects` (0x468a60, 0x468a90), then both `??_G`, then both `??1`: where implicit constructors come out, not ahead of each class's `get_value` like the written constructors of the other effect classes. Mac's `initialize_artifact_effects` calls the effect base constructor directly for the two | the compiler's implicit constructors (same bodies, pair exact at /Od; Complete expands them as before) | not removed logic; an in-class `{}` would compile the same in both builds, so only the out-of-class spelling is ruled out |

## Helper families replaced by the original's helpers

These were not removed logic: the invented family was replaced by the helper
the original calls.

| Removed family | Replaced by | Commits | Evidence |
| --- | --- | --- | --- |
| `cppMin` / `cppMax` templates (Dreamcast port's substitute header) | by-value `min`/`max` wrappers in includes.h over VC6's `std::_cpp_min`/`_cpp_max` | 2133ef72b and call sites | SoD jump buckets fit `_cpp_min`/`_cpp_max`, not `cppMin`; every SoD site calls the four wrappers |
| `readLittleEndianValue`, `writeLittleEndianCopy`, `writeLittleEndianValue`, `writeScalar`, `readValues`, reference `readValue` | one `readValue<T>` and one `writeValue<T>` per type, `writeValue` returning bool | 6a3905585 | SoD has one body per type; `write(...) == sizeof value` |
| `quotient` template (most sites) | `checked_quotient` macro (operand checks compiled out) | 7e7d2dd2b and call sites | SoD has no quotient call at any site; `AICheckRetreat` still uses the template (open) |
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
