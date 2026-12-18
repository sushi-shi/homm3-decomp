# Native symbol coverage

Which symbols the native builds name, whether the source uses them, and what
the unused ones reveal (lane M, 2026-12-04). Regenerate with

```sh
PYTHONPATH=scripts python3 -m homm3.analysis.native_census --calls
```

It writes `build/mining-m/census.tsv` (every symbol), `unused.tsv`,
`respelled.tsv`, `comment.tsv`, `summary.md`, the Dreamcast call graph cache
`dc-calls.json` and `unclaimed-procedures.tsv` (each unclaimed game procedure
with its Dreamcast callers and their source claims).

## Sources

- **Dreamcast** `H3.EXE` NB11 CodeView (older RoE pressing): procedures, data
  (globals, file statics, function-local statics), classes with their data
  members, methods (inline ones included) and nested types, enumerations and
  enumerators (type stream and `S_CONSTANT`), typedefs (`S_UDT` naming a
  different type) and compiland modules.
- **Loki** `h3maped` dynamic symbols (g++ 2.95), functions and data.
- **Loki game** `heroes3` is stripped: 343 dynamic imports and 12
  `__PRETTY_FUNCTION__`-style strings (`skNetPlay::*`), no game inventory.
- **HD Android** `libhomm3.so` (Heroes III HD Edition 1.1.6, DotEmu 2015,
  ARM Thumb-2): its dynamic symbol table (`homm3 hd`, below) names the
  game's functions with Itanium parameter types, its globals, and its
  polymorphic classes with their bases and virtual slots.
- **Mac** PEF: its traceback names are MSL runtime only (`std::` streams).
  No game function names survive, but each vtable's RTTI `type_info` keeps
  the original class spelling (298 names; see the Mac section below).

## Status

