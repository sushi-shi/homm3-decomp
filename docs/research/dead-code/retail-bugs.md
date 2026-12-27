<!-- Working notes behind ../dead-code.md. -->

# The `Retail bug:` comments: what a player would see

## All notes, 26 December 2026

Every note was read again with its function, the callers and whoever reads
the value: 592 notes in `src/`, `include/` and `vendor/`.

- 512 were right.
- 59 described a real mistake but got a detail wrong or claimed too much.
  Their text is corrected.
- 21 described nothing wrong. They are plain comments now, see below.
- 16 mistakes had no note. They have one now.

[retail-bugs.tsv](../../reference/retail-bugs.tsv) lists the 587 mistakes with
the reason for each verdict. A player can notice 392 of them, and only
someone making maps or campaigns 21. The other 174 stay hidden: they need
damaged files or unusual memory contents, or have no visible effect.

| Where | A player | A map maker | Hidden |
| --- | ---: | ---: | ---: |
| Game | 353 | 0 | 112 |
| Random map generator | 33 | 2 | 16 |
| Map and campaign editors | 2 | 16 | 3 |
| Pictures, fonts and archives | 4 | 3 | 43 |

This was reading, not playing. The table marks a verdict `medium` where the
code allows the mistake but its effect depends on the screen, a network game,
the contents of memory or a rare order of events.

Added on 27 December 2026: 22 mistakes of the map and campaign editors that
only a map maker sees. 19 were done in the original editors, not only read. The
other three are read from the code: a recovered map and the two about Cancel.

### Not mistakes after all

| Function | Why nothing goes wrong |
| --- | --- |
| `advManager::OnDeadHero` | The same pointer is stored twice. |
| `advManager::VWDrawGround` | The code is never reached, and maps are square. |
| `BinkManager::OpenBink`, `SmackManager::OpenSmacker` | They compare the address of an empty name. All empty names share one. |
| `CAdvancedOption::Draw` | `Setup` replaces the unset bonus before any row is drawn. |
| `CChatManager::SetMaxLines` | The only caller passes the number that is already stored. |
| `CDPlayLobby::CreateTCPIPConnection` | No caller passes a previous address, so ten slots are enough. |
| `LODFile::clear` | No archive is opened a second time. |
| `oldmain`, the campaign file name | The copy of the string shares the text of the campaign's own. |
| `ResourceManager::GetBitmapResourceSize` | Both callers look the file up first. |
| `searchArray::TestPossibleDirections`, Water Walk | A tile crossed by Water Walk is no place to stop, so a later test skips it. |
| `soundManager::MemorySample` | No sound uses the index the test asks for. |
| `THeroPrototypePropsSheet` | A failed `new` throws and never gets to the test. |
| `townManager::Main`, the building cheat | Nothing ever asks for a building this way. |
| `TPannerCtrl::_track` | The bitmaps are as wide as they are high. |
| `TViewArmyWindow::convertID2HelpID` | The speed value lies over its label and answers for it. |
| `type_AI_spellcaster::get_disease_value` | The resistance check is always switched off. |
| `type_random_map_generator::createSubterraneanGate` | The only caller skips water zones. |
| `type_random_map_generator::remove_object` | The object is always in the list. |
| `type_random_map_generator::write_header` | Only the three known map versions are asked for. |
| `value_of_horde` | Both horde buildings always have an effect. |

### Open questions

- With Angel Wings or Boots of Levitation the route planner drops flying and
  Water Walk where a route goes into the next day, although the artifacts
  still work then. It can switch them on again at the next stop. Whether the
  route shown is ever wrong was not worked out.
- `dxplay.cpp`: whether DirectPlay sets the password flag by itself.
- `ai_player.cpp`: whether leaving out Death Knights was meant.

---

# The first survey, 10 December 2026

Survey of the 81 `Retail bug` comments that stood in `src/` and `include/` at
86c344c3a. Points that the later reading disproved are marked. Each one marks a place where our source
reproduces, on purpose, behaviour that retail has and that is wrong. Several
comments describe one bug at two sites (save/load, two shadow cases, two
draw delegations, the RMG mark comment in `rmg.h` and `rmg.cpp`), so there
are about 70 distinct bugs.

