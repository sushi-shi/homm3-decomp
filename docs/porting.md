# Porting

New World is moving the game from Win32 to other hosts: Linux, the
browser (wasm32), the Mac and the [Nintendo Switch](switch.md), maybe
Android later. Each port must
play the same game as Complete. That means the same random sequence,
file formats, saved games and network messages. The Win32 builds (VC6
and clang-cl) stay as they are.

The whole game builds and runs on Linux, in 32 and 64 bits, and in the
browser (wasm32, [The browser](#the-browser)). [The Mac](#the-mac) gets
the 64-bit program. It reaches the main menu, plays a
scenario, saves and loads games, and plays its sound, music and Smacker
and Bink movies, through SDL3 and FFmpeg. It switches between English and
the [languages](localization.md) of the player's localized releases from
System Options. Multiplayer is not available.

## Layering

```text
include/Platform/            the interface that the game, the resource manager and the editors call
include/Platform/Win32Shim/  DirectPlay and Windows Sockets, not implemented, and the Microsoft runtime's names

src/Platform/Windows/        that interface over Windows, DirectDraw, Miles, Smacker, Bink and Immersion's library
src/Platform/Hosted/         that interface everywhere else (C++17): the window, clock, files, sound and movies
  Sdl3/                      the window, screen, input and sound output through SDL3
  Ffmpeg/                    Smacker, Bink and MP3 through FFmpeg
  Posix/                     files and the program's entry
  Win32Shim/                 the answers of the two network libraries, and the runtime's functions
  Absent.cpp                 the parts of the interface that have nothing to do outside Windows
  System.h                   what Linux, the Mac and the browser each do in a way of their own
src/Platform/Linux/          that for Linux
src/Platform/Mac/            that for the Mac, and what the application says about itself
src/Platform/Web/            that for the browser: its turns, fibers, reads of the installed game
src/Platform/Switch/         that for the Switch, its controls and its folders
src/Platform/Sdl2/           SDL3's calls through SDL2, for the Switch
src/Platform/Desktop/        what Linux and the Mac have in common

web/                         the browser build's page, its JavaScript library, a server and the test
tests/posix/                 tests of these builds, and the gameplay replays
tools/mac/build.sh           the Mac application with its libraries
cmake/posix.cmake            the builds other than Windows (HOMM3_PLATFORM=Linux, Mac, Web or Switch)
```

### One library for each platform

The build names its platform, and that selects the library `Platform`.
Everything else is built on the same interface and does not ask where it
runs:

```text
     game, resource manager, editors
             include/Platform
      +-------------+-------------+
      |                         Hosted
      |                        System.h
      |                 +---------+--------+--------+
   Windows            Linux      Mac      Web    Switch
                        +-Desktop-+
```

[System.h](../src/Platform/Hosted/System.h) lists the differences between Linux,
the Mac, the browser and the Switch: how the program starts and ends, how
it waits, how the game's threads take turns, where the player's files and the installed game are, how a
file name is spelled, how a file replaces another, the kind of window, the
devices SDL does not know, and what a crash leaves behind.
Each folder defines all of it, and its `Platform.cmake` holds what the
build does differently: libraries, compiler options, and how the program
is packed. A new platform is a new folder. A `#if` for a system belongs
in none of the other files. Four have one: `msvcrt.h`, which stands in
for the Microsoft runtime where there is none, the resource scripts of the
two editors, where Microsoft's compiler wrote it, and the `pcx.h` of the
Victor library, whose records hold Windows handles.

Shared game code is still built by VC6 and stays VC6-era C++, and so does
`src/Platform/Windows`. The types the interface takes from the system,
such as `RECT`, are in the `PlatformTypes.h` of `Windows/include` and
`Hosted/include`; the build puts one of the two on the include path.
Files that only the other builds compile use C++17.

- [File.h](../include/Platform/File.h): `platform::openFile` and
  `platform::resolvePath` for game paths (below).
- [GzFile.h](../include/Platform/GzFile.h): `platform::openGzFile`,
  zlib's `gzopen` of a game path: saved games, maps and campaigns.
- [Random.h](../include/Platform/Random.h): `platform::msvcRand` and
  `platform::msvcSrand`, the generator of the Microsoft runtime the game
  links (`/MT`): the same multiplier and increment, `RAND_MAX` 0x7fff,
  one state per thread, starting at seed 1. The game calls these instead
  of `rand` and `srand`.
- [Time.h](../include/Platform/Time.h): `platform::currentTime`, the
  C runtime's `time`, with which the random map generator seeds itself.
- [Clock.h](../include/Platform/Clock.h): `platform::milliseconds` and
  `platform::sleep`, winmm's `timeGetTime` and kernel32's `Sleep`, and
  `beginFineClock` and `endFineClock`, the game's `timeBeginPeriod(1)`
  and `timeEndPeriod(1)`. The game's own clock, `GameTime::Get` in
  `kbwin.cpp`, its `CTimer` and the sound helpers' waits read and wait on
  it; on the port it is the host's clock, virtual under a replay.
- [OpenFile.h](../include/Platform/OpenFile.h): the file handles of the
  sound and video archives and `winfile.cpp`, the descriptors of the
  saved games sent over the network, and a file's date.
- [Folder.h](../include/Platform/Folder.h): the current folder, folder
  listings, deleting a file and the free disk space.
  A listing gives each file's date and size, by which the lists of maps
  and saved games keep the headers they have read until the program ends.
- [ReadAhead.h](../include/Platform/ReadAhead.h): a thread that reads
  those files, and takes the texts out of the maps, so that neither a slow
  disk nor the scan of whole maps holds up the window for a new scenario.
  They are read from the first main menu on. The window opens at once
  even so, and its idle turns take the maps in the order of the
  folder, as the original did, so that the random numbers are the same.
  Until the last it shows the hourglass, and of the player's input only
  Back counts. Linux, the Mac and the Switch have the thread, outside of a
  replay. The others answer that they do not, and the game reads by itself.
- [Video.h](../include/Platform/Video.h): Smacker and Bink clips, opened
  in an archive of `OpenFile.h`: RAD's calls and fields on Windows,
  FFmpeg on the port. The cut is Loki's `smackmgr_linux.cpp`, but below
  the game's own file, which stays.
- [Sound.h](../include/Platform/Sound.h): sample handles and music streams:
  Miles on Windows, the mixer on the port. Opening the sound output tries
  Miles' drivers one after another on Windows.
- [Window.h](../include/Platform/Window.h): the window, its messages and
  menu, the message pump's two steps, and the state of the keys and the
  pointer. Off Windows SDL's window sends the same messages to the
  game's own `AppWndProc` ([Window.cpp](../src/Platform/Hosted/Window.cpp)). The
  calls are the ones Loki's `kblinux.cpp` replaced; `kbwin.cpp` stays,
  because what the game does with a message is not Windows' own.
- [Surface.h](../include/Platform/Surface.h) and
  [Rect.h](../include/Platform/Rect.h): the front and back buffers and the
  pointer's surfaces: DirectDraw's on Windows, memory on the port, where
  the front buffer is the window's screen. The display mode, the clipper
  and lost surfaces are DirectDraw's own and have no work elsewhere. No
  name of a Loki file for the screen survives, so there is no cut of
  theirs to compare this one with.
- [Notice.h](../include/Platform/Notice.h): message boxes, the help
  program, other programs and the debugger's lines.
- [Rgb.h](../include/Platform/Rgb.h): Windows' palette entry. A loose PCX
  picture in the `Data` folder takes the place of an archive's; Victor
  reads it on Windows and [Pcx.cpp](../src/Platform/Hosted/Pcx.cpp), behind the
  same five calls, on the port: 256 colors and 24-bit RGB.
- [ForceFeedback.h](../include/Platform/ForceFeedback.h): the effects and
  the enclosure of Immersion's mice, which only Windows ever had.
- [Keyboard.h](../include/Platform/Keyboard.h): the character a key types
  in the player's layout ([Keyboards](#keyboards)).
- [Pointer.h](../include/Platform/Pointer.h),
  [Gestures.h](../include/Platform/Gestures.h) and
  [ScreenKeyboard.h](../include/Platform/ScreenKeyboard.h): a gamepad, a
  touch screen and a keyboard on the screen ([switch.md](switch.md)). Builds
  that set `HOMM3_CONSOLE_INPUT` have them, as `posix.cmake` does. The game
  uses them in `gestures.cpp`, `pointerspot.cpp` and `textntry.h`; without the
  setting their functions do nothing.
- [Program.h](../include/Platform/Program.h),
  [Report.h](../include/Platform/Report.h) and
  [Disc.h](../include/Platform/Disc.h): the program's version, the debug
  build's reports and the drive that holds the game's disc.
- [Instance.h](../include/Platform/Instance.h): the named event that keeps
  a second copy of the game from starting on Windows.
- [Settings.h](../include/Platform/Settings.h): the game's settings,
  registry values on Windows and `registry.reg` in the player's folder
  on the port, in REGEDIT4 text: `misc.cpp`'s preferences,
  `language.cpp`'s language and `remote.cpp`'s DirectPlay registration.
- [Thread.h](../include/Platform/Thread.h): the game's threads and what
  they share: `startThread` and `endThread` (the C runtime's
  `_beginthread` and `_endthread`) for the sound helpers nobody waits
  for; `startWaitedThread`, `waitForThread` and `closeThread`
  (`_beginthreadex`, `WaitForSingleObject`, `CloseHandle`) and an `Event`
  for the set-up screen's pointer; the `CriticalSection`s of the sound
  and pointer managers. On the port they are the host's tasks
  ([The game's threads](#the-games-threads)).

`main` ([Main.cpp](../src/Platform/Hosted/Posix/Main.cpp)) starts the host
services and then calls the game's own `AppMain`, as `WinMain` does on
Windows. No Windows header is left in
the port. The game's code is unchanged apart from the edits listed under
[Shared-source edits](#shared-source-edits).

### Game paths

The game names files the Windows way, relative to its current folder:
`.\DATA\h3bitmap.lod`, or `*.GM1` after `chdir("games")`. On the port a
game path has two roots:

```text
game path        games\Save1.GM1
player's folder  $HOMM3_USER_DATA/Games/Save1.GM1     everything the game writes
installed game   $HOMM3_DATA/Games/save1.gm1          read when the first is absent
```

Each component matches its directory entry without regard to ASCII
case; an exact spelling wins, and a component that differs only in case
in two entries is missing. A new file in the player's folder takes the
spelling of the installed folder it mirrors (`Games`). The game's
current folder is the port's own: `chdir` and `_getcwd` change and report
it, as `C:\HEROES3` and its subfolders, while the process's working
folder stays where it was. Folder listings (`_findfirst`,
`FindFirstFile`) merge both roots, the player's names hiding the same
installed ones, in the order NTFS lists them (by upper-case name).

The installed game is never written. A write mode (`w`, `a`,
`CREATE_ALWAYS`, `O_CREAT`) creates the file in the player's folder,
making its folders. `r+` of an installed file, as the resource manager
opens its archives, opens it for reading only, which is all the game does
with them. Deleting an installed file fails. A path that starts with `/`
is a host path and is only matched for case, as the resource tests do.

`HOMM3_DATA` names the installation (or its `Data` folder).
`HOMM3_USER_DATA` names the player's folder; it defaults to
`$XDG_DATA_HOME/homm3`, that is `~/.local/share/homm3`. The registry is
the file `registry.reg` there, in REGEDIT4 text.

### The game's threads

The game starts threads for the set-up screen's pointer and for sound
helpers. On the port they take turns with the main thread instead of
running beside it ([Host.h](../src/Platform/Hosted/Host.h)): one runs at a time,
and the others get their turn whenever the running one waits, sleeps or
pumps messages, in the order they were started. Their order is fixed,
the browser can run them as fibers, and the game's unguarded shared
state stays as consistent as it was on one Windows processor. A critical
section only has to remember its owner. Events, waits, `Sleep` and
`_beginthreadex` are built on this; `rand` keeps one state per thread.
On Linux and the Mac each task is a thread that waits for its turn
([Flow.cpp](../src/Platform/Desktop/Flow.cpp)); in the browser it is a fiber ([The browser](#how-the-program-runs-in-a-page)).

One thread runs beside the game, that of
[ReadAhead.h](../include/Platform/ReadAhead.h). It takes no turns, because
it is there for the time a disk needs. So it works only on its own copy of a
file's bytes, uses nothing that the game changes, and hands over what it has made when the game asks. It is not started under a replay.

### Idle

The game waits by polling: its loops pump messages and read the clock
until a moment has passed (`GameTime::DelayTil`), and its menus and map
pump an empty queue over and over. On Windows that keeps a processor
busy. On the port, when the game pumps an empty queue twice within one
millisecond of the host's clock, the host sleeps until the next
millisecond begins ([Host.cpp](../src/Platform/Hosted/Host.cpp)): the game
reads the clock in whole milliseconds, so it sees time advance exactly
as before, and input that arrives meanwhile is read at the next pump.
Loops that do work between pumps are not slowed. Under a replay's
virtual clock nothing sleeps, and the replays write the same files as
before. In the browser the shortest wait is the browser's timer, 1 to
4 ms.

Measured with `HOMM3_REAL_CLOCK` (below), 15 s on the idle main menu and
on the idle adventure map of the saved test game:

| Build | Before | After |
| --- | --- | --- |
| Linux, the game's process | 95% and 96% of a core | 3% and 3% |
| Browser, the page's process (headless Chromium) | 94% | 20% |

The game still presents about nine frames a second there. Headless
Chromium draws them with its software renderer, SwiftShader, which
costs its GPU process about 85% of a core before and after; a browser
with a graphics processor draws them for almost nothing.

### The window

The game's DirectDraw surfaces are memory in 5:6:5 RGB. The primary
surface is the platform window's 800 by 600 screen; a blit to it marks
the screen changed, and the next idle message pump presents it through
an SDL3 streaming texture, scaled to the window with letterboxing. On
Windows every copy was seen at once, also when the game then computed,
loaded or slept without pumping. So a change that has stood for 4 ms is
also presented where the game reads the clock, waits, draws again or
loads from an archive (`presentStanding`). The
game draws its own pointer; the system pointer is hidden while the
game's `ShowCursor` count is negative. An exposed window is presented
again rather than repainted by the game. The scaling keeps the aspect
and takes the nearest pixel, so nothing is blurred; at a scale that is
not whole some columns are one pixel wider. A pointer maps from the
centre of its window pixel to the game pixel shown there, and outside
the picture it holds to the picture's edge, where the map scrolls. A
full screen keeps the pointer on itself, as DirectDraw's exclusive mode
did, and lets it go while another window has the focus.

While a person plays, the window system's queue is read at most every
millisecond and the window presented at most every 4 ms. A replay does the same work at
every pump, so that even what the game reads from uninitialized memory
repeats.

SDL's events become the window messages the game's window procedure
reads: `WM_KEYDOWN` and `WM_KEYUP` with the PC set 1 scan code in
`lParam` (the game reads only the scan code), the mouse messages with
Windows' double-click rule (a second press within 500 ms and a 4x4 pixel
square), `WM_ACTIVATEAPP` on focus changes and `WM_CLOSE`. `GetKeyState`
answers for the modifier keys from the same events.

The game knows keys by the scan codes of a US keyboard. A key that types
nothing is what the player's settings make of it (Escape and Caps Lock
swapped, say), a letter, digit or sign is the US key of its character, so
that shortcuts are the letters printed on the keys, and in a layout
without Latin letters the key's place counts. A release is always the key
its press was. The character a key types travels with the message in
Unicode ([Keyboard.h](../include/Platform/Keyboard.h)) until
`inputManager::AsciiConvert` has `encodeCharacter` put it into the
language's code page; where it types nothing the language can write, the
release's scan code tables answer, as on Windows. Recordings keep it
(`key-down A U+0444`), and one without it replays through the tables. Closing the window
sends one `WM_CLOSE`, as on Windows (SDL also reports the last window's
close as a quit), so the game asks once whether to quit when a game is
in progress and otherwise quits.

### Movies

`SmackOpen` and `BinkOpen` receive the archive handle positioned at the
movie, as the game passes it from its `.vid` index. The shim reads the
RAD header for the numbers RAD reports (Smacker's frame count without its
ring frame, its frame rate) and decodes with FFmpeg's `smk` and `bink`
demuxers and decoders, into the game's 16-bit buffer: Smacker through its
palette, Bink with the arithmetic of `BINKW32.DLL`. Its factors for the
two colour differences are exchanged against BT.601, and the original's
pictures show them: the tavern's differs in no pixel. A frame is due when RAD's
libraries make it due, on the game's clock. A silent Smacker movie starts
its clock at the first `SmackWait`, shows its first frame one frame's
length later, and starts its schedule again when it is more than one frame
behind; with sound its first frame is due at once. Bink starts its clock
at the first frame decoded, counts the frames decoded, so that a frame the
game decodes twice stands twice as long, and starts again when more than two
behind. A movie with sound catches up instead, since its sound plays on. The whole
frame is the changed rectangle. `BinkGetSummary` reports the playing time
on the game's clock and no decoding cost, which the game's first-start
speed test reads as a machine fast enough for Bink. A movie's sound
plays as a voice of the mixer from the same moment, so picture and sound
keep to the same clock; it pauses, loops and stops with the movie. It is
decoded as it plays. In the browser, whose sound callback cannot wait for
a file, it is decoded whole before the pictures' schedule starts.

### Sound

The Miles calls of `soundmgr.cpp` go to a mixer of voices
([Audio.h](../src/Platform/Hosted/Audio.h)). Samples are the WAV files of the
sound archives in memory (PCM, 8 or 16 bits); music streams are the MP3
files of `mp3/`, read whole when the game opens them (FFmpeg's demuxer
finds the packets, 5 to 7 ms) and decoded packet by packet as they play.
Volumes run from 0 to 127 as in Miles and scale the amplitude. A stream
position is a frame of the decoded music; the game only hands back what
it was given.

A voice's progress is reckoned from the game's clock, not from what the
host has played. The game waits for its sounds to end, so it must do
the same thing whether or not anyone listens, and a replay must stay the
same run. The host's device mixes the voices by itself: SDL's audio
thread asks for a block of 512 frames (12 ms) at 44.1 kHz in stereo when
the device needs one, and a voice is heard from the next block on,
however busy the game is. Nothing is queued ahead. With
`HOMM3_AUDIO_RENDER` naming a file, the mix goes to that WAV file
instead, every millisecond of the game's clock, and no device is opened;
that is the test mode for runs without speakers.

## Build and run on Linux

```sh
HOMM3_DATA=/path/to/Heroes3 nix run .#linux -- -j4
```

This configures, builds and tests the `linux` preset in `build/linux`
with nixpkgs' i686 Clang, SDL3 and FFmpeg. Arguments go to the build
step. Clang is also the compiler of the browser build, and GCC has no
switch for its warning on the game's narrow enum bit-fields. Without
Nix, use a multilib Clang, i686 SDL3 3.4 and FFmpeg development files,
and CMake 3.20 or newer:

```sh
nix develop .#linux                 # or a host with them
export HOMM3_DATA=/path/to/Heroes3
cmake --preset linux
cmake --build --preset linux
ctest --preset linux
```

The game is `build/linux/Game/heroes3`:

```sh
HOMM3_DATA=/path/to/Heroes3 build/linux/Game/heroes3
```

`HOMM3_DATA` is read when CMake configures (for the tests) and when the
game starts. `nix build .#checks.x86_64-linux.linux` builds in the
sandbox and runs the tests that need no data.

Without `HOMM3_DATA` the program looks for the installed game itself
([InstalledGame.cpp](../src/Platform/Desktop/InstalledGame.cpp)): the folder
chosen before, the folder of the program, Steam's folder. Then it asks
the player, and keeps the answer in `~/.config/homm3/installed-game`,
where `nix run .#play` keeps it too. It checks that the archives of
Complete are there and names the missing ones. A replay never asks.

The `linux` preset is the 32-bit build. Its records and pointers have the
sizes of the original, so it is the reference for the others. `linux64`
is the same for x86_64, in `build/linux64`:

```sh
HOMM3_DATA=/path/to/Heroes3 nix run .#linux64 -- -j4
```

CMake builds for the compiler's own pointer size. `-DHOMM3_32BIT=ON` adds
`-m32` on a 64-bit compiler and stops if that cannot link.

The game sources are compiled with `-fsigned-char
-fwrapv -fno-strict-aliasing`, Microsoft's extensions (for the `i64`
literal suffix), and without the overflow checks distribution compilers
add (`_FORTIFY_SOURCE`, the stack protector): the game was built without
them, and they stop the program where its readers write past a buffer
into the next field. The flake turns nixpkgs' `fortify` and
`stackprotector` hardening off for the same reason.

The program links with `--exclude-libs,zlib.a`, so that the game's zlib
1.1.3 stays inside it. Exported, its `inflate` took the place of the
system's zlib in the shared libraries: on a Wayland desktop that draws
window decorations through GTK, GTK's PNG reader then failed and stopped
the program before the main menu.

### Floating point

VC6 computes on the x87 at the 53-bit precision Windows sets, and the
game's `/Op` rounds each value to its declared type when it is stored.
The port builds with SSE2 (`-msse2 -mfpmath=sse`), whose double
arithmetic is IEEE double, the same as the x87 at 53 bits inside the
range of normal numbers, and evaluates float expressions as double
(`-ffp-eval-method=double`), rounding them to float where VC6 does: at
assignments, casts and arguments. VC6 did not round what a function
returned, so the functions whose last step is a calculation return
double, and two more places round or wrap by hand
([Visual Studio](visual-studio.md#what-differs-from-the-visual-c-60-build)).
Contraction into fused multiply-adds is off. The x87 at 53 bits was the
other choice; Clang keeps float values in registers across statements
without `/Op`'s rounding, so it would match less often. The C library's transcendental functions may still
differ from Microsoft's in the last place. WebAssembly's `f32` and `f64`
are IEEE single and double like SSE2, and the browser build evaluates
float expressions as double too; its C library is musl, not glibc.

| Test | Checks |
| --- | --- |
| `platform` | `msvcRand` against the runtime's published first values for seeds 1 and 0, wrapping, per-thread state; path resolution; the `stricmp` and `_fullpath` shims |
| `resources` | every archive: entry count, directory CRC-32, CRC-32 over all expanded members; text tables, a palette, pictures, a font and `radar.def` |
| `resources_repeatable` | two runs print the same bytes |
| `gameplay` | the replays below, each run twice: the same screenshots, the same rendered sound and the same player folder (saved games, registry); then the new game's input recorded and the recording replayed, and a walk heard with the music off (Testing) |
| `assets_sounds`, `assets_movies`, `assets_music`, `assets_graphics` | every sound, movie, piece of music, picture, sprite, font and palette of the installed game loads, checked against its own file; the sounds also against FFmpeg's decoder, sample for sample |
| `sprites` | every frame of every DEF, drawn by each of the game's functions whole, mirrored, turned and cut at every edge, against a [renderer of the test's own](../tests/posix/sprites.cpp) written from the [format](formats/sprites.md) |
| `redraw` | three fights, a walk over the map, a town, nine numbered battles and the menus (also in the packs of `HOMM3_LANGUAGES` with buttons of their own size) with the checks of every partial redraw ([Drawing](#drawing)); no pixel may differ from a complete redraw |
| `languages` | the [language switch](localization.md#tests) with the packs of `HOMM3_LANGUAGES`; skipped without them |
| `language_maps` | the [texts of maps](map-texts.md) with the same packs: in the map, beside it and in the pack, after a switch and a load, and in each code page; skipped without packs |
| `homm3_engine_types` | compiles [engine_types.cpp](../tests/engine_types.cpp): record sizes and offsets as Visual C++ lays them out |

## The Mac

```sh
tools/mac/build.sh                  # on the Mac; needs CMake, Ninja and
                                    # Apple's command line tools
open "build/mac/Game/Heroes III.app"
```

A Mac runs only 64-bit programs, on an Apple or an Intel processor.
`--universal` builds one application for both. The script builds SDL3 3.4
and the same minimal FFmpeg 8.1 as the browser's from pinned sources into
`build/mac-libraries` and links them into the program, so the application
needs macOS 11 or newer and nothing else. The first start asks for the
folder of the installed game (the one with `Data`, `Maps` and `MP3`,
copied from a Windows computer, for example) and remembers it. When the
application lies in that folder, it does not ask.

What differs from Linux:

- The player's folder is `~/Library/Application Support/homm3`: settings,
  saved games, `languages`, `sessions` and the remembered `installed-game`.
- A Mac's volumes take only UTF-8 for a file's name. The game names files
  in its language's code page, so each byte above 0x7f stands for the
  character of that number, as in the browser
  ([FileName.h](../src/Platform/Hosted/FileName.h)). Between a Mac and Linux a
  saved game with such a name has to be renamed.
- The window uses all pixels of a Retina screen
  (`SDL_WINDOW_HIGH_PIXEL_DENSITY`). Otherwise the system would enlarge
  and blur the picture.
- A second thread gets 512 KB of stack there. The game's threads ask for
  8 MB on every host, as glibc gives them.
- `crash.txt` has the line for Apple's `atos` instead of the mappings that
  `addr2line` needs.
- The application is signed without a developer's name (`codesign --sign -`).
  That is enough on the Mac that built it. A Mac that downloads such an
  application refuses it until its owner allows it in the system settings.
- C and C++ libraries are Apple's. The sine or the logarithm of a number may
  differ from glibc's in the last place (Floating point, above).

GitHub builds the application for both processors and runs the tests that
need no game data, on an Apple processor and under Rosetta as an Intel one
([mac.yml](../.github/workflows/mac.yml)). It keeps logs and
pictures of the window drawn by [homm3_window](../tests/posix/window.cpp),
not the program. The game's files cannot go there, so the gameplay tests
run on Linux, in 64 bits.

## The width of the screen

The game's screen takes the shape of the window: 800 x 600 on a 4:3 display,
about 960 x 600 on a 16:10 one, 1064 x 600 on a 16:9 one and 1400 x 600 at
most, for 21:9. Nothing is stretched. A narrower window has bars.

    x -margin    0                          800   800 + margin
          +-------+---------------------------+-------+
          |       |  every screen of 800x600  |       |
          +-------+---------------------------+-------+
          |<------------ the adventure map ---------->|

- The adventure map and View World are as wide as the screen, with their panel
  at the right edge. The outermost columns may be cut; the middle one is where
  it always was. The frame, rollover strip and resource bar are widened from
  the game's own pictures.
- Towns, battles, the kingdom overview, the puzzle map and the menus keep
  their size in the middle, between the dialog boxes' leather.
- Smaller windows stand on the wide map.

A window that changes its shape changes the screen too, once it has kept its
size for a fifth of a second and the adventure map rests or a menu is there.
In a town or a battle the old width stays until the map is back
(`heroWindowManager::FitScreen`).

The CMake option `HOMM3_WIDE_SCREEN` has it, `ON` by default; with `OFF` the
screen is always the original's 800 x 600, as it is on Windows and in the
browser. The environment variable `HOMM3_SCREEN_WIDTH` sets a width for one
run, for the tests.

The width is only what the player sees. The computer players, the path search
and the random numbers know nothing of it. Dimension Door and Scuttle Boat
reached any square on the original's screen; they still reach those 19
columns, and no more on a wider one. The test `widths` plays a week at several
widths and compares the saved games byte for byte.

## Gamepads on Linux and the Mac

A gamepad that SDL3 knows can be connected before or while the game runs.
Xbox, PlayStation and Nintendo gamepads all do what the Switch's controls do
([switch.md](switch.md#controls)):

| Switch | Xbox | PlayStation |
| --- | --- | --- |
| A, B | A, B | Cross, Circle |
| X, Y | Y, X | Triangle, Square |
| L, R | LB, RB | L1, R1 |
| ZL, ZR | LT, RT | L2, R2 |
| Plus | Menu | Options |
| Minus | View | Create, or Share |

A touchpad works as a laptop's: one finger moves the pointer, a press clicks
there, two fingers scroll the map, a list or a text, and two that spread or
close in change the map's scale.

While a gamepad is used, the pointer moves with every frame and a chosen row
stays in view as its list scrolls. A mouse that moves brings the original's
way back. Escape closes every window while a gamepad is connected.
Recordings keep all this, and a replay does not read the devices.

There is no keyboard on the screen, so the name of a saved game needs a real
one. On Linux SDL reads a touchpad only with access to the gamepad's
`/dev/hidraw`, which Steam's udev rules give. A build with `HOMM3_SDL2` has no gamepads.

[Hosted/Controls.cpp](../src/Platform/Hosted/Controls.cpp) has what the
controls do, and
[Desktop/Gamepad.cpp](../src/Platform/Desktop/Gamepad.cpp) reads them. The
test `gamepad` uses SDL's virtual ones.

## The browser

The browser build is the same program compiled by Emscripten for
wasm32, which is a 32-bit little-endian target like i686: the same
sources, the same SDL3 and FFmpeg backends, the same replay and
screenshot hooks. It plays the gameplay replays to the same screenshots
as the Linux build, byte for byte (below).

### Build and run in the browser

```sh
HOMM3_DATA=/path/to/Heroes3 nix run .#wasm -- -j4
```

This configures, builds and tests the `wasm` preset in `build/wasm`
with nixpkgs' Emscripten 5.0.6 and Emscripten builds of SDL3 3.4 and of
a minimal FFmpeg 8.1 (the flake's `sdl3-web` and `ffmpeg-web`: the
Smacker, Bink and MP3 demuxers and decoders, the MP3 parser and
swresample, nothing else). Emscripten keeps the system libraries it
builds in `build/emscripten-cache`. The page is `build/wasm/Game/heroes3.html`
with its `heroes3.js` and `heroes3.wasm` (7.5 MB). By hand:

```sh
nix develop .#wasm                  # Emscripten, Node, Chromium, and the
                                    # HOMM3_WEB_SDL3 and HOMM3_WEB_FFMPEG builds
emcmake cmake --preset wasm
cmake --build --preset wasm
HOMM3_DATA=/path/to/Heroes3 ctest --preset wasm
```

To play, serve the folder of the page and open it:

```sh
node web/serve.mjs build/wasm/Game     # http://127.0.0.1:8080/heroes3.html
```

The page asks for the folder Heroes III Complete is installed in (the
one with `Data`, `Maps` and `MP3`). Chromium remembers the choice and
the next visit only asks for permission to read it again; Firefox and
Safari ask for the folder each time. Nothing is uploaded: the page reads
the files where they are. To serve the game with its data instead, for
example from a web server of your own, package your installation next
to the page:

```sh
python3 tools/package_web_data.py --game-data /path/to/Heroes3 --output build/wasm/Game
python3 tools/package_web_data.py --game-data /path/to/Heroes3 --output build/wasm/Game --link
```

The first copies the game's folders (`Data`, `Maps`, `MP3`, `Games`,
`Random_Maps` and `languages`, 941 MB for Complete) to `data/` with an index,
`data/index.json`; the second links to them instead, for a server on the
same computer. The page then offers a Start button that needs no folder.
Any static server that answers HTTP range requests can serve the
bundle; `web/serve.mjs` does, Python's `http.server` does not. Do not
publish your game's files.

[Language packs](localization.md#language-packs) in the installation's
`languages` folder are there in the page too. For packs in another folder, press
"Add language packs…" before the start and choose the folder that holds them,
or one pack. Chromium remembers this folder as well. `--languages /path/to/packs`
packages them with the game. System Options then has the language button.

### How the program runs in a page

A page's program has to return to the browser for anything to happen:
the canvas is shown, input arrives and sound is played only between
calls into it. The game never returns: it has its own message loops,
nested in its dialogs, and threads that wait for each other.

- **Asyncify.** The program is linked with `-sASYNCIFY`, which lets a
  call set the whole call stack aside, return to the browser, and take
  the stack up again later. [Time.cpp](../src/Platform/Web/Time.cpp) gives
  the browser a turn whenever 10 ms of the host's time have passed since
  the last, at the moments the game waits, pumps an empty queue or reads
  the clock; a turn is a message to the page's own `MessageChannel`, which
  comes back as the next task without the clamp of nested timers. A real
  wait of a millisecond is `emscripten_sleep`. SDL's own yields at every
  presented frame and delay are turned off (`SDL_HINT_EMSCRIPTEN_ASYNCIFY`).
  The turns change nothing the game can see, so a replay stays the same
  run.
- **Fibers for the game's threads.** The tasks of
  [The game's threads](#the-games-threads) are Emscripten fibers in the
  browser: a hand-over is `emscripten_fiber_swap`, the same points and the
  same order as the Linux build's threads taking turns. Each task
  has a 512 KB C stack, freed when it ends. No pthreads, so the page
  needs no cross-origin isolation headers and runs from any static server.
- **Exceptions through JavaScript.** The game catches C++ exceptions.
  Asyncify cannot unwind through WebAssembly's own exception handling
  (a fiber resumed after a `catch` traps), so the build uses Emscripten's
  JavaScript-based exceptions (`-fexceptions`), which it can.
- **The end.** Emscripten's `exit` runs the `atexit` functions only when
  nothing asynchronous is pending, which with fibers is never, and
  outside the game's stack, where nothing could wait any more. The link
  wraps `exit` ([Web/Page.cpp](../src/Platform/Web/Page.cpp)): the
  functions run on the game's stack, as on Windows, then the page hears
  of the end and writes the player's folder out. `main` calls `exit` with
  `AppMain`'s result instead of returning it for the same reason.
- **Memory.** The heap starts at 128 MB and may grow to 2 GB, not 4: the
  game keeps addresses in signed numbers of 32 bits, such as a message's
  `extra`, which must not turn negative. The replays never grow it. The C stack is 1 MB, as
  on Windows.

### The installed game

The installed game is 941 MB, 600 MB of it in `VIDEO.VID`, and stays
where it is: in the player's folder or on the server. Preloading it,
Emscripten's usual way, would download and hold all of it before the
first screen. Emscripten's lazy files read synchronously, which browsers
allow only in workers, and a worker has no canvas, no `AudioContext`
and no input events of its own. Asyncify already lets the program wait,
so it waits for its data too:

```text
source (a File, or a URL)   |....|....|....|....|....|....|   256 KB pieces
kept in memory                   ####      ####  ####          at most 96 MB
a read of the game                 [=======]                   waits for the
                                                               pieces it covers
```

[web/library.js](../web/library.js) mounts the installation as the
read-only folder `/game`. Its files are read in pieces of 256 KB, fetched
the first time the game reads them: `Blob.slice` of the `File` from the
chosen folder, or an HTTP range request for packaged data. The pieces
are kept outside the program's heap, up to 96 MB, and the pieces read
longest ago go first; a read that follows the last read of the same
file also asks for the next four pieces, for the movies and the music.
The file system's own read is synchronous and only copies out of the
pieces. Every read of the program (the C library's `read`, `fread`,
zlib, FFmpeg) ends in `__wasi_fd_read` or `__wasi_fd_pread`, which the
link wraps ([Web/Data.cpp](../src/Platform/Web/Data.cpp)): before the
read, the program asks whether the pieces are there and, if not, waits
for them through Asyncify. The page shows a note in its corner while
the game waits.

A language pack is 6 to 15 MB. Until its language is selected the game reads its
settings and its messages, 50 KB at most. The texts and pictures come with the
switch, and the maps' translations with the first look at the map.

The new-game replay reads 149 MB of the installation; the heap stays at
its first 128 MB and at most 96 MB of pieces are kept. Over a local
server it takes 85 s against 14 s for the Linux build, most of it
decoding the 250 s of intro movies; played in real time, the game runs
well ahead of its clock.

### The player's folder

It is `/user`, Emscripten's IndexedDB file system. It is
read back from IndexedDB before the program starts, and written to it
whenever the game closes a file it changed there (`autoPersist`), when
the game ends and when the page is hidden or closed. Saved games and
`registry.reg` therefore survive a reload; the test checks it.

### The page

[web/shell.html](../web/shell.html) loads the program, offers Start (or
the folder choice) and starts the game on a click, which is also the
gesture browsers require before a page plays sound. The canvas is the
largest 4:3 box of the page. SDL makes it that many device pixels and
scales the game's 800x600 screen into it with its pixel-art filter: the
game's pixels stay sharp and of one size, and only their edges are
blended. SDL takes the pointer and the keys of the whole page; the game
draws its own pointer, and SDL hides the system's. A folder without
`Data/H3bitmap.lod`, `Data/H3sprite.lod` or `Data/Heroes3.snd` is refused
with a message saying which are missing. When the game ends, the page
says so and offers to start again. The game's request for full screen is
ignored, as a page may only go full screen on the player's gesture.

### The browser test

`ctest --preset wasm` runs [browser-test.mjs](../web/test/browser-test.mjs):
the page in a headless Chromium driven through the DevTools protocol,
with the installation packaged as links and served by `web/serve.mjs`.
It reports itself skipped without `HOMM3_DATA` or without a browser
(`HOMM3_CHROMIUM`, which the flake sets).

| Run | Checks |
| --- | --- |
| `new-game` | `new-game.replay` on an empty player folder: the screenshots, the sound and the saves |
| `load-game` | the page loaded again in the same browser: the save is back from IndexedDB, and `load-game.replay` loads it |
| `folder` | `load-game.replay` again on the page without packaged data, given the installation the way a chosen folder gives it (`File` objects) |
| `languages` | the replay of the Linux build's `languages` test in one Latin, one Russian and one Chinese pack of `HOMM3_LANGUAGES`: added as a folder of packs, packaged with the game, and added as the pack's own folder. After each, a map with its texts, as the Linux build's `language_maps` test plays it, a saved game whose name has the language's letters, and that game loaded at the next visit. Then all packs, with one press of the button for each. In English nothing of a pack's `lang.lod` and maps may be read. At the end the page's button for packs, and the next visit, which offers them again |
| `input` | the page without a replay: a real click on Start, clicks on the scaled canvas to skip the intro and open New Game, Escape to close it; the sound's `AudioContext` must be running |

With `HOMM3_WEB_REFERENCE` naming the Linux build's `tests/gameplay`
folder after its `gameplay` test (`nix run .#wasm` uses
`build/linux/tests/gameplay` when it is there), every screenshot and saved
game must equal the Linux run's. They do: the eight screenshots and two saves
of `new-game`, and the four screenshots of `load-game` and of `folder`. The frames of `languages` are compared with those
in `tests/languages` and `tests/language_maps` beside that folder, after the
Linux build's tests of these names. The test also compares the sound and reports it,
without failing. It has the same length, and 35,010 of 27.4 million samples
differ by one step: FFmpeg's decoders and resampler use x86 SIMD on Linux and
portable C in the browser, which round floating point differently.

### What does not work in the browser

- Network play, as on Linux.
- Full screen only through the browser's own command.
- Firefox and Safari ask for the folders at every visit
  (they have no `showDirectoryPicker`), and Chromium asks for permission
  to read them again.
- A packaged installation needs a server that answers range requests.

## Replays and screenshots

`HOMM3_INPUT_REPLAY` names a script of timed input
([InputReplay.h](../src/Platform/Hosted/InputReplay.h)). While it runs, the
game's clock is virtual: it starts at a fixed value and moves only when
the game waits (a sleep, a timed wait, a message pump that finds
nothing, or a thread polling it), so a run does the same work at the same
game time every time, as fast as the host allows. The host's mouse and
keys are ignored. The time of day is 2000-01-01 00:00 UTC plus the
game's clock, and every file is as old as that, so that seeds and the
lists of saved games repeat.

```text
# comment
250000 shot 01-menu          the time is milliseconds of the game's clock
+200 click 640 75            "+n" is n after the line before
+100 key-down Return         SDL key names
+10 key-up Return
+100 key Backspace           key-down then key-up
+100 move 400 300
+100 left-down 400 300       left-up, right-down, right-up likewise
+10 close                    asks the window to close
+10 exit 0                   ends the program with that status
+10 focus-lost               focus-gained, minimize and restore likewise
+0 advance 25                the clock steps on: time spent computing
0 date 1766400000            the time of day when the clock starts
```

`HOMM3_REAL_CLOCK` set to anything plays a replay on the host's clock
instead, as a player would; such a run does not repeat, but it shows
or measures the game in real time (the browser page takes `?realclock`).

`HOMM3_SCREENSHOT` is the prefix of the screenshots that `shot` lines
write, as 24-bit BMP files: `HOMM3_SCREENSHOT=out/` and `shot 01-menu`
write `out/01-menu.bmp`. `HOMM3_AUDIO_RENDER` writes the sound to a WAV
file (above). The hooks work with `SDL_VIDEODRIVER=dummy` or
`offscreen`, without a display.

[tests/posix/replay](../tests/posix/replay) holds the two scripts of the
`gameplay` test. `new-game.replay` starts from an empty player folder,
so the intro plays to its end; it opens New Game, Single Scenario and
begins the first scenario of the list (Arrogance), closes its opening
message, ends the turn, saves on day 2 as `porttest` and quits through
System Options. `load-game.replay` starts from the folder that left,
skips the intro, and loads `porttest.GM1` from Load Game, Single
Scenario. [gameplay.cmake](../tests/posix/gameplay.cmake) runs each
twice, rendering the sound to a file, and compares the screenshots, the
sound and the player folders byte for byte.

### What a save held from uninitialized memory

The original writes fields into a saved game that it never set, so two saves
of the same position differ in what the memory held before. The games built
from this source set them where the object is made. The layout of the file
stays the original's, and no byte that means something changes:

| Bytes | Set in |
| --- | --- |
| the 32 reserved bytes after the header's version and game type (offsets 16 to 47), and the file-name field behind the name (351 bytes in all) | `t_save_game_header::save`, whose two buffers are on the stack |
| the unused eight bits of a map point, whose three bit-fields use 24 of 32 bits, and a point that nothing set | `type_point` |
| the reward of a seer's hut (12 bytes) where it gives none, and what a smaller reward leaves of them | `TSeerHut::TSeerHut` |
| a town's `townSpells` that its mage guild has no place for, `summoningPopulation`, `threatening_heroes` and `bIsGrouped` | `town::town` |
| the seven `resources` of a player the scenario does not have | `playerData::Init` |
| the upper three bytes of each player's four-byte system ID | `game::SetupOrigData` |
| a hero's `targetZ` and `target_distance` before the hero has a target | `hero::initialize` |
| an object's `obscured_location` while it covers nothing | `type_obscuring_object::initialize` |
| a boat that `get_new_boat_id` added when the game only asked whether one can be built | `boat::boat` |

To find such a field, build the game twice, with Clang's
`-ftrivial-auto-var-init=pattern` and `=zero`, and play one replay in both with
two values of glibc's `MALLOC_PERTURB_`: what differs in the saves was never
set, on the stack or the heap. `homm3_compare_saves` names the offsets in the
expanded save. Five large scenarios and the first one of a campaign show no
difference on the first day, nor do the replay of the `gameplay` test and four
of those scenarios on the second. The `gameplay` test gives its recording and the
replay of it two values of `MALLOC_PERTURB_` and compares the saves byte for
byte.

A saved game's gzip CRC covers only the data after the last empty list
it writes: `save_vector` passes an empty vector's null pointer to
`gzwrite`, and zlib 1.1.3's `crc32` returns 0 for a null buffer. The game
does not check the CRC when it loads. This is the original arithmetic,
not a port difference, and `gzip -t` reports such a save as damaged.

## Nothing is dropped silently

What the port cannot do it says. `host::report`
([Host.h](../src/Platform/Hosted/Host.h)) writes `NOT SUPPORTED` with the kind and
the details to the log, once for each kind, and an unattended run that
made a report ends with status 70, whatever its script asked for, so a
test fails. Unknown sound formats, movies and music that do not decode,
files that cannot be written, unknown drawing flags, F1's Windows help
and the like are reports. A condition the game itself handles, such as a
file that may be missing, is not; the source says so where it is not
plain.

These calls do nothing on purpose:

| Call | Why nothing is lost |
| --- | --- |
| menu bar (`LoadMenu`, `SetMenu`, `CheckMenuItem`, ...) | the window has none; its commands repeat keys of the game, except the About box, which only the menu opens |
| `SetWindowPos`, `MoveWindow`, `ShowWindow`, `ValidateRect`, `BeginPaint` | the platform window places and shows itself and keeps its pixels |
| GDI drawing (`FillRect`, `FrameRect`, `CreateSolidBrush`) | only the unused window-painting path refers to it |
| `ClipCursor`, `SetCursor`, `LoadIcon` | the pointer is held by the platform window; the game draws its own |
| `MessageBeep` | the system's beep beside a message the game also shows |
| `timeBeginPeriod`, `SetDisplayMode`, `Restore`, `SetClipper` | the clock is always fine, the display mode is never changed, surfaces are never lost, copies are always clipped |
| `CreateEvent` with a name | it finds a second copy of the game, which the port allows |
| the DirectPlay classes at start | a machine without them; the network screens then say that no connection is available, and the log says so too |
| `GetFileVersionInfo`, `GetVolumeInformation` | the version of an `.exe` and the label of a CD; the port has neither |
| force feedback | no such device |

`GetDiskFreeSpace` always reports 2 GB; a write that fails is reported.

## Drawing

The original's partial redraws leave wrong pixels. The port corrects
those that need nothing but pixels: they sit behind `HOMM3_FIX_DRAWING`
([drawfix.h](../include/ResourceManager/drawfix.h)), which the Win32
programs have only with [`HOMM3_FIX_BUGS`](optional-fixes.md#drawing).

`HOMM3_REDRAW_CHECK=<folder>` checks the redraws while the game runs,
driven by a replay or by hand
([redrawcheck.cpp](../src/Game/redrawcheck.cpp)). After each partial redraw
of the battlefield the game draws it again from scratch in memory and
compares that with the player's screen, the pointer left out:

```text
game state ----> partial redraw ----> the player's screen
     |                                        |
     +---> complete redraw in memory ---> must be equal
```

`redraw.txt` in the folder counts the checks and lists the faults with
their bounds, `fault-NNN.ppm` shows the screen beside the complete
redraw, and an unattended run with a fault ends with status 70. The check
reads no clock, polls no sound and draws no random number, so the run
stays the same.

Four more comparisons run each time the game waits for input and has
shown something since the last time (`idle` in the same file):

- `battlefield`, `adventure map` and `town`: the player's screen against a
  complete drawing of that state;
- `screen`: the player's screen against the game's picture in memory. A
  change that was drawn but never shown differs here;
- `window`: the picture in memory against the top window drawn again over
  its background. What a closed window or a message left behind differs
  here, so this is the check for ghosts of temporary drawing;
- `clip`: the player's screen against memory between two pictures of a
  clip that plays behind a window, as in the menus.

The mouse pointer has no saved background to go wrong: the platform draws
it over the finished picture, and the checks leave it out. The status line
of the map is left out of `window`, because its hint is written over the
finished window on purpose.

A comparison cannot see a fault that a complete drawing has too. For
those, each drawing that depends on the pixels below it reports what it
changed ([drawprobe.h](../include/ResourceManager/drawprobe.h)): the same
picture at the same place may not darken or blend with a pixel that still
holds its own last result.

`HOMM3_REDRAW_COMBATS=1-40` plays battles of that number from an endless
list, both sides moved by the computer, and ends the game after them
([redrawcombats.cpp](../src/Game/redrawcombats.cpp)). The number decides
the ground, the walls, boats, heroes, fourteen stacks, fortune, options
and the spells that are cast.

The tests of the installed game are `sprites` (every frame of every DEF
file whole, mirrored and cut at every edge, against a renderer of the
test's own, written from [the format](formats/sprites.md)) and `redraw`
(three fights, a walk over the map, a town and nine numbered battles with
all of these checks).

### Drawing that depends on the pixels below

Drawn twice over one background, these change the picture again. Each
place that calls them, and the reason why the background under them is
fresh:

| Drawing | Called from | Restored background | Why it covers the drawing |
| --- | --- | --- | --- |
| `DrawCreature`, `DrawCreatureAlpha`, `DrawCombatHero`, `DrawSpellEffect` | stacks, heroes, missiles and effects in combat (`army.cpp`, `drawing.cpp`, `spells.cpp`) | `SaveScreenPostGrid`, over the bounds of the frame (`Extent`) | the port clips each of them to `Extent`, which holds the old and the new picture; the original does not |
| `DrawCreature` | creature pictures of windows (`iconwdgt.cpp`), the animated dialog (`remote.cpp`) | the window's own background | the widget's background is drawn first in each frame |
| `DrawCombatHero` | hero pictures of windows (`iconwdgt.cpp`) | the window's own background | as above |
| `DrawAdvObjShadow`, `DrawHeroShadow`, `DrawTileShadow`, `DrawHeroAlpha`, `DrawShroudTile` | the adventure map (`advmgr.cpp`, `cursor.cpp`) | the ground of the cell, opaque | `CompleteDraw` draws the whole view, ground first, and each shadow is cut to its cell |
| the same | View World (`viewwrld.cpp`) | the ground of the cell, opaque | the whole view is drawn, ground first |
| `DrawTile`, `DrawHero` | ground, rivers, roads and heroes on the map and in View World | the layer below in the same drawing | as above |
| `Darken` with a hex | shaded hexes (`UpdateGridMarks`) | `SaveScreenPreGrid`, over `GridAreaLimits` | the port restores the whole battlefield; the original leaves out the outer columns, where the war machines stand |
| `Darken` with a hex | the marked hex (`UpdateMouseGrid`, `ShadeMouseGrid`) | `combatMouseBackground`, one hex each | the port takes the marks off before the shades below them change; the original does not |
| `Darken` | the whole screen behind the results of a battle (`DoVictory`) | none | runs once; the map is drawn anew afterwards |
| `Darken` | disabled widgets (`widget::Dim`) | the widget | called right after the widget is drawn |
| `Darken` | shadows of windows (`heroWindow::DarkenShadow`) | the window's saved background | drawn when the window opens, and again only after its background is put back |
| `Colorize` | the box of a stack's number (`army.cpp`) | the box's own picture | the opaque box is drawn just before |
| `Colorize` | the puzzle map (`ViewPuzzle`) | the drawn map | once after `PuzzleDraw` |
| `Colorize` | marked frames in windows (`coloredBorderFrame`) | the window's own background | the widgets below are drawn first |

Copies of the screen that are put back later:

| Copy | Kept while | Why nothing old comes back |
| --- | --- | --- |
| `heroWindow::SaveBackground` | a window is open | the game below does not draw; after a change of language the port draws it anew (`ReplaceBackground`) |
| `TSubWindow::SaveBackground` | a panel over a stack or hero is shown in combat | the battle goes on below it: the port draws the battlefield anew, the original puts the old picture back |
| `textEntryWidget::SaveBackground` | the text field exists | the field's own background, which does not change |
| `SaveScreenPreGrid`, `SaveScreenPostGrid` | the battle | made again when an obstacle, a wall or a shade changes (`bBackgroundDrawn`) |
| the backdrop of `army::Fly` | one flight | nothing else moves during it |
| the source of `FizzleForward`, `FadeScreen` | one transition | the game waits for it |

## Sessions and recordings

The browser build has no sessions: a page has no folder to hand over and
no signals, so there is no recording, `session.log`, `crash.txt` or last
screen; the page sets `HOMM3_INPUT_RECORD` to `off`. The log goes to the browser's console, a crash is the page's own
error with its call stack, and settings and saves are kept in IndexedDB.
Replays work there (`HOMM3_INPUT_REPLAY`), as the browser test uses them,
recordings from Linux among them.

A person's input is recorded unless `HOMM3_INPUT_RECORD` is `off`, so
that a session can be replayed when something goes wrong. Each start
makes a folder in the player's folder; the five newest stay
([Session.h](../src/Platform/Hosted/Session.h)):

```text
~/.local/share/homm3/sessions/2026-12-22_17-40-05/
    input.replay.gz   the input, in the replay format, and the date
    start/            each file of the player's folder as the session first
                      found it (settings, the saves it listed or loaded)
    session.log       drivers, window, files written, error messages
    crash.txt         after a crash or a stopping signal: the signal, a
                      backtrace and the executable mappings
    last-screen.bmp   the screen at that moment
```

`nix run .#play -- --replay <folder>` copies `start/` to a scratch
folder and replays the input there at the game's own pace (`--fast`: as
fast as it goes). By hand: `HOMM3_USER_DATA=<copy of start>
HOMM3_INPUT_REPLAY=<folder>/input.replay.gz heroes3`, and
`HOMM3_REPLAY_PACE=1` to watch it. The backtrace names offsets in the
program: `addr2line -f -C -e heroes3 0x1234`.

While input is recorded, the game's clock is the replay's virtual clock
kept to the host's: a wait that the virtual clock would pass at once is
also slept on the host, and when the host is 4 ms or more ahead because
the game computed or drew, the clock steps on by that much and the
recording notes it (`advance`). The game so sees the host's time, and
its replay the same clock. The host's input reaches the
game at the first message pump of the next millisecond of that clock;
a replay gives an action at the first pump at or after its time, which
is the same pump, and reads the clock as often. The date starts at the
host's time of day (in UTC, as under a replay) and is written into the
recording. Moves between two pumps become one, as Windows makes them.
`HOMM3_INPUT_RECORD=<file>` records to that file instead (compressed if
its name ends in `.gz`); with `HOMM3_SCREENSHOT` set, a recording also
takes a screenshot every 5 s of the game's clock and writes its `shot`
line, so its replay takes the same screenshots.

## Testing

### Recording

The `gameplay` test gives `new-game.replay` to the game as the host's
input with `HOMM3_INPUT_RECORD` set, then replays that recording, also
recorded. The two runs write the same screenshots and the same sound,
the second recording equals the first, and the saved games are equal, with
new memory filled differently in the two
([above](#what-a-save-held-from-uninitialized-memory)). A session played
through X11 with `xdotool` replayed to 26 equal screenshots and the same save.

### Sound

Two runs that leave a sound out are equal, so the sounds are checked
against something else. All 1,232 sounds of the archives are IMA ADPCM;
each decodes to the samples FFmpeg gives and is not silent. Every movie
that declares a sound track has one as long as its pictures. With the
music off, the walk of `walk.replay` is heard, and with both volumes at 0
the mix is exactly silent. In 45 days of automatic play, 143 of 121
million samples reached the 16-bit limit, where the mixer holds them as
Miles did. The game waits for a sound no longer than its own time limits;
the walks through the game below pass with sounds of their real length.

### Like the original

`tests/feel` compares the port with the original game, a `HEROES3.EXE` of
the English GOG Complete 4.0 that runs under Wine on a virtual display.
Neither can be heard: the Wine prefix has no sound driver, and our probe
DLL ([feelprobe.c](../tests/feel/probe/feelprobe.c)) gives Miles a device
that plays nothing and notes when a sample would be heard. The probe
writes the same log as the port does with `HOMM3_FEEL_LOG`
([Trace.h](../src/Platform/Hosted/Trace.h)): input read, copies to the screen,
frames shown, sounds started and heard, on one clock.

```sh
export HOMM3_DATA=<installed game> HOMM3_ORIGINAL_EXE=<HEROES3.EXE>
nix run .#feel                          # everything below
nix run .#feel -- pictures [scene ...]  # every pixel of the scenes' screenshots
nix run .#feel -- schedule [scene ...]  # the game time of every copy and sound
nix run .#feel -- timing                # a player's clicks in real time
nix run .#feel -- stall --minutes 30    # the same after forced stalls, for long
```

Without the original, `timing` compares the port with the figures kept in
`tests/feel/reference.json` and `stall` watches the port alone; without
the installed game it is skipped.

**The game's own time.** `pictures` and `schedule` run both games on the
port's virtual clock with the same replay, so that what differs is the
game and not the computer. Every animation frame, wait, scroll step,
footstep and hit comes at the same millisecond of the game's clock in both,
at every walking, computer walking, scrolling and combat speed. The movie
libraries take the virtual clock too and decide themselves when a frame is
due; only a Smacker movie with sound is timed by the probe, as in the port,
because it follows its sound:

| Scene | Moments with a copy, and sounds | Largest shift | Pictures equal in every pixel |
| --- | --- | --- | --- |
| menus | 409 | 0 ms | 23 of 24 |
| new game | 340 | 0 ms | 8 of 8 |
| adventure map | 379 | 0 ms | 21 of 22 |
| sleeping hero, options | 200 | 0 ms | 7 of 8 |
| tavern | 279 | 0 ms | 5 of 7 |
| nine towns | 3201 | 0 ms | 54 of 54 |
| a fight | 879 | 0 ms | 13 of 14 |
| panels in a fight | 611 | 0 ms | 6 of 10 |
| walk, fight, scrolling, others' turn at four settings of the speeds | 1649 to 1661 each | 0 ms | 9 of 10 |

(2026-12-23.) The unequal pictures are the port's
[drawing fixes](optional-fixes.md#drawing) and, in the menus and on the
adventure map, one pixel beside a glyph read from unset memory; each scene
names its own. The fixes also copy larger areas at the same moments, and
make 9 copies more in the towns and 5 in the tavern. Not compared: music
fades and changes of the track, the underground, terrains other than the
road's in a fight, a siege, the campaign screens, combat options, long
dialogs and level-ups.

**Real time.** `timing` lets a player's hand (XTEST) use both games in
turn, in the same minutes. What the original adds to its own clock here
is Wine's and Miles': Wine shows a copy at once, as an exclusive screen of
Windows 98 did, and Miles mixes ahead in fragments, which delays its
sounds by more than the port's block does. A difference is tolerated up
to the spread of the original's own values around their median, which its
players met all the time, but at least 10 ms, one frame of a 100 Hz
screen; a delay shorter than the original's is no fault, a shorter
animation step is. The still picture in the others' turn is allowed one frame of the
hourglass, 50 ms.

| Measure, ms | Original: median (5 to 95%) | Port | Difference | Port, not recording |
| --- | --- | --- | --- | --- |
| footsteps' end to the last step's picture | -0.0 (-0.0 to -0.0) | 6.4 (4.0 to 6.6) | 6.5 | 7.3 |
| game's clock, ms lost per minute | 0.0 (-0.0 to 0.2) | -1.6 (-2.1 to -0.9) | -1.6 | 0.1 |
| key C, spell book to picture | 74.5 (66.7 to 82.8) | 79.0 (68.9 to 85.2) | 4.5 | 74.7 |
| key O, options to picture | 74.0 (70.8 to 415.6) | 77.9 (69.4 to 83.3) | 3.8 | 76.3 |
| map button, press to picture | 1.6 (1.1 to 9.7) | 7.8 (5.7 to 10.9) | 6.2 | 6.5 |
| map button, press to sound started | 0.4 (0.3 to 8.6) | 1.9 (1.5 to 3.7) | 1.5 | 1.8 |
| map button, release to picture | 0.6 (0.5 to 10.4) | 10.8 (8.3 to 13.2) | 10.1, **differs** | 10.9 |
| menu button, press to picture | 1.7 (1.4 to 6.3) | 7.6 (5.2 to 10.8) | 5.9 | 8.1 |
| menu button, press to sound heard | 137.7 (94.3 to 187.6) | 6.8 (3.0 to 13.1) | -130.9, sooner | 8.6 |
| menu button, press to sound started | 0.5 (0.4 to 2.5) | 2.1 (1.5 to 4.3) | 1.6 | 2.6 |
| menu button, release to picture | 0.7 (0.5 to 4.0) | 7.8 (5.3 to 10.9) | 7.1 | 8.3 |
| others' turn, longest still picture | 3356.3 (3338.9 to 3389.4) | 3433.8 (3431.9 to 3438.1) | 77.6, **differs** | 3403.8 |
| picture interval, fighting | 67.0 (58.0 to 100.1) | 67.0 (57.9 to 100.4) | 0.0 | 67.0 |
| picture interval, scrolling | 56.4 (3.5 to 70.1) | 60.6 (7.6 to 71.0) | 4.1 | 61.0 |
| picture interval, walking | 47.0 (3.6 to 74.6) | 47.4 (5.0 to 154.0) | 0.4 | 48.3 |
| pointer in a town to picture | 16.2 (0.8 to 31.0) | 22.8 (8.4 to 37.1) | 6.6 | 22.2 |
| pointer in the menu to picture | 13.9 (1.4 to 27.7) | 23.3 (6.7 to 39.5) | 9.4 | 26.0 |
| pointer on the map to picture | 17.3 (1.2 to 32.7) | 22.9 (9.8 to 34.6) | 5.6 | 23.0 |
| right-click popup to picture | 1.2 (0.8 to 14.0) | 6.6 (3.6 to 174.3) | 5.5 | 5.7 |
| sound started to heard | 140.1 (93.8 to 185.0) | 4.6 (1.2 to 11.1) | -135.5, sooner | 6.7 |
| sound to its picture, fighting | -0.0 (-1.2 to 1.2) | 3.1 (1.9 to 5.9) | 3.2 | 4.7 |
| sound to its picture, walking | 1.2 (1.1 to 1.8) | -0.1 (-0.6 to 9.9) | -1.3 | 8.8 |
| spell book's page turn, start to end | 603.6 (603.2 to 606.8) | 602.3 (602.2 to 602.4) | -1.3 | 605.3 |
| town button, press to picture | 2.0 (1.7 to 6.0) | 9.5 (6.6 to 10.2) | 7.6 | 6.3 |
| town button, press to sound started | 1.1 (0.5 to 4.9) | 2.9 (1.2 to 4.1) | 1.8 | 1.1 |
| town button, release to picture | 1.7 (0.4 to 14.5) | 8.1 (6.2 to 32.9) | 6.4 | 6.2 |
| town opens to picture | 29.8 (7.0 to 197.5) | 32.4 (9.6 to 50.3) | 2.6 | 28.3 |
| walk's sound, start to end | 454.4 (453.3 to 467.1) | 462.0 (458.2 to 471.5) | 7.5 | 476.0 |

(2026-12-23, three rounds of both games in turn on a machine of 24 threads
that other work kept at a load of 18 to 46; music off, the settings of
[games.py](../tests/feel/games.py): Combat Speed 0, Walk Speed 2, Window
Scroll Speed 1.)

Two rows differ, and a third without a recording: the pointer in the menu,
12.1 ms later. The release of a map button was 10.1 ms later than in the original
here, 8.1 and 8.7 ms in two sets of rounds before; the port draws with the
processor there and shows a picture at most every 4 ms. In the others' turn the
port's players finish sooner: its last hourglass came 243 ms after the day's sound
began, the original's 296 ms (last round), and then both wait for that sound. The map was back
3718 ms after the end of the turn, the original's after 3661 ms, whose
sound itself took 3633 to 3674 ms from one round to the next.

One recorded session of the port among 39 left the script between the walk and
the spell book, before the harness kept the logs of such sessions. Thirty more
did not show it again, and its cause is not known. `timing` now names such a session,
keeps its log and repeats it.

**Stalls.** `HOMM3_FEEL_STALLS` makes the game stand still for 50, 200,
1000 and 5000 ms at random moments. Every delay must return to what it was:

| Median (95th percentile), ms | Before | 2 s after a stall | Later | Last 3 minutes |
| --- | --- | --- | --- | --- |
| Port: press to picture | 10.1 (15.8) | 8.1 (13.0) | 8.4 (13.7) | 7.6 (12.7) |
| Port: release to picture | 13.8 (24.8) | 12.5 (21.4) | 12.6 (20.6) | 11.5 (19.0) |
| Port: pointer to picture | 21.8 (37.8) | 24.4 (38.0) | 24.0 (38.8) | 24.6 (37.9) |
| Original: press to picture | 1.7 (5.8) | 1.8 (16.2) | 1.8 (11.8) | 1.9 (15.5) |
| Original: release to picture | 0.7 (2.5) | 0.7 (18.3) | 0.7 (11.7) | 0.7 (11.9) |
| Original: pointer to picture | 16.2 (108.8) | 17.5 (111.2) | 17.6 (33.1) | 17.3 (112.3) |

(2026-12-23, 98 stalls in 30 minutes on the adventure map in each game, one
after the other, recording on, load 30 to 33 of other programs on the machine.) The sound's delay
after stalls is measured by the tests below, since the map's own sounds hide
when one is first heard.

**Without data.** `timing_record` and `timing_plain` of CTest
([timing.cpp](../tests/posix/timing.cpp)) drive the platform alone with
SDL's dummy devices: a click must reach the game within 4 ms, a drawing
the window within 9 ms, a sound the device within one block and 5 ms
(medians), from the start, after each stall, after a long run, and when
the game sleeps or computes right after it drew; and a thousand moves of
the mouse during a stall must come as one. `pictures` plays the scenes and
compares the port's screenshots with the hashes in
[pictures.txt](../tests/feel/pictures.txt), which
`pictures --save-reference` writes for those that equalled the original's in
every pixel. A second hash in a line is the picture of a build with
`HOMM3_FIX_BUGS`, which tells another rumour in the tavern. After a change
that means to alter the picture, compare with the original again.

**The browser.** The `timing` run of `web/test/browser-test.mjs` clicks in
the main menu before, right after and later than stalls of 50 to 5000 ms.
On 2026-12-23 in headless Chromium, medians in ms from a press to the game's
message, the picture and the sound's block: 1.0, 5.1, 22.6 before a stall;
2.3, 6.9, 30.3 within two seconds after one; 0.9, 6.1, 27.1 later. The page asks for
blocks of 1881 frames, 43 ms.

What was found and mended this way: music and movie sound decoded whole
on the game's thread (0.1 to 0.2 s without a picture at each town, fight
or change of terrain; an intro whose sound lagged by as much); a picture
that waited up to 0.3 s for the next message pump; pictures of a movie
that stayed behind their sound after a stall of over a second; silent
movies a frame or two early, so that a page of the spell book turned in 534
instead of 606 ms; a message
for each report of the mouse without a recording; the sound queue that
once stayed 0.2 s full; the recording's writes, which stopped the game at a
click for as long as a busy disk took; and random numbers drawn in another order when a
map is read ([shared-source edits](#shared-source-edits)).

Not measured: a graphics card, a compositor and a real sound device (all
runs draw with the processor on a virtual display and play to nothing),
Windows itself, and network games.

#### Everything that can hold time

Whatever sits between the player and the game, or the game and the
player, with the most it can hold:

| Where | Holds at most | Grows by | Drains by | At the bound the player notices |
| --- | --- | --- | --- | --- |
| Sound device (`Sdl3/Audio.cpp`) | one block, 12 ms; in the browser 43 ms | nothing: mixed on demand | each block | nothing |
| Music and movie sound decoders | one packet, 26 ms of sound | nothing: decoded on demand | the mixer | nothing |
| SDL's event queue, `g_messages` | what came since the last pump; moves of the mouse as one | a stall | all of it at the first pump after it | clicks made during a stall act after it, as on Windows |
| Reading input | 1 ms | - | the next pump | nothing |
| Presenting | 4 ms, 4 ms more for a picture the game left standing | the game computing without a clock, a wait, a copy or a load | the next of these | a late picture; the longest found was 0.3 s before the archive reads were added |
| `SDL_RenderPresent` | one refresh, if the driver waits for it | the driver | the refresh | nothing |
| Recording's input (`g_pending`) | 1 ms | a stall | all of it at the next pump | nothing |
| Recording's file and the log (`Writer`) | the text of the last second | a busy disk, which held up a write for 40 to 130 ms here | a thread of its own | nothing; it was a stop at a click when the game's thread wrote |
| Recording's clock (`clockLag`) | under 4 ms behind the host | the game computing | `advance` at the next pump | nothing |
| `pace` of a replay | 50 ms | a slow host | its origin moves on | a replay to watch only |
| Idle rest | until the next millisecond | - | - | nothing |
| The game's other threads | until the main one pumps, waits or sleeps | a stall | the next pump | the set-up screen's pointer stands during a stall |
| A minimized window's wait | 10 ms | - | - | nothing |
| Movie pictures | the length of a stall | a stall | shown one after another at once; a silent movie one (Smacker) or two (Bink) frames late goes on from there | with sound a short rush of pictures, then in time with it |
| Browser: turns | 10 ms | the game computing | at the next clock, wait or pump | nothing |
| Browser: IndexedDB | the files written since the last copy | saving | in the background | nothing; closing the page at once may lose the last save |

### Keyboards

Typed through X11 with the keyboard maps of us, fr, de, pl, ru, Dvorak and
pl with Escape and Caps Lock swapped: save names came out in the
language's code page, French with an AZERTY pack or a QWERTY keyboard
alike, `ą` and `Ł` with AltGr, Cyrillic in Russian; with a Russian layout
in English the English table types Latin. S opens the save screen on the
key that types s. Dead keys and input methods are not followed yet.

### At a desk

Checked on a virtual X11 display (Xvfb with openbox) and a headless
Wayland compositor (weston, client-side decorations through libdecor's
GTK plugin), with sound through a PulseAudio null sink, at real time:

- the window opens full screen by default, 800x600 letterboxed without
  blur; the recorded pointer positions were exact at scales 1, 1.17,
  1.6 and 1.8 (corners included), and clamp to the edge outside;
- a minimized window takes 2% of a processor;
- focus loss, minimize and restore reach the game, which redraws and
  takes input again;
- closing the window quits at the main menu and during the intro, and
  asks first on the adventure map and in combat;
- muted music and sound give a silent mix.

The pointer's feel, scrolling and the sound by ear need a person and a
real GPU.

### Walking through the game

Replays drove: a town (build, recruit, Blacksmith, Marketplace, Mage
Guild, Fort, Tavern hire), manual combat (shooting, Lightning Bolt from
the spell book, wait, defend, ballista, melee, flying), auto and quick
combat, retreat, the meeting and hero screens (artifacts to the backpack
and between heroes), a level-up choice (Tutorial), spell book, view
world, underground, kingdom overview, puzzle map, scenario information,
adventure options, digging, every system option (all persisted in
`registry.reg` across a restart), save and load from each place the game
offers, restart scenario, quitting to the main menu and to the desktop,
high scores, credits, a campaign start with its bonus choice and video,
hot seat with two humans, the random map generator and the Tutorial.
Surrender, a siege, a combination artifact and the quest log were not
reached.

### Saves from Windows

Saves written by the Windows game load and play on; the decompilation's
save reader (`tools/homm3-save` on `decomp-complete-4.0`) parses the
port's saves to their end. Both needed the bit-field layout below. The
gzip trailer's CRC of a port save covers a different tail than the
original's would, because a copied empty vector has no storage in the
host library and so resets zlib's CRC; neither game checks it.

### The sanitizer preset

```sh
nix develop .#linux
cmake --preset linux-asan && cmake --build --preset linux-asan
ASAN_OPTIONS=halt_on_error=0:detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=0 \
  build/linux-asan/Game/heroes3
```

AddressSanitizer and UndefinedBehaviorSanitizer, 32-bit, reporting and
going on. Alignment is not checked: the game's records are packed to
their file layouts. Findings and what the port does about them:

| Report | Where | Disposition |
| --- | --- | --- |
| overlapping `memcpy` | `TTextResource`, `TSpreadsheetResource` | port uses `memmove`, the VC6 result (Shared-source edits) |
| reference to element 0 of an empty `std::vector` | save and load of empty lists | original; yields the null pointer on both libraries |
| index 163 of `HeroPix[163]` | scenario selection | retail bug in the source; same layout, same result |
| member call on a null `CDPlayHeroes`, `TCombatWindow` | `GetRemoteData`, `combat_message` | original; both return before touching the object |
| heap read 1 byte before a string | `DrawBoundedString` on the level-up text | retail bug in the source; reads the allocator's byte as Windows did its heap's |
| heap read 4 bytes before a vector | `THeroScreenWindow`'s `Widgets.back()` | retail bug in the source, never used |
| index -1 of a hero list, invalid hero IDs | `readHeroData` | retail bug in the source |
| shift by 40 to 69 or by -1 | `InsertSound`, `SetEnvironmentOrigin`, `oldmain` | x86 masks the count; Clang emits the same instruction |
| NaN to `i32` | `SetupPuzzlePieces` with no obelisks | VC6 gives 0 and SSE2 0x80000000; the game then sets the number to 0 itself |
| -2.5e9 to `i32` | `net_value_of_location` | mended: VC6 keeps the low 32 bits, 1794967296, and SSE2 gave 0x80000000. The source now goes through `i64`, which gives VC6's number on Linux and in the browser |
| index -1 of `hexcell[187]` | `army::range_attack` | the address is formed before `ValidHex` rejects it; nothing is read |
| index 254 of `hexcell[187]` | `get_hypnotize_value` | original; **open**: it reads the members of `combatManager` behind the grid, whose sizes differ with the host's strings and vectors, so the AI may value a spell differently |
| index 8 to 12 of `wallTargets[8]` | `should_stay_in_castle` (siege AI) | retail bug; the result depended on the tables that follow in the program, so the source has the hexes that Complete's executable reads there (12, 0, 0, 12) |
| index -1 of `TCreatureTypeTraits[150]` | `create_skeletons` | retail bug in the source; an empty slot's zero count cancels what was read |
| an invalid hero ID saved | `SaveBoatPool`: `get_new_boat_id` adds a boat whose fields are never set | original uninitialized memory; now the boat has no hero (table above) |
| a random map that its seed does not fix | the random map generator reads the first keymaster's tent colour (`m_nextKeyTentColor`) and the town flags of the zones that `create_zones` adds, and sets neither | original uninitialized memory; the 32-bit and the 64-bit build made different maps, and the latter another one in some runs. Now the first tent has the first colour and these zones allow no town, like all else that `create_zones` clears in them, so a seed gives one map in every build |
| one pixel of a new bitmap shown without being set (seen in the tests' pictures) | `CreditsWait` copies the menu behind the credits without the pixels of value 1, and the menu has one | original uninitialized memory; now the pixel has the menu's own value |
| integer division by zero | `oldmain`'s first-start Bink speed test | the test movie did not open: `hasLoop` compared the address of an empty string with that of another, which is one address only where the compiler pools them; off Windows it now compares the text, which gives the pooled result |

The walks through the game give the same screenshots in the sanitizer
and the release build. Valgrind
also sees the bottom view's end time, the view world window's level and a
text field read before they are set, as the original did.

### Long automatic games

`gosolo`, typed into the adventure map's chat, is the game's own solo
mode: the computer plays the person's side. It ran 61 days of Irrational
Hostility, 99 of Crimson and Clover and 97 of Free for All with eight
players without a crash or a hang, at 8 to 20 s of processor time an
in-game week and with 56 to 97 MB of memory, not growing. Two runs of 45
days with sound are the same in screenshots, sound and saves.

## What is still on the shim

Everything below still goes through the Win32 shim, which has no
`windows.h` any more.

The interfaces follow where the original developers cut the game from
its platform. Loki's Linux port, which DotEmu's Android HD build kept
(its symbols name the files, see `docs/reference/native-symbol-coverage.md`
on the decomp branch), replaced three Windows files with its own:
`kbwin.cpp` by `kblinux.cpp` (the entry, the window, the message pump,
the keys and the game's clock `GameTime`), `smackmgr.cpp` by
`smackmgr_linux.cpp` (the movies) and the DirectPlay and Windows Sockets
code by `sk_linux.cpp` (its `skNet` network layer). The game's other
files stayed, with their calls. New World keeps `kbwin.cpp` and the
rest as the game's own and moves the calls below them instead, so that
the Windows build stays the original; the interfaces are therefore cut
by service (the clock, the window and its input, the screen, files,
movies, sound, the network), and one Loki file's worth of calls can span
several of them. The clock, the first to move, is the one `GameTime`
read in both ports, and the other direct readers of `timeGetTime` and
`Sleep` (`CTimer`, the sound helpers) read it too.

The window, its messages and the pump, the pointer and keys, and drawing
followed, and with them `windows.h` itself.

| Use | Where | On the port |
| --- | --- | --- |
| DirectPlay, COM, Windows Sockets | `dxplay.cpp`, `multiplayerwindow.cpp`, `mainmenu.cpp`, `remote.cpp` | `dplay.cpp`: no class is registered, `CoCreateInstance` fails and `WSAStartup` reports no network, so multiplayer is not available |
| `stricmp`, `strrev`, `_fullpath`, `__min`, `__int64` and other runtime names | throughout | `msvcrt.h`, `msvcrt.cpp` |

Why these are still here:

- Network play has no transport on the port. `dxplay.cpp` is written on
  DirectPlay's objects, and an interface cut before there is a second
  transport to put under it would be a guess; Loki made that cut at
  `skNet`, in `sk_linux.cpp`. Until then the two headers and the types
  they need (`objbase.h`) only let the code compile and fail as on a
  Windows machine without a network.
- The runtime names are the C library that the game was written with, not
  Windows calls. They keep the Microsoft behaviour where the host's
  differs, and cost nothing where they are.

`min` and `max` are those of `includes.h` in every file. It adds templates
for compilers other than VC6, which ranks every integer to `int`
conversion above integer to `double` and so gives any two integers to its
`int` overloads.

## Failures and deliberate no-ops

The interfaces of `include/Platform` drop nothing silently on the port. A
call that fails either returns the failure to a caller that handles it (a
file that does not exist, a setting not made yet), or writes a
`[homm3]` line saying what failed and where, and mostly both. These do
nothing, or answer with a fixed value, on purpose:

| Call | On the port | Why |
| --- | --- | --- |
| `claimInstance` | always succeeds | a second copy is not refused; the two share a player's folder, so the last to save a game or a setting wins |
| `openForAccess` and `openFile` of an installed file for writing | open it for reading | the installed game is never written; the game only reads the archives it opens this way, and a write then fails and is logged |
| `startSoundSystem`, `prepareSmacker` | nothing | Miles starts and Smacker's MMX switch have no counterpart |
| `musicStatus`, `sampleStatus` of no handle | 0, no status | the game asks before its first music; Miles answers the same. Every other sound call without a handle is ignored as Miles does, and logged |
| `pauseMovie` of no movie | nothing | the campaign window pauses a preview that did not open, which `openBink` has logged; Bink ignores it too |
| `summarize`: the costs of reading, decoding and drawing | 0 | the game's first-start speed test then chooses Bink |
| `smackerPreload`, `binkNoSkip` | ignored | a movie is read as it plays and never skips a frame |
| the menu calls of `Window.h` | nothing; no menu loads | the window has no menu bar; the menu repeats keys and buttons of the game, and opens the about box, a Windows dialog |
| `blitWait` | ignored | a copy in memory never waits for a display chip |
| `styleWindow`, `placeWindow`, `windowOrigin` | nothing; 0,0 | the window system frames and places the window, and the pointer's coordinates are the screen's own |
| `capturePointer`, `releasePointer` | nothing | SDL keeps the pointer's events while a button is down |
| `readDesktopMode` | 16 bits, 1024x768 | the game asks whether its 16-bit pixels fit the desktop, and the window converts them |
| `beep` | nothing | the game beeps only before a notice that says what is wrong |
| `openHelp` (F1), `openProgram` | reported | `HEROES3.HLP` needs Windows' help program, and the online service's `autorun.exe` is a Windows program |
| `force_feedback` | no device, no effect | Immersion's mice and library are for Windows; the game handles their absence |
| `beginFineClock`, `endFineClock` | nothing | the host's clock is always as fine as the game needs |

## Shared-source edits

The port changed shared sources only where the host's library or a
Windows path needs it; each keeps the Windows behaviour.

- A custom campaign of the `Maps` folder opens by its host path
  (`customcampaign.cpp`). It went through the C++ library's own `open`,
  which knows nothing of the game's folders, so on the port it was
  never found there.
- `hiscore.cpp` opens `HiScore.dat` through `platform::openDescriptor`.
  Its `::open` was the host's on the port, which wrote a file named
  `.\DATA\HiScore.dat` into the process's working folder.
- `kbwin.cpp`: `WinMain` calls `AppMain`, which has its body. The messages
  about a window's place, frame and repainting, the about box and the
  window class are compiled on Windows alone.
- `wingraph.cpp` creates, restores and releases DirectDraw's surfaces on
  Windows and the port's own in a short part beside it; the error table
  is Windows' too.
- `forcefeedback.cpp` and `u2dvers.cpp` (the version resource) have a short
  part, or none, for other hosts; the port gives its version as
  `heroes3.rc` does.
- `ZeroMemory`, `LOWORD`, `HIWORD`, `MAKELONG`, `DWORD` and `BOOL` in game
  code that has nothing to do with Windows are the C++ they stand for;
  [packed_words.h](../include/Game/packed_words.h) packs the two numbers
  of a reward.
- `singleselectionwindow.cpp` and `newgame.cpp` show the lists of maps and
  saved games by name first, and read the files afterwards
  ([Folder.h](../include/Platform/Folder.h)); `maptext.cpp` can take a map's
  texts from bytes that another thread has read. This is the same on Windows,
  except for the thread.
- `event_record.cpp` names a boat by its place in the pool and not by its
  address, which went stale when the pool grew. `game.cpp` takes no first
  element of an empty list and does not divide by a map's obelisks when it has
  none. `town.cpp` spells out the row that the original found behind its table
  of costs.
- `TObjectType` (`objecttype.h`) has a member that is always zero where
  pointers have 64 bits, because the map editor compares whole objects.
- `screen.h` has the margins beside the 800 columns
  ([The width of the screen](#the-width-of-the-screen)). They are 0 on Windows,
  and every drawing is where it was.
- `lodfile.cpp` calls `platform::beforeLoading` before it looks for an
  item, which is empty on Windows and shows the last drawing on the port.
- `mapcell.cpp` draws as many random numbers as VC6's code does: `resize`
  with one `CObject()` made once. The engine branch writes out the order of
  two draws in one expression, and the order of equal elements in a sort.
- `setp` takes two arguments.
- `rand` and `srand` are `platform::msvcRand` and `msvcSrand` in every
  shared source the game compiles; the random map generator seeds with
  `platform::currentTime`. A grep for `rand(` and `srand(` not preceded by
  `.`, `>`, `:` or an identifier character finds none left in `src/Game`,
  `src/ResourceManager`, `src/Editor/rmg*.cpp` and the headers.
- Game paths open through `platform::openFile` (`winfile.cpp`'s text
  files, `misc.cpp`'s `FileSize`, the resource manager) and
  `platform::openGzFile` (`gzfile.cpp`), and the POSIX `open` calls of
  `game.cpp` and `misc.cpp` are the runtime's `_open`.
- `gzinflatebuf.cpp` includes `<string.h>`, which VC6's `<string>` gave
  it.
- `THeroRecord` (`hero.h`), the hero of two network messages, also has the
  original's 1170 bytes with the string of the host's library.
- For libc++ the browser build keeps `std::auto_ptr`, `bind2nd` and
  `binary_function` (`_LIBCPP_ENABLE_CXX17_REMOVED_*`), and the shim's
  `winsock.h` names `u_long`, which musl gives only on request.

## Divergences from the original

| Behaviour | Original | Port | Why |
| --- | --- | --- | --- |
| `type_map_square::remove` and the generator's `remove_object` of an object they do not hold | `erase(end())` copies elements from beyond the vector until it meets the end again | the host library's `erase(end())` drops the last element | undefined in both; the test that reaches it is unchanged |
| Movies | RAD decoders, the picture following the sound | FFmpeg decoders; picture and sound both on the game's clock | no RAD libraries on the host |
| Sound timing | a sample ends when the sound card has played it | a sample ends when the game's clock has passed its length | the game waits for its sounds; it must not depend on the host |
| Music resume positions | Miles' file positions | frames of the decoded music | the game only stores and returns them |
| Network play | DirectPlay and Windows Sockets | not available | no transport yet |
| The last bit of some sound samples (browser build) | Miles and RAD | FFmpeg's portable C decoders round a sample one step from its x86 SIMD code at times | no SIMD code in the browser build of FFmpeg; the game never reads its sound back |
| Partial redraws of the battlefield | shadows darken in rectangles beside moving stacks, cut numbers and outlines stay behind, blasts pile up, a shot at a close target shows unset memory ([optional fixes](optional-fixes.md#drawing)) | each frame restores, clips and redraws the same bounds | a fault of the original, pixel for pixel the same in both before the fix; it changes no timing, draw or state ([Drawing](#drawing)) |
| Shown parts of windows | marks, panels, bars, hints and buttons that keep an old picture ([optional fixes](optional-fixes.md#drawing)) | drawn or shown whole | faults of the original; pixels only |
| Flags of the first hero in the briefing of a campaign that starts with a choice of heroes | reads the entry before the list, whatever is in memory there | takes the first choice | a read outside the list; it crashed the port |
| Force feedback | an iFeel mouse if present | never present | no device on the host |
| Lists of maps and saved games (every build) | reads every file, then shows the list; at most 5,000 names | the same with any number; on Linux, the Mac and the Switch the window for a new scenario opens before its maps are read, and does nothing but wait for them and remember Back | the window came late with many files |
| Adventure map and world view under a finger, at the screen's edge and with Ctrl and the arrow keys | jumps from square to square; no touch | by squares too, and a finger moves them; with `HOMM3_SMOOTH_MAP`, off by default, by the pixel at the same pace, and they settle on a whole square; with `HOMM3_FREE_MAP_SCROLL`, off too, they stay where they stop | touch screens; smooth scrolling is easier to follow, and the game sees whole squares |
| Map that comes to a chosen hero or town, and to the first hero of a turn | jumps there | the same; with `HOMM3_SMOOTH_MAP` it glides there in at most 0.45 s, except to the other level, and in a hot seat game it still jumps as a turn begins | the player sees where the place lies |
| Heroes that walk, of the player and of others | two to four pictures for a square, 50 ms each | the same; with `HOMM3_SMOOTH_MAP` as many as the display shows, in the same time and with the same pictures of the legs | the map moves with the hero, so the jumps are those of the whole view |
| Width of the adventure map and world view (not on Windows or in the browser) | 19 columns, 800 pixels | as wide as the display's shape, up to 1400 pixels ([The width of the screen](#the-width-of-the-screen)) | wide displays; the rules still use the 19 |
| Memory errors with `HOMM3_FIX_MEMORY` (off, but for the `switch` preset) | reads and writes outside its data in a few places | stays inside | another memory layout would not survive them ([switch.md](switch.md#memory-errors-of-the-original)) |

## Assumptions about the processor

- Bit-fields are laid out as Visual C++ lays them out (`-mms-bitfields`).
  `type_point` packs `short` fields of 10, 10 and 4 bits under
  `pack(1)`: Visual C++ starts the second field in a new `short` and
  gives four bytes, GCC and Clang let packed fields straddle and gave
  three. Saved games write it and the records that hold it with
  `sizeof`, so the port's saves did not load on Windows and a save from
  Windows stopped the port. Saves the port wrote before this do not load:
  the game stops with a `length_error`. `NewmapCell`, `pathCell` and what
  holds a `type_point` changed size too, but only in memory. The build for
  Linux compiles [engine_types.cpp](../tests/engine_types.cpp) and
  [record_layouts.cpp](../tests/record_layouts.cpp), which check it.
- The sources name integers by size, so a 64-bit `long` changes nothing.
  Records with pointers have another size in a 64-bit program
  ([Integer types](integer-types.md#64-bit-programs)).
- `byteorder.h` assumes little-endian data.
- File sizes come from `ftell` into `i32`.
- The random map generator keeps its `time` seed in an `i32`.

## Next steps

1. Network play: a transport for the port, and the interface between it
   and `dxplay.cpp`.
2. Follow the sanitizer build's open differences (Testing), and add the
   scenes that the comparison with the original still lacks (Testing).
3. Languages: Chinese and its double-byte text
   ([languages](localization.md)).

## Open questions

- How long must `new-world` compile with VC6? Shared code is still
  C++98 with VC6's library: `std::auto_ptr`, `throw()` specifications and
  iterator assumptions. libc++ (Emscripten, the Android NDK) removes
  `auto_ptr` in C++17 unless `_LIBCPP_ENABLE_CXX17_REMOVED_AUTO_PTR` is
  defined, which the browser build does.
- Case matching covers ASCII letters only. Localized installations with
  non-ASCII file names would need byte-exact names.
- The enum bit-fields of `mapcell.h` are signed on every compiler where
  their enum has a negative value. `ScholarInfo::primary_skill` is a
  3-bit `TPrimarySkill`, which has none: VC6 reads it as signed, Clang as
  unsigned. The game stores only 0 to 3 there.
