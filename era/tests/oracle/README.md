# Comparing the port with the original by running both

A case prepares a state in the original ERA (`h3era.exe` 2.306 with its
scripts), raises an event there and records every random number, dialog and
script line. The port then runs the same event on the same state with the
same random numbers and answers. Dialogs, draws and the state afterwards must
be equal. No one needs to be at the keyboard, and one start of each game runs
all cases of a file.

Loading the original's prepared save also restores the port's script
state from the start of the map. One field comes from the prepared save
itself. Scripts 52 and 67 use `UN:A` to read artifact bans, including IDs
144 to 170 that overlap place knowledge in ERA. A setup command can clear
one of those bans after the scripts run. The replay uses the 27 saved
flags and discards the initial mask. A save made in the port has its own
`ArtifactBans` mask and keeps it through a normal load. See the fixed
prize wheel in `cases/palace-of-dreams.txt`.

To play the original yourself and compare a sequence of moves, see
[Recording and replaying a private test game](record.md). The player uses
the same sandbox, save reader, script tracing and picture comparisons.

## Setting it up

`stage.py` prepares a game directory and a Wine prefix once. Both are links to
the installations and to Wine, about 40 MB of their own if they are on the same
disk. Runs mount them read-only below an overlay in memory, so nothing is
copied for a run. Worktrees can share the result through `ERA_ORACLE_CACHE`.

```sh
nix shell nixpkgs#python3 nixpkgs#xvfb nixpkgs#bubblewrap   # and wine
export ERA_2306=...        # checkout of era-project-eng at a7e29ec3
export ERA_DEBUGMAP=...    # debugmaps/H3era.dbgmap, only for names in the output
export ERA_ORACLE_CACHE=.. # default: build/oracle/original of this worktree
python3 era/tests/oracle/stage.py "$ERA_2306" "$COMPLETE_DIR" --resources DIR
```

The plugin for the original is C and needs `i686-w64-mingw32-gcc`, from the
`PATH` or the Nix store. The port's side is the CMake target `EraOracle`:

```sh
nix develop --command cmake --build build --target EraOracle
```

Build it again after a change in C++ or in a script. The games run in a
sandbox without network, sound or a visible window.

## Local multiplayer

Build the CMake target `EraHotseat` as well. The first command below runs the
hot-seat cases under `era/tests/hotseat/cases`. The second hands the turn
to the other player before replaying a single-player case on `map field`.

```sh
python3 era/tests/hotseat/hotseat.py --jobs 1
python3 era/tests/hotseat/hotseat.py --second era/tests/oracle/cases/battle-clicks-wog.txt --case "the heroes, right button"
```

Both games use two local players by default. Write `seats N` after
`map field` to use up to eight, each with a town and a hero. `endturn`
hands control to the next person. Every case verifies the initial human
players. Use `active 2` to require that player 2 has the turn at the end of
the case, even if both games made the same mistake. The hot-seat command
`restart` asks the game to start the map again. It exercises the same command
as the Restart button and leaves restoration of the players to the game.
The `playermenu` route in `player-menu.txt` enters New Game, Multiplayer and
Hot Seat, accepts ERA's two suggested names and starts the scenario from the
map picker. It requires both setup windows in the pictures, two distinct
names and a local human in each seat before the first turn. Other cases
place the people directly.

The two `replay*.txt` files hand the turn to the second player and choose
Replay in Adventure Options. One exercises a captured garden, including
after saving and loading. The other exercises the old and new objects at
each entrance when scripts replace cartographers and obelisks. For option
879 the comparison checks both the saved owners and when their flags change.
The original stores entrance coordinates in ERA_RuntimeServices.OwnerReplay.v1
and names each owner by coordinate. The port uses map object numbers, so the
comparison resolves each entrance from the saved trigger mask.

Results belong to `build/hotseat/report`. The files in
`build/hotseat/second` show which operands changed for the second player.
`--second` translates the heroes, towns, coordinates and setup commands
used by the field cases. Each full day passes through the first person and
returns to the second. Answers, text replies and creature numbers stay intact. Write a two-person case directly for other maps.

## Running

```sh
python3 era/tests/oracle/oracle.py                                    # everything
python3 era/tests/oracle/oracle.py era/tests/oracle/cases/landmarks.txt --case "arcane"
python3 era/tests/oracle/oracle.py --jobs 3 --through "nice -n 19"    # three files at a time
python3 era/tests/oracle/oracle.py --stored                           # play nothing
python3 era/tests/oracle/oracle.py --original                         # record the original, while the port is built
```

The first line compares all of `cases/`. It leaves three tables and a JSON summary in
`build/oracle/report` (`--report` names another folder), brought up to date after
every file, so a run that was stopped still tells what it found:

- `results.json` records each case, its first open difference, counts, picture
  verdicts and the exceptions actually used. The ordered frames include the
  explanation for every picture accepted with a tolerance or a named check.
  The baseline verifies the counts and names against those frames and the
  saved outcome. Cases that failed to play stay
  separate from disagreements. Check `success` before comparing totals. An
  incomplete run or any process, menu or case failure keeps it false.
  The answers section counts, for each game, the supplied, used and unused
  answers and the questions left to defaults. The menu count includes
  questions before the map starts. The comparison checks those prompts,
  their options and the selected responses separately from play. Surplus
  answers fail a case even when both games skip the same question. Explicit
  window inputs also have to run before that window closes. In the University
  lesson test each game has to open tuition and return to the selection frame
  after cancel.
  `other_checks` lists failures outside the cases. A normal run identifies the
  program, library and pack by SHA-256. With `--stored` the current binaries
  may have no connection to the recordings, so their hashes are omitted.
- `differences.tsv`: every difference once, with the cases that show it and the
  script, line and trigger of `era/parity` it belongs to. The column `its` says `yes` where a draw, a dialog
  or a written field names the line, `maybe` where the trigger ran in the case
  and handles that kind of thing, and `no` where nothing points to a trigger.
- `compared.tsv`: every trigger of `era/parity` with what running it showed:
  `same`, `differs`, `ran` (only in cases with a difference elsewhere) or
  `not run`, which only reading has checked.
- `timing.tsv` gives the positions where the order of dialogs, battle
  actions and completed computer turns or the number of draws before them
  differs. The final row compares the totals when they differ. It counts
  every recorded draw, including
  pictures and sounds, and serves as a diagnostic without changing verdicts.

The comparison checks when each command reseeds the generator, including
the number of rolls already spent in that command. The only rolls left
out of that position are the two clock-driven creature fidgets in
`CycleCombatScreen` (0x4961F2 and 0x49624B). For example, the monsters in
the Adventure Cave can idle for two extra frames while the computer
chooses a target. The raw timing report includes them. Equal adjacent resets
before another draw count once. ERA resets before placing obstacles and
discards one number even in quick combat. The port must request that roll.
This check matters because the port takes its rolls from the recording.
A missing reset can change a live game while leaving the replay unchanged.