For each I read the function and its callers and sorted it into one of three
groups: **gameplay-visible** (a player of the game could notice it),
**editor-visible** (the map or campaign editor), or **invisible** (a leak,
something that can't happen with shipped data, or harmless because maps are
square). VAs are HEROES3.EXE (Complete 4.0) unless marked h3maped. Where a
helper was inlined and has no retail body of its own, the VA given is the
caller that contains it.

Confidence levels:
- **high**: the code path and the trigger are both clear.
- **medium**: the code is clear, but the visible effect depends on data or
  memory I did not inspect.
- **low**: plausible, but not traced end to end.

No `Retail bug:` comment is about a known community bug that I could name for
certain, so none is labelled as one. RMG items also cite
`docs/reference/rmg-undefined-behavior.md`, which holds the oracle
reproductions.

---

## 1. Gameplay-visible

### 1.1 Selling backpack artifacts at a scrolled position pays the wrong price (exploitable)
- `TSellArtifactWindow::ComputeTradeRatios`, `src/Game/tradpost.cpp:2973`,
  VA 0x005ecdc0. Confidence: high.
- **Situation:** the Marketplace's "Sell artifacts" tab (Artifact Merchants).
  The hero has 6 or more backpack artifacts, so the left and right arrows are
  enabled. Scroll the backpack, pick one of its visible slots, then pick a
  resource.
- **What happens:** the price is computed from `get_backpack(slot)`, which
  ignores the scroll. The icon, the "trade X for Y" text and the removal of
  the artifact on sale all use `(scroll + slot) % count` (tradpost.cpp:2497,
  2559, 3736). The screen therefore shows artifact A, removes artifact A, and
  quotes and pays (`resources += g_priceRatio * units`, 3730) the price of the
  artifact at the unscrolled position.
- A player can sell a cheap trinket and be paid as if it were a relic.

### 1.2 Tavern rumour about the Grail ignores the Y coordinate
- `game::SetSpecialRumour`, `src/Game/game.cpp:9810`, VA 0x004cd170.
  Confidence: high.
- **Situation:** a map with a Grail. A tavern rumour of the "The Grail may be
  found in the %s regions of the world/underworld" kind (GENRLTXT 316/317).
- **What happens:** every test in the if-chain reads `ultimateX`, so only
  three answers are possible:
  - "northwestern" if the Grail is in the western third;
  - "southeastern" if it is in the eastern third;
  - "central" otherwise.
- The real north/south position is never used, so the rumour is wrong for
  most Grail locations. The seer-hut monster quest (`seerhut.cpp:897`) has
  the correct x/y nine-way chain.

### 1.3 "Defeat monster" victory text says "central" for top-middle and bottom-middle monsters
- `game::GetVictoryConditionText`, `src/Game/newgame.cpp:270`,
  VA 0x005139e0. Confidence: high.
- **Situation:** a scenario whose victory condition is "Defeat a specific
  monster". Open Scenario Information (`scenarioinfo.cpp:218`).
- **What happens:**
  - The text reads "Defeat the %s in the %s region of the world"
    (GENRLTXT 378/772).
  - The third test (`x < 0.33` → western) catches the whole west column.
  - The north and south arms repeat x-only tests, so they can never be
    reached.
  - A monster in the middle column is therefore always "central", even at
    the top or bottom edge of the map.

### 1.4 Canned tavern rumours: the first one is never told, and they repeat early
- `game::SetCannedRumour`, `src/Game/game.cpp:9699`, VA 0x004ccf20.
  Confidence: high.
- **Situation:** the weekly tavern rumour when it falls back to the canned
  list (`randtvrn.txt`, 256 rumours, rows 0..255).
