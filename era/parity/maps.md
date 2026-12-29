# ERA map support and compatibility

The addresses below refer to `h3era.exe` or to the named plugin. The WoG source
references use `review-2026-12-20/wog-ref` and `wog-erm.cpp`. The ERA source
references use `Erm.pas`. Historical engine line numbers refer to `bdac28c68`.
Section F lists the checks in the native integration runner.

## A. Maps of 180, 216 and 252 squares

### What the original changes (WoG/EraPlugins/XXL.era, all hooks read)

| address | what |
|---|---|
| 0x4130DF | small map, a cell's pixel. Only if both sides are above 144: x = left + col * radar width / MAP_WIDTH, y the same, rounded down, one pixel; of several cells on one pixel the last one stays |
| 0x41336E | frame around the visible part: `radar.def` with 29 frames, frame = MAP_HEIGHT / 36, +7 / +14 / +21 for the three scales of the view of the world (16.0, 11.84, 7.68). Above 144 its place is multiplied by radar width / MAP_HEIGHT |
| 0x40A0AD | click on the small map: above 144 the divisor is radar width / MAP_HEIGHT as float, one step (nextafterf) smaller if the product passes the width |
| 0x5FCCA4 | the same click in the view of the world |
| 0x784539 | WoG's line of points of a path, 0x90 to 0xFC points, buffer 0x2933560 moved (17 places) |
| 0x706DDB, 0x70727E, 0x7074FA, 0x7083C0, 0x779E42, 0x77A1FD, 0x77A41E, 0x77A66A, 0x77A832, 0x77B250 | WoG's own search for a path (computer players, wandering monsters) rewritten for 252 squares, paths up to 999 steps |

The two click hooks do nothing when HD_WOG.dll is loaded. Nothing else in the engine is patched: every other
array is allocated by the size of the map.

The sizes in the scenario window are not from this plugin but from RMG_CustomizeObjectProperties.era: buttons
3000 to 3005, `SCHGBUT/SCXHBUT/SCGTBUT.def`, `RanSizHG/RanSizXH/RanSizGT.def`, a map is shown if
size <= filter and size > filter - 36, the last button also shows larger ones; texts `XXL.rmcHint.%d` and
`XXL.mapSizeColumn.%d` in `Mods/WoG/lang/XXL.json`.

### Engine changes

| Source | Behavior with ERA enabled |
|---|---|
| `advmgr.cpp` | `UpdateRadar` places tiles with `Era::radarPixel` and scales the frame with `Era::radarScale`. |
| `advmgr.cpp` and `viewwrld.cpp` | Both click handlers use `Era::radarDivisor` for maps above 144. |
| `singleselectionwindow.cpp` | The scenario list and size filters use `sizeLetters`, `sizeFrame` and `sizeShown`. |
| `scenarioinfo.cpp` and `campaignbrief.cpp` | The scenario and campaign windows use the matching size icon. |
| `kb.cpp` and `adventuremapwindow.cpp` | The typed reveal and hide cheats and the debug menu's Reveal command share `Era::cheatVisibility` on both layers. |

`game bug fixes extended.dll` writes 360 at 0x4026FA and 0x402751. Then
`RMG_CustomizeObjectProperties.era` intercepts the calls at 0x402704, 0x40275B
and 0x4F4B61. It uses the centre of the map and its longer side as the radius
(0x100171C0 and 0x10017220). The earlier radius from (0,0) covered the same cells
on all square maps through 252. The typed commands record the changed tiles for
replay, while the menu's Reveal passes the remote flag and skips that record.
`Maps::checkCheatVisibility` covers both layers of a 252-square map and a 71 by
251 visibility array.

`type_point` uses signed ten-bit coordinates. The largest positive value is
511. Hero, town, boat and object positions use bytes with 255 reserved for a
missing coordinate. All fit the 252-square map. Path and visibility arrays
grow with the map. The save header supplies the side and layer count, so
larger maps keep the same format as smaller maps. CPU turn times on a
252-square map with two layers have yet to be measured.

The generator in `src/Editor/rmg.cpp` chooses a template by dividing the
total number of tiles by 1296. A 252-square map with two layers scores 98.
Six of the 64 templates in WoG's `rmg.txt` cover that size. The original
game's templates stop at 32. See section G for generation rules.

Original bug, kept: in the view of the world, a drag past the right or lower edge of the small map gives a square
above 511 on maps of 216 and 252. The 10 bits of a coordinate cannot hold it, and the view jumps to the left or upper
edge.

### Size handling in the scenario window

- A map of 180, 216 or 252 squares loads, plays and is saved. `MAP_DIMENSION_HUGE`, `MAP_DIMENSION_EXTRA_HUGE` and
  `MAP_DIMENSION_GIANT` (mapformat.h) are its sizes. Scenario selection can list other
  sizes. Loading requires a positive side and a signed ten-bit map cursor can reach at most
  511 at the end of a row. Object coordinates still occupy one byte.
- era_maps.h: `sizeLetters(size)` gives "H", "XH" or "G" for the list of maps, NULL for a size of the game;
  `sizeFrame(size)` gives the picture of `scnrmpsz.def`, whichever of the two files is open (the last frame represents all sizes).
- `ScnrMpSz.def` of `era_InterfaceAssets.pac` and the other pictures of the window (`RanNum*`, `RanRand`, `RanSiz*`,
  `RanUndr`, `SCSelBck`, `SCSMBUT` to `SCXLBUT`).
- The generator (rmg.cpp) needs no change for the sizes themselves, only WoG's rmg.txt (part G): it takes a template
  by width * height * levels / 1296, and the game's own table ends at 32.
- The buttons of the window for these sizes are in part G.

## B. Extended Object Limits.era