| status | meaning |
|---|---|
| claimed | a `DC_ADDRESS` claim pairs a source body with the procedure |
| used | the exact spelling appears in code; members, methods and scoped procedures are looked up in their class body |
| recorded | a `docs/reference/*.tsv` row records the native name as deliberately not taken |
| respelled | the source has it modulo case, underscores, `m_`/`g_`/`s_` and a Hungarian prefix: a missed-rename lead |
| misplaced | Dreamcast data whose spelling the source uses with another scope or owner (below) |
| comment | the spelling occurs only in comments: an evidence note left by earlier review |
| platform | SDK, CRT, STLport, zlib, Bink, DirectX, GTK/glade/libxml, compiler-generated (`$E`, `` `vftable' ``) or a Dreamcast platform compiland (`DC_*`, `ResSw`, `ds_engine` callers aside) |
| unused | nothing in the source names it |

## Counts (2026-12-04, after the lane M renames)

| source | kind | total | claimed | used | recorded | respelled | comment | platform | unused |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dreamcast | class | 806 | 0 | 359 | 0 | 8 | 9 | 412 | 18 |
| dreamcast | data | 489 | 0 | 177 | 12 | 41 | 2 | 198 | 59 |
| dreamcast | enum | 170 | 0 | 109 | 0 | 0 | 0 | 56 | 5 |
| dreamcast | enumerator | 3059 | 0 | 2676 | 0 | 26 | 61 | 65 | 231 |
| dreamcast | member | 5342 | 0 | 2288 | 17 | 2 | 142 | 2721 | 172 |
| dreamcast | method | 7167 | 0 | 3192 | 1 | 1 | 75 | 3693 | 205 |
| dreamcast | module | 141 | 0 | 121 | 0 | 0 | 0 | 19 | 1 |
| dreamcast | procedure | 9684 | 4322 | 183 | 0 | 2 | 74 | 4979 | 124 |
| dreamcast | typedef | 381 | 0 | 54 | 0 | 0 | 2 | 298 | 27 |
| loki | data | 550 | 0 | 238 | 0 | 1 | 1 | 285 | 25 |
| loki | procedure | 6592 | 0 | 1676 | 3 | 1 | 89 | 4251 | 572 |

Of the 4,705 non-platform Dreamcast procedures, 4,322 (91.9%) carry a source
claim. Every Dreamcast compiland but `ds_engine.obj` (the Dreamcast sound
engine) maps onto a source file of the same name.

## What the unused ones reveal

- **Procedures without a claim** (`unclaimed-procedures.tsv`): Dreamcast-only
  controller, VMU and sound-engine code (`TAdvMenu`, `TTownMenu`,
  `VRKeyboard`, `combatManager::DoKeyboardNavigation`/`MoveCursor*`,
  `VM*File`, `ds_engine`/`ds_genericsample`/`wavfile`); helpers Windows
  expands in its callers (the list for the inline-helper lane: game names
  with claimed Dreamcast callers and no Windows body); and functions the
  source has under a lowerCamel spelling with no claim (missed renames).
- **Methods and members** respelled inside the owning class body: the
  earlier member pass covered the large classes; the residue is nested and
  small structs (`ExtraInfoUnion`, `combatManager::TArcher*`, `TWallTraits`,
  `TObstacle*`, `TPlayerSlotAttributes`, `CAutoArray`, `BinkManagerStruct`)
  and unclaimed methods (`File`, `CFindFile`, `TSeerHut`, `game`).
  Static data members (`s_*`) are data: lane N.
- **Enumerations**: `widget::ETypes`, `widget::EQualifiers`,
  `button::TButtonStates`, `TRace`, `TSex`; per-window widget-ID enums
  (`TSingleSelectionWindow::EOtherWidgetIDs` and siblings) the source writes
  as literals or other names.
- **Typedefs**: `TCustomHeroPool`, `TCustomCampaignMapTraits`,
  `TGeneralRLEOffset`, `TTilesetRLEOffset`, `TAdvObjRLEOffset`,
  `TObjectHeightMap`, `army_array`, `TTime`, `sbyte`/`sword`/`uchar`.
- **Data** globals and statics: listed for lane N, not renamed here.
- **Loki**: the unused rest is the GTK port (`_TImpl` pimpls, property-page
  signal handlers) and small accessors (`THero::getProtoNum`) that the MFC
  editor writes inline.

## Line-range gaps

`homm3 loc --gaps` (docs/matching/dc-line-tables.md) reads the `DC_LOC(line,
size)` positions across the Dreamcast corpus: per game source file, the line
ranges no Dreamcast procedure covers. A gap is a lead, not proof: it can hold
includes, globals, data tables, comments, `#if` blocks, or functions the
Dreamcast build never emitted (inlined everywhere, unused, or compiled out).
Leading gaps, gaps right after a static initializer (`$E`) and header files
are left out by default (`--leading`, `--headers`). Snapshot 2026-12-05: 3,718
gaps in `.cpp` files covering 27,611 lines, and 179 runs of procedures we
have no source for (all reviewed `dc_only` exclusions).

Largest `.cpp` gaps (misc.cpp first, the motivating case; "ours" is the line
after the preceding neighbour's body in our source):

| Dreamcast range | lines | after | before | ours | native leads |
|---|---:|---|---|---|---|
| `misc.cpp:68..150` | 83 | `Random` (58..67) | `GenerateUniqueSystemID` (151..167) | `src/Game/misc.cpp:55` | - |
| `cspriteframe.cpp:1553..1877` | 325 | `CSpriteFrame::Draw` (1357..1552) | `CSpriteFrame::DrawCreatureImpl` (1878..2230) | `src/ResourceManager/cspriteframe.cpp:1063` | - |
| `advmgr.cpp:5226..5504` | 279 | `advManager::CompleteDraw` (5223..5225) | `advManager::GetCloudLookup` (5505..5568) | `src/Game/advmgr.cpp:4217` | - |
| `newgame.cpp:376..609` | 234 | `pick_next_alignment` (368..375) | `game::ShowScenInfo` (610..625) | `src/Game/newgame.cpp:147` | - |
| `hiscore.cpp:383..614` | 232 | `CHSInputDlg::WindowHandler` (371..382) | `highScoreManager::ResetHighScores` (615..628) | `src/Game/hiscore.cpp:411` | - |
| `events.cpp:66..264` | 199 | `InitializeAdventureEventText` (61..65) | `InitializeArtifactEventText` (265..276) | `src/Game/events.cpp:68` | - |
| `resourcemanager.cpp:1692..1887` | 196 | `ResourceManager::GetSample` (1606..1691) | `ResourceManager::GetSprite` (1888..2069) | `src/ResourceManager/resourcemanager.cpp:1637` | - |
| `resourcemanager.cpp:536..728` | 193 | `ResourceManager::GetResource` (438..535) | `ResourceManager::GetBitmap816` (729..805) | `src/ResourceManager/resourcemanager.cpp:868` | - |
| `wingraph.cpp:541..718` | 178 | `DDAppBlitX` (529..540) | `DDRestoreFrontBuffer` (719..792) | `src/Game/wingraph.cpp:386` | - |
| `game.cpp:8969..9145` | 177 | `game::SetRandomHeroArmies` (8924..8968) | `game::InsertObject` (9146..9192) | `src/Game/game.cpp:7981` | - |
| `path.cpp:292..468` | 177 | `GetAdjacentCellIndexNoArmy` (278..291) | `OppositeDirection` (469..475) | `src/Game/path.cpp:174` | - |
| `ai_player.cpp:4764..4923` | 160 | `AI_value_of_observatory` (4728..4763) | `$E508` (4924..4924) | `src/Game/ai_player.cpp:4564` | - |
| `smackmgr.cpp:655..810` | 156 | `DeleteSoundHeaders` (631..654) | `SmackManager::SetPixelFormat` (811..855) | `src/Game/smackmgr.cpp:817` | - |
| `smackmgr.cpp:331..484` | 154 | `VideoDrawRects` (328..330) | `VideoShutDown` (485..487) | `src/Game/smackmgr.cpp:587` | Mac mac:0x25ecd0 |
| `wingraph.cpp:379..528` | 150 | `DDAppBlit` (370..378) | `DDAppBlitX` (529..540) | - | - |
| `sacrifice_window.cpp:1908..2055` | 148 | `type_transformer_slot::handle_click` (1900..1907) | `type_skeleton_window::type_skeleton_window` (2056..2123) | `src/Game/sacrifice_window.cpp:1794` | - |
| `smackmgr.cpp:856..1000` | 145 | `SmackManager::SetPixelFormat` (811..855) | `SmackManager::NextSmackerFrame` (1001..1065) | `src/Game/smackmgr.cpp:920` | - |
| `hero.cpp:4691..4827` | 137 | `hero::HasSecondarySkill` (4689..4690) | `hero::TransferArtifacts` (4828..4875) | `src/Game/hero.cpp:4662` | - |
| `soundmgr.cpp:190..321` | 132 | `soundManager::soundManager` (165..189) | `soundManager::Open` (322..377) | `src/Game/soundmgr.cpp:139` | - |
| `game.cpp:221..347` | 127 | `InitializeRandomTavernText` (208..220) | `Buffer::Buffer` (348..354) | `src/Game/game.cpp:211` | - |

`misc.cpp:68..150`: 83 Dreamcast lines between `Random` and
`GenerateUniqueSystemID` with no procedure; our misc.cpp goes straight from
one to the other (line 55). Candidates include RoE helpers inlined at every
call site or never called on Dreamcast; none of the other natives names one
between the neighbours.

Gaps with a native lead between the neighbours (selection; `--gaps` lists
all 69):

- `resourcemanager.cpp:806..905` (100 lines) between `GetBitmap816` and
  `GetBitmap16`: Loki `ResourceManager::GetBitmap24`.
- `resourcemanager.cpp:2092..2109` between `GetBackdrop` and
  `PointToSpriteResource`: Loki `ResourceManager::GetBackdrop24`, not named
  in our source.
- `resourcemanager.cpp:345..356` between `Close` and `SetPath`: Loki
  `ResourceManager::_fullpath`.
- `lodfile.cpp:218..225` between `LODFile::getErrorString` and
  `LODEntry::LODEntry`: Loki `LODFile::addItem`, `LODFile::deleteItem` (the
  latter not named in our source).
- `textresource.cpp:147..176` between `~TTextResource` and
  `TSpreadsheetResource::TSpreadsheetResource`: Loki `TTextResource::GetText`.
- `smackmgr.cpp:331..484` (154 lines) between `VideoDrawRects` and
  `VideoShutDown`: an unclaimed Mac body at `mac:0x25ecd0`.
- `soundmgr.cpp:933..975` (`WaitEndSample` / `launch_sample`) and
  `soundmgr.cpp:1313..1342` (`ResumeStream` / `StartMP3`): unclaimed Mac
  bodies `mac:0x2190a0`, `mac:0x219378`.
- `button.cpp:52..68` between the two `button::button` overloads: unclaimed
  Mac bodies `mac:0x62b68`, `mac:0x62bec`.
- `army.cpp:3794..3801` (`CancelIndividualSpell` / `CancelAllSpells`):
  three unclaimed Mac bodies.

Largest runs of Dreamcast procedures we have no source for, all reviewed
`dc_only` exclusions (Dreamcast controller, VMU and menu code):
`customcampaign.cpp:222..935` `SCampaign::give_custom_items`,
`inputmgr.cpp:274..519` `inputManager::FocusTheWidget`,
`adventuremapwindow.cpp:1486..1697` `TAdvMenu::WindowHandler`,
`csprite.cpp:998..1204` `CSprite::SpriteDataReload`,
`singleselectionwindow.cpp:8878..9081` `VMSaveFile`,
`hero.cpp:3239..3417` `THeroScreenWindow::ShowWidgets`,
`game.cpp:2806..2969` `game::GetSaveGameHeaders`.

Twenty-one position comments the conversion left as written disagree with the
procedure's `DC_LOC` line or name two positions (for example
`recruit.cpp:472` cites DC 492, `remote.cpp:2571` cites 1293 for a procedure
at 2834); `homm3 loc --kept` lists them for review.

## Applied (lane M)

Methods without a claim, nested and small-struct members, static data
members (rows in `original-function-names.tsv`, `original-member-names.tsv`
and `original-names.tsv`), `TSex`/`TRace` as the types of
`THeroTraits::m_sex`/`m_race`, and `TSingleSelectionWindow::EOtherWidgetIDs`.
Still open: `widget::ETypes`/`EQualifiers` and `button::TButtonStates` (no
typed Dreamcast field records which values carry them), `TSeerData`'s twelve
fields (need offset pairing), the typedefs (CodeView keeps underlying types at
their uses), and the per-slot widget ids of the other windows.

## Class keys (lane KA, 2026-12-07)

g++ 2.95 manglings do not encode `class`/`struct`/`union`, so the Loki
mining above never checked them; VC6 decorates with the key (`V`/`U`/`T`),
so it reaches symbol names, RTTI and the `.bss` walk of function-local
statics. `PYTHONPATH=scripts python3 -m homm3.analysis.class_keys` lists
every key the source writes (definitions, forward, friend and elaborated
declarations in include/ and src/) beside each native verdict and writes
`build/class-keys/class-keys.tsv`:

| source | evidence | native types | matched in source | disagreements |
|---|---|---:|---:|---:|
| retail RTTI | `.?AV`/`.?AU` type descriptors, HEROES3.EXE | 27 | 6 | 0 |
| retail RTTI | h3maped.exe | 484 | 334 | 0 |
| retail RTTI | h3ccmped.exe | 207 | 74 | 0 |
| Dreamcast | CodeView LF_CLASS/LF_STRUCTURE/LF_UNION | 1,109 | 471 | 13 (fixed) + 1 lead |
| Dreamcast | V/U/T in decorated publics (same build) | 206 | 159 | 0 |
| Loki | `class X`/`struct X` in `__PRETTY_FUNCTION__` (h3maped, heroes3) | 43 | 35 | 2 |
| Mac | RTTI names (`*advManager`) carry no key | - | - | - |

The Dreamcast decorated names never disagree with its CodeView records, and
no two native sources disagree about one type.

Applied (definition, forward and elaborated declarations together):
`struct` for `HeroExtra`, `SCampaign`, `SGameSetupOptions`,
`SavedGameHeader`, `Sign`, `TownExtra` and `message`; `class` (with an
explicit `public:`) for `func_moves_before`, `spell_level_order`,
`type_AI_attack_hex_chooser`, `type_AI_combat_parameters`,
`type_AI_spellcaster` and `type_obscuring_object`. Game retail has no RTTI
for them; its `.bss` does not decide either (spells' two `message`
handler statics are explicit zeros, campaignbrief's do not follow the walk).

Loki also gives `class` for `TObjectType` and `TMapLineFilter::TCellRef`.
Both declarations now use that key. The constructor at Loki 0x8366660
calls the read-only base constructor at 0x83665cc. SoD 3.1 has the
same two steps at 0x59d010 and 0x59d050, supporting `TCellConstRef` in
the Windows source as well.

The editors' `TCreatureStack` (`class`) remains open. Dreamcast's
`struct TCreatureStack` is the game's separate `Creature`/`numTroops` record.

## Mac function inventory (lane MU, 2026-12-05)

`homm3 mac inventory` divides PEF code section 0 into rows. A row is
*unowned* when no `MAC_ADDRESS`/`MAC_COMPGEN_ADDRESS` claim and no
runtime, glue or zlib label owns it.

| rows | before | after |
|---|---:|---:|
| source claims | 4199 | 4335 |
| runtime labels (`runtime-map.tsv`) | 438 | 634 |
| vendor (`zlib-map.tsv`) | 31 | 37 |
| glue | 362 | 362 |
| unowned | 1891 (0x5c9f0 bytes, 13.3%) | 1553 (0x5440c bytes, 12.1%) |
| unresolved gaps | 113 (0x24828) | 113 (0x24828) |

How the rows were identified:
- Relocation-masked matches of full-TU CodeWarrior hunks: lane listings
  of 162 units, read-only.
- Retail calls aligned with the CodeWarrior candidates' call names in each
  paired function.
- Mac vtables named through their RTTI. Word 0 of each vtable points to a
  `type_info`, which points to the class name. Each named vtable is
  aligned slot by slot with the claimed bodies.

Added:
- 35 standalone `MAC_ADDRESS` claims, all for source functions that have
  no retail body. Examples: readRmgTemplateConnections,
  TRmgMapItem::getObjectType, findConnection, the two-argument
  _pickFullTile, isRmgPointRightOfEdge, and the ICF-folded empty or
  constant virtual overrides.
- 1 Windows-VA pair: CMPEdit::OnKeyPress, which on Mac uses Mac key codes.
- 100 class destructors from vtable slot 0:
  - 28 paired with the class's `VA_COMPGEN`
  - 72 standalone `MAC_COMPGEN_ADDRESS` (Mac-only bodies; Windows shares
    another class's deleting wrapper)
- 196 MSL template instances in `runtime-map.tsv`, owner `msl_cxx`.
- 6 zlib `trees.c` bodies in `zlib-map.tsv`.

No helper restoration was needed. Every helper call the Mac evidence shows
from a non-exact Windows function already exists in source. The 74 unowned
callees of the 96 Mac-paired non-exact game functions are MSL template
instances (vector, bitset, set, sort, string), plus the six helpers claimed
above.

Remaining unowned rows by class. The classes are leads; the per-row table
is `build/mac-mu/unowned.tsv`.

| class | rows | bytes | reading |
|---|---:|---:|---|
| library_region | 496 | 0x158ec | after the last game TU (>= 0x268b2c): CW runtime, MSL C/C++, the Mac port layer, Smacker |
| library_platform | 118 | 0x8f98 | same region; calls Toolbox glue (mac_port / mac_platform) |
| vendor_zlib_region | 40 | 0x4bc0 | between zlib labels; zlib 1.1.3 source order identifies most |
| global_dtor | 182 | 0x49c0 | deleting-destructor shape, reached only through TOC transition vectors: destructors registered for global objects (`__register_global_object`), mostly MSL containers |
| static_init | 135 | 0x10488 | per-TU static initializers called from the startup routine at 0x0, e.g. the header-defined `bitset<10>` mask table repeated in many TUs |
| unowned_callers_only | 142 | 0xadf4 | called only by other unowned rows: sort, tree, deque and vector internals |
| template_shape / tiny_leaf / template | 175 | 0x6a18 | MSL template bodies without an exact hunk (allocator/compressed_pair constructors `stw r4,0(r3)`, iterator steps, bitset words) or under 0x14 bytes |
| virtual / msl_virtual / class_dtor / msl_class_dtor | 95 | 0x16d8 | RTTI-named slots without a unique source method: duplicate per-TU vtable copies, MSL exception/stream classes, header-only classes |
| address_taken | 42 | 0xc5c | function pointers taken through the TOC (callbacks) |
| unknown / no_refs / game_objmatch / platform | 128 | 0x8c40 | to review; mostly MSL container internals for game types |

Mac RTTI spellings absent from the source (passed to the naming lane):
`t_start_<kind>_bonus` (eight bonus classes) and `t_start_bonus`,
`t_crossover_options`, `t_start_hero_options`, `t_bonus_options`,
`t_scenario_start_options`, `t_campaign_type_window`,
`t_custom_campaign_window`, `t_net_file`, `CMPInputDlg1`, `CAdvancedOption`
and `type_map_creation_bar`.


## Unused Dreamcast symbols resolved (lane NS, 2026-12-05)

The question was which Dreamcast game symbols the source does not use. The
answer by kind:

- **Procedures** (128): every one already had a reviewed row in
  `config/source/dc_only.tsv`, with its retail reason: platform code (the
  controller menus, VMU, `ds_engine`, the translated 640x480 viewport) or an
  interface Complete replaced (`army::FreeResources` became t_resource_ptr
  members, the seer dialogs became the quest vtable, `ReadFromSpriteResource`
  went with the global sprite file). The census now reads those rows as
  `recorded`.
- **Methods without a procedure** (~100): Dreamcast emits a body for every
  method it calls; 3125 of the 3200 used methods have one. So a field-list
  method with no procedure was declared and never called. These are now
  declared at their field-list places, using Dreamcast's types. Bodies are
  written only where a native body or the header layout evidences them:
  - Loki bodies: `LODFile::deleteItem`, `CSpriteFrame::DrawCombatHero`,
    `Bitmap16Bit::GetDataSize`/`GetImageSize`, `CSprite::GetSequence`.
  - The free lines in the five-line header spacing: the `type_spellvalue`
    accessors.
  - Setters that store the field of their own name.
  None has a caller in any image. `Bitmap8Bit` is left to lane VR.
- **Mac RTTI**: the 319 class names Complete's Mac vtables keep are a census
  source (`docs/reference/mac-rtti-classes.tsv`). 18 of our classes are
  renamed to them: the campaign `t_start_*_bonus` family and its option
  classes, `t_campaign_type_window`, `t_custom_campaign_window`,
  `type_map_creation_bar`, `CAdvancedOption`, `t_net_file`. `CMPInputDlg1`
  is open: its Mac destructor 0x21b704 follows `TMultiPlayerWindow::OnHost`,
  and no source class matches it yet.
- **Data**: the `Initialize*Traits` string owners take Dreamcast's
  local-static names (`aNameAutoStrs`, `aAbbNameAutoStrs`, `aDescAutoStrs`,
  `aPluralAutoStrs`, `special_ability_strings`, `pAutoTextBuf`). The
  census had a bug that counted static data members such as
  `CSpriteFrame::div2mask` and `ResourceManager::RedBits` as unused; that
  is fixed.
- **Recorded** (`docs/reference/dreamcast-unused.tsv`): Dreamcast-only
  members, data and typedefs (WinCE/Bink SDK), and the retired seer and
  fixed-table campaign records. A recorded class covers its members.

Counts before and after (unused / recorded; `homm3.analysis.native_census`):

| source | kind | unused before | unused after | recorded before | recorded after |
|---|---|---:|---:|---:|---:|
| dreamcast | class | 18 | 10 | 0 | 11 |
| dreamcast | data | 42 | 3 | 6 | 13 |
| dreamcast | enum | 5 | 4 | 0 | 1 |
| dreamcast | enumerator | 225 | 223 | 0 | 3 |
| dreamcast | member | 174 | 97 | 13 | 113 |
| dreamcast | method | 204 | 8 | 1 | 209 |
| dreamcast | module | 1 | 1 | 0 | 0 |
| dreamcast | procedure | 128 | 0 | 0 | 237 |
| dreamcast | typedef | 27 | 9 | 0 | 18 |
| loki | data | 23 | 23 | 0 | 0 |
| loki | procedure | 552 | 547 | 3 | 3 |
| mac | class | - | 1 | - | 0 |

Still open after lane NS:
- The 8 remaining methods: Bitmap8Bit's six (lane VR), plus the CMapChangeMsg
  and SMapChange constructors, whose classes are absent.
- Enumerators: about 180 of the 223 are the per-window widget-id enums
  (lane EL). The rest are `widget::ETypes`/`EQualifiers`,
  `button::TButtonStates`, `eRS_Messages`, `CR_VAR` and a few unnamed
  enums.

Lane NS2 (2026-12-05) took the ExtraInfoUnion arms and their bitfield
names, TObstacle/TObstacleInfo, `game::TRumour::RumourText`,
`legal_cells`/`primary_loc`, herodefs' `aNameAutoStrs`/`aDescAutoStrs`,
`army_array` and the three RLE offset typedefs, and the names recorded in
"Original:" notes. The five typedefs it did not restore are recorded in
dreamcast-unused.tsv. Census, after its out-of-line nested class fix
(`class TGameMap::_TImpl {` bodies now count):

| source | kind | total | claimed | used | recorded | respelled | comment | platform | unused |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dreamcast | data | 489 | 0 | 270 | 14 | 7 | 1 | 197 | 0 |
| dreamcast | member | 5342 | 0 | 2347 | 123 | 7 | 69 | 2736 | 60 |
| dreamcast | typedef | 381 | 0 | 56 | 23 | 0 | 2 | 300 | 0 |
| loki | procedure | 6592 | 0 | 1779 | 182 | 1 | 75 | 4255 | 300 |

- Loki: loki-unused.tsv records 179 procedures: GTK/GDK, glade callbacks,
  libxml, libstdc++ and the port's front-end glue, plus Loki-only spellings
  Complete's RTTI contradicts (the `T*Reward` seer rewards, the mine,
  generator and sign caps). The other 300 are open leads, mostly in model
  classes the Windows editor shares (THero's default/custom accessors,
  TGameMap and its `_TImpl`, line-placement ops, terrain-transition
  helpers in the anonymous namespace) and in property pages whose MFC
  versions share most method names. Each needs its Windows caller checked:
  a helper Windows expands (restore and call), dropped by the linker
  (restore the declaration), respelled (rename) or Loki-only (record).

Lane LK (2026-12-05) closed the Loki procedure leads. Two census fixes
first: a g++ `{anonymous}::name` is looked up as a free name (34 leads
were existing source), and Loki's own `_private` spellings are no longer
taken for generated names (245 procedures left platform: 147 used, 88
new leads), so 353 were open. Each was read against its Loki body and
callers:

- Renamed to Loki's spelling: the terrain painter's methods and helpers
  (getTransType, getTransitions, computeGroundShape, isOutsideDiag,
  isInsideDiag, _placeTile, _validTilePlaced, _validateTile,
  _processTransitions, _pickFullTile), the line filter's
  `TMapLineFilter::TCellRef` and its setType, `getPQuestReward` and
  `_isMapPlayable`.
- Restored: TGameObject's four object-type forwarders, TGarrison's
  getType/getTypeTraits (getTypeName calls them) and
  THeroPropsSheet::getPCreaturesPage.
- Recorded in loki-unused.tsv (status platform, loki-only or represented,
  with Complete's form in the reason): the GTK port (glade handlers, the
  CWnd emulation's UpdateData/OnCancel, signal blocking, X clipboard and
  timers), the GTK property pages' per-widget handlers and read-back
  getters (the MFC pages commit in OnOK), the RoE hero model (prototype
  numbers, custom/default accessors), Loki's map notifications
  (Complete's map takes setHeroOwner/setTownOwner itself), the line
  operations' clients and per-field cell slots, the condition cloners and
  dispatchers, and the find dialog's entry table.

| source | kind | total | claimed | used | recorded | respelled | comment | platform | unused |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| loki | data | 550 | 0 | 241 | 1 | 1 | 1 | 275 | 31 |
| loki | procedure | 6592 | 0 | 1984 | 519 | 2 | 75 | 4012 | 0 |

The two respelled procedures (`TGameMap::_TImpl::onHeroAdded`,
`TMapView::_animate`) are recorded too; a class-body near miss reports
before a record. The 31 unused Loki data symbols were not reviewed.

Lane NL (2026-12-06) closed the Loki data and Dreamcast member leads.

- Loki data: all 31 (and the respelled `game_version`, the port's build
  banner) are the GTK port and are recorded in loki-unused.tsv: ELF, GLib,
  GDK, GTK and libxml statics, the port's GdkColor globals (`_m_red`,
  `_m_white`...), the glade callbacks' live-dialog pointers (`*Modal`) and
  `kRegistryKeyStr`, Loki's general string 0 (Complete's table starts with
  kAppTitleStr; its registry key is a literal).
- Restored or renamed: the nested typedefs Dreamcast records (heroWindow
  and TSubWindow `TWidgetVector`, `TTownGateWindow::TownVector`,
  BlackBoxData `TSecSkillList`/`TArtifactList`,
  `NewmapCell::TObjectCellList`, `combatManager::TObstacleVector`, the
  Bitmap `TPixel`s, the templates' `element_type`,
  `type_AI_spellcaster::type_enchant_func`), `combatManager::adjacency_array`
  as gAdjacentIndex's row, TResourcePtr's `_m_bOwns`/`_m_ptr`, Bitmap8Bit's
  members, the local records' members (NextRandomFrame, GetBitmap816,
  GetBitmap24 and find_and_load_bitmap16), `TResourceDisplay::BackgroundPalettes` (declared
  only, as in Dreamcast), and two respelled leads:
  `combatManager::iElevationOverlay` (was m_largeObstacleId; Dreamcast
  PlaceLargeObstacle stores its pick there) and the private static
  `combatManager::sCmbtHero` table of SCmbtHero (was g_combatHeroSprites).