- **What happens:**
  - The slot `x` that was picked is marked used, but the text shown is
    `cRandomTavernText[rumourIndex]`, the roll from 1 to the count.
  - Row 0 ("The Black Dragon may be stronger than a Titan, but not even a
    Titan could defeat an Archangel without help.") can never appear.
  - A roll of 256, possible on the first pass when all 256 are free, reads
    one entry past the 256-pointer table.
  - Because the "used" marks don't follow the text shown, rumours repeat
    before the list is used up.

### 1.5 Withdrawn: the Speed label in the creature info window
- The label maps to the help of the health row, but the speed value has the
  same rectangle and answers both the hover and the right click.

### 1.6 Enchanters choose their mass spell by looking only at the first stack
- `enchanterSpellHasTarget` (Mac-retained helper, inlined) inside
  `army::castEnchanterSpell`, `src/Game/army.cpp:4501`, VA 0x00447fe0.
  Confidence: high.
- **Situation:** an Enchanter stack takes its turn in combat. It picks one of
  Haste, Air Shield, Slow, Stone Skin, Bloodlust, Bless, Cure or Weakness by
  weighted lottery and casts it at expert level.
- **What happens:** the "is this spell useful on some stack" loop never
  advances its pointer. It tests the side's **first** stack n times.
  - Buffs judge only the first friendly stack; Slow and Weakness judge only
    the first enemy stack.
  - Example: Bloodlust is never chosen if the first friendly stack is a
    shooter.
  - Example: Cure is chosen only if the first stack is damaged.
  - Example: a spell the first stack already has is skipped even if every
    other stack lacks it.
  - If no spell suits the first stack, the Enchanters cast nothing that turn
    (`total == 0`, so `castEnchanterSpell` returns false).

### 1.7 Network game: Cover of Darkness uncovers instead of shrouding on the other machines
- `CAdvMgrNetMsgHandler::HandleNetMsg`, case `RS_RESET_VISIBILITY`,
  `src/Game/advmgr.cpp:380`, VA 0x00405e30. Confidence: high.
- **Situation:** a TCP/IP or DirectPlay game (not hot-seat). A player's hero
  visits a Cover of Darkness.
- **What happens:**
  - Locally, `DoEventCoverOfDarkness` calls `ResetVisibility`, which shrouds
    radius 20 for everyone outside the visitor's team.
  - The remote machines receive `CResetVisibilityMsg` and handle it with
    `SetVisibility`. That *reveals* the area to the visitor's team and leaves
    the opponents' map uncovered.
  - Result: on remote machines the Cover of Darkness hides nothing, and
    remote copies of the game disagree about the shroud. Dreamcast and Mac
    have the same handler.

### 1.8 Player handicaps are lost when a saved game is loaded
- `SGameSetupOptions::save` / `load`, `src/Game/game.cpp:2944` and `:2977`,
  VA 0x004be140 / 0x004be260. Confidence: high.
- **Situation:** start a game with a handicap ("Mild" or "Severe") on any
  player, save, then load.
- **What happens:**
  - `save` writes the `color` array twice and never writes `handicap`;
    `load` mirrors this.
  - After loading, `sSetup` is copied from a freshly constructed header,
    whose constructor sets every handicap to 0 (`game.h:651`).
  - `calculate_production` then stops cutting the handicapped player's
    non-gold mine income by 15% or 30% (`game.cpp:595`).
  - Scenario Information shows "None" for every handicap.
  - The starting-resource cut (×0.85 or ×0.7, game.cpp:3881) has already
    happened and stays.

### 1.9 A map with more than 127 signs and ocean bottles cannot be reloaded from a save
- `game::LoadSignPool` / `SaveSignPool`, `src/Game/game.cpp:622`,
  VA 0x004b9070. Confidence: medium-high.
- **Situation:** a map whose signs and ocean bottles total 128 or more. Every
  sign or bottle object pushes one entry (`mapcell.cpp:2426`). Save, then
  load.
- **What happens:**
  - The count is written and read as a signed `char`.
  - For 128..255 entries, `resize(char)` receives a negative value, which
    becomes a huge `size_t`. The allocation fails or crashes, so the load
    fails.
  - For 256 or more, the count wraps, and later sign reads index past the
    pool.
  - Playing the map fresh is fine, because the map loader doesn't use this
    path.

### 1.10 "Not enough disk space" at startup, or refused saves, on large disks
- `get_available_disk_space`, `src/Game/misc.cpp:963`, VA 0x0050c7a0.
  Confidence: high (arithmetic). How often it fires depends on the free-space
  value.
- **What happens:**
  - free clusters × bytes per sector × sectors per cluster is computed in 32
    bits, so the result is the free space modulo 4 GiB.
  - If that remainder is under 5 MiB, the main menu shows the low-disk
    message and quits the game (`mainmenu.cpp:177`, `dialogReturn = QUIT_ID`).
  - If it is under 1 MiB, every save is refused with "insufficient disk
    space" (`singleselectionwindow.cpp:534`, `SaveValid`).
  - On a modern disk this fires about once per 4 GiB of free-space change,
    seemingly at random.

### 1.11 Kingdom Overview: Page Down / End with fewer than four heroes or towns
- `TOverviewWindow` handler, `src/Game/overview.cpp:2882`, VA 0x00521960;
  the reads happen in `game::SetupDynamicStuff`, VA 0x0051bd50.
  Confidence: medium. The code is clear; what gets displayed depends on
  memory.
- **Situation:** Kingdom Overview with 1 to 3 heroes (or towns, on the towns
  tab). Press PgDn or End (scan codes 0x51 and 0x4f, which are also numpad
  3 and 1).
- **What happens:**
  - The top row is clamped to `count - 4` with no lower bound, so it becomes
    negative.
  - `SetupDynamicStuff` then builds rows from `g_overviewHeroesIds[-k]` or
    `player->towns[-k]`, which are entries before the list.
  - The result is garbage rows or wrong heroes/towns, or a crash.
  - The scroll bar path (`SetupNewOverviewType`, overview.cpp:915) clamps to
    0 correctly.

### 1.12 Computer players Teal and Pink never get the Expert/Impossible movement bonus
- `hero::GetMobility(bool)`, `src/Game/hero.cpp:5859`, VA 0x004e4990.
  Confidence: high for the code. The comment's "likely bug" judgement is
  kept: it could be intended.
- **Situation:** difficulty Expert or Impossible (`difficulty > 2`).
- **What happens:**
  - AI heroes get +75 movement points, plus +50 for the Explorer personality.
  - The owner test is `playerOwner < 6`, so the 7th and 8th colours (Teal,
    Pink) never get the bonus.

### 1.13 Random maps: the description lists the wrong town for each player
- `type_random_map_generator::writeMapHeader`, `src/Editor/rmg.cpp:11027`,
  VA 0x00549cb0 (also in the editor). Confidence: high.
- **Situation:** generate a random map with a fixed town chosen for some
  player, then read the map description ("Map created by the Random Map
  Generator. Template was ..., Red town choice is ...").
- **What happens:** the town name is `g_rmgTownNames[player]`, not the
  player's chosen town. Red is always described as Castle, Blue as Rampart,
  and so on. Also in `rmg-undefined-behavior.md` ("Map description").

### 1.14 Random map generator crashes
These are the generator's known crash classes. Each is a `Retail bug` site.
Confidence: high; reproduced by the project's RMG oracle.

- **River drawing to a target that was never reached.**
  - `routeRiverBedTowardExit`, `rmg.cpp:10600`, VA 0x00548df0.
  - It tests the river-target flag of the last tile it inspected, which may
    not have been reached. It then walks predecessors (-1,-1) and faults in
    `TRmgRiverMapAdapter::getLineType`.
  - The oracle's 100,000-request campaign hit this 137 times.
  - `createRiverToJoin` (`rmg.cpp:10363`) has the same unchecked test.
    Crashes there have not been reproduced.
- **Map description buffer.**
  - `writeMapHeader`, `rmg.cpp:10960`.
  - The description is built with `sprintf`/`strcat` into `char[500]`.
  - 8 human players, each with a fixed town choice, need 525 bytes, which
    overflows the stack buffer. The doc gives this as a calculated example;
    it was not executed.
- Related, but without a `Retail bug` comment: the monolith guard's
  `m_zones[-1]` (23 crashes in the same campaign), in the same doc.

### 1.15 AI behaviour quirks (visible only as AI decisions)
All are in AI evaluation code. A player sees them only as slightly odd AI
choices. Confidence: high for the code, low for how noticeable they are.

- **Mass damage spells overrated in battle prediction.**
  - `type_AI_combat_data::cast_mass_damage_spell`, `ai_combat.cpp:624`
    (inlined in `cast_spell`, VA 0x004253e0 region).
  - In the AI's battle predictor, `value` is never reset per creature. Each
    simulated stack takes its own damage plus everything already applied to
    earlier stacks.
  - The AI therefore overrates enemy and own mass-damage spells (Fireball
    class, Chain Lightning, Armageddon, ...) when deciding whether to fight.
- **Fire Wall and moat danger mispriced.**
  - `combatManager::mark_firewalls` and `markMoat`, `ai.cpp:1651`,
    VA 0x004214f0 and 0x00421590.
  - The AI's estimate of Fire Wall and moat danger passes `lowest_attack` as
    both the attack and the defence floor.
- **AI teleport attacks on two-hex enemies.**
  - `searchArray::mark_teleport`, `findpath.cpp:972`, VA 0x004b2ff0.
  - Used when the AI plans a teleport attack (`choose_melee_target(teleport)`).
  - A two-hex enemy's front hex is marked twice and its rear hex never, so
    the AI considers only the front hex.
- **No gold reserve for single-stack towns.**
  - `ai_player.cpp:908`, VA 0x00429ad0.
  - The "reserve gold for the two most valuable stacks" loop uses
    `size() - 2` on an unsigned. A town with exactly one creature stack
    available wraps it, so the AI reserves nothing for that town.
- **Shooter-splitting limit truncated.**
  - `split_armies`, `ai_player.cpp:2766`, VA 0x0042d8e0 region.
  - The limit (5 × strongest enemy stack value) passes through `short`. With
    very strong enemies it wraps, possibly negative, and the AI splits its
    shooters wrongly.
- **Friendly-hero distance wraps.**
  - `ai_player.cpp:3573`, VA 0x0042f570.
  - Adjusting a friendly hero's remaining distance tests in reverse. A target
    beyond this turn's movement adds 0, and a nearer target wraps to a huge
    unsigned value.
  - Effect: the AI's choice of which hero claims an object.
- **Hero hiring reads an uninitialised value.**
  - `ai_player.cpp:4356`.
  - With the second tavern slot empty, `secondValue` is read uninitialised.
    A stale large value makes the AI skip hiring the first hero.
- **One-use object table built wrong.**
  - `type_AI_initializer`, `ai_player.cpp:5865`; table at 0x00660540.
  - The table is meant to mark one-use object types (artifact, Pandora's
    Box, treasure chest, campfire, scroll, ...) so a hero leaves them to a
    closer friendly hero. It marks indices 0..36 instead of the listed types.
  - Types such as 79 (resource), 93 (scroll) and 101 (treasure chest) are not
    treated as one-use. Types 0..36 that aren't one-use are.
- **Seer hut luck reward priced as resources.**
  - `TSeerReward::getValue`, `seerhut.cpp:2144`, VA 0x00573a70.
  - A luck reward falls through into the resource case and is priced by
    reinterpreting its union. Affects only how much the AI wants a seer hut
    with a luck reward.

### 1.16 Smaller visible ones
- **Random map computer teams clamped to the human count.**
  - `singleselectionwindow.cpp:5420`, VA 0x005860e0. Confidence: medium.
  - In the random map setup, if the requested computer teams exceed the
    computer players (e.g. computers "random" rolled 1, teams set to 3), the
    team count is clamped to the *human* player count.
  - The generator gets a team count above or below the computer count. What
    it then does with that was not traced.
- **Network chat after an abort message.**
  - `CNetMsgHandler::CheckHandleNet`, `remote.cpp:2715`, VA 0x00557860.
    Confidence: low.
  - The pending-abort path writes `*msgReceived` without the null check.
    `heroWindowManager::DoQuickView` (`winmgr.cpp:448`) passes NULL while in
    a popup.
  - If an abort message (a player won or lost) is pending when a right-click
    quick view opens in a network game, the game crashes.
- **TCP/IP IP-address display.**
  - `GetIPAddress`, `multiplayerwindow.cpp:1481`; caller `OnTCP`,
    VA 0x005113f0. Confidence: medium.
  - If UDP port 2000 can't be bound (e.g. another copy of the game on the
    machine), the "your IP address" line is silently missing. The socket and
    WinSock session leak.
  - If `gethostbyname` fails, it dereferences NULL and crashes on entering
    TCP/IP.
- **No sound at startup.**
  - `soundmgr.cpp:231`, VA 0x005997d0 region. Confidence: low.
  - Corrected: the game always asks for 16 bits. If every 16-bit rate fails,
    8 bits are never tried and there is no sound. Nothing loops.
  - Hardware-specific.

---

## 2. Editor-visible (map editor h3maped, campaign editor h3ccmped)

- **Quarter-zoom flags drawn too wide.**
  - `CSpriteFrame::DrawAdvObjWithFlagScaled25`, `cspriteframe.cpp:3751`
    (DC 0x078774; used only by the editor's 1/4 zoom table, `Tile.cpp:227`).
    Confidence: medium.
  - At 1/4 zoom in the map editor, the player-colour flag pixels on owned
    objects (towns, mines, dwellings, heroes) step by 2 where every other
    quarter-size loop steps by 4, so the flag colour is drawn too wide.
- **Quarter-zoom shadows smeared.**
  - `DrawAdvObjShadowScaled25`, `cspriteframe.cpp:3871` and `:3889`
    (DC 0x07897c; h3maped 0xe2990 in config). Confidence: medium.
  - A partial 75% or 50% shadow run doesn't advance the output pointer. At
    1/4 zoom, shadows are shifted or smeared by a pixel at run ends.
- **Withdrawn: panner scrolls east at the wrong rate.** The bitmaps are
  28 by 28, so width and height are the same.
  - `TPannerCtrl::_track`, `PannerCtrl.cpp:161`, h3maped VA 0x00493d50.
    Confidence: medium.
  - In the panner's horizontal-only mode, dragging past the east edge
    subtracts the control's height instead of its width, so eastward
    auto-scroll runs at the wrong rate. The two-way case is correct.
- **Blank-text checks with accented or Cyrillic characters.**
  - The editor's "is this text blank" checks pass `char` straight to
    `isspace`, so bytes 0x80..0xFF become negative indices into the CRT
    classification table. With the data in front of it, 0xea for example
    counts as white space. 0xff reads the first entry and is right.
  - Places: map validation "map has no name/description"
    (`MapValidation.cpp:64`, in the 0x0047c767 body), and text import for
    rumours (`Rumor.cpp:55`, 0x004b495c), towns (`Town.cpp:318`), timed
    events (`TimedEvent.cpp:111`) and heroes (`Hero.cpp:658`), plus
    `_isspace` in the hero prototype general page
    (`HeroPrototypePropsGeneralPage.cpp:93`, 0x00455d02).
  - Possible effects: a name written only in accented or Cyrillic letters is
    flagged as blank and the import is refused, or the opposite. This is a
    localized-editor issue.

The RMG items in section 1 also exist in the editor's copy of the generator.

---

## 3. Invisible, latent, or harmless with shipped data

These need data the game never produces, a hand-edited file, or are
harmless because maps are square.

**Square-map axis mix-ups (maps are always square):**
- `advManager::InMapArea` (advmgr.cpp:915, 0x00407ac0): the right edge uses
  `m_y`; it holds because the widget is at (8,8).
- Border tile drawing (advmgr.cpp:5404).
- `advManager::ValidMove` (cursor.cpp:809, 0x00481be0).
- `setup_shipyards` (game.cpp:2467, 0x004bcb30).
- Grail placement (game.cpp:4247, 0x004c0870).
- The monthly monster-spawn loop (game.cpp:7731).

**Unreachable with game data:**
- `combatManager::ShowSpellMessage` default arm (spells.cpp:4717,
  0x005a8950): the artifact caster arm indexes artifacts by spell id. Only
  the five auto-cast spells reach it.
- `initialize_creature_bank_traits` row guard (creature_bank.cpp:90,
  0x0047ab30): checks 13 rows but reads 46. The shipped `crbanks.txt` has
  them all.
- `get_new_hero` (game.cpp:7372): returns 156 instead of -1 when no hero of
  the class is free. Only the tutorial's first weeks call it.
- `font::LineWidth` (font.cpp:412, 0x004b5920): would loop forever on a
  newline. Every caller passes single-line text.
- `font::DrawBoundedString` (font.cpp:222, 0x004b5490): reads the bearing
  table through a signed char for bytes 0x80 and up. This can shift the
  first or last glyph of a line in localized text. It may be visible in
  non-English builds; with English text it is invisible.
- Combat mouse-hex shading (drawing.cpp:763, 0x00493ea0): reads one byte past
  its table only with more than 19 shaded hexes.
- MP3 resume-position table (soundmgr.cpp:959, `SaveMP3Position` inside
  `ThreadStopMP3`, 0x0059b080): has no bound. A 51st distinct interrupted
  track overruns it. A session rarely touches that many tracks.

**RMG with shipped templates:**
- Template row length checks (rmg.cpp:4260 0x00537ff0, 4320 0x00538480).
- The second zone's blank test reads the first zone's column (rmg.cpp:4092).
- Empty monster list `size() - 1` (rmg.cpp:3405).
- Empty road list (rmg.cpp:10270, 0x00548290).
- Withdrawn: unknown map version falls off the end (rmg.h:2162). Only the
  three known versions are passed.
- `createGuard` rank reaching -1 (rmg.cpp:7046, 0x00540b20). Needs a
  creature without a monster prototype; the 100k-request oracle campaign
  never hit it.

**RMG behaviour changes not tied to one visible symptom:**
- `scoreObjectPlacement` (rmg.cpp:3697 + rmg.h:105, 0x00536bc0) overwrites
  blocked cells' marks. The placement rules' "blocked" scores are never
  applied and overlap priorities apply only under passable cells. This shapes
  how decorative obstacles cluster.
- `tryPlaceMine` (rmg.cpp:9134, 0x00545990) uses the last scanned
  prototype's entrance and width.
- `createSubterraneanGate` (rmg.cpp:7621, 0x00542080) tests the source
  zone's water twice and never the destination's. Withdrawn: the only
  caller skips water zones.

**Reachable only from an RoE-format random map:** in Complete this happens
only in a network game with an RoE-version peer (`getCommonGameContext`).
- `readRmgTemplateZones` (rmg.cpp:4409, 0x00538480) clears index 8 =
  Fortress instead of Conflux, so Fortress guards are banned. Conflux
  creatures are removed anyway by the version filter.
- `createGuard` (rmg.h:86, 0x00540b20) never evaluates creature 117 (Diamond
  Golem) but leaves it selectable. Rank 0 picks a Diamond Golem guard
  regardless of zone or value, and the lowest-id eligible creature can never
  be chosen.

**Memory and handle leaks, double frees:**
- `TCampaignWindow::~TCampaignWindow` (campaignwindow.cpp:271, 0x0045f210):
  14 campaign-preview Bink handles never closed.
- `get_campaign_name` (campaignbrief.cpp:1300, 0x0045bc10): leaks a header
  per call.
- Overview row-3 backpack arrows (overview.cpp:245, 0x0051bd50): never
  removed or deleted. Stale arrow widgets may linger in the window.
- `CChatManager::SetMaxLines` (remote.cpp:1014, 0x005540d0): new size never
  stored. Withdrawn: the only caller passes the size already stored.
- `LODFile::clear` (lodfile.cpp:9, 0x004fa590): double delete on reopen.
  Withdrawn: no archive is reopened.
- `CSprite::CSprite` (csprite.cpp:30, 0x0047b920): frees an uninitialised
  pointer for a zero-sequence type.
- `CDiffMaker::CountSameBytes` (diff.cpp:96): one-byte overread.
- Map editor `TProductVersion` (MapEditor.cpp:74, 0x0045c08d): `delete` vs
  `delete[]`.
- Campaign editor `TFileContent` (CampaignDoc.cpp:57): `delete` vs
  `delete[]`.
- `THeroPrototypePropsSheet` (HeroPrototypePropsSheet.cpp:53): tests the
  wrong page after an allocation. Withdrawn: a failed `new` throws.

**Overruns needing out-of-range input:**
- Registry network name read with 31 bytes into `char[21]` (misc.cpp:498).
  Needs a hand-edited registry.
- Lobby name terminator at `cNetName[21]` (remote.cpp:1973): writes one byte
  past the field, into a variable that nothing reads.

**Sprite loader and decoders (never triggered by shipped DEFs):**
- Compact-header arm passes an unread encoding (resourcemanager.cpp:1910).
  Every shipped sprite type takes the cropped arm.
- General-RLE delegation passes `sw` as the source x:
  `CSpriteFrame::DrawAdvObjImpl` (cspriteframe.cpp:1384, 0x0047d0a0) and
  `DrawTile` (:1938, 0x0047dd40). It matters only for a clipped draw of a
  general-RLE frame through these entry points.
