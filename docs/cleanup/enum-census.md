# Enum census and reuse ledger

`homm3 enums` (`scripts/homm3/analysis/enum_census.py`) is HoMM3's
counterpart of `homm2 verify enum-reuse`. It lists every `enum` block of
`src/` and `include/`, where its members are used, which blocks look like
copies of one another and which Dreamcast CodeView enum each corresponds
to. `config/reviews/enum-reuse.tsv` holds one decision per block. Equal
values are leads, never proof: two blocks are one domain only when their
producers and consumers are the same quantity.

The module's docstring is the reference for the scan, the reports under
ignored `build/gen/enums/` and the ledger check. In short:

- A block's key is `file:Scope::Name`; an anonymous block is keyed by its
  first member.
- Use contexts are lexical (`switch:`, `cmp:`, `store:`, `mask:`, `arg:f#N`,
  `return:`, `index:`), named by the last identifier of the other operand.
  They do not resolve types: `m_flags` or `m_codeY` stand for every
  variable of that name. A context fed by more than six blocks is treated
  as a transport and does not pair blocks.
- A duplicate cluster joins blocks with an identical member set, blocks
  that share at least half of the smaller one's (value, role name)
  members, and blocks whose initializers alias at least half of each
  other. Ordinal placeholder names (`FOO_3 = 3`) and lone counts
  (`kNumStrings = 5` per struct) never join blocks.
- The ledger check fails on a block without a row, a decided row whose
  members changed, a `reuse` row whose mapping is wrong, and on more
  pending rows than the `#pending-ceiling` line allows. It is not part of
  `homm3 build` or `homm3 land`.

## First census (2026-12-02)

| Quantity | Count |
| --- | --- |
| Enum blocks | 845 (7,006 members) |
| In game or shared headers / game `.cpp` / map editor / campaign editor | 402 / 49 / 334 / 60 |
| Anonymous / class-nested | 435 / 473 |
| Single-member blocks | 392, of which 175 counts or limits and 136 MFC `IDD` ids |
| Widget or control id sets (half or more members end in `ID`) | 52 (1,005 members) |
| Blocks no code refers to | 131 |
| Placeholder members whose name is their number | 148 in 30 blocks |
| Member references classified / left ambiguous | 32,331 / 677 |
| Duplicate clusters (strong links only) | 28, holding 61 blocks |
| Groups of blocks with identical member sets | 27 (108 blocks, mostly per-struct counts) |
| Role pairs (two or more shared value-and-role members) | 344: 32 game-game, 220 inside the map editor, 80 map editor to campaign editor |
| Pairs feeding one non-transport context | 544 |
| Contexts fed by two or more blocks / transports | 332 / 50 |
| Integral consts and `#define`s that copy an enumerator | 49 |
| Dreamcast enums / with a block carrying their members by name | 160 / 92 (a class-nested Dreamcast enum matches only blocks of that class) |

The strong clusters are small because most duplication here is not a
second copy of a whole enum. It is one window's or one file's own enum for
values that another domain already owns, which shows up as context pairs
and const copies rather than as identical lists. The 68 Dreamcast enums
with no block under their spellings (for example `TArtifact`, `THeroClass`,
`TRace`, `EResourceType`, several windows' `EWidgetIDs`) are the other
large item: the tree names those values differently from the original.

## Ledger

`config/reviews/enum-reuse.tsv` started with every block `pending` and a
ceiling of 845. Decisions and their evidence are also summarised in
[Enums and constants](enums-constants.md); decisions recorded there stand.
A `pending` row may carry a reason: the reuse is decided but its source
change is blocked (a use inside a function below 100, a header that the
user does not include) or the lead still needs reading.

### Phase 2, batch 1 (2026-12-02)

Ledger after the batch: 831 pending, 7 retain, 6 canonical, 1 reuse.

| Cluster | Decision | Evidence |
| --- | --- | --- |
| `CNetPlayerHandler::MAX_PLAYERS` / `EPlayerCount::NUM_PLAYERS` | merged | the class constant was initialised from `NUM_PLAYERS` and bounds the per-seat arrays; 32 uses take `NUM_PLAYERS` |
| `CHotSeatMan::MAX_PLAYERS` | pending, reuse decided | same eight seats; `remote.h` does not reach `game.h` |
| townmgr `EXIT/CANCEL/BUY_BUTTON_ID` (seven blocks) | pending, reuse of `DIALOG_RETURN_CLOSE/CANCEL/OK` decided | `m_dialogReturn = TTownScreenWindow::EXIT_BUTTON_ID` and `m_dialogReturn == TBuyBuildWindow::BUY_BUTTON_ID`: the button id is the reply. Three blocks are blocked by `townManager::main` and `buyBuild` (below 100); the other four wait for one batch |
| `EMapSize` / `EMapDimension` | pending, reuse decided | both case the map header's size field; `EMapSize`'s only uses are in the non-exact `TCampaignBrief::select` |
| `ECampaignStartOptionType` / editor `TScenarioOptionsType` | pending | one h3c field; the game's uses are in the non-exact `ScenarioStruct::read` |
| `ScholarAwards` / editor `TScholar::TRewardType` | retain | Dreamcast-proven game enum; the editor declares the same h3m field in its own spelling |
| `DIALOG_CLOSE_KEY`, `DIALOG_ACCEPT_KEY` (three windows) | pending, reuse of `EKeyCodes` decided | compared with `m_codeX` of `MESSAGE_KEY_DOWN`; the three sources do not reach `inputmgr.h` |
| per-window `NWIDGETS` | retain | Dreamcast-proven class constants; equal counts are each window's own |
| `ERmgSpellTraitFlags` / `ESpellTraitFlags` | retain the alias | `tools/homm3-rmg` imports the `ERmg*` enums |
| `EGameVersion`, `TCampaignVersion` | retain | recorded in enums-constants.md: different file fields |
| `ETileDirection` / `EMapDirection`, `EMagicTerrain` / `TMagicTerrain` | pending | leads written in the ledger; not decided |