Playing and comparing are two steps. What each game did in a case is kept in
`build/oracle/runs`, with a key of all that went into it: for the original its mods,
options, map, plugin and the commands of the case, for the port its program, scripts and
modules, the commands, and what the original recorded. The port key includes
the draws at map start and the contents of every save and WoG file it reads,
even if the original played the same commands again. A case is played again
only on the side whose key is another one, so after a change in the port only the
port plays, and after a change in how `oracle.py` compares nothing does. `--stored`
compares even records whose key is no longer right. Nothing is
played if `era.pack` has other scripts than `era/scripts`, as after a build that failed. To play a
case again anyway, delete `runs/FILE/original/CASE.key` or `runs/FILE/port/CASE.key`.
The Difficulty Mod reads `Runtime/difficulty mod.ini` at startup and when loading.
Use `difficulty-option H3_Game_Difficulty=3` before the first case to put a value
in the original's private `[main]` section before the first dialog. Set the
matching modules for the port. If ERM setup commands save preferences
after that dialog, the original needs the whole file in one run when a case changes.
A script of the port that fails at an event opens no window here. It is a record of
the case, and the case fails with the name of the module, the event and the error.

The gameplay and random map keys include a SHA-256 digest of the names and
contents in the staged game, including Complete's files, the ERA programs,
mods and settings. The first run reads these files once. Further runs share
`build/oracle/game-inputs.json` and recheck each file's device, inode, size,
modification time and change time before reusing its digest. Both runners
recheck the game before keeping new records. Recordings made before these
keys included the staged game need a fresh run. The old records can still be
examined with `--stored`. Run `python3 era/tests/oracle/test_recordings.py`
for the checks that need no installed game.

To use a previous review of the same installed release and scripts, set
`ERA_ORACLE_RECORDINGS` to the other checkout's `build/oracle/runs` folder.
This is separate from `ERA_ORACLE_CACHE`, which holds the installed games.
The runner copies complete recordings of the original into this checkout
only when the keys for the scenario, plugin, map, options and case commands
match. It skips interrupted cases and never imports results for the port.
Unset the variable before forcing a fresh recording by deleting a key.
`--stored` reads only this checkout and requires no compiler.

A failed recording process makes the run fail, even if an older result
exists on disk. `--original` also reports and fails on cases where the
original stopped before finishing its commands.

Every game has a sandbox with a Wine prefix and a game folder of its own in memory, so
`--jobs` plays several files at a time. `--through` names a command to start each with.
The files with the released set-up, battles and days come first, and each is
compared as soon as it is played.

A game needs up to two cores and less than 3 GB, and no particular speed: a command
is given up after 30 seconds of processor time, not of waiting. On a machine
that others use, start it through whatever limits it there. Everything it
starts, the display and Wine's server too, is a child of that one command.

## Checking a complete comparison

Use `python3 era/tests/oracle/baseline.py build/reference --run --summary build/reference/summary.json`
after building both comparison executables. With the setup above it runs every
file in `cases`, `pictures`, `banks` and `../hotseat/cases`. The default runs one
worker. With two free CPU cores, add `--jobs 2` to play two files at a time.
Suites always run in sequence.
Each set gets its own directory, run.log and results.json. This uses the
picture requests in each file. Use the separate exact picture checks below
for the additional frames and stricter comparisons.

Omit `--run` to recheck a completed run. The checker verifies each executable,
pack and DLL against the installed build, compares the full scenario command
lists (including shared fixtures), and reads and checksums every outcome.
A filtered run, older stored report, unplayed case, failed setup or unresolved
difference cannot establish the reference. The summary records the four
report hashes, visible comparisons and count of each kind of exception.
Keep the reports and the original recordings with the build. They can contain
private inputs and must stay outside Git.

From the Luau checkout use the first build for both sets of original
recordings. Adjust the paths to the actual directories.

```sh
python3 era/tests/oracle/baseline.py build/candidate --run \
  --recordings-from ../reference/build --compare ../reference/build/reference \
  --summary build/candidate/summary.json
```

This sets `ERA_ORACLE_RECORDINGS` independently for the three suites in
`build/oracle/runs` and the hot seat games in `build/hotseat/runs`. Only
complete, matching recordings of the original are reused. Start with a
fresh candidate checkout. A recording made earlier in that checkout can
still take precedence, and a different input fails the comparison.

Keep the original `summary.json` in the reference directory. Before starting
the game, the checker verifies the four recorded reports against the hashes
and counts in that summary, checks the shared binary identities, and reads
the original inputs and results. Its candidate summary records the reference
summary hash. A candidate cannot in turn stand in for the reference.
`--changes DIRECTORY` accepts per-set files named `cases.json`,
`pictures.json`, `banks.json` or `hotseat.json`. Every entry must match an
actual changed field. A change to the original input needs a new recording
and a fresh comparison on both builds. This check covers scenario replay.
The native, launcher, random map and generated rule checks run separately.

## Comparing two port builds

Use a separate report folder per build and keep the original recordings
available to both checkouts. For example, from each checkout run the same
case with a different value of `report`.

```sh
report="$PWD/build/oracle/report-day"
python3 era/tests/oracle/oracle.py --outcomes --report "$report" \
  --case 'the second day' era/tests/oracle/cases/calendar-era.txt
```

To include replayed actions in dispatch coverage, set
`ERA_ORACLE_TRACE_DIR` to a fresh absolute directory when playing the
cases. Pass the same path to `properties.py --coverage FILE --oracle-dir DIR`
along with the normal runtime, package and release arguments. The trace
contains only handler names and whether each handler ran or changed its
result. It is separate from the original observations, native tests and
generated inputs. The reader selects the package and DLL by content hash.
Use the same directory for incremental replays of a build. A fresh
directory forces a fresh port replay and still reuses the original.

Set `ERA_ORACLE_RECORDINGS` in the second checkout to the absolute path of
the first checkout's `build/oracle/runs`. This reuses only the recordings
with matching input keys. Compare the two directories containing `results.json`.

```sh
python3 era/tests/oracle/outcomes.py "$reference_report" "$candidate_report"
```

The first run must have passed its own ERA comparison. The scenarios
must have the same commands after expanding shared fixtures. Each case
uses the original setup, saves and draw sequence, even when it skips the
map start comparison. Extra inputs include the default answers from the
original's dialogs, the computer players' map address and each requested
spy's orders before and after the action. Changing one invalidates the pair.

For these commands the port reads noon on 23 December 2026 for the
Advanced Classes play time. This fixes the real-world input for every
seat, even if a replay crosses midnight or takes a minute longer. The
results still compare saved turn starts and minutes played. In a normal
game the clock reads local time. The officer integration group advances
the clock across noon and checks which turns contribute to the total.