- Recorded in dreamcast-unused.tsv: members Complete's proven layouts have
  no slot for (TSingleSelectionWindow's seat-row/VMU block and header
  bookkeeping, advManager's +0x38 run, the heroWindowManager and
  inputManager tails, CHeroWindowEx::lastHover, LODFile::tempoff,
  TPalette16::PaletteStored, combatManager::OnCursedGround,
  TCampaignBrief::RolloverWidget), zlib's ct_data_s union and RoE's
  SMapChange/CMapChangeMsg.
- Census fix: a member of a function-local unnamed record
  (`Proc::__unnamed`) is looked up in that function's body instead of
  always reporting `class absent`.

| source | kind | total | claimed | used | recorded | respelled | comment | platform | unused |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dreamcast | member | 5342 | 0 | 2386 | 174 | 0 | 50 | 2732 | 0 |
| loki | data | 550 | 0 | 241 | 33 | 0 | 1 | 275 | 0 |

## Dreamcast debug information: utilization (lane DX, 2026-12-05)

Every record kind the Dreamcast NB11 stream holds, how much of it the source
agrees with, and what checks it. `homm3 dreamcast records` lists the kinds
present with their counts and readers (`--modules`: each compiland's section
contributions, line-table files, compiler record and import thunks). The
stream has no `S_LABEL32`, `S_REGISTER`, `S_BPREL32`, friend
(`LF_FRIENDFCN`/`LF_FRIENDCLS`) or virtual-base records, and every
`S_BLOCK32` is unnamed. Counts are from tree 6ba313d81; the audit row is the
raw report (`--no-suppressions`, 590 reviewed rows in
`config/source/dreamcast-audit-suppressions.tsv` explain part of it).

