# Flagged levers

A lever is source that steers VC6 to an exact match without being a
recovered fact: an assignment inside an expression, a lifetime block, a
declaration order chosen for register allocation. While the project accepts
a lever only for a function it makes exactly 100%, each one carries a
`FLAGGED FOR CLEANUP` comment naming what it does and the date.

Measured by `homm3 debt` (row `flagged`): every `FLAGGED FOR CLEANUP`
comment except a pointer to another note ("the FLAGGED FOR CLEANUP note
there"). `homm3 debt --sites flagged` lists them. Owner: lane C2.

Closing a lever means recovering the natural source (the helper, type,
local lifetime or statement order the lever imitates) that keeps the
function exact, then deleting the comment. A lever that cannot yet be
replaced stays, with its comment; an exact function never drops below 100%
for a cleanup.

Dispositions are recorded here, one paragraph per lever, as they are worked.

## Inventory (lane C2, 2026-12-04)

46 comments, 45 levers (`include/mapcell.h:1637` points at `game.cpp`'s
note). Every owning function is exact in its image (measured; the
editors' 2026-12-03 levers are measured 100% and not yet banked). Checked
against lane M's native census (`build/mining-m/census.tsv`, Dreamcast and
Loki): no Dreamcast, Loki or Mac fact newer than each comment settles any
of them, so all stay, unchanged. Grouped by what each says cannot be
recovered:

- **Pre-review exact form restored** ("the exact form from before the
  October review cleanup", 2026-11-28; 16 sites): `RawStream.h`
  writeContainer; campaign editor `CampaignDoc.cpp` (three option
  writers), `EditCrossoverScenarioOptionDlg::OnInitDialog`,
  `ScenarioPropsStartingOptionsPage.cpp` 658/1277/1291; map editor
  `GameMap.cpp` `_TImpl` ctor, `Hero.cpp` secondary-skill writer,
  `HeroPropsGeneralPage` / `HeroPrototypePropsGeneralPage` /
  `MonsterPropsTreasurePage` `OnInitDialog`, `MapEditWnd::_drawMap`,
  `Monster::write`, `Town::write`. The cleaner form is in git history and
  measures below 100%; Loki h3maped exports no symbol for these bodies'
  helpers (no `writeValue`/count-local evidence), so nothing decides it.
- **Helper call written out or bypassed** (8): `advmgr.cpp:7766` and
  `swapmgr.cpp:834` expand `UpdateScreen()` (lane D's checklist tracks the
  pair); `Campaign.cpp:526` reads the traits table, not
  `getNumScenarios()`; `Campaign.cpp:917` sets the last retained bit
  directly; `GameMap.cpp:3116` expands `_assignUniqueLinkID`;
  `hero.cpp:5184` reads the owner row and human byte, not
  `getPlayer()`/`IsHuman()`; `town.cpp:1274` reads `generator_bonus`, not
  `get_generator_bonus()`; `townmgr.cpp:7033` omits Dreamcast's
  `del_Spr_from_Cache()` (console addition not proven).
- **Duplicated helper bodies** (2): `seerhut.cpp:599` (second
  `questTexts`), `town.cpp:957` (second `update_full_building_mask`).
- **Header inline placed in a .cpp** (1): `game.cpp:5007` `SetWagon`
  (Dreamcast owns it in MapCell.h; as a header inline RandomizeEvents
  expands it and no body is emitted).
- **Inline-budget sites** (5): `seerhut.cpp` 170/228/475 closing VERIFYs
  (also among the `HOMM3_RELEASE_VERIFY` uses), `singleselectionwindow.cpp:4247`
  accessor reads, `game.cpp:3034` braced write-guard returns.
- **Register/stack levers** (8): `volatile` in `command.cpp:622` and
  `game.cpp:1819` (the cleanliness board's two volatiles), the embedded
  assignment in `philai.cpp:2613`, `mainmenu.cpp:255`'s late reference,
  `resourcemanager.cpp:1811`'s unread `--remaining`, `rmg.cpp:9224`'s
  counted fit loop (the editor's /O1 schedule), the campaign editor's
  `MainFrame::OnCreate` structure view and
  `ScenarioPropsStartingOptionsPage.cpp:574` member alias (2026-12-03).
- **Spelling choices without native evidence** (5):
  `ScenarioPropsGeneralPage.cpp:194` (four measured setter spellings),
  `ScenarioPropsStartingOptionsPage.cpp:309` (`while (true)` scan),
  `TimedEvent.cpp:63` (direct flag stores versus Loki's setters),
  `GameMap.cpp:3668` and `GameMapHeader.cpp:157` (`writeValue<T>` recovered
  from h3ccmped, absent from Loki h3maped's symbols).