The tool checks the digest of every compressed result before comparing
the commands, dialog contents, actions in battle, messages, visits, tables,
options, picture sequence and named save fields. The export cases also
compare all JSON values by relative file name, ignoring whitespace and
object key order. The picture settings must match. A missing or newly failing frame counts as a difference. Equal and
tolerated frames both count as shown. For a visibly changed or additional
port frame, the comparison includes the SHA-256 of its unpacked pixels.
A reviewed replacement must remain that specific image. The baseline
checker rejects invalid or empty images in both builds.

The named fields include all nonzero script values in
the port's save trailer (for example `saved.ShrineDay.123`), even when
the release stores them differently. It also checks players' knowledge
of map objects and the recorded moves after clearing spare coordinate bits.
It omits animation frames, the subtype of an
empty map square and the creature kind when none are offered. It reports
changes to the port's random draws independently. It exits with 1 on an
outcome difference and 2 on missing or incompatible evidence. A candidate
can match outcomes and still have differences against ERA. Review these
separately, including the picture verdicts and unnamed save bytes. Store
the private `outcomes/` directory beside its report, outside version control.
A complete comparison writes `outcome-audit.jsonl` in each candidate
report directory. It lists every changed field with the old and new values
and labels it `planned` or `unexpected`. The standalone command takes
`--audit FILE` for a new file. These local diagnostics contain private
game state. Keep them out of source control.

A Luau change can deliberately differ on a specific field. Pass `--changes changes.json`
to `outcomes.py` for that comparison. For example, a test of a new training cost
could declare the following change.

```json
[
  {
    "case": "field / training",
    "path": "state.hero.1.mana",
    "before": "7",
    "after": "6",
    "reason": "Training costs one point of mana."
  }
]
```

The file describes exactly the selected cases and fields. Omit `before` or `after`
only if the value is absent. JSON `null` is a value. A changed array length
requires the length and each added or removed element. A missing explanation,
duplicate, unused entry or different value fails the check. The report counts
deliberate changes separately and still displays differences against ERA.
Keep this file separate from the reference port's accepted differences.


## Pictures

```sh
python3 era/tests/oracle/oracle.py era/tests/oracle/pictures/screens-released.txt
python3 era/tests/oracle/oracle.py era/tests/oracle/pictures/menu-language.txt era/tests/oracle/pictures/menu-change.txt
python3 era/tests/oracle/restart.py
python3 era/tests/oracle/oracle.py era/tests/oracle/pictures/menu-export.txt era/tests/oracle/pictures/menu-merged.txt
python3 era/tests/oracle/oracle.py era/tests/oracle/cases/tour-wog.txt --pictures
python3 era/tests/oracle/oracle.py era/tests/oracle/cases/tour-wog.txt --stored --exact-pictures
python3 era/tests/oracle/pictures.py screens-released "the hero" 1 out.png --at 0,0,300,200 --zoom 2
```

The language cases check the list, cancellation, and switching to Spanish
without a restart. The separate restart check accepts the prompt in the
port. It uses a temporary profile and Wine registry. Two distinct processes
must open the profile, the second must start in Spanish, and the launcher
must return successfully with the profile lock released.

The export cases compare the JSON produced by the two games as well as the
dialog pictures. Both save all nine text categories and six data categories
to a private Runtime/Exports directory. The first includes default settings
in separate data files. The second merges the data into the text files and
omits defaults. Each file must have the same path, object keys, array order,
value types and values. Whitespace and object order can differ.

A file with the line `pictures windows` really shows every window, in both
games, and takes a picture when it is open and after each click that is not a
right one. For a list of radio buttons or checkboxes (`IF:G`), this includes
the initial state and each change needed for the scripted answer. The
original checks that the buttons produce that answer. An explicit garrison
density of 1, 2 or 3 is the initial selection. The original reads it from
its private wog.ini. With the default profile, both games start with
no garrisons selected. Both games also photograph
towns, heroes that meet, battles and, in
`map start`, the menus and the list of scenarios. With `pictures named` a file has only
the pictures that a case asks for by `picture NAME`. `--pictures` does the
former for a file that has neither line; its records are kept apart in
`runs/FILE-pictures`.

The fixture `pictures/campaigns-released.txt` opens New Game, Campaign and
Custom Campaign. It opens the Warlords of the Wasteland briefing, then backs out and
starts the usual scenario. Its `campaigns` setting requires pictures of both choosers
and the briefing. It checks the eight Chronicles against
the pinned release. For a cache staged before the campaigns were included,
set `ERA_ORACLE_CAMPAIGNS` or `H3ERA_RESOURCES` to a resource tree containing
`Mods/WoG/Maps`. Missing files are mounted read-only in both runs. Their names
and contents count toward the recording keys. The cache stays unchanged.

Each Chronicle has two starts in `pictures/campaign-hc*.txt`. The base
fixture uses `campaigns` for the left bonus. Its `-second.txt` companion
uses `campaigns second` for the right bonus. This setting records the
expected index. Both drivers select the bonus with a real click.

The fixtures share the route to the custom campaign list in
`campaign-start.part`. The first title is highlighted on entry. For the
other rows the click sequence includes Begin in case the click fell
outside the chooser's 400 ms double-click interval. Both drivers wait
for the region flashes to end. For a pair of choices, the briefing
places 58 by 64 pixel icons at (510,455) and (578,455). The fixtures
click (539,484) and (607,484) respectively, then Begin at (544,555).

| Map | Opening scenario | Human | Tarnum ID | Left bonus | Right bonus |
| --- | --- | ---: | ---: | --- | --- |
| HC1 | A Barbarian King | 5 | 102 | 15 Hobgoblins | Basic Leadership |
| HC2 | Cerberus Gate | 0 | 6 | Equestrian's Gloves | Boots of Speed |
| HC3 | The Trouble with Magic | 1 | 147 | 10 Obsidian Gargoyles | +1 Spell Power |
| HC4 | The Dragontalker | 3 | 148 | 5 Sharpshooters | 2,000 gold |
| HC5 | A Distant Cry | 7 | 102 | 20 Hobgoblins | 10 wood |
| HC6 | The Endless Sands | 2 | 102 | +1 Attack | +1 Defense |
| HC7 | Hopewielder | 4 | 112 | Basic Logistics | Basic Leadership |
| HC8 | Tarnum the Overlord | 6 | 151 | Basic Tactics | Basic Offense |

Both drivers check the player and Tarnum's owner against
`../chronicle_data.h`. The port checks the campaign filename, opening
region and bonus index too. The chapter and the table contents enter the
recording key. No separate scenario file is staged. Falling back to the
single scenario list fails the recording. The second case loads the
day-one save and opens Tarnum's hero screen to compare his portrait,
skills and troops. A missing hero screen fails the case.

