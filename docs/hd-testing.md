# Testing the game

The game can play a script instead of a person. A script presses keys,
clicks at screen pixels, waits for windows, and writes the screen, what
the display shows of it and pieces of game state to files. A runner starts
the game for each script in a private copy of the installation and compares
what the script wrote with approved references. One command builds the game
and runs it all.

[Quick start](#quick-start) · [Scripts](#writing-a-script) ·
[Saved games](#saved-games) · [Suites](#suites) ·
[References](#references-and-approval) ·
[The HD mod](#comparing-with-the-hd-mod) · [Runs](#what-a-run-does) ·
[Several copies](#several-copies-by-hand) · [Gaps](#known-gaps)

## Quick start

Tell the runner where your copies of the game and of the HD data are,
once, in `~/.config/homm3/tests.toml`:

```toml
install = "/path/to/a/copy/of/the/game"      # never your only copy
hd-data = "/path/to/_HD3_Data"
references = "/path/to/the/approved/references"
hd-references = "/path/to/the/HD/mod's/pictures"  # optional
work = "~/.cache/homm3-tests"               # prefixes and results
```

The environment variables `HOMM3_TEST_INSTALL`, `HOMM3_TEST_HD_DATA`,
`HOMM3_TEST_REFERENCES`, `HOMM3_TEST_HD_REFERENCES` and
`HOMM3_TEST_WORK`, or the options of the same names, override the file.
Without `hd-references` nothing is
[compared with the HD mod](#comparing-with-the-hd-mod), and the runner
says so. Then, from the root of the tree:

```sh
nix run .#check                       # build the C++17 game with the
                                      # test driver, run every suite
nix run .#check -- hd                 # one suite
nix run .#check -- --only 'hd/1024x768-32/*'
nix run .#check -- --full             # both compilers, the editors,
                                      # every suite with both games
nix run .#gametest -- approve hd      # approve what the last run made
nix run .#gametest -- compare-hd      # compare the last run's pictures
                                      # with the HD mod's again
nix run .#gametest -- clean           # delete old results
```

`check` ends with a table:

```text
suite                   tests  passed  failed unlike HD  skipped  pictures    as HD
unchanged (cxx17)           6       5       1         0        0         1        -
hd (cxx17)                 25      21       0         4        0         0    41/48
```

Above it stand the commit and the time each game was built.
`pictures` counts new and changed pictures waiting for approval,
`unlike HD` the tests whose only fault is a picture that differs from the
HD mod's, and `as HD` how many of the files compared with the mod's are
as the mod's. The runner prints where the index of the pictures is. The
check fails while a test failed or is unlike HD.

Quick mode builds only the C++17 game with the driver
(`build/test-cxx17`). Full mode first builds the game and both editors
with both compilers, as `nix run .#cxx17 -- all` and `nix run . -- all`
do, then the game with the driver with both compilers (`build/test-vc6`
too), and runs every suite with both games. Builds treat warnings as
errors, run under `nice` and one at a time.

## The test driver

The driver is compiled in with the CMake option `HOMM3_TEST_DRIVER`
(off by default; without it the code is absent). It acts only when the
environment variable `HOMM3_TEST_SCRIPT` names a script; otherwise every
hook returns at once and the game behaves as without the option.
`HOMM3_TEST_OUTPUT` names the folder it writes to.

With a script:

- The desktop's keyboard and mouse are ignored. The driver's keys go
  through the window procedure as Windows sends them; its mouse events
  enter the game's input queue where the window procedure puts them, in
  screen pixels, whatever the presenter does with the picture.
- `GetKeyState` sees the keys and buttons the driver holds, so code that
  asks for Shift or Ctrl directly sees them too.
- The game's clock, `GameTime::Get`, counts virtual milliseconds: one
  for each pass through the message pump (`Process1WindowsMessage`).
  Fades, animations, timers, double clicks and the random seed the game
  takes from the clock repeat exactly under any load. A loop that reads
  the clock 100,000 times without pumping messages moves it on by one
  millisecond; the log says when that happens. The pump does not
  pause for an idle game (`Sys.CPU.SmartReduceUsage`) while a script
  runs. Drawing takes no virtual time, so `UI.AdvMgr.HigherFPS = 2` turns
  the smooth walk on with the first step a script takes, every time.
- The driver reads the next line of the script whenever the game asks
  for input (`inputManager::GetEvent`) and finds none queued. It goes
  on until a line makes it wait. An input command becomes steps, one
  event each; a step reaches the game on the next pass through the
  message pump, and the next step waits until the game has taken it and
  asks for input again.

## Writing a script

Scripts live in `tests/game/scripts/<name>.test`. One command per line;
`#` starts a comment. Coordinates are screen pixels: on a screen larger
than 800 x 600, the 800 x 600 screens are centred.

| Command | What it does |
| --- | --- |
| `wait window CLASS [timeout MS]` | Wait until the top window is of the C++ class `CLASS` (as `dump windows` names it) and the game asks for input. |
| `wait idle [MS] [timeout MS]` | Wait until the game has asked for input, with none queued, for `MS` virtual milliseconds in a row (default 100). |
| `wait time MS` | Let `MS` virtual milliseconds pass. |
| `key CHORD...` | Press and release keys. A chord is a key or keys joined with `+`: `key n`, `key ctrl+s`, `key shift+tab esc`. |
| `keydown KEY`, `keyup KEY` | Press or release one key and keep it so. |
| `type TEXT` | Type letters, digits, spaces, `-` and `.`; capitals with Shift. |
| `move X Y` | Move the pointer. It starts in the middle of the screen. |
| `click X Y [right\|middle] [shift] [ctrl] [alt] [hold MS]` | Move, press and release a button, with modifiers held around it and an optional pause between press and release. |
| `press X Y ...`, `release X Y ...` | The two halves of a click. After a release Windows reports the pointer's place again, and so does the driver: the game then looks at what lies under it now. |
| `wheel X Y NOTCHES` | Move the pointer and turn the wheel; positive is away from the player. Only the HD edition takes the wheel and the middle button. |
| `setup ...` | Put the running game into a state (below). |
| `dump frame NAME [mask X Y W H]... [layout-mask X Y W H]...` | Write the screen buffer to `NAME.bmp`, with the masked rectangles black: for parts that differ in every run, such as the time a file was saved or the tavern's film. A `layout-mask` counts from the corner of the 800 x 600 layout in the middle of a larger screen, where the game's own windows stand, so one line fits every screen size. |
| `dump screen NAME` | Save what the display shows to `NAME.screen.bmp`: the picture after the window has scaled and filtered it ([below](#what-the-display-shows)). |
| `assert absent X Y W H RRGGBB`, `assert present ...` | Fail the script when a pixel of the rectangle has the colour, or when none has. The script goes on and ends with exit code 1. |
| `include NAME` | Read the lines of `scripts/NAME.test` here. The runner expands this. |
| `saved-game NAME` | Go from the start to the map of the saved game that `scripts/saves/NAME.test` makes ([below](#saved-games)). The runner expands this. With `list` behind the name, go only to the list of saved games the file should be in. |
| `saved-revision N` | In a script of `scripts/saves`: mark the saved game made as one of an earlier revision of the format. The runner does it. |
| `dump windows NAME` | Write the windows, bottom to top, and the managers to `NAME.txt`. |
| `seed N` | Seed the game's random numbers now. |
| `map-seed N` | Give every random map made from now on this seed instead of the time ([below](#random-maps)). |
| `log TEXT` | Write a line to the driver's log. |
| `quit [CODE]` | End the game with an exit code (default 0, or 1 after a failed assertion). |

Keys: `a`-`z`, `0`-`9`, `f1`-`f12`, `esc`, `enter`, `space`, `tab`,
`backspace`, `up`, `down`, `left`, `right`, `home`, `end`, `pageup`,
`pagedown`, `insert`, `delete`, `kp0`-`kp9`, `kpplus`, `kpminus`,
`shift`, `rshift`, `ctrl`, `alt`, `minus`, `equals`, `comma`, `period`,
`slash`, `backslash`, `semicolon`, `apostrophe`, `grave`, `lbracket`,
`rbracket`. Alt only changes the keyboard state: keys pressed while it
is held arrive as system keys, as in Windows, and the game never sees
Alt itself.

`setup` changes the game directly, for states a script could only reach by
long play. The hero is the one visiting the open town, else the one
selected on the map; creatures, artifacts, slots and towns go by their
numbers in the game.

| Setup | What it does |
| --- | --- |
| `setup town TYPE` | Give all the player's towns this type; a town then has every building when it is opened. |
| `setup artifact ID SLOT [SPELL]` | Put an artifact on the hero's doll; `pack` for the slot puts it in the backpack. SPELL is a scroll's spell. |
| `setup army SLOT CREATURE COUNT` | Set a stack of the hero. |
| `setup garrison SLOT CREATURE COUNT` | Set a stack of the open town's army. |
| `setup class CLASS` | Give the hero another class (0 Knight, 2 Ranger ...), for windows that depend on it. |
| `setup place CLASS [DATA]` | Make the open ground under the selected hero a place of this class of map object (2 Altar of Sacrifice, 100 Learning Stone ...), which `key space` visits. It looks like the ground. DATA is the map cell's own word for the object, such as a Witch Hut's skill. |
| `setup skill SKILL LEVEL [HERO]` | Raise a secondary skill of the hero, or of any other by number, to this level (1 to 3). |
| `setup mana POINTS` | Set the hero's spell points. |
| `setup move X Y LEVEL` | Take the selected hero to free ground elsewhere on the map (LEVEL 1 is underground), which uncovers it there. |
| `setup see LEVEL` | Uncover all of this level of the map (0 or 1). |
| `setup foe HERO X Y LEVEL` | Take another player's hero there. |
| `setup claim TOWN` | Give the player a town, by its place in the map's list, that nobody's hero visits. |
| `setup offer PLACE HERO` | Put a hero nobody has into the tavern's first (0) or second (1) place. |

Only our game knows `setup`, so use it in a script that makes a
[saved game](#saved-games): then the HD mod can go on from it too, and the
test's pictures can be compared with the mod's.

The driver checks the whole script before the game starts. The game
exits with 0 when the script ends or quits, 1 when an assertion failed,
2 for a script it cannot run and 3 when a wait ran out (120 virtual
seconds unless the line says otherwise). On a failure the driver also
writes `failure.bmp` and `failure-windows.txt`. `driver.log` lists each
step with the pump pass and the virtual time:

```text
[502 502] frame main-menu (TMainMenu on top)
[507 507] window TGameTypeWindow
```

A typical script waits for a window, lets it settle, dumps, acts:

```text
wait window TMainMenu
wait idle 500
dump frame main-menu
key n
wait window TGameTypeWindow
wait idle 500
dump frame new-game
quit
```

Two clicks at the same place within 400 virtual milliseconds are a
double click, as for a person; put a `wait idle 500` between clicks that
must stay single. To find a window's class, `dump windows` and read the
file.

Start a scripted game with `include common/to-map`. It reaches the
adventure map of the scenario Arrogance and seeds the random numbers
twice: in the main menu, since the scenario window draws the random
towns when it opens, and just before Begin for the heroes, the monsters
and the rest. The player then starts in the Castle Highcastle with
Sorsha, a knight without a spell book, 16 Pikemen and 5 Archers; the
Peasants south-west of the town attack her at once. A script that needs
something else uses `setup`. A suite's `maps` in `suites.toml` names the only
scenarios the private copy keeps, so the list starts on that scenario
whatever order a feature gives it; `maps = "all"` keeps every map.

`nix run .#gametest -- try FILE --game GAME [--variant SUITE/VARIANT]`
runs one script, compares nothing and keeps what it wrote.

Every 32-bit picture also fails its test when it shows pure cyan, the
sprites' transparent colour, which the game draws on purpose in one place
only: HD's frame round the battle queue's cell of the stack under the
pointer (`hdq_sel2`; its own transparent colour is magenta). A variant's
`key-colour-areas` in `suites.toml` names the rectangles where the colour
is allowed. At 16 bits ordinary colours near cyan round to it, so only an
`assert` looks there. Pictures of the display are not searched: filters mix
colours of their own.

### Saved games

A test that needs a state no short play reaches is two scripts. One, in
`scripts/saves`, makes a saved game and is played by our game only; the
other goes on from it and can be played by the HD mod too:

```text
scripts/saves/altar.test            scripts/altar.test
  include common/to-map               saved-game altar
  setup artifact 19 0                 key space
  setup place 2                       wait window type_sacrifice_window
  include common/save-game            dump frame altar
          |                                   ^
          |  our game                         |  our game, every variant
          v                                   |  the HD mod
     saved-games/altar.GM1  ------------------+
```

The runner plays a script of `scripts/saves` once in each run, before the
tests that name it, with the game under test, the HD data, 800 x 600 and the
16-bit mode of the suite `saves`. It keeps the file in the results as
`saved-games/<name>.GM1` and gives it to the test's private copy of the game
as `GAMES\prepared.GM1`, the only saved game there: the list of saved games
then opens with it selected, whatever folder the HD edition saved it in.
When a saved game is not made, the tests that need it fail and say so.
The suite's `script-maps` name the scenarios of a script that needs others
than Arrogance; its test in another suite has its own `maps`.

`saved-game mod/NAME` loads a game the HD mod itself saved: the one it wrote
at the end of its recording of the test `NAME` (`include common/save-game`),
kept as `saved-games/mod/NAME.GM1` beside the mod's pictures. Without that
file the test is skipped.

`common/load-game` loads it, seeds the random numbers, since loading takes
some, and puts the pointer at 400,300. The map is that of the first day,
centred on the hero or the town that was selected. A town's new buildings
(`setup town`) are built when it is first opened, so the script that saves
opens it and answers the greeting of its special building, which comes once.

```sh
nix run .#check -- saves          # make all of them; the last lines of the
                                  # run name the folder
nix run .#gametest -- try tests/game/scripts/altar.test \
    --variant hd-town/800x600-32 --game GAME    # makes its saved game first
```

### Random maps

After `map-seed N` a new random map is the same in every run, and the
runner keeps its file as `random-map.h3m`, like a picture: unpacked it
must hash to the approved one, and equal the file
`<hd-references>/<set>/<test>/random-map.h3m` that the HD mod made from the
same seed. Only the map's name is left out, which holds the time, and eight
bytes of nothing that HD+ writes behind the map's end. `include
common/to-random-map` goes from the start to the map; the choices are
those of `UI.Ext.ScenarioMgr.Settings` in the variant's settings.

The HD mod asks for its tournament rules at Begin; its script player answers
with Enter, which leaves them all off.

### What the display shows

`dump frame` writes the game's screen buffer, which is the same in every
graphics mode of one colour depth. What a mode, a filter or a window makes of
it is only on the display. `dump screen NAME` saves that: all of the virtual
display at its own size, with the black bars, the window's frame and menu
and the pointer. Use it for the [graphics modes](hd-graphics.md), and
`dump frame` for everything the game draws.

The game cannot read the display, so the driver and the runner take turns:

```text
driver, in the game                     tools/gametest.py
waits until the window has drawn
the last picture
creates NAME.screen-request ----------> sees it within 50 ms
waits, the game's clock stands still    waits until the display has not
                                        changed for 0.4 s
                                        writes NAME.screen.bmp
goes on <------------------------------ deletes NAME.screen-request
```

All these waits are in real time, about half a second together. The script
ends with exit code 2 and the reason in `driver.log` when

- the window has not drawn the picture within 60 s;
- the display still changes after 30 s (`the display never showed the same
  picture for 0.4 s`);
- nobody answers within 60 s, as when the game is run without the runner.

`try` answers too. A picture of the display is approved, compared and shown
in the index like any other; its file is `NAME.screen.png`, so a frame may
have the same name. The runner takes size, depth and channels from the
header of the display's X window dump. A variant's `screen-masks` in
`suites.toml` are rectangles `[X, Y, W, H]` of the display that are saved
black, for what depends on the machine's speed: the counter of
`Graphics.OpenGL.ShowFPS`. How exactly a filter's colours repeat depends on
the graphics driver, so approve the OpenGL ones on the machine that runs the
tests.

## Suites

`tests/game/suites.toml` lists the suites. Each runs its tests once per
variant; a variant names the size of the virtual display and, with the
HD data folder, the values written to the player's settings file
(`_HD3_Data/Settings/sod.ini`).

A variant's `tests` are the only tests it runs, and its `hd-reference`
names the pictures of the HD mod it is compared with. `hd-files` names files
of the HD mod, beside its data folder, that are copied beside the game:
`HD_VGL2.dll`, from which the OpenGL filters 9 and 10 are read. It is not run.

| Suite | Proves | Does not prove |
| --- | --- | --- |
| `unchanged` | Without `_HD3_Data`, every scripted screen and window list is identical, pixel for pixel, to what the reference engine build shows. | That unscripted screens are unchanged, or anything about sound, video timing or the network. |
| `hd` | With `_HD3_Data`, the scripted screens at each size and colour depth are the pictures a person approved, and, where the HD mod was recorded, the mod's outside the accepted differences. | That a screen nobody recorded on the mod looks like the mod's: approval says someone looked. |
| `advmap`, `combat`, `hd-options` | The same for the adventure map on one and on sixteen threads, the battle, and the options that are off in a fresh installation. | The same. |
| `random-maps` | Random maps from fixed seeds, ordinary and mirrored, are the HD mod's to the last byte; the set-up window pairs the seats of a mirrored map; a mirrored map is saved, loaded and played for a week. | Other templates and seeds, and that the game played on the map goes as in the HD mod: the runner does not compare saved games. |
| `saves` | The saved games the other suites need can be made. Runs by itself only when named. | That what they hold is right: the tests that load them show it. |
| `hd-town` | The same for the HD features of the town, hero and trade windows, played with clicks at 800 x 600, most of them from a saved game. | What needs a second player: refusals out of turn, chat from others, allied Castle Gates. |
| `gdi` | What the display shows in modes 1, 2 and 5, in full screen and in a window, with each filter of modes 2 and 5. | Other sizes and scales than 1024 x 768 on 1600 x 1200 and, for mode 5, 800 x 600 on 1200 x 900. |
| `opengl` | The OpenGL modes 3 and 6 run with their filters and versions of OpenGL, the game draws the same screens, and the display shows each filter as approved. | The same picture from another graphics driver. `driver.log` says `shown with GDI` when the display has no OpenGL. A filter the graphics driver refuses is drawn as another one; the script fails then, with the driver's reason in the log. |
| `shots` | Nothing: it has no tests. Its variants are the screen sizes and settings of the [pictures of the launcher and the game](../launcher/screenshots/README.md), whose scripts lie in `scripts/shots`. | Anything. Nothing is compared, and `check` passes it over. |

### The reference engine build

The `unchanged` suite's references come from `engine-complete-4.0` with
only the test driver commits, which carry nothing of HD so that they
apply to that branch unchanged. To record them again, for instance after
adding a screen:

```sh
git worktree add ../h3-test-base -b hd/testkit-base origin/engine-complete-4.0
cd ../h3-test-base
git cherry-pick <the driver commits>
nix develop -c sh -c 'cmake -S . -B build/test-cxx17 -G Ninja \
    -DHOMM3_CXX17=ON -DHOMM3_TEST_DRIVER=ON -DHOMM3_WARNINGS_AS_ERRORS=ON \
    -DHOMM3_MSVC_DIR="$HOMM3_MSVC_DIR" \
    -DHOMM3_MSVC_OVERLAYS="$HOMM3_MSVC_OVERLAYS" \
    && nice -n 19 cmake --build build/test-cxx17 --target Heroes3 -j 6'
cd -
nix run .#gametest -- record unchanged --game ../h3-test-base/build/test-cxx17/src/Game/HEROES3.EXE
```

`record` runs the suite and makes everything it wrote the references,
dropping references the scripts no longer make. The scripts are this
tree's; the driver branch needs a new commit only when a script of the
suite uses a command its driver does not know (it has no `setup`, no
wheel and no `dump screen`).

## References and approval

References live outside the repository, since they show the game's art:
`<references>/<suite>/<variant>/<test>/<name>.png` for pictures and
`.txt` for state. `tests/game/references/<suite>.tsv` in the repository
lists each with its SHA-256 and, for a picture, the screen format the
hash covers (size, bits, channel masks). A picture's hash covers the
screen buffer's own pixels, so a 16-bit and a 32-bit picture never
compare equal; the PNG holds them at 8 bits a channel and rebuilds the
exact pixels.

After a run the runner writes `index.html` in the run's results folder
with every new and changed picture: the reference, this run's picture
and their difference (the reference darkened, changed pixels in
magenta). A changed picture fails until it is approved:

```sh
nix run .#gametest -- approve hd                    # everything new or changed
nix run .#gametest -- approve hd 'hd/800x600-16/start/*'
```

Approval copies the pictures into the references folder, drops those the
scripts no longer make and rewrites the manifest; commit the manifest
with the change that made the picture change. A run whose reference file
does not hash to the manifest says so in the index ("not the approved
one").

## Comparing with the HD mod

The HD mod itself can play the scripts, and its pictures are the
reference for what our HD edition should look like. The folder
`hd-references` holds one set for each size and renderer mode it was
recorded in:

```text
index.tsv                      what was recorded, how and when
1024x768-mode5/map-windows.txt      the files of `start`
1024x768-mode5/adventure-map.png
1024x768-mode5/combat/battle.png    the files of any other test
1024x768-mode6-on-1600x1200/        a display larger than the game's screen
```

A variant with `hd-reference = "1024x768-mode5"` has each picture and
window list compared with the file of the same test and name. A picture is

- **identical**;
- **identical outside accepted differences**: every different pixel lies
  in a rectangle that `tests/game/hd-accepted.toml` accepts for it;
- or it **differs**. The runner prints the number of pixels, the largest
  difference of a colour level (0 to 255) and the largest regions, and the
  test is `unlike HD` when it has no other fault. One or two levels on many
  pixels of a filtered picture are not to be waved through: the filters
  equal the mod's to the last level, so a small step means that something is
  added, rounded or scaled in another order.

`index.html` lists every file with its verdict, and below, for each one
that is not identical, our picture, the mod's and their difference: the
mod's darkened, different pixels magenta, those in an accepted rectangle
green, and each accepted rectangle with its pixels and its reason. Files
without a counterpart are listed too. Window lists are compared line by
line.

An accepted difference names the pictures, the rectangles and why:

```toml
[[pictures]]
files = ["800x600-mode*/town-keys/tavern.png"]
areas = [[271, 103, 258, 122]]
reason = "The tavern's film, which plays by the real clock."
```

Accept what the clock decides (animation, films) and what our game does
differently on purpose. Do not accept what is still to be fixed; the check
stays red until it is. After a change of the file

```sh
nix run .#gametest -- compare-hd                         # the last run again
nix run .#gametest -- compare-hd FOLDER 1024x768-mode5   # any folder of
                                                         # pictures laid out
                                                         # like a set
```

compares again without running the game.

The sets `...-on-1600x1200`, `...-on-1200x900` and `1024x768-mode1` hold
pictures of the display for the scripts `opengl-filters`, `gdi-filters` and
`window`. These stay on the menus, where nothing moves and no chat line
covers the picture. The mod shows nothing in modes 2 and 4 under Wine, so there are no pictures to
compare for those. Its display was saved without the Windows cursor, which
ours has.

The mod's pictures are only worth something while both play the same
script: a changed step, or another seed, needs the mod recorded again. The
mod runs by the real clock, so an animated object shows another phase in
every recording.

The mod plays a test with a [saved game](#saved-games) from the file our
game made, a copy of which is kept as `saved-games/<name>.GM1` beside the
sets. When this run's file is another, the runner adds a note with the number
of bytes that differ. Up to a few hundred are not another game: a town's
places for spells it does not have hold whatever was in memory. More mean
that the state has changed and the mod must be recorded again.

## What a run does

For each test and variant `tools/gametest.py`:

1. makes `<work>/results/<run>/<suite>/<variant>/<test>/install`, a private
   copy of the installation with the built game as `HEROES3.EXE`. Files of
   1 MB and more are hard links; smaller ones, every map and save among
   them, are copied, so that nothing written in a run's folder reaches
   the installation. With HD
   on, `_HD3_Data` gets hard links to `Common`, `Compability`, `Lang`,
   `Packs` and `Templates` and a copy of `Settings` with the variant's
   settings file; HD's own programs are left out;
2. takes a Wine prefix from a pool of four (`<work>/prefixes/w0`-`w3`).
   The pool shares one template, made once with `wineboot`: its Windows
   folder is hard links, and its registry is copied fresh before every
   run, so every run starts from the same preferences (no intro, the
   first start done, full screen);
3. starts its own `Xvfb` of the variant's size;
4. runs `wine HEROES3.EXE` under `nice` with the script, with a time
   limit (300 s, `--timeout`), and saves the display when the script asks
   for it;
5. ends every process of the prefix, the Wine server included, and the
   display, whether the game quit, crashed or hung;
6. keeps saved games the run wrote (`out/games`, in their folders), deletes
   the install copy, compares, and, when the test passed, deletes the folder
   but for the pictures the index shows beside the HD mod's. The saved games
   made for tests stay in the run's `saved-games`.

Sound is off three ways, and none may be dropped: the prefix has no
audio driver (`HKCU\Software\Wine\Drivers`, `Audio` empty), the DLL
overrides disable every Wine audio driver, and no sound server is
reachable (`PULSE_SERVER` leads nowhere, `XDG_RUNTIME_DIR` is an empty
private folder).

Before a run the runner compares the installation with the sizes, times
and hashes the first run recorded in the references folder
(`install-*.json`). It stops and names the files when one changed.

Runners started side by side share the prefix pool; one that finds all
four in use waits. `--jobs` (default 2) sets how many games run at once.
The template is about 560 MB, each pool prefix a few MB more, and the
runner keeps the last three runs of each working tree, and any failing
run for a day.
`nix run .#gametest -- disk` prints the space used; `clean` keeps this
tree's latest results and failures younger than a day; `clean --all`
deletes all of this tree's results, and the prefixes when no runner uses
them.

## Several copies by hand

To try a network game on one machine, set `<Debug.Multi.Count> = 1` in the
player's `sod.ini` and start the game up to four times: each copy opens a
window in its own corner of the screen, in the order top left, top right,
bottom left, bottom right. `<Sys.AutoLobbyIn> = 1` with it skips the films
at the start. Every copy uses the same settings file.

## Known gaps

Still non-deterministic, and why:

- Smacker and Bink videos decode by the real clock, so a screen with a
  video (the tavern, campaign screens, the win and loss screens) can show
  a different frame each run. Keep video out of dumped pictures.
- The random map generator seeds itself from the real time of day, unless
  the script says `map-seed`.
- Threads that read the virtual clock (the pointer thread during
  loading, the sound threads) see whatever value it has; they do not
  draw into the screen buffer.
- A real network game is not driven.
- Nothing plays a script on the HD mod from here: its pictures are
  recorded separately, and their folder is only read.

Not yet available: state dumps and the logic suite. See
`notes/testkit/README.md` in the analysis workspace for the state of the
work.