| record kind | count | agreeing | disagreeing | unchecked | checked by |
|---|---:|---|---|---|---|
| procedures (`S_GPROC32`/`S_LPROC32`) | 9,684 | 4,346 of 4,705 game procedures claimed | - | 359 unclaimed | source-inventory, native_census |
| parameters (`S_REGREL32` before `S_ENDARG`, `LF_ARGLIST`) | 19,174 | 6,935 parameter and 3,701 return types checked (lane DC2; raw audit, 3,351 of 4,354 functions without a coverage gap) | 1,509 type findings (all kinds; 1,338 before the newly parsed functions, whose new findings are mostly lowered-`bool` `unsigned char` records); 189 signatures recorded in parameter-differences.tsv (2026-12-06) | no Clang-error or profile gap left; 102 inventory, 43 partial-name gaps; 177 bodyless procedures | `dreamcast audit`, `native-types` |
| locals (`S_REGREL32` after `S_ENDARG`) | 5,333 | 3,496 of 4,030 in 2,720 analysed functions matched by name (lanes DL, DC2); 3,474 local types checked | 534 Dreamcast-only names (313 our type differs, 137 same-type candidates, 84 no unmatched local of ours); 6,092 of our locals and temporaries have no record | lifetimes; 121 compiler-generated bodies (implicit destructors) | `dreamcast diff-locals`, audit, `native-types` |
| shared frame slots | 109 slots in 87 procedures | - | - | all | manual (`show`) |
| lexical scopes (`S_BLOCK32`) | 53,470 in 3,841 procedures | - | - | all: AGENTS.md rules out an automated scope comparator | manual (`asm --blocks` scope-depth) |
| helper calls (line rows of named callees) | 14,377 helper groups, 40,837 order pairs (lane DH, 2026-12-06) | all but the findings | 992 helper, 139 order findings raw; 681 + 59 reviewed in the suppressions (platform boundaries 305, GetText kept over `(*GameText)[]` 170, represented by a nested or Complete helper 150, Complete reorders 58 and dropped statements 42 in exact bodies, compiler-generated 9, kept back 4, deferred 2) | 311 helper, 80 order leads open | audit |
| classes (complete `LF_CLASS`/`STRUCTURE`/`UNION` by name) | 522 | 315 authored under that name: 172 sizes agree, 135 layouts identical | 143 sizes differ (Complete fields; STLport `vector` 12 / `deque` 40 bytes against VC6's 16 / 48) | 207 not authored under that name | `dreamcast layout` |
| data members (`LF_MEMBER`) | 6,231 (2,181 in authored classes) | 1,994 paired by name, 877 at the same offset | 310 shift events (57 library sizes, 51 member sizes, 202 inserted or removed members); 96 storage sizes, 16 bit-fields | 187 unpaired, 8 same-offset rename leads | layout, `native-types` (types) |
| bases (`LF_BCLASS`) | 471 | all but 4 | 3 net messages derive `t_complex_net_message` in Complete; `sample` | - | layout |
| vtable slots (introducing virtuals) | 143 compared | 142 in the same relative order | `heroWindow::DrawWindowX` (Dreamcast only); 3 Complete-only virtuals (`widget::Open`/`on_sleep`, `slider::onValueChanged`) account for the 9 shifted base counts | - | layout |
| special members (`compgenx`) | per class | | 3 destructors (`army`, `CAdvPopup`: retail bodies; `CNetMsgHandler`), 1 `operator=` (`resource`), 31 constructor-arity sets (the widget family's extra Dreamcast constructors) | copy constructors (never marked) | layout |
| member access | 12,650 recorded | 4,929 | 108 (100 ours looser, 8 stricter with recorded evidence) | 348 name, 94 signature gaps; 991 Dreamcast members of our classes not authored | access_facts |
| method properties | 11,458 methods, 2,200 overload groups | 2,991 | 6, each recorded | - | access_facts |
| declaration order (field-list order) | 619 classes | 550 | 69 classes in 48 headers would reorder | 7 conflicting records | member_order (dry run) |
| nested types (`LF_NESTTYPE`) | 2,397 | names via census | | positions | native_census |
| function-local statics (`S_LDATA32` in a procedure) | 202 | 174 in the claimed owner | none: 26 recorded in dreamcast-unused.tsv (6 platform, 8 represented by their Complete owner, 12 not restored) | 2 in zlib | `dreamcast statics` |
| file statics (`S_LDATA32`) | 135 | 23, 40 header statics (terrain masks), 48 compiler `$S` | none: mouse `XData`/`YData` recorded (platform) | 22 in zlib | statics |
| globals (`S_GDATA32`) | 751 | 235 used of 489 named data | 8 respelled, 42 unused | | native_census (lane NS) |
| `S_CONSTANT` | 1,640 unique | every one is an enumerator; no numeric named constants exist | | | census, enum-literals |
| enums / enumerators | 170 / 3,041 | 109 / 2,682 used | 26 respelled | 225 unused | census, enum-literals |
| typedefs (`S_UDT` naming another type) | 381 (32 inside procedures) | 52 used | | 27 unused game typedefs | census |
| modules (`sstModule`) | 299 (141 compiled) | link order alphabetical, used | | | link-layout.md |
| line-table files (`sstSrcModule`) | 234 files in 141 modules | 526 headers in the unit's include closure | 4 not reached: `kbwin`/`wingraph` `terrain.h` (retail has no mask-initializer run before 0x4f7a30 / 0x5ffe20: Complete dropped the include), `campaignbrief` `SingleSelectionPopups.h` (Complete removed the popup arm), `adventuremapwindow` `includes.h` (Dreamcast's `TCheatCode::encode` calls `::min(int, int)`; ours `cppMin<int>`, exact) | 4 STLport-only files | `dreamcast includes` |
| compile records | 141 + 153 linker records | all 141 game modules identical (SH4, flags 0x80a00) | | nothing distinguishes units | records |
| unread before this lane | `S_OBJNAME` 294, `S_THUNK32` 138, `sstLibraries`, `sstSegMap`, `sstFileIndex` | | | `LF_DERIVED` 215 still unread | records |

Lane DL (2026-12-06) took the statics and local names. `dreamcast statics`
now compares every source unit, reports zlib's statics as `library` and
reads `data` rows of `docs/reference/dreamcast-unused.tsv` as `recorded`.
Restored: bink/smack's unreferenced `gbPlayedThrough`/`bBinkNum`/`bMainDone`
(retail .bss keeps their cells in Dreamcast's name order; cl stores no
uninitialized static that no compiled body reads, so the claims only label
them), the unread `lastIMHoverID = -1` of the combat options, combat results
and system options handlers (VC6 does store an unreferenced initialized
static: each -1 heads its unit's .data), and `aaCampaignMapRegionTraits` as
its loader's local. Recorded with reasons: TAdvMenu's statics (carried by
TAdventureMapWindow), the campaign handlers' unread `q`/`x`, hiscore's
`lastIMHoverID` (no cell), the Remap/SaturateGraphics debug counters
and the three statics Complete moved. SoD 0x7c966c confirms the second
`slot_order` in `Clear`, now restored. Locals:
355 renames to the Dreamcast spelling in 46 units, where the pairing is one
local of a type on each side, a same-type group paired by role, or one
same-type name stem; every renamed function keeps its score. Of the 685
Dreamcast-only names left, 370 have same-type candidates whose pairing is
not clear from type, order or name; 243 have no unmatched local of that type
(our code differs in type or uses a temporary); 72 sit in functions where we
have no unmatched local at all. The 213 functions Clang cannot read are not
analysed.

Lane DC2 (2026-12-06) made the Clang side read every game unit. The
compiler profile passed `-fms-compatibility-version=1200`, which Clang
reads as major version 1200 (`_MSC_VER` came out as a wrapped 34100): the
VC6 header arms vanished and the modern overload ranking made `min`/`max`
of two longs ambiguous, so 23 game TUs failed (1,073 audited functions
incomplete, 20 bodies rejected outright). `12.00` fixes that; a patched
analysis mirror of Bink's `Rad.h` (`lock inc dword ptr`) clears the 13
units that include `bink.h`, and header bodies (606 functions with no
profile of their own) now parse through an including unit, preferring the
one named like the Dreamcast module, then the header's own tree. Only
rmg, rmg_terrain (VC6 for-scope, temporaries bound to non-const
references) and savejpg still fail; none has a Dreamcast body. The IR
name oracle reads the 23 units too, with identical names where it read
before. Locals: renames to the Dreamcast spelling resolve 159 more names (693 -> 534
Dreamcast-only), paired by scope, SH4 first store and role, including
repeated names (`msg` x3, `pos`, `iDelayTil`, `FRAME_PERIOD`), the map
readers' `x`/`int_buffer`/`ListSize` and the per-target/total split in
`army::range_attack`; ten locals also took the Dreamcast integer type
(`int x` loop indices, `long` saved values), and six newly audited facts
(const, pointee, widths) were applied. Every touched function keeps its
MAX.
Kept back: locals whose rename would shadow a variable their block reads
(`make_gift`'s `resource`), `or`/`og` (alternative operator tokens), the
Complete-only SPACE arm of ProcessKeyPress, and pairings that need moved
declarations (SummonElemental's `col`/`hex`, VWDrawShroud's
`bCloudFlip`). Most remaining type differences are Complete rewrites
(`char[N]` buffers that became `std::string`, `short` costs that became
`int`) or values Complete computes inline.

`homm3 native-types` (2026-12-05) applies the types these records give:
integer 254, const 73, indirection 190, pointee 310, record 14 and category
11 findings across the three images before the first fixes (bool and enum
bases stay with bool-literals and enum-literals).

## HD Android port (lane OH, 2026-12-07)

`homm3 hd symbols` parses `libhomm3.so` of Heroes III HD Edition for Android
(APK 1.1.6, `../homm3-orig/versions/hd-android-1.1.6/`, pinned by size and
SHA-256; never executed) into `build/hd-android/symbols.tsv` and
`classes.tsv`; `hd show`, `hd calls`, `hd callers`, `hd refs` (the
functions that address a global, through the PIC `ldr`/`add pc` pairs) and
`hd class` read single entries. The library has no `.debug_*` sections. Its
`__FILE__` strings (`sk_linux.cpp`, `kblinux.cpp`, `smackmgr_linux.cpp`)
show DotEmu built on Loki's Linux port. Its game interfaces are mostly
Dreamcast's (older than Complete: `void*` file handles, the seer-hut
dialogs, the custom-campaign traits), with a few later than Dreamcast's
(the three-parameter `record_hide_hero`). The iOS 1.2.0 Mach-O
(`hd-ios-1.2.0/ios120.macho`) is unencrypted (`cryptid` 0) but stripped:
687 symbols, 11 defined (libc++ type_info), about 200 RTTI name strings and
the DotEmu `__FILE__` paths; the census does not read it.

| origin | functions (weak) | data | classes |
|---|---:|---:|---:|
| game | 4,071 (415) | 546 | 202 |
| port (DotEmu, Android, SDL, Theora, Loki's skNet/SDL layer) | 489 (35) | 125 | 12 |
| runtime (STLport, libsupc++, EABI) | 903 (307) | 74 | 124 |

The original census below counted HD port and runtime symbols as
`platform`. The current exclusions are in [hd-unused.tsv](hd-unused.tsv).
One former exclusion, `SmackManager::SmackOptions`, now names Complete’s
video descriptor array at 0x6839c0. The Android table at 0x293c38 opens
with the same Win3, LoseCstl and LoseCslp stems. Windows reads the main
and loop clips through both OpenBink and OpenSmacker.

Android also preserves the name `ShowBorderedMovie(int)` at 0x1780d0.
The code loads a bitmap at 0x1780e2, opens the video at y = 187 at
0x17810e and pumps input until playback stops. Both the Android and
the Windows routine precede LostGame. Windows also accepts a frame
filename. Of the four combinations of int or long with char pointer
or const char pointer, only `?ShowBorderedMovie@@YAXHPBD@Z` reaches
bucket 3539. The original Chinese SoD jumps on either side of
0x58c390 both occupy that bucket.

Seven more entries from the original exclusion list now have named
Windows definitions. Chinese SoD retains `SleepAllWidgets` (0x41af00),
`GetBackdrop24` (0x644370) and `DoLuck` (0x6a5fd0). Complete expands
`CheckCastleAttack` in Main, with a retained Mac body at 0x8627c.
The game also defines `bMapInitialized` at 0x6972a8, the main menu's
own `MainMenu` at 0x699660 and the scenario field array `tew` at
0x69fba8. The historical counts below predate these recoveries.

| kind | total | used | recorded | respelled | comment | platform | unused |
|---|---:|---:|---:|---:|---:|---:|---:|
| procedure | 4,369 | 3,155 | 88 | 0 | 0 | 1,126 | 0 |
| data | 745 | 489 | 49 | 2 | 0 | 205 | 0 |
| class | 338 | 198 | 1 | 0 | 0 | 139 | 0 |

The type audits read it too: `homm3 bool-literals` and `homm3 native-types`
compare the game's declarations with its parameter types (no return types:
Itanium mangles none for non-template functions), and `native-types
--native hd` shows them alone. Against the source:

- **Parameter types** (`native-types`, game image): 165 positions differ;
  155 repeat Dreamcast's reviewed differences (`void*` file handles against
  `TAbstractFile*`, `NewmapCell*` against `ExtraInfoUnion*`, `message&`
  against `message*`, `CObjectType`); the ten HD-only ones are the port's
  own changes, which Dreamcast contradicts and the source keeps:
  `playerData::SetName(const char*)`, `FileSize(const char*)`,
  `hero::GetLevel(unsigned int)`, `heroWindow::BroadcastMessage(..., __int64)`,
  `InitConnection(..., unsigned long*)` and the `SDL_Surface*` blits.
  `TSingleSelectionWindow::OnWidgetDeselect`'s `bool&` confirms Dreamcast's
  lowered `unsigned char&`. `bool-literals` finds two HD-only `bool`
  parameters, the hide-hero town-garrison flag (applied), and the ten enum
  parameters `parameter-differences.tsv` lists where both natives agree
  (`TSkillMastery` applied; the rest need caller casts and stay leads).
- **Class hierarchies**: of the 202 game classes with type_info, 194 have the
  source's bases; `type_necromancy_artifact` derives `type_combat_artifact`
  directly (Complete inserts `type_base_necromancy_artifact` for the undead
  king cloak); the rest are templates, a nested chat class and the port's
  `bitmapBorder24`.
- **Weak (inline) functions**: 90 non-special game methods are emitted
  weak, all virtual in-class definitions or header inlines whose helper the
  source already has (`hero::GetMaxMana`, `CSpriteFrame::Clip`,
  `load_vector`/`load_object_vector`, the chat-edit handlers). No pasted
  helper body was found to restore; the out-of-line Windows definitions of
  in-class HD virtuals (`CBitmapWidget::Draw`, `CMPEdit::OnKeyPress`, ...)
  are placement leads, not source changes.

Applied: `soundManager::AllocateSampleHandles`, `DigitalReport`,
`PauseSamples`, `ResumeSamples` and `CChatManager::PlayChatSound` (paired by
callers and calls), `TAdventureMapWindow::SleepAllWidgets`
(Dreamcast and HD, corroborated by the SoD jump table), `TAdvObjectTypeTraits::m_stopOnTrigger`/
`m_approachFromAnyDirection` (HD's `bStopOnTrigger[165]`/
`bApproachFromAnyDirection[165]` hold exactly the loader's id lists), the
`bool` hide-hero flag, and `army::SetSpellInfluence(..., TSkillMastery, ...)`
(Dreamcast and HD agree; every caller passes one). Not taken: HD's
`MainMenu` (Dreamcast's decorated `mainMenu` wins).

Round 2 (same lane): the eight enum parameters both natives agree on are
applied (`hero::remove_artifact(TArtifactSlot)`, the sacrifice window's
`artifact_click`/`pick_up_artifact`/`update_slot`, `town::PlaceInMap(THeroID)`,
`town::UpgradedDwellingID(type_building_id)` and its return,
`TBuyBuildWindow::set_prerequisite_text(..., type_building_id)`, with
`army::SetSpellInfluence` from round 1); `get_spell_description(SpellID)`
again drops `TSpellbookWindow::WindowHandler` to 98.91% and stays `int`.
`TOverviewWindow::setHeroArtifactPage` is HD's `artifact_mode_click` (same
body, same 0x80 page id, same `SetupNewOverviewType` tail call). Every other
lead is paired against Dreamcast and retail and recorded in `hd-unused.tsv`
(`GetNextPlayer` is the port's turn of Complete's claimed `GetPriorPlayer`;
`OnJoinIPX`/`OnJoinTCP` Loki's split of `OnJoin`; `empty_backpack2` the
port's spelling of Dreamcast's second `empty_backpack`; the campaign music,
video and AI value tables older forms of Complete's merged tables). `hd refs`
now also follows the GOT-base `ldr rD, [rBase, rOff]` loads, and `hd disasm`
names calls and globals. The census has no unused HD name left.

The HD port ships no editors: it
has no campaign-editor classes (`TScenario`, the `t_start_*_bonus` family)
and no map-editor code beyond the game's own map structures (`NewfullMap`,
`NewSMapHeader`, `CObjectType`), whose names the source already uses.

## Windows HD Edition builds (lane OH, 2026-12-07)

`homm3 hdwin` parses the Steam HD Edition's two Visual C++ 2012 executables
(`../homm3-orig/versions/hd-windows-steam-2015/`, pinned, never run):
`HOMM3 2.0.exe` (the game, 2015-04-02) and `mapEditor.exe` (3DO's MFC map
editor rebuilt in 2015). It writes `build/hd-windows/{game,editor}-rtti.tsv`
(key, name, nesting, anonymous namespace, direct bases from the class
hierarchy descriptors, vtable slot count) and `game-asserts.tsv`. The game's
`.text` is SteamStub-encrypted (a `.bind` section), so only data is read:
the 457 `DOTEMU_ASSERT` format strings with the `src\*.cpp` name pooled
beside each (lines are pushed by the encrypted code). The asserts are
DotEmu's; the few in original files name original locals and constants
(`hero.cpp`: `iMinExp`, `newLev`, `new_level`; `game.cpp`:
`MAP_NAME_LENGTH`, `MAP_DESC_LENGTH`; `unihead.h`: the CSprite frame
accessors), no source change followed from them.

| image | RTTI types | source | anonymous namespace | matched in source | key disagreements |
|---|---:|---:|---:|---:|---:|
| game | 262 | 207 | 0 | 193 | 0 |
| editor | 861 | 450 | 76 | 264 | 0 |

`class_keys` reads both as `hdwin` (after retail RTTI, before Dreamcast):
no key differs from the source, and none from Complete's retail RTTI where
both describe a type. The game table is the first compiler-recorded key for
most game classes (retail HEROES3.EXE describes 27 types); all 193 agree.

The editor is a later revision of the source than Complete's: of its types
364 are also in retail `h3maped.exe`'s RTTI, and the rest are VS2012 MFC or
classes the 2014 export refactored (`TSeersHut::TManaReward` against retail
`TRewardMana`, condition dispatchers and cloners against `TVisitor`, the
line-op clients, the property-sheet parents, `TTown::TGeneratorTraits`
against retail `TTownGeneratorTraits`, as Loki 1.0 also has it). Retail RTTI
already names every editor class the source has, so the HD editor confirms
keys and nesting but proves no rename; `hdwin-unused.tsv` records the 123
types not taken. The census reads its classes as source `hdwin`:

| kind | total | used | recorded | platform | unused |
|---|---:|---:|---:|---:|---:|
| class | 964 | 449 | 124 | 391 | 0 |

## Data scope (lane CL-NATIVE, 2026-12-13)

`used` once meant only that a data symbol's spelling occurs somewhere. The
census now checks Dreamcast data scope as well and reports a mismatch as
`misplaced` (`misplaced.tsv`):

- File and function-local statics (`S_LDATA32`) take the verdicts of
  `homm3 dreamcast statics`: a function-local static must be a `static` in
  the claimed body of its Dreamcast procedure, a file static a file-scope
  `static` of its compiland's source. A static Complete moved with its code
  is `recorded` with the reason in `dreamcast-unused.tsv`.
- A global (`S_GDATA32`) repeats in every compiland that references it, so
  its owner is the compiland whose sstModule segment contribution holds its
  address (`nb11.Symbols.contributions`), not the first record. It is
  misplaced when another unit's source defines it at file scope and its own
  unit's source does not.
- Dreamcast data in game compilands is no longer read as toolkit or SDK by
  spelling: `smackmgr.obj` and `binkmanager.obj` are game source (the
  Smacker/Bink rule matched their prefixes), and `g_turnDuration` or the
  `__inside__` reentry latches are game names, not GTK or reserved ones.

Object symbol tables agree: comparing every non-platform Dreamcast data
symbol with the compiled objects (`build/objdiff/base`, storage class and
the owner in a local static's decorated name) leaves only the recorded
differences, constant statics VC6 folds (cspriteframe's `kOpaqueRunCode`
copies) and statics VC6 keeps without a symbol.

Applied: `durations` is again `get_hypnotize_value`'s local static, and the
disc video directory takes Dreamcast's `AnimHeader`, `numAnim` and
`AnimFile` (smackmgr.cpp gives the evidence; `VideoHeader`, `numVideo` and
`VideoFile` are recorded). Every global and class static data member
(`ResourceManager::RedBits`, `combatManager::wallCell`, ...) is defined in
its Dreamcast compiland's unit; Loki's data symbols are all globals, and
none is a file or function-local static in the editors' source.

Leftovers of the same lane (after the scope check):

- Renamed to Dreamcast's spelling: TTownType's `TOWN_*` ids are
  `eTownCastle` .. `eTownFortress` (and `eTownConflux`); the disc video
  directory's `AnimHeader`, `numAnim`, `AnimFile`.
- Enumerators added where Complete keeps Dreamcast's numbering:
  THighScoreWindow, TQuickHeroWindow, CHSInputDlg, CMPInputDlg and
  CHotSeatDlg widget ids, `recruitUnit::DELAY` (the 100 ms card animation
  step), `type_sacrifice_window::const_base_widget_id`; CTimer's
  declared-only `IsRunning`, `disable`, `display`.
- Recorded (`dreamcast-unused.tsv`, status `open`): enumerators whose
  added names shift VC6's symbol handles in other units
  ([handle period](../vc6/handle-period.md)), measured one header at a
  time: `secondaryskill.h` or `armygrp.h` alone take
  `TCampaignBrief::TCampaignBrief` to CUR 99.82, both with `spell_type.h`,
  `csprite.h` and `creature_bank.h` also `AI_enter_town` to MAX 99.97;
  `widget.h`'s ETypes `army::do_attack` to CUR 99.96; `netmsg.h`
  `TCampaignBrief` again and, with the window and manager constants,
  `CEnterNameEdit::OnKeyPress`/`OnKillFocus` to 99.89/99.87;
  `quicktownwindow.h`, or `inputmgr.h`, `mousemgr.h` and `font.h`
  together, `game::TransmitSaveGame` to CUR 99.98. They wait until the
  headers' other differences from the original are known. Dreamcast-only
  or reworked enums (TCastleWindow, TCampaignWindow,
  TSingleSelectionWindow, CR_VAR, game's MapVersion/SavedGameVersion) are
  recorded with their reasons.
- Loki's `computeGroundShape`, `isOutsideDiag`, `isInsideDiag` stay
  Complete's `_TImpl::_computeGroundShape` .. members: their statics'
  decorated names fit the `.bss` walk of six editors and the game.

## Calls distinguished by the Chinese SoD incremental link

VC6 can emit the same instructions for different C++ calls once their
addresses are set aside. Following the original jumps distinguishes
these cases. The same source preserves Complete's optimized callers.

- The three chat checks at 0x637f42, 0x637fc2 and 0x638082 and the two
  cursor assignments at 0x6c9686 and 0x6cadde call `string::length`
  at 0x468ca0. Dreamcast names `length` in all five callers.
- The pyramid at 0x547840 uses the same `vector<SpellID>` operations as
  the event code. Construction, append, size, subscript and destruction
  reach 0x52a190, 0x52a320, 0x52a2a0, 0x52a2f0 and 0x52a1e0.
  Its exception cleanup also destroys that vector. The local at EBP-0x20
  is passed by address and later receives the draw. Dreamcast's older
  procedure records a local named `spell` of type `SpellID`.
- The seer name loader appends to the vector itself. Readers see a
  const reference to it. `TSeerHut::GetName` at 0x663ff0 uses the
  const subscript at 0x6658e0. The mutable subscript is at 0x52a670.
- The second slot of the necromancy base vtable at 0x7b06b4 goes to
  `type_combat_artifact::get_value` at 0x464300. The shared calculation
  at 0x4647a0 is a separate helper. Mac calls it at 0x370f8, 0x38504
  and 0x3859c. The protected constructor and protected nonvirtual
  `get_base_value` agree with both SoD jump positions. The slot proves
  the inherited virtual dispatch. The access and helper name are inferred.
- The campaign header at 0x4f3c20 reads scenario pointers through
  the mutable subscript at 0x4a7a50. The call at 0x4f3c58 goes
  through 0x40cac2. The briefing window receives 32 one-byte
  flags. Mac 0x9761c writes the same true and false values. The
  older Dreamcast local is an eight-byte `bitMask`. The spelling
  `compute_scenario_flags(bool*)` fits the native jump order.
- The campaign state at 0x4f4cb0 scans scores through the const
  subscript at 0x4f7550. The call at 0x4f4ce8 goes through 0x4066c7.
  Dreamcast's `SCampaign::CampaignComplete` at 0xe6ef8 also sets a
  completion flag. The Windows and Mac (0x98448) versions only
  inspect the vector. `campaign_won() const` fits the Windows jump.
  Both Windows names and the bool type of the availability flags
  remain inferences. The call targets distinguish the two vector
  overloads independently of those names. Complete retains the same
  code at 0x488f00 and 0x4897d0 with these declarations.

With the same 146 game units and stock two-pass Microsoft link, both
calls now reach their original functions. The intermediate jump slots
still differ. Correctly ordered jumps increased from 9,382 to 9,384
of 10,468. The changed positions of jumps and references cost 921
raw matches across the executable. All 12,852 game addresses held.

### Text files

The nine SoD jumps for the line-oriented file class fit `CTextFile`
with `Open`, `Close`, `IsOpen`, `ReadLine` and `WriteLine`. This
includes the constructor, destructor and both deleting destructor
names for the one body at 0x72b5b0. The vtable at 0x7d23b4 points
through the first of those two jumps. The five other entries point
to 0x72b650, 0x72b700, 0x72b760, 0x72b790 and 0x72b830.

`WriteLine(char*)` fits the original position where the const pointer
misses. It leaves the input alone. Both qualifications of `IsOpen`
fit. The ordinary member follows `File::IsOpen` in the same header.
These spellings and types are inferred. Complete discards all the
methods. The recovery preserves all 44 emitted bodies in Complete
and all 47 in Chinese SoD.

With the campaign changes in place, the stock link gained 245 raw
matches. The number of jumps in their original relative order rose
from 9,384 to 9,393. All six vtable entries now use the expected
jump within each target's group, though their addresses still move
with the rest of the jump table.

### Quest text

The constructor and destructor at 0x65c390 and 0x65c450 fit
`type_quest_text`, one quest's five strings. The pair at 0x65c250
and 0x65c300 fit `type_quest_text_set`, a whole spreadsheet column.
Two more jumps support the same names independently.

- `type_quest::get_text() const` at 0x41f460 selects the seer or guard
  table and advances by 0x340 bytes per variant. A const reference
  to `type_quest_text_set` fits the jump position. The earlier pointer
  declaration gives the same instructions but misses this position.
- `type_quest::get_quest_text() const` at 0x41f420 calls the selector
  and adds 0x50 bytes per quest type. Its result is a const reference
  to `type_quest_text`.

The names and return types are inferred. Complete retains the selector
at 0x52e6b0. The spreadsheet loader at 0x56c120 (SoD 0x65c650) keeps
its provisional name.

The selectors expose named fields. The loader at 0x56c120 writes five
strings and the constructor at 0x56bed0 constructs each separately.
The unused column switch had no remaining caller after 9b2a8f7c3.
`game.cpp` uses the base `type_quest::update` interface, while the
factory at 0x573240 and the legacy readers construct the concrete
quests. Keeping their declarations with the Seer Hut readers preserves
the code in `game::TransmitSaveGame` and the order of the string vector
helpers in `seerhut.obj`. Leaving all ten classes in `quest.h` after
removing the switch changed the former. Moving the nine classes into
`seerhut.cpp` moved the latter. The header split is inferred.

The two `monster_defeated` jumps at 0x65d1b0 and 0x65f290 fit a
`type_point` value and a player index. The skill dialog at 0x65e080 and
formatter at 0x65e4e0 fit protected methods with the same array of
constant characters (`QBD`). Mac 0x164e44 reads four signed bytes. The
four-element bound follows the skill data and is absent from the MSVC
symbol. These constraints support the inferred spellings `do_dialog`
and `get_skill_string`.