The pictures are those the games draw in memory, 800 x 600 with 16 bit colors,
before the mouse pointer is added on the way to the display. What moves by the clock stands at its
first frame: water, lava, the objects of the map (each begins at a random frame
otherwise), creatures and heroes that wait in a battle. In window mode both
drivers stop the objects on the first adventure redraw after each map opens.
Two openings check when map replacements become visible. In HC1 a monster
replacement redraws the adventure map. The two rule dialogs show the new
treasure chest at (0,4,0). In HC3 the opening story still shows the five
gems at (35,22,0). Script 78 has already replaced them with a Sapphire of
Defense but requested no redraw. Each start checks the object and subtype
in the day-one saves as well as the picture behind the dialog.

A run with pictures gives the original the mod archives opened by the port.
To avoid running unrelated scripts it hides the `Data/s` and `Data/Buttons`
directories of extra mods. Without `gem_fixes` it also hides the plugins and
settings of the Game Enhancement Mod. Both games use the released battle
settings unless the scenario overrides them. At 800 × 600 the original has
health bars but no space for the battle queue. A right-click opens its
window by the pointer, initially at 0,0. Use `pointer X Y` to move it.

The harness checks the build of `EraOracle.exe`, `EraLuau.dll` and `era.pack`.
At the start and at each load, the port must run every module requested by
`era.cfg` and report how many ran. Missing counts fail the comparison.

The comparison reports what a player could see. Another shade of a color (up to `SHADE` of the
31 steps), a line one pixel beside its place, and spots of fewer than `FEW` pixels are
passed over. A picture with nothing else counts as `alike`. The report gives the differing
rectangles and the number of pixels they contain that exceed these tolerances. When
tolerances exclude other differences, it also gives the count before applying them.
Both counts exclude independently verified pixels and undefined reads.
`build/oracle/pictures/FILE.CASE.NUMBER.png` shows that place in the
original, in the port, and only what differs. `FILE.tsv` in that folder lists all
pictures with their verdict. `pictures.py` cuts out any part of any picture, also of
equal ones. The menus, wallpaper, scenario controls, system options,
ten-skill hero screen, creature windows and battle panels are compared in
their actual positions. A picture missing from one game always fails.
For window scenarios the comparison also requires a frame for each
direct `heroscreen`, `townscreen`, `meet`, `battle` and `button 3`
command, even when both games recorded the same secondary popups.
Within each case the frame numbers must start at one and increase by
one, even if both games record the same gap or duplicate. A version
letter, a verified resource pixel or an undefined pixel cannot explain
a neighbouring difference by a one-pixel shift.
Combat results and the tavern compare each film at frame one. Both drivers
call `VideoRestart` just before the capture to make the frame independent
of how many times the input loop polled for the next command. The
Commander window starts on its walking sequence in both games.
`pictures/commander-abilities.txt` opens that window from the hero
screen and checks skill popups, artifacts, scrolling and a level choice.

`--exact-pictures` enables `--pictures` and disables the shade,
neighbour and small-spot tolerances. It uses the same recordings, so
`--stored --exact-pictures` can diagnose a one-pixel difference without
running either game. The independent label and resource checks below
still apply, and the original's undefined reads are still reported.
The recorder's separate `--exact-pixels` switch compares raw RGB565
including the intentional differences.

The first adventure map F1 in `help-global` and `help-creatures` opens
the English quick guide. At 0x5BA547 the hook in era.dll at 0x4A36C0
reads the slider pointer before 0x5BA63C assigns it. Two original runs
of the same case showed either the full words “click” and “not” or
clipped endings. The comparison verifies the SHA-256 of all 13×40
little-endian RGB565 pixels starting at (763,248) against these two
original samples. The port must match the full words. An accepted
clipped original accounts for exactly 74 ink and 23 shadow pixels.
All other pixels of the frame must match even in the default mode.

With Advanced Classes the original can promote a hero during setup.
The handoff keeps the chosen class, the level until which to defer the
choice, and all six Master and Grandmaster flags. The dump compares
the chosen path, delay, active path and active level after the action.
Opening the hero screen again must keep an existing promotion without
repeating its dialog.

Random wallpaper has its own Delphi random generator, separate from
gameplay and script draws. The `menu_pictures` integration group checks
two selections from a fixed starting counter. Each selection follows
`Random skin.txt` in order, with 25 and 28 entries for the scenarios,
41 for loading, 17 for the menu and 4 for multiplayer. For picture runs
the original sees a private copy of the list with each group's first
picture in every slot. The port's test driver checks all five draw ranges
in order and chooses the first item. With `wallpaper last` the original
keeps the first name as the redirect key and points every other slot at
the last member. Its separate fixture seeds the private Delphi generator
with `0x12345678`, giving slots 19, 13, 34, 16 and 3. It checks the
resulting state after all five draws. Both games then show the last member
of each group. This exercises the far end of the lists in
`pictures/loading.txt` and `../hotseat/cases/player-wallpaper.txt`,
including the loading screen and the multiplayer panel.
Each game must also show the expected release artwork. The comparator
checks an unobstructed 320×10 sample of each of the five final PNGs
against the release archive, so falling back to the same picture in
both games fails. Every pixel in these samples still participates in
the ordinary screen comparison.
The scenario window has another draw of its own from 1 to 100.
Both drivers consume it and choose 50 after menu interaction or 51 otherwise,
covering both background slots on either side of the game's cutoff. This keeps
both games on the same art from the release. All pixels of the wallpaper,
logos and controls are compared.

The version labels on the main menu name different products by design
(`Assembly_MainPlugin.era` in `era/parity/accepted.tsv`). The oracle reads
the release's `medfont.fnt` to check the position, ink and shadow of every
letter on both sides. Across all 8,316 pixels of the widgets (columns
0–159 and 582–799 on lines 578–599), both game type menus must show
the same unlettered background. Each main menu must show its own text
and that exact background everywhere else in the widgets. The verdict
`accepted` requires these checks. A dialog that covers the labels on
both sides receives no exception. If only one side has the expected
labels, the comparison fails. All other menu pixels compare as usual.

The port also keeps the Game Enhancement Mod's grouped gold amounts
on the standard display. For five and six digits the oracle reads the
original amount using `smalfont.fnt`, then verifies the complete number
in the port. With `gem_fixes` the port must place a space before the last
three digits. Without it the strings must match. The check covers all
50×18 pixels of the text field on the same player's `aresbar.pcx` or
`kresbar.pcx` using `players.pal`. Only a verified formatting difference
is `accepted`. The report includes the amount. An incorrect balance
still fails.

`pictures/resource-bars.txt` checks the same display code on the map and
in the kingdom overview. Each case names both the exact balance given to
the original and the expected text in the port. The checks cover 9,999,
10,000, 999,999, one million and two larger balances with truncated
fractions. For example, 1,234,567 appears as `1234567` in the original
and `1.234M` with the HD formatting retained in the port. Each side
must match the released font and the same player's bar across all 50
columns, even when both games show identical pixels.