| limit | game | plugin | port now |
|---|---|---|---|
| boats | 64, the number a byte (+0x19) | 65535 (0x4BAE30, 0x4BAEA7, 0x4BAF82, 0x4BB07D, 0x4D7840) | `Era::boatLimit()`; `boat::id` has two bytes |
| events and Pandora's Boxes | 400 together (0x50038F, 0x5010B9), 10 bits | 65535 (0x500392, 0x5010BA). The number has 16 bits: the low ten in bits 0 to 9, the upper six in bits 20 to 25 of the square (0x10002AD0, 0x4A0890) | `Era::boxLimit()`; `get_index()` and `set_index()` of the two bit fields |
| signs | a saved game counts them with a signed byte | 65535 (0x4B8D70, 0x4B8DDD, 0x4B8F30) | `Era::readCount`, `Era::writeCount` |
| mines, garrisons | a saved game counts them with a byte | 65535 (0x4B9000 to 0x4B9580) | the same |
| seer huts | 48 names; hut 49 divides by zero | the names begin again after each 48 (0x574D5C, 0x574DF2), with a mistake by one hut; the count is read unsigned (0x4FE4B3) | seerhut.cpp read_definition |
| obelisks | 48; the others keep what stood in the square | the count stays 48, the others use the entries from the first on (0x4C1E32) | game.cpp RandomizeEvents |
| dwellings | 32767 | 65535 (0x4BCE6F, 0x4BE374) | unsigned two-byte counts in `save_object_vector` and `load_object_vector` |
| towns | 48 | not changed | not changed |

Map cells point to the drawing list with a two-byte index. A template's map ID has the
same representation. Only 65535 is absent. A cell in a large map can still find the trigger
of object 32768 through 65534. Events and boats do not enter the drawing list.

A replay records a boat by number and looks it up again at each embark, landing and undo.
Building more boats can move the boat vector during a turn. The number in the file
takes one byte through version 42 and four bytes in version 43.