The kingdom overview cases on `towns` start with zero Mithril. With
the Game Enhancement Mod, the oracle checks the extra icon against
`SMALmith.def` and the zero against the same font. Across all 76×18
pixels, transparent parts must match the original bar, including the
date that extends into the field.

The `help in a town` case in each preset requires four refusals to
demolish buildings without a visitor and two views of Fort help. Compare
the flags and waterfall exactly even in the default mode. A refusal
leaves the town on the same animation frame.

All nine fully built towns in `screens-era` and `screens-released` must
show the spell research introduction followed by the guild. The other
two presets, `screens-classes` and `screens-wog`, must open the ordinary
mage guild once per town. Both spell research views check the
resource strip. The original reports a missing `HD_kRes4.pcx` when `gem_spell_research.erm`
opens window 506 on line 69. In `srm_gm_rebuild`, widget 49 draws 740×22
at (5,556) using the 32×32 `default.pcx`. The original advances by 32
pixels between rows. The first 1,024 source pixels match the fallback,
even when a row runs into the next. On rows 565 through 577 the last
4, 36, …, 388 pixels would read beyond the bitmap. The port skips the
missing picture and leaves the released `srm_bg.png` intact.

The nine town cases in each spell research preset check that background, all
eight amounts in both games and every defined fallback pixel. The report
marks 2,543 original pixels as `undefined`, with the exact bounds. Five
of the 2,548 positions beyond the bitmap are still checked because
the game draws digits over them. The port has no undefined pixels.

The pictures show the options of the four presets and no others: half of them are on in none.
`battlefields.txt` has the battlefields of WoG (option 68). The files `*-era.txt` in `cases/` have
almost every option on, so `--pictures` with these shows the windows of the rest.

Each dedicated window case must produce a picture. The opening must show
the main menu, game type and scenario selection. Dialogs that swap places
fail even if their individual frames match. Each `picture NAME` also
requires the named map frame, even when both games skip it. The report
marks omissions as `missing`, missing or damaged files as `invalid`, and
frames of fewer than `COLORED` colors as `empty`. All three fail. A file
also fails if one picture is in each of its cases (three or more) or
stands for two different windows, since the screen stood still.

Taking and comparing are two steps here, too: the pictures are among the records of
a case (`CASE.NUMBER.pic`), and `--stored` compares them again without a game.
The `run` column tells `pictures.py` which folder holds those frames, including
the separate `FILE-pictures` recordings made with `--pictures`. An
equal picture is kept once for both games. A file needs up to 1 MB for each picture
while it is played and about 0.3 MB after it.

The lists of clicks are in `*.part`, which the files of several presets take in by
the line `like NAME`. The plugin with pictures is `oracle-pictures.era`, compiled from the
same source with `-DPICTURES`; that of all other files is not changed by it.

## Adding a case

A file in `cases/` is one map with one set of rules. Lines before the first
`case` describe it:

| Line | Meaning |
| --- | --- |
| `map field` | An empty map made by `field.py`: two players, land and sea. `map towns` has a town of every kind with and without a fort as well. Or the name of one of Complete's maps. |
| `like screens.part` | The lines of another file in the same folder, here. |
| `pictures windows` | See "Pictures" above. |
| `place 63/9 80/0` | Adds objects (type/subtype) to the map before the scripts start. |
| `random 1` | Both games take the map for one of the random map generator. |
| `preset wog` | The port's modules of `era/tests/wog.cfg`, or `core`. |
| `module wog_chest 1` | One more module. `options.tsv` knows the original's options for it. |
| `released` | What a player gets who installs ERA 2.306: the 15 mods of its list and the options as they are without an options file. The port has the launcher's preset "As released"; an option of the original that this preset does not stand for is a failure. |
| `launcher WoG` | The modules of a preset of the launcher: `WoG`, `Era`, `AdvancedClasses`. |
| `ini Combat Army Info Level=0` | One line of `heroes3.ini` other than the release has it, for both games. |
| `option 42 1` | One option of the original, if `options.tsv` is not enough. |
| `seed 1`, `human 0`, `difficulty 1` | Start values. |

For a `map start` case with `released` and `pictures windows`, the harness
compares all 1,000 option slots before and after the menus. The original
setup has 87 nonzero slots. Options 1 to 4 are on at zero. Opening WoG
Options changes the disabled checkbox 144 from 0 to 2. When the map starts
ERA replaces the WoGify choice in slot 5 and the scripts update other slots.
Every `map start` with `pictures windows` also compares those effective
settings against the read-only window in the port. A file with no map start
case goes straight to saved games in the port.

The `pictures/wog-options-*.txt` cases cover nested checkboxes, all eight
pages, search, bulk edits, restored defaults, setup files and the read-only
window in System Options. The two file cases mount a private `Setups` folder
for each game. A previous setup with the release defaults keeps the original
file picker in that folder. The transfer case saves two changes, unchecks
them and reloads the file. The harness compares all 4,000 exported bytes and
checks the selected options to catch a missed save.

With explicit modules the harness sets every option of the original. What
no module stands for is off. It
loads only the mods that the modules come from, in the order of the shipped
list, and adds the modules for scripts that run whenever their mod is there
(`always` and `everywhere` in `options.tsv`). Options that scripts of the
original change at the start are listed below the cases. The options of the game
itself (Quick Combat, automatic spells, creature information) are those of the
shipped `heroes3.ini`, in both games.

Case names also name the recordings. Use distinct names even after conversion
to lowercase and replacement of spaces and punctuation with dashes. The names
`base` and `start` are reserved for the starting saves.

Each `case NAME` then has:

| Line | Meaning |
| --- | --- |
| `expect-say dialog 4 8` | Require exactly eight popups (dialog mode 4) in each game. Omit the mode to count all dialogs, or use `expect-say window 1`, `choose` or `messagebox` for another kind. Zero checks that a window stays closed. |
| `expect player.7.heroes 2` | Require a final dump field to have this exact value in both games. A missing field or a different result in both games fails the case. Each key can appear once per case. For a script field listed in `state.tsv`, name the field as in `expect state.InvaderTeam.value.0 8`. |
| `setup erm HE0:F10/10/10/10` | Prepares the state, in the original only. The port loads the original's save. Before the first `case` it holds for all of them. `HE*` is the selected hero. |
| `setup date 1 4 7` | Month, week and day. ERA is told too that this day has begun, so that its scripts do not begin it again. |
| `setup luck 0 -3`, `setup morale 0 3` | The bonus of a hero until the next battle, which ERM cannot set. |
| `setup rank 0 7 5` | A skill of a hero up to 5: Advanced Classes keeps Master and Grandmaster beside the game's Expert. |
| `setup sight` | For pictures after granting Scouting. Run the original adventure manager's visibility pass again so both games first show the map with the new skills. |
| `visit 63/9` | The current hero visits the first such object. `visit 63/9 1` the second, `visit 10 12 0` a place. |
| `aivisit 48 63/9` | Hero 48 of a computer player visits, in that player's turn. On the place of another computer's hero it is a battle of the two. |
| `click 63/9 +right` | A click on that object on the adventure map, with `+right`, `+shift`, `+ctrl`, `+alt`. `button 12 +right` clicks on another part of the screen. As in the game, a button tells its window only that it was released, any other part that it was pressed and released. |
| `hover 63/9` | The pointer moves over that object: compares the hint below the map. The player has to see the place. |
| `heroscreen 0 79 105+right` | Opens the screen of hero 0 and clicks on its parts in turn. `townscreen 1 149` does it for a town (`149+hover` only shows its hint there), `meet 0 1 113` for the screen where heroes 0 and 1 meet. `@bank` is a button that a mod adds, by its name in `Data/Buttons`. On the hero screen `@Commander` selects WoG's native button 4445. |
| `battle 0 20 2 12` | The current hero fights one to seven neutral stacks. Give each creature number (0–196) followed by its count. The computer plays both sides. Every action, every change of a stack and every line of text is compared. |
| `quickbattle 0 20 2 12` | The same with Quick Combat switched on in the options. |
| `tables` | Compares the tables of creatures, artifacts, spells, skills and heroes and the text files of the game, as the mods leave them (`tables.h`). Creature growth is random with some options and then differs. |
| `roll 78 wog - wogify.erm:1407 3` | What the draws of that line give in the original, and so in the port, to reach a rare branch. The line has to draw. |
| `intactics 2009 30722` | Click during Tactics placement. Here 2009 passes to the next stack and 30722 ends placement. A following `inbattle` line starts on the first regular turn. A missing placement phase fails the case. |
| `inbattle 100+right 2008` | Clicks in the next battle, each at the next turn of the player's troops: a hex from 0 to 186, a hero (252, 253), or another part of the window. The pointer moves to the hex first and shows its hint. |
| `inwindow 55+ctrl 30722` | Clicks in the next window of a script, by the numbers of its parts in the original's template (30722 or 30725 is OK; a wrong number lists those there are). Another line is for the window after it, also if a click opens that one. If no click closes it, its texts are compared again and it counts as cancelled. |
| `picture NAME` | A picture of the adventure screen as it is now. |
| `picture loading` | At the end of `case map start` with `pictures windows`, capture the loading screen before the first progress mark. See `pictures/loading.txt`. |
| `pointer 700 60` | Moves the mouse pointer, which is at 0,0 in every case with pictures: windows of the right button open beside it. |
| `view 98/0`, `view 15 32 0` | Moves the map to an object or a place. |
| `inrecruit 538+right 532 30722` | Clicks in the next window that offers recruits: 538 to 541 are the creatures, 532 takes all, 30722 buys, 30721 leaves. Such a window without a line closes at once. Only with `pictures windows`; a file with this command uses `oracle-recruits.era`. |
| `inown 2 13+right` | Clicks in the next window of the game itself, as `inwindow` does in one of a script. Only with `pictures windows`. A line without numbers passes over a window. Both drivers reject a list that still has inputs when a window closes. Put the closing control last, including in nested dialogs. In `case map start` both commands apply to the menus before the map starts. Both games must open those windows before leaving scenario selection. See `pictures/menu-released.txt` and `pictures/menu-language.txt`. |
| `inwindow 50,45+hover 295,25` | Move over a point and click another one. With `pictures windows`, either window command accepts screen coordinates in the 800 by 600 image for panels whose controls have no individual widget IDs. |
| `inwindow wait:2600` | In a New Game submenu at map start, both games wait 2600 ms before dispatching an idle message and taking the next picture. With this command the oracle uses elapsed time in New Game, so polling cannot speed up an animation. Other menus and scenarios keep their accelerated clocks. See `pictures/generation-settings.txt`. |
| `endturn` | Until the human player's next turn. Computer players do nothing. |
| `computers` | Play through the next computer turns. At least one computer must finish, and both games must play the same seats in order. With two local players, use `endturn` for the first handoff and `computers 2 3 4 5 7` to require these five seats after the second. The report names the processor time of both games. A port that needs over three times the original time plus five seconds fails. Computers think with random numbers of the game itself, so one early difference changes the rest of the day: read the first lines. A file with this command uses `oracle-mapplace.era`, which also records where the map is in memory: to the computers of the original that is the value of a pile of Mithril. |
| `reload` | Each game saves the current turn, leaves the map and reloads its own save. Comparison includes the on-load scripts and subsequent actions. |
| `reload menu` | With `playermenu` and `pictures windows`, the game opens Multiplayer and Hot Seat and loads its own save from the picker. `hotseat/cases/player-load.txt` moves down from the automatic save to `resume.gm2`. Both files have fixed dates. The replay snapshots use a private extension. |
| `reload classic` | In hot seat the port ends the current script session, writes a Complete save, checks for version 42 and loads the file with the active profile. The original resumes its own save as usual. |
| `experience 0 5000` | A hero gains experience. Both games grant the Commander the change in hero experience when they next check the hero's level. |
| `select 0` | Selects a hero. |
| `activehero 0` | Checks that hero 0 still has the movement cursor and that the underlying map object is exposed. |
| `key F3`, `key 4+alt` | Presses a key on the adventure map. On the other screens and in battle `key:F3` stands among the clicks. |
| `answer yes 2 left` | Answers to questions in turn: `yes no ok cancel`, `left right third fourth fifth` for pictures, or the number of a line in a list, from 0. Without answers it is yes, the first choice or what the script preselects. An answer that a question does not offer is an error. |
| `reply Magic Arrow` | Fills the next `IF:E` window's text field and presses OK. It takes up to 63 bytes in cp1251. A bare `reply` submits an empty line. Without a reply or clicks the window closes with Cancel. Queue `reply` and `inwindow` in the order the windows open. |
| `port-answer 0` | The port's answers, where it asks differently. |
| `port state HenchState 1 1` | Sets the port's own state (a field of `era/state.h`, index, value) that the save cannot carry. |
| `port spy 0` | Reads hero 0’s espionage orders from the original’s w50, w51 and w55–w59. Compares the assignment, days left to travel, successes and today’s attempts after the case. |
| `port landmark 63 57 0 9 0` | The port's state of every such landmark: type, subtype and the values from index 0. |
| `known *text* -- reason` | A difference that is accepted. The case fails when it is gone. |

Every case starts with the mods' settings files (`Runtime/*.ini`) as they were
at the start, so a window that saves options does not change the cases after it.

Right-clicks on widgets pass only the right-button flag to the window.
The modifier keys remain down in Windows. Script 240 checks both the exact
flag and the Ctrl key before returning a banner to the hero. `+ctrl` holds
left Ctrl, `+rctrl` right Ctrl. GEM also takes a banner with left Ctrl.