An event that a script places (WoG's AddStrObject, common.cpp 3192) is refused from the 1025th on, in both.

**Two-way monoliths** (RMG_CustomizeObjectProperties.era 0x10024920 to 0x10026FA0). WoG's editor offers the kinds
45/8 to 15, and WoG's random maps use them. The game has eight pools; a monolith of a further kind went into those of
the one-way exits behind them, in the original without this plugin and in the port. The plugin gives each kind from 8
on a pool of its own (0x4C1413, 0x4CDAC3, 0x56B151). The game now uses `game::addLith` for insertion and `game::get_liths` for lookup.

- Version 43 has these pools behind those of the game (`Era::saveLiths`), as the plugin has a section
  "TwoWayMonoliths" with the kinds, the counts and the squares.
- An older saved game has the monoliths among the one-way exits. `Era::findLiths` looks for them on the map and takes
  them out of those pools (the plugin: 0x10025C60, also under a hero). A map needs nothing: it only has the objects.
- The plugin does the same when its section is damaged. The port refuses such a file, because the pools stand in the
  middle of it.

A saved game uses version 43 if scripts are running or any of the sign, mine,
garrison or boat counts exceeds 255. The script selection follows the header in
`era_choice.h`. The four counts and the number of a boat in a replay occupy four
bytes. Other games keep version 42. A long message retains its two-byte length.
The ERA reader and writer use both bytes for event texts above 32767 characters.

The loader checks the coordinates and layer of each destination, including
whirlpools and underground gates. Gate indices must name another entry or -1.
The original ERA plugin keeps a private `EOLERA` section in its saves.
The port does not import those saves or support network games with mods.

## C. Maps of the WoG editor (version 51)

### Format

WoG maps use the Shadow of Death layout. WoG changes five version tests
from `== 28` to `>= 28` (0x4C415E, 0x513791, 0x5836DF, 0x585BD7, 0x58C168)
and reads 19 equipment slots for each hero (0x502BA3). There are no extra
records at the end of the file. The patch `no hota maps.bin` excludes
version 32.

A protected map begins with a marker of at least 0x34 (`LoadProtected` in
`_B1.cpp`, 0x4C4141). Take the high and low nibbles of the marker's first
byte. The filler length is `16 * low + high + min(low, high) - 1`.
The final three bytes of filler must be zero. The reader then treats the
map as version 51. A short or invalid filler prevents the map from opening.

ERA writes random maps with version 51 at 0x54A1D4. They use the same record
layout as maps from the WoG editor. The header reader accepts these maps with
an ERA profile and keeps the version marker. The selector uses the fourth
`ScSelC.def` frame when available for such maps.

The load screen uses the saved map's version too. WoG's writes of 51 at
0x749EDA and 0x749EF1 do not apply to every save. The original saves in
`map-clicks-wog` and `player-load` have 14 and 28 respectively at byte 48
of the decompressed header. In the latter, both the automatic and player
saves have the Shadow of Death icon. `CheckFileTypeN` at 0x5849C7 checks
for 28 before choosing the WoG frame. Campaigns apply their own override.

The release lacks the `AZVid*` files for the two optional films in `_B1.cpp`
4595–4625. Nagash and Jeddite keep their usual specialties on WoG maps
(see finding 15). ERA also bypasses the old WoG loaders for adjacent
`<map>.erm` and `<map>.cmd` files at 0x72CA8A and 0x771CA8
(`Erm.pas` 9341–9345). A map's active resource folder is described below.

### Objects on such maps

The map brings its own templates. The port knows 63/1 to 74, 16/11 to 20, 17/80 to 100, 101/1 to 10, 79/7, 33/2
and 3, artifacts from 141 and creatures from 150 (era_landmarks.cpp readLandmarks). The gods' banks with
Emissaries are D. 207/1 is a tree (`zzzz.def`, a strip of six squares): it shows one square at a time, burns down near a town
in ruins and grows again (era_forest.cpp). No map or template of the release has it.

When WoGification places a Mirror of the Home-Way (63/66), WoG's zobjcts.txt
blocks its entrance and the two squares above it. WoG Fix Lite replaces that row
in Data/objects/wogfixlite_objects.txt. Its Mirror blocks the entrance and just
the square to its left. On A Viking We Shall Go Allied, the first shape fits
at (140, 99, 0) in the core preset. The release preset uses the second shape.
Random generation has its own table, zaobjts.txt.

A Mithril pile (79/7) placed by the author keeps its guards and message unless
option 170 replaces the pile. The scripted replacements use a fresh object.
When Mithril is disabled, WoG rolls from 1 to 5 at pickup and changes ore (2)
to sulfur (3). The computer uses WoG's Mithril valuation before this roll.
The native `maps` and `warehouses` groups read the same guarded twelve-bar pile
with Mithril disabled and enabled.

A hand-placed artifact and a Seer's artifact quest can refer to WoG equipment above 143.
These items have no slot in the 144-entry random artifact masks. The game preserves the
item ID and treasure message while reserving only IDs present in those masks. The same
limit applies when the victory condition requests an item. WoG hero overrides and placed
heroes both use nineteen equipment slots and a two-byte backpack count. A placed hero
can replace a longer backpack from the scenario with up to 64 items. Restoration of
Erathia stores each artifact in a byte. Later versions use two bytes per ID.

### Entrances under heroes

The script instruction `UN:U` visits entrances by layer, row and column. A visiting hero
covers the object but leaves its entrance in the search. Option 755 gives each mine a
reserve in that order. Abandoned mines count because their object type is still 53.
Lighthouses share the mine pool but have type 42 and consume no draw.

On `All for One.h3m`, the recorded `map-clicks-era` start has 33 such draws,
including one abandoned mine. The first sawmill at (70, 2), laboratory at (63, 22)
and gold mine at (33, 30) have 55, 41 and 41 production days. The three popups show
110 wood, 41 mercury and 41,000 gold. The original names the reserve by coordinates
in `opt755_x_y_z`. The comparison reads those variables directly, checks the
coordinates against the save and compares the stock after each case.

Neutral Town (option 67) starts another search for each source subtype in script
order. A dwelling converted in an earlier pass can move its entrance into the area
of a later pass. The script draws for it before checking the conversion marks at
the entrance and its two neighbors.

### Maps with their own scripts

ERA loads timed events whose messages begin with `ZVSE` in day order
(`Erm.pas` 3028–3130, 6199–6257). It can also read scripts from
`Maps\Resources\<map>\Data\s\*.erm`. The file `load only these scripts.txt`
in the same directory restricts the choice of scripts.

The port warns the player before starting a map with its own scripts. A player
can return to the scenario list or continue with the normal rules. Quests,
dialogs, prices and victory conditions implemented only in third-party ERM
will be absent. A map that depends on these scripts may be impossible to win.

Numbers for the maps that come with ERA 2.306:

- single maps (.h3m): **0**
- campaigns (.h3c): 8 (Heroes Chronicles 1 to 8) with 58 scenarios, all version 28, sizes 36, 72 and 108
- scenarios with `ZVSE` inside the map: **0**
- 58 scripts with seven distinct contents set option 5 and Tarnum's portrait on hero 6, 102, 112, 147, 148 or 151.
  The port uses `era/scripts/chronicles.luau` and the six portrait pairs from `campaigns_data.pac`.

The seven `.h3c` entries of `campaigns_data.pac` are byte-for-byte copies of campaigns in
`H3ab_bmp.lod`. They are the six Armageddon's Blade campaigns and `Neutral.h3c` (Spoils of War).
The native group opens all seven from the PAC without mounting the stock archive. The selected
archive supplies both the data and its length. The six corresponding campaign preview stills
in the PAC and the six `C1*.bik` clips in `wog.vid` also match the copies in `H3ab_bmp.lod` and
`H3ab_ahd.vid` respectively. The four `Camp*.txt` tables in `hmm35wog.pac` match `H3bitmap.lod`
byte for byte.

The executable also requests seven separate files for Shadow of Death. At 0x66CB10 its campaign
table names `Zc3.h3c`, `Zc4.h3c`, `Zc1.h3c`, `Zc2.h3c`, `Zc5.h3c`, `Zc6.h3c` and `Zc7.h3c`.
The release ships none of them. `Mods/WoG/Data/Redirections/Missing/era.json` directs each missing
name to the corresponding Complete campaign. The port keeps the requested name for campaign saves
and applies that fallback only after checking both loose files and archives. The native test moves a
five-region chapter through all seven fallback names and supplies an eight-region replacement for
`Zc3.h3c` to distinguish a real replacement, a fallback and an unmodded game. Removing that
replacement after selection leaves eight saved regions. The port stops before using the five-region
fallback for a restart or transfer.

The first region of `Neutral.h3c` and `Neutral1.h3c` in Spoils of War offers Blue (player 1)
a choice of heroes 117, 123 or a random hero. Until the player chooses, the briefing requests
ally flags with choice −1. The modded preview uses the first entry, just as a crossover list
does, avoiding a read before the array. A restart needs a real choice if that region offers one.
The native group checks the difference on the PAC copy, including the final region with only
two hero pools. It also checks each Chronicle's restart choice, including regions without bonuses.

The custom campaign list and saved games resolve each filename in the game's `Maps` folder first, then in
`Mods/WoG/Maps` under the game and the resource installation. The native `chronicles` group opens all 58 maps
with the resources installed. It exercises the crossover bug at 0x486424 with the actual Conquest of the Underworld
flags. Its second scenario admits Dracoliches via artifact bit 36 and the third also admits Hell Steeds via bit 35.
The port reads those flags explicitly so no creature index runs past the campaign's 145-bit list.

In the custom campaign chooser and scenario briefing, era.dll 0x4A36C0 intercepts the call at 0x5BA547 and subtracts
16 pixels from a line widget's width when the scroller's slider pointer at +0x54 is nonzero.
The pointer is first assigned later at 0x5BA63C. The port reserves that space in both windows
without reading uninitialized storage. The replay in `pictures/campaigns-released.txt` checks the
first two lines of Warlords of the Wasteland and the clipped line endings in the HC1 briefing.

The three artifact patches in the 2.306 executable use bytes at 0x78BCF0, 0x78BCF4 and 0x78BCF8.
For selective transfer the backpack branch at 0x486672 goes to 0x48668D, adding the WoG item directly.
The equipment branch at 0x4865CE skips to the next slot at 0x48662C. The separate pool branch at
0x4875F5 ends at 0x48767C and skips that item too. The native group compares a mixed inventory
with the mod disabled and enabled. Each chapter assigns a different player to Tarnum. In chapter
order these are players 5, 0, 1, 3, 7, 2, 4 and 6. The test checks the starting position against
the embedded map, runs the victory and transfer logic with that player and restores the first win
from a save in each chapter. Each of the 50 subsequent maps reserves Tarnum by ID. The third map
of Clash of the Dragons also names hero 18. The test checks those exact lists. It places a single
named placeholder on the test surface for each of the 50 transfers. The game places Tarnum at
the trigger, gives him to the local player, reuses pool zero and restores his credit. The test
tracks his Scholar balance, Commander experience and gear, and the Master and Grandmaster
skill flags of `advanced classes skills.erm` lines 38880–38938. Class and spell training fields
reset. Only the last map of The Sword of Frost has no starting bonus. On restart, the test
restores the signed choice of -1, checks the latest win in that pool is map seven and applies
the empty list with Tarnum's credits intact. The test calls the game's victory logic directly.
It does not simulate battles.

A campaign uses each reserved ID as an index in a 156-slot array when scoring the previous map.
The modded reader rejects an invalid ID in the header. The native test changes just the second
Warlords map's named reservation at byte 447 from hero 102 to the first invalid index.

Before version 28 the fixed campaign record has 32 score slots, but its pool conversion table
covers only seven campaigns with up to four regions each. The native test checks the fixed
record length and both index limits. For a current save, it writes a copy of the first HC1
victory with one damaged field at a time. A modded game rejects an invalid campaign number,
last pool, score-to-pool index, returning hero ID or portrait before applying that header. If
a replacement map offers a choice from a pool yet to be filled, its briefing shows the
default portrait without a tooltip.

A modded game checks the header of each loose campaign before listing it. In the native
`chronicles` group, a private copy loses the last byte of a map, advertises an unsupported
version, names an invalid region and carries a truncated title in separate checks. Reading a
title stops at the end of the compressed header even if the buffer already contains the next
member. Removing the damaged file restores the installed chapter on reopening.

A modded game refuses a failed scenario start before the rules or AI can use a partial world.
The native `chronicles` group starts HC1 after an invalid edit to the private profile, then restores
the profile and starts the scripts again. The `profiles` group opens a truncated map with valid rules.
Both errors unwind to the chooser or menu. The launcher's initial check for a runtime and script pack
of the same build still runs before the menus.

So nothing that ERA ships needs ERM; only maps from the internet do, and how many of those have scripts cannot be
said from here.

The selector also displays a warning in the description of a WoG map.
A campaign with a script event writes a warning to the log.
`Era::ownScripts` in era_maps.cpp checks local ERM files and a fixed script list in the map's
resource folder. Its preview skips the header and streams the body, looking for a complete
length-prefixed message longer than four bytes beginning with uppercase `ZVSE` and enough
room for the event fields. The preview can mistake another body string with that prefix
for an event. Players can still proceed. Third-party ERM scripts are not executed.

## D. Emissaries (creatures 160 to 163)

`era_emissary.cpp` implements the rules in `Monsters.cpp` 997–1310, 1455–1640,
1992–2055, 2199–2230 and 3043–3118.

- They come from the banks 16/13 to 16/16 (War, Peace, Mana, Lore). On random maps these are switched off
  ("enabled": false, density 50, value 15000), but the window of the random maps can switch them on, so this is
  not only for maps of the editor.
- Visit (Enter2Bank): already emptied: row 48. Otherwise the message row 46 with the picture; then a hero who has an
  Emissary already gets row 45 with both pictures and no fight.
- After the fight, if the hero has one: +1 to the primary skill (160 attack, 161 defence, 162 power, 163 knowledge),
  window row 47.
- Each Monday (day % 7 == 1) of their owner: +1 to 3 by the game's generator, the skill at most 99; the sum is kept
  for each hero (table of 1000).
- One a hero. Handing over: to no hero: row 50, refused; the other has one: row 51, refused; question row 52. The
  points leave with the creature; the new hero begins with 1.
- Dismissing: question row 49 with the sum of the points.
- Lost in a battle: the points are gone (G2B_After). Next map of a campaign: the points are taken off
  (CrossOverGodBonus).
- In a battle: on autopilot any order becomes "defend"; a person's order to strike becomes a step away from the enemy,
  with row 59 once in a battle; they never retaliate.
- Troops left on the map: Emissaries cannot be left there (rows 60 and 61, era_beasts.cpp, was there before).

Rows are those of zmess00.txt (lines end with CR LF, a lone LF belongs to the text). Rows 53 to 58 are the text and the
names of the skills for a click on the cup in the hero window (era_curses.cpp). The points are in the state of the map
as `EmissaryPoints`, hero * 4 + kind. The key 1024 higher records the one-based row of
the original 1000-entry table. Each arrival takes the first free row. Monday rolls
follow row order. Older saves that lack these rows start in hero order.

## E. Objects of Horn of the Abyss

Written: era_abyss.h and era_abyss.cpp (rules, texts, hints, worth for a computer), hooks in events.cpp DispatchEvent,
game.cpp RandomizeEvents and PerWeek, philai.cpp AI_value_of_event, era_sites.cpp (hints, option 879, shrines),
era_sorcery.cpp (script 55, lines 319 to 336), sounds in era_creature_bank.cpp, rows for random maps in era_generation.cpp.

The following counts come from 42 maps generated by the release. Each row
totals six maps, one and two levels with each of dry land, coast and islands.
The cases in `era/tests/oracle/random_maps.py` use the first seed of each kind
except for `252-2-dry-1`, where the original stops at 0x549BD8. Its replacement
is `252-2-dry-2`. These are counts in the map files before WoGification.

| Side | Warehouses (142/0–7) | Colosseums (144/2) | Gazebos (144/6) |
|---:|---:|---:|---:|
| 36 | 1 | 0 | 0 |
| 72 | 15 | 3 | 4 |
| 108 | 24 | 3 | 4 |
| 144 | 98 | 18 | 16 |
| 180 | 150 | 30 | 36 |
| 216 | 200 | 51 | 53 |
| 252 | 290 | 97 | 76 |
| **Total** | **778** | **202** | **189** |

The map writer puts these objects in the first block of 12-byte placements.
Their IDs belong to `g_adventureObjectDecorationIds` in `objnames.cpp`.
Each placement names a prototype from the preceding table. In a port replay
the `.parts` files give that prototype's type and subtype in columns 2 and 3.

Objects_CommonHotaObjectsPack.era (all of it read) has **three** kinds, not a long list; the Mineral Spring of the
ledger row is not in it. Its archives wog_HotaObjects.pac and wog_objects.snd are opened by the port already
(resourcemanager.cpp 191, 212). Rows for objects.txt, sounds, values and texts are in
`Mods/WoG/lang/wog_RMG_CustomizeObjectProperties.json` under `142` and `144`.

| object | rule | texts, pictures |
|---|---|---|
| 144/2 Colosseum of the Magi | once a hero: choose +2 power (command 0x7809) or +2 knowledge (0x780A). A computer raises the smaller of the two, power when they are equal. Value for the computer: 2 * (experience to the next level) * the hero's factor at +0x109 | AVSmgarn.def; value 3000, density 50, at most 32 a map |
| 144/6 Gazebo | once a hero, 1000 gold for 2000 * the hero's experience factor. A person is asked (0x7805 = yes); a computer pays always. With less than 1000 gold: `cannotVisit`. Value: experience minus 1000 * the player's worth of gold | AVXgazeb.def; value 1500, density 50, 32 a map, 2 a zone |
| 142/0 to 7 warehouse | see below | avwrhs??.def; value 2250 to 6000, density 30, 1 a zone |

Warehouse, contents at the start and again each week (0x10003FF0, 0x10004090): wood and ore 10; mercury, sulfur,
crystal and gems 6; gold 4 (counted in 500: 2000); 142/7 Mithril 2, or gold 2000 while Mithril is off. The ledger's
"5 or 10, 1000 or 2000" is wrong. First visitor of the week takes all; afterwards text `visited`. The kind stands in
bits 0 to 4 of the square, the amount in bits 13 to 22.

"Once a hero" is kept by the number of the object and of the hero (`gazebo_%d_%d`). Right click and hint: the
name, then "(visited)" or "(not visited)" for the chosen hero, for a warehouse for the player.

Further kinds of the game's own objects (RMG_CustomizeObjectProperties.era, plugins.tsv 310):

- **Shrines 88/3 and 88/4** teach spells of the 4th and 5th level: the level drawn at the start of the map is the
  subtype + 1, a subtype above 4 counts as 4 (0x4C1974). Text `text.hint`; the game's own rule for wisdom stays.
- **Shrines 89/n** teach the spell n - 1 (0x4C1A0E) to heroes from level 15 on; below that `text.level` (0x4A5459).
  Written: era_sites.cpp. No map or template of the release has one, and no file of the release has its texts.
- The Lang folders of mods provide names, messages and the list of allowed skills.
  Missing translations for a Spell Market message or hint and the level requirement
  and hint of a named shrine show their translation keys. A shrine's visit text
  uses the game's own message if the key is missing (0x1003002C and 0x10002330).
- **Universities 104/n**: the four skills are drawn only from `skills.allowed` (0x4C03B0: the others are forbidden for
  the time of the draw). Written: era_sites.cpp limitStudies; the name stands in the hint and in the window. No file of
  the release names such a kind. The text for the generator's window (0x1002D560) belongs to that window.
- **Market of spells, 144/12** (0x1002BCC0 to 0x1002CC70). Written: era_spell_market.cpp. Two spells of the 4th level
  that the map allows. A weekly refill shuffles three or more eligible spells with
  the last seed from `SRand` (0x50C7B0, 0x1002C9A0), so markets with the same seed
  share their offers. Each hero can buy one a week for 2000 gold, with a book and the wisdom for
  it. A computer compares both spells with the price. No file of the release has its texts or its picture.

Option 879 (Capture the mills): the script also counts type 142: owner, flag, weekly delivery after the refill, sight
around it. The flagged pictures are eswrhs??.def with 1, 8, 1, 12, 8, 8, 6 and 7 frames.

Where they stand: on random maps (part G) and on maps made with ERA's editor.

## F. Map versions and checks

| Map header | Complete | ERA profile |
|---|---|---|
| 14, 21, 28 | Plays | Plays |
| 29–31, 33–50 | Hidden | Uses the Shadow of Death layout |
| 32 (Horn of the Abyss) | Hidden | Hidden |
| 51 (WoG) | Hidden | Plays |
| 52 and above | Hidden | Plays if the protected header is valid |

The native integration groups cover the following cases.

- `maps` checks the radar and both layers at 180, 216 and 252. It compares
  uncompressed bytes before and after a save, and checks the 144-square
  surface against the version 42 layout. It also exercises version 51,
  protected headers, map script warnings and a 40000-byte timed event.
- `maps` covers 1500 boxes, the high bit of drawing indices, template
  failure, seer huts, obelisks, boat replays, hero inventory, artifact masks,
  migration of two-way monoliths under a hero and invalid destinations.
  The same group exercises Emissaries, forests, warehouses, the Gazebo,
  Colosseum and Spell Market, including computer turns.
- `profiles` writes and reloads whole games with more than 255 signs, mines,
  garrisons and boats, 65535 dwellings, and monolith kinds 7, 8 and 32767.
- `economy` checks two mines whose entrances reverse their pool order, then depletes one
  under a hero. `neutral_town` exchanges two dwelling types with different
  entrances and checks the stock in the second slot.
- `warehouses` checks option 879, resource delivery, capture and Mithril.
  These headless checks do not compare graphics or audio. Random placement
  belongs to the generator checks in section G.

## G. Random maps

The game supplies a `TRmgExtension` in era_generation.cpp to the generator in src/Editor/rmg.cpp.
With the extension active, a generated map has WoG's format byte 51. The game loads that header
through `NewSMapHeader::Read`. Compare the first two bytes of the original 36-1-dry-1 map with
the file written by `type_random_map_generator::save`.

### The three tables

| table | the game | WoG |
|---|---|---|
| rmg.txt | 57 templates, for areas up to 32 | the same 57 and 7 more: '8XM8a' (9 to 32) and six 'XXL' ones for 16 to 98 |
| rand_trn.txt | 109 rules for obstacles | 109 rules, 108 of them changed |
| objects.txt | 1326 rows | zaobjts.txt, 1469 rows: all rows of the game (97, the Den of Thieves, is not chosen on snow) and 143 more |

The area is width * height * levels / 1296. With WoG's file a map of 144 with two levels (32) has 21 templates
instead of 14, and only the six 'XXL' ones fit above that.

The plugin changes the table of objects each time it is read (0x515038). Each row of a mod takes the place of **every**
row with the same picture, type and subtype; if there is none, it comes to the end:

    WoG's table        a mod's row             after it
    1044 AVMwndd0      AVMwndd0, not on snow   1044 AVMwndd0, not on snow
    1045 AVMwmsn0                              1045 AVMwmsn0 (snow)
    1046 AVMwndd0                              1046 AVMwndd0, not on snow

The loader reads arrays of rows from `RMG.objectGeneration.<type>.<subtype>.properties` and
`RMG.<mod>.properties` (0x10022657, 0x10022CA6). The port supplies the released rows as
defaults when their files are absent. A row with an empty recommended terrain mask clears that
mask on every matching row, preserving each footprint (0x10020B89). The checks in
`Generation::checkConfiguredRows` cover an override, two disabled copies of the same windmill
and an added picture. Banks and dwellings stay within the installed tables.

### The treasures

The generator has a list of treasures, each with a value and a weight, and draws among those that fit
(createTreasureObject). RMG_CustomizeObjectProperties.era changes the list once it is made (0x10032570).
`applyExtension` in rmg.cpp applies the rules to the following list.

    the game's treasures | those of the mods, by type and subtype | one level 6 scroll
      minus prisons,       16/11 to 31, 20/0 and 20/1, 63/2 to 66,
      Keymaster's Tents    142/0 to 7, 144/2, 144/6, 213/0

The order determines the draw and each kind also draws its picture. The original game's
`choice.tsv` recording has 101 single-creature dwellings in descending order, from the Dracolich
(17/100) to the Basilisk (17/0). Each has the AI value of its creature in the list. Its price
in the zone still depends on weekly growth and towns of that faction.

`g_settings` supplies the released defaults. Both Generation Settings and the actual draw read
the same `RMG.objectGeneration` fields from the Lang files. The common `map` and `zone` keys
apply to all types (0x10031DE2). A type can set these limits and `enabled`, `value` and
`density`. Subtypes inherit fields that their own rows omit (0x100346D9, 0x100347ED).
The physical zone limit counts all kinds together unless the type sets its own zone limit.
The latter applies to each kind separately (0x1003201E, 0x10035A40).

| rule | original | port |
|---|---|---|
| a kind of 63 above zero only with its WoG option | Objects_WoGObjectsExtender.era reads each subtype's `optionId` at 0x10002B10 and the option value at 0x10002C30 | `isOffered` reads the pregame `ScriptChoice` once per generation. The settings window lists inactive kinds too. |
| "map" and "zone" count one kind: type and subtype, for a scroll the level, for a box what is in it | 0x10032DD0, 0x10032EC0 | `TRmgKind`, `isKindExhausted`, `countKind` |
| a type with "zone" in the files has no limit for the whole type in a zone | 0x10035A40 | `m_typeLimits` |
| what the generator takes away again stays counted | 0x10032EC0 has no counterpart | the same |
| single-creature dwellings use the chosen value for their unit during the calculation | ERA_DwellingsExtender.era 0x1000642D | `type_map_dwelling_def::get_value` |
| Elemental Conflux and Golem Factory show the sum of the four AI values, then the first creature selects the zone and each contributes its growth there | 0x1001F430, ERA_DwellingsExtender.era 0x1000634C | `dwellingValue`, `fourCreatureValue` |
| Pandora's Boxes and seer huts use tiers 3, 5 and 4 for Ice, Magma and Energy Elementals | WoG `_B1.cpp:2557`, 36-1-dry-1 draw 19670 offers 25 Ice Elementals at 11875 | `wogCreatureLevel` |
| no prisons, although the window lists them | 0x10032A6F | the same, marked as a bug of the original |
| Fly, Dimension Door and Town Portal on level 6 scrolls. Water maps also have Water Walk there and allow the two boat spells at their ordinary levels | temporary levels 6 and 7 (0x10032C70, 0x100330C0) | `spellLevel` |
| gates with the picture for the ground of their zone | 0x5426B5, 0x5427DA, 0x542937 | createSubterraneanGate |
| no part of a combination is asked for in a quest | 0x54B9C0, 0x54BA1B | create_quest |
| a river bed does not begin outside of the map | 0x549DE8 | createRivers |

On the Small Ring template, four zones and eight directed connections
reserve twelve counters before water zones are added. The plugin counts
distinct ordered pairs at 0x1003513E and sets its limit at 0x100351AF.
For seed 1045 (`36-1-islands-2`), zone 11 can draw flotsam. In zone 12
the check at 0x10032E54 rejects every ordinary treasure, including
flotsam worth 500 on draw 15752. The original tries all twelve groups
and never asks for a prototype. See `prepareKindCounts` and the test in
`checkTreasures`.

The last treasure, a travel scroll, comes from the call to 0x535390 at 0x10032734 with
level 6 and value 20000. The settings for 93/6 change its value to 12500 and limit it to
one per zone and 16 per map. If all travel spells are disabled, the scroll constructor's
caller returns no object before drawing a number (0x100333C0, 0x5353F6, 0x53547A).

When such a map begins, "78 wog - wogify.erm" skips the tables for objects the generator has already placed
(`ConversionPass.placed`, lines 607 to 1146). Option 76 still adds the Sanctuary at line 837. The skipped reset at line
910 leaves that table in use for both the Rally Flag group (844) and the Temple group (1000). The script clears the
random-map flag at 1148, so chests, stones, scrolls, hives and Forgotten Shrines still change.

### An unreachable river outlet

The released generator stops after 1,323,268 draws on `252-2-dry-1` (seed 40, two
levels, one human and seven computers). Beside a water wheel, the last neighbour
examined can be an outlet that the river never reached. Its cost is still 32000.
The game follows its predecessor `(-1,-1,-1)` to mark the next outlet.

The original's `Debug/Era/exception context.txt` reports a write fault at
`0x549BD8`, the call to `set_water_sink(true)` in `routeRiverBedTowardExit`.
The array starts at `EAX = 0x7EA20014`. The chosen cell at `ESI = 0x7E734DA4`
is exactly `(252 * 252 + 252 + 1) * 48` bytes before it. The bounds check in
RMG_CustomizeObjectProperties.era at `0x100333F0` checks the search's starting
point only.

The last draw in the original is at `0x4FA69F`. It chooses a frame for the outlet
itself. On WoG maps the port draws this tile and stops before following the missing
predecessor. `Generation::checkRivers` puts a join and then an outlet across a snow
line. Each gets the isolated tile. The clear river reaches the outlet after the
test changes the snow to grass.

### The window Generation Settings

RMG_CustomizeObjectProperties.era 0x10036BB0 to 0x1003E2B0. The last entry of the menu "New Game" opens it (0x1003E69B). It has nine
pages, and a row for each kind of treasure: allowed or not, the most on a map and in a zone, the value and the density.

    treasures of the game and the mods       RMG_CustomizeObjectsProperties.ini
    (listTreasures, g_settings)              only what differs from the standard
              |                                        |
              v                                        v
         GenerationEntry.standard  ---------->  GenerationEntry.chosen  ---->  rules of the next map
                                                (the window changes it)        (extendGenerator)

| rule | original | port |
|---|---|---|
| the list holds every kind of the generator that the table of objects knows, also those whose WoG option is off | 0x1003E2B0 | `GenerationSettings()` |
| the page of a type; artifacts, scrolls, tents and Seer's Huts have none | 0x1003C100 | `generationPage` |
| the Colosseum and Gazebo belong to Learning Objects | Objects_CommonHotaObjectsPack.era 0x10002A99, 0x10003399, page lookup 0x10028B50 | `generationPage` |
| bounds: map from 0 to the limit of the type, zone from 0 to map, density up to 99999; 0 switches off | 0x100339D0 | `limited` |
| density -1 or value -1: as in the generator | 0x10032A36 | `applyExtension` |
| dice: allowed or not, limits below the standard, value and density up to 14 times and down to a 16th | 0x10033AC0 | `random` |
| names of the sections and keys of the file | 0x10034910, 0x10034A00, 0x10034B40 | `section`, `save` |
| Cancel keeps the page only | 0x10038840 | `savePage` |
| Ctrl applies the clicked row's new setting to the whole page. Alt reverses each row, even with Ctrl held | 0x1003B681, 0x1003B743, 0x1003A0E0 | `toggle` |
| a click on a title sorts, largest first, a second one turns the list around. Names ignore case and equal numbers follow the partition order | 0x1003B3E0, 0x1003FE30, 0x10040490, 0x100420E0, 0x6197C0 | `sort`, `orderRows` |
| the creature category of Pandora's Boxes starts collapsed, and the snowy Trading Post comes last | 0x1003ABD2, 0x1003E436 | `addCategories`, `addPictures` |
| the image in a 44 by 44 thumbnail uses 16 weighted source pixels per output pixel | 0x1003C3F0, 0x1001DB50 | `newThumbnail` |
| visible rows advance after 2.5 seconds. Opening another page restarts the timer. Choosing the current tab leaves it running | 0x10039F0E, 0x1003B45A, 0x1003BB55 | `turnPictures`, `openPage`, `press` |
| only explicit right-click text opens a popup. The hint bar, checkboxes and Pandora categories have none | 0x100374CF, 0x10038505, 0x100391C3, 0x1003ADDD | `handle_message`, `generation-pointer` |
| moving to another widget updates the hint bar. A move queued behind a right click waits until the popup closes | 0x10038539 to 0x100385A2 | `handle_message`, `handle_widget_hover` |
| a popup uses the object's base name even for prison and box variants. Neutral dwellings omit the town picture | 0x10029C1A, 0x10034CB0, 0x1001F2F0 | `objectName`, `addCreatures` |

The `generation-info` pictures exercise ERA's popup placement before the map
starts. The plugin puts a map object on its own lines with the `block` tag
(0x10029BBA). Rainbow in era.dll rounds the cropped height up to whole lines
and centers the image in that space (0x4A2524 to 0x4A25D0). WoG's medium
font has 15-pixel lines. The 64-pixel Temple starts 5 pixels below the top
of its five lines, and the 69-pixel Prison starts 3 pixels below it.

The plugin has a separate random sequence. Its seed starts at one (0x1004F530).
The settings dice and object information pictures use this sequence (0x10033B23,
0x10029BA8, 0x1004E1E7). A Spell Market restock with at least three eligible spells
sets the seed to the last game seed and shuffles to the very last spell (0x1002C9A6,
0x1002CA1E). The next dice roll continues from there. With `alwaysRandom=1`, the
generator visits its nine pages in order (0x100327FB). Within each page it uses
treasure insertion order, starting with the Black Market on Places (0x1003E3FA).

The thumbnail scaler uses opposite signs for the horizontal and vertical spline
arguments (0x1001E06B, 0x1001E158). It drops each fractional colour before adding
the contributions. On the second Temple image in `generation-settings`, the green
channel at (102,502) sums to 243. Reversing the vertical sign gives 244 and changes
the displayed colour from 0xFF9E to 0xFFBE.

The first calculation of dwelling values fills only missing fields (0x1001F4C0).
The chosen value of a single-creature dwelling (17) becomes that creature's AI value for the
zone calculation. A four-creature dwelling (20) and a box of creatures always calculate their
own zone value. Prison settings have no effect.

Left out, because it comes with the larger screen and the HD mod's functions: the button of the scenario window that
opens the same window, and the dice there, which give each map settings of its own. The file's `alwaysRandom=1` does
that already.

### The comparison with the original

Run `python3 era/tests/oracle/random_maps.py --seeds 2 --verify-river-fault`
after building EraGenerator. Each seed set covers seven sizes, one and two
levels, and dry land, coast and islands. The original and the port must
select the same treasure definitions and prototypes in order. The
comparison checks each draw against the function that requested it,
each candidate's local value and weight, and the decompressed map.
[The recording guide](../tests/oracle/README.md#random-maps) describes
the separate high-subtype and WoG object cases.

In the first two-set comparison at `d5b2281a4` all 83 completed maps
agreed. This included 1,146 treasures, 1,513 prototypes and 40,432,200
requests for random numbers. At that stage the port replayed the recorded
values, and the comparison omitted the seed in the description. The
remaining request was the river fault above. It is checked separately
and contributes no completed map to the equality count.

The next comparison uses the game's own generator in both programs.
Each reads a fixed clock in the constructor, so the seed in the description
must agree too. The game in the port sets the initial key tent color and
the unused town flags of the extra zones. The observer no longer zeroes
its heap. A difference in a draw appears even if the same object is
eventually chosen.

### The sizes in the scenario window

RMG_CustomizeObjectProperties.era 0x10015CE0 to 0x100176F3, without HD_WOG.dll:

| | game | plugin |
|---|---|---|
| list, y 52 | words, then x 161, 208, 255, 302, 349 | x 23, 70, 117, 164, then 211 (180), 258 (216), 305 (252), 351 (all) |
| random map, y 81 | words, then x 161, 208, 255, 302, 349 (levels) | x 58, 101, 144, 187, then 230, 273, 316, 359 (levels, 34 wide) |
| button of the list | its own size | the sizes above the button before it; 252 also all larger ones |
| click on a size of a random map | only the button | also the size in both headers, the picture of the size, and the same at the other players |
| below the picture of the size | nothing | "72x72", also in the window of the running game |
| date of a saved game | 12/24/2026 - 9:05 | 12.24.2026, 9:05 |
| list opened after the random map | the right side stays with the random map | shows the chosen map; heroes and towns chosen before are lost |

The words "Map size" and the sentence below "Random map setup" are gone, as their place is used.

**A size that no template allows.** The original of these settings (without the HD mod) lets the player choose it. The
generator finds no template, and the window shows the game's own message and stays. The port does the same. With the
HD mod the buttons of such sizes are grey; that comes with the larger screen.

### Starting towns and heroes

At 800x600, the plugin hides the separate computer count and enables handicaps for local
games (0x10013700). In Advanced Options the player can choose towns and heroes for the
computer too. Pressing a town or portrait opens the picker (0x1001329D). The town panel
is 186 pixels wide and the hero panel 237, with eight pixels between them
(0x10014630, 0x10015690). A town press rebuilds the list of heroes. A hero press followed
by release closes the picker (0x10015190). Escape and a click outside close it too.

`Era::MapSelection` removes heroes chosen by other active colors before making pages of
twenty (0x10014900). The last slot in the game's sixteen-entry list can hold a choice
from farther along (0x100180E0). This preserves the layout of the player records.
When Advanced Classes is enabled, `heroesStartingParameters.era` sets the expansion
flag and clears the special flag of all 156 heroes before the menus open (0x4EEAF2,
0x10001774). The picker and the generated map share this roster. The picture case
`map-selection-classes` chooses the eighteenth Castle portrait.
`game::start_map` reserves the choices of the computer and `game::CreateTownHeroes` uses
them when placing starting heroes (0x4BFC27, 0x4C9E03).

Checkbox 7900 stores `RememberSettings` under `[XXL]` in the profile's `MapSelection.ini`.
The first random-map setup in a window restores town, hero and bonus from each
`[PlayerN]` section when the version is 1. It checks allowed alignments and availability
before applying choices (0x10018810, 0x10018AA0, 0x10018B50). A successful start saves the
choices by color (0x10019280). Campaign and remote-player setup retain their own rules.
The original tests for HD_WOG.dll at 0x10013EDB. The template and alliance controls
installed through 0x10013AB0 belong to that larger window.