The case named `map start` is special: it compares the state at the first
turn, and needs no event.

## Reading the result

```
FAIL landmarks / Arcane Tower: 5 triggers, 0 draws, 9 dialogs, 3 values changed
    draw 1..100 of the original is missing in the port: 74 wog - arcane tower.erm:80 in OB(...)/9
    hero.0.attack (was 2): original 4, port 2
    saved by hero::save: 3 bytes differ, those of the fields above among them
```

Draws are matched per function of the game, as listed in `original/draws.tsv`,
and per script or plugin of the original for its rules. An explicit helper
in that table can have a native draw and a corresponding script draw
with the same range. Use whichever comes first in the recording.
For example, the Commander skill roll on load precedes the tie break
at a Power Stone later in the turn. What a function of a library draws
("... - stdlib.erm") counts for the script that ran before it. Some rules of the port get
a handful of numbers ahead (`Era::roll16`) instead of drawing where the original
does. Nothing can be fed to these, and one line names the rules. For a function of
the game only the first fault is shown, since the later ones follow from it. Draws
that choose a sound or an animation do not count. A plugin's draws carry the
plugin's own function names, if its map lies beside `H3era.dbgmap`. State is compared by field name
first. Then the complete saves are compared byte by byte, so a value that
`port/dump.cpp` does not know still shows, with the function that saves it.

The `OW:R7` rows of `state.tsv` record all eight signed Mithril balances
in the original's `.wog` file. The observer copies the table read by
`OW:R` without executing any scripts. `cases/bank-mithril.txt` checks
that a balance below zero survives a reload and goes to the recipient
of Transfer All, just as a positive balance does.

The original's `.wog` file also records the six visible Commander skills.
The importer also reads the seventh rank, Magic Resistance (`CO:S6`),
from the `NPCS` block of the same original game save. It checks the
WoG header, the preceding MP3 tag and every hero number. This lets
`classes-general.txt` set Magic alone with `CO:S4/3`. The level window
then shows the General's base 5% resistance. The importer takes the prior
hero experience (`CO:X0`) from that block too. A change to this baseline
can produce a negative Commander award even when the hero stays at the
same level, as in the retreat in `pictures/commander-abilities.txt`.
That case and the Brute check the survival flag in the same record.
The gear case reads stored health and damage. Changing the level alone
with `CO:X2/9` leaves the two values at 40 and 12 until the hero's
next level check. The ring raises them to 50 and 15 on the sheet.
The original adds Power Stone gains to the four primary values directly.
The importer subtracts the starting values, including WoG 51's higher
speed, to compare the gains in `pictures/commander-stones.txt`.

`build/oracle/runs/FILE/original` and `.../port` hold for each case the records
(`CASE.records.gz`), the original's saves, the port's dumps of both states (`zcat`), in `CASE.stopped`
why a game stopped, and in `CASE.run` what was left of it.

The port keeps some differences that no player notices, such as the order of dice.
`era/parity/accepted.tsv` lists them. If the harness sees one, the last column of its row,
"seen in", says where: `file / case: difference` as in the output, with `*` for
any text and ` || ` between several, as in `landmarks / *: draw 1..100 of the port is not
in the original: *arcane_tower*`. Such a difference is shown as "accepted", and a case with
no other one is ok. A round of all files ends with the rows that it saw and those that
it did not see any more, and with a sum: the cases that agree, those that differ, and those that
were not played to their end in one of the games. The last count for neither of the others. The
older records of a case are deleted before it is played, so a game that does not start leaves nothing to compare.

`round.tsv` has the outcome of the last full round: for each file how many of its
cases agree, how long it took in both games, and what differs. A later round can be
held against it.

A case shows 40 differences (`--limit`) and two values of each kind; `--limit 0` shows them all.

A question that the case has no answer for gets the usual one. The window of a new level
cannot be left without a skill, so it gets the first, with or without a third class, and that of a
commander is closed with OK, as the original takes the first skill even then. When it comes back
for the third time in one event, the case stops and fails with "no answer for:"
and the question. Both observers stop at 24 MiB of records per
case. The port records longer caller chains. For an original recording with
more than 49,152 draws, its allowance increases to 512 bytes per expected
draw up to 128 MiB. The limit is set before playing, independent of the
number of draws the port makes. A two-level 252 map needs this at startup.

## Random maps

```sh
nix develop --command cmake --build build --target EraGenerator
python3 era/tests/oracle/random_maps.py                  # 42 maps: seven sizes, one or two levels, three kinds of water
python3 era/tests/oracle/random_maps.py '252-*' --seeds 3
python3 era/tests/oracle/random_maps.py --dwellings 36-1-dry-1
python3 era/tests/oracle/random_maps.py --banks 36-1-dry-1
```

The generator can be compared to the last byte, because it uses nothing but the request, the
tables and `rand()`. The original (`original/generator.c`, a plugin of its own) makes the maps in
place of its main menu, with all mods of the release, and keeps every number with the address of
the call. The port (`port/generator.cpp`, target `EraGenerator`) makes them with the scripts of the
preset "As released". Both games read the selected time in the generator's
constructor, use it for the one call to srand and write it into the map.
The comparison includes the seed printed in the description. The port
generates its own numbers. Each must match the value
and caller in the release recording, beginning with the first draw.
The observer rejects an extra reseed or town choice, including the
temporary zones used when placing water.

With `--dwellings`, both games get the extra single and four-unit dwellings in
`dwellings.json`. The original must register the pictures and treasures for
17/301 and 20/302 before the maps can agree. Recordings for this fixture
stay in `random-maps/dwellings` and depend on the fixture contents.
The separate `--banks` comparison requires both the object and treasure rows for
the bank 16/303 in `banks/extra.json`. It keeps its own `random-maps/banks` reports.

Run `python3 era/tests/oracle/oracle.py era/tests/oracle/banks/bank-rewards.txt`
to play through a custom stockpile. Both games roll the bank on the initial map,
reload it for a visit, fight the guards and visit the empty stockpile. The check
requires the custom question, victory and empty-bank messages in both games.
The book in the backpack teaches no spells. Equipping it lets the hero learn
Magic Arrow and Ice Bolt. Basic Wisdom also unlocks Lightning Bolt, a level 3
spell under ReMagic. Each case checks both learned and castable spells.
Pass `era/tests/oracle/banks/menu-bank-export.txt` as a second argument to
compare the JSON files written from those same messages and prize settings.

A map interrupted in the original has no equality verdict. The generator
reports the first access violation as a diagnostic and lets the game handle
it. A restart must provide the same ordered tables, including duplicate
rows. The comparison uses the plugin addresses of each process separately.
For example, the original stops in 252-2-dry-1 after 1,323,268 draws in
the river search. Use `--seeds 2 252-2-dry-2` to check a completed map of
this size and kind. The interrupted request remains part of the full run.

To test the WoG river guard separately, run
`python3 era/tests/oracle/random_maps.py --after-fault 252-2-dry-1`.
This requires a fault recording. It checks every recorded draw's value,
caller and the treasure selections up to the interruption. The port
must then finish the map and produce readable tile and
object tables. It cannot certify equality past the original fault.

For the full set with the interrupted seed checked separately, run
`python3 era/tests/oracle/random_maps.py --seeds 2 --verify-river-fault`.
It requires exactly the access violation at 0x549BD8 on seed 40 after
1,323,268 draws. It runs the survival check above on that map and the
ordinary full comparison on all other maps. Any other interruption fails.

Add `--summary build/generated.json` to preserve the requests, seed and draw
counts, SHA-256 of the normalized draw input, generated numbers, treasure
choices and unpacked maps, the object counts and build identities. Each
`NAME.rolls` contains the port's own 32-bit numbers in order. The summary
checks these against the original's values again without using the cursor
that tracks matching callers. If the original crashed, the port's stream
and choice table continue to the end of generation. Each completed comparison
requires an intact tile and object table. The interrupted seed records its
fault, the available original input and the resulting map from the port.
The summary is written only on success. Use a separate path per run and
object fixture.

To test a large map in play, keep the same map input in both games.
These six cases start at the initial position, run all seven computer
turns, then load the save and play another day. They cover the released
options and a second combination with the core rules and object media.

```sh
python3 era/tests/oracle/random_maps.py --seeds 2 252-2-dry-2
python3 era/tests/oracle/oracle.py --jobs 1 --outcomes --report build/large \
  era/tests/oracle/large/*.txt
```

The `map generated/NAME.h3m` directive reads the original generator's
output in `build/oracle/random-maps/original`. Use `random 1` for the
rules to see the random map directory. These tests are separate from
the four standard suites because they need a completed map. To check a
revised port, compare the two large-map reports with `outcomes.py` too.

The result of the generator check has this form (illustrative numbers):

```
ok   412 treasures, the same in both
FAIL 72-1-dry-1: made, 41230 numbers, 900 ms and 700
     number 5120 of 41230: the port asks in type_random_map_generator::createRoads
         5119 5477e0 type_random_map_generator::place_block: 17
       > 5120 546979 type_random_map_generator::createTreasureObject: 23011
```

The first lines compare the list of treasures and the table of objects. Then each map has one line.
A number that another function asks for ends the comparison of that map: what the port did just before
is wrong. `original/generator.tsv` has the port's functions for each call of the original. If all
numbers are used in the same places, the unpacked files must be equal. A byte that differs is named by what it
belongs to: a square, a line of the table of objects or an object with its place. Both games must write the same header, including the WoG format number (51)
and player flag, and the same seed in the description. Both games must also agree when
no map is possible. Missing answers, incomplete object tables and interrupted recordings fail the run.

Each side records the treasure pool in `NAME.pool`. Every successful prototype draw records
the random number index, zone, value range, placement flags, definition index, local value and
total weight so far as eight little-endian 32-bit integers. A definition of −1 marks the final
weighted draw. This catches the first different candidate even in a long sequence of requests
from the same function. The report resolves each definition through `original/choice.tsv`.

RMG_CustomizeObjectProperties moves the scroll selection call out of the game image. A recording
can identify it only when a single unnamed caller consistently follows the treasure choice and
the original site is absent. The port must still request the same draw in the scroll function.
The map comparison checks which scroll was placed.

These cases use fixed player counts and the released settings. The original sometimes reads
uninitialized memory. Its recorder clears the first Keymaster's Tent color and the town flags of
the test and water zones so the input is reproducible. The ERA generator in the port sets those
fields itself. Its recorder leaves the allocator and the generator's memory alone.

## Does it notice errors?

`oracle.py --breaks` changes the rules of `breaks.tsv` one by one in a copy of
the port's scripts. Each named case must pass with the ordinary package and
show a difference with the changed one. A stopped game or a script error
fails the check. The rules include a draw made by the Advanced Classes bonus
table, even though its value never appears in the window.

The harness also ran against the port at 6b35ce3a7, which had two known errors:

- Wogify's odds: `map-start` reports 659 rolls of `Era::placeLandmarks` that the
  original does not make, and as missing the rolls of `78 wog - wogify.erm`
  lines 1407 (144 times), 1408, 1409, 1427 and 1333.
- Bad luck without option 767: `battles / bad luck` reports the missing roll
  1..12 of `luck::PlayLuckOrUnluckAttack` in Game Bug Fixes Extended and the
  damage that differs after it (299 creatures left against 298).

Both reports are gone since the rules were corrected.

## What it cannot see

- The original's script variables have no counterpart in the port. The report
  names every one that changed. It compares the effects of orders for the spies a case names.
- How a window looks, except with pictures: its texts and what a right click on its
  parts says are compared. A window without `inwindow` or `answer` closes at once and counts as
  cancelled.
- What a plugin draws into a box of the game after the harness has read it: the four values above
  the text of an artifact, and the words below the picture of a Commander's skill. Where the port
  shows more only in one of these, a line says so and the case can still agree.
- The relative order of draws from different queues between one dialog or
  battle action and the next. The order within each queue is compared.
- A tactics phase with the presets `wog` and `core`: both switch on WoG option 218, which
  gives speed for the Tactics skill instead of the phase, in the original too. Only
  a file without a preset can test one (`tactics-placement.txt`).
- Hints that no case moves the pointer for.
- The help of buttons that a plugin adds, as part of a window. A click with
  `@NAME+right` shows and compares it.
- Which objects on the map are animated and how the replay looks on screen.
  The comparison checks the saved replay itself, including the order of moves,
  changes in visibility, changes of ownership for option 879 and the data used
  to undo each erased object. It checks the resulting map after hot-seat replay
  and skips the intermediate animation frames.
- What a script keeps in its own variables and the port in `era/state.h`, apart
  from commanders, the experience and banners of stacks, the contents of the two
  new chests, the stock of limited mines (option 755), the ranks above Expert
  and the variables that `state.tsv` names:
  those are taken over before each case and compared after it.
- Experience that still awaits a level check after the first day. Map start
  compares the Commanders before that check. Before each subsequent case the
  original checks the levels of the computer players' heroes and the port
  takes over their Commander records.
- The rest of the port's own state is empty after loading an original save, unless
  the case sets it. Rules that remember something from the map start need
  `port state`.
- With pictures of windows, a film that opens and closes at once can stop the game in its film library
  (BINKW32.DLL+54DF, the thread that reads the file). The original has the same library.
- Sounds, and pictures outside of the files for them, except that a text names those inside it. The original runs without the HD mod, so its messages
  about missing pictures named `HD_*` are left out.
