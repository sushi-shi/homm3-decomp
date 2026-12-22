# Porting

New World is moving the game from Win32 to other hosts: first 32-bit
Linux, then the browser (wasm32), maybe Android later. Each port must
play the same game as Complete. That means the same random sequence,
file formats, saved games and network messages. The Win32 builds (VC6
and clang-cl) stay as they are.

The whole game builds and runs on i686 Linux. It reaches the main menu,
plays a scenario, saves and loads games, and plays its sound, music and
Smacker and Bink movies, through SDL3 and FFmpeg. It switches between
English and the [languages](localization.md) of the player's localized
releases from System Options. Multiplayer is not available.

## Layering

```text
include/Platform/            interfaces called by shared game code
include/Platform/Win32Shim/  temporary <windows.h>, DirectX, Miles, RAD and runtime names
src/Platform/                the host services (C++17): Host, Window, Audio, Files, Movie, InputReplay
src/Platform/Sdl3/           the window, screen, input and sound output through SDL3
src/Platform/Ffmpeg/         Smacker, Bink and MP3 through FFmpeg
src/Platform/Posix/          files and the program's entry
src/Platform/Win32Shim/      the shim's Win32 calls over the host services
tests/posix/                 tests of the POSIX build, and the gameplay replays
cmake/posix.cmake            the POSIX build (HOMM3_PLATFORM=POSIX)
```

Shared game code is still built by VC6 and stays VC6-era C++. On
Windows each interface of `include/Platform` is the original call,
inline, so the Windows programs compile as they did. Files that only the
POSIX build compiles use C++17.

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

`main` ([Main.cpp](../src/Platform/Posix/Main.cpp)) starts the host
services and then calls the game's own `WinMain`. The game's code above
the shim is unchanged apart from the edits listed under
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
current folder is the shim's own: `chdir` and `_getcwd` change and report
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
running beside it ([Host.h](../src/Platform/Host.h)): one runs at a time,
and the others get their turn whenever the running one waits, sleeps or
pumps messages, in the order they were started. Their order is fixed,
the browser can run them as fibers, and the game's unguarded shared
state stays as consistent as it was on one Windows processor. A critical
section only has to remember its owner. Events, waits, `Sleep` and
`_beginthreadex` are built on this; `rand` keeps one state per thread.

### The window

The game's DirectDraw surfaces are memory in 5:6:5 RGB. The primary
surface is the platform window's 800 by 600 screen; a blit to it marks
the screen changed, and the next idle message pump presents it through
an SDL3 streaming texture, scaled to the window with letterboxing. The
game draws its own pointer; the system pointer is hidden while the
game's `ShowCursor` count is negative. An exposed window is presented
again rather than repainted by the game.

SDL's events become the window messages the game's window procedure
reads: `WM_KEYDOWN` and `WM_KEYUP` with the PC set 1 scan code in
`lParam` (the game reads only the scan code), the mouse messages with
Windows' double-click rule (a second press within 500 ms and a 4x4 pixel
square), `WM_ACTIVATEAPP` on focus changes and `WM_CLOSE`. `GetKeyState`
answers for the modifier keys from the same events.

### Movies

`SmackOpen` and `BinkOpen` receive the archive handle positioned at the
movie, as the game passes it from its `.vid` index. The shim reads the
RAD header for the numbers RAD reports (Smacker's frame count without its
ring frame, its frame rate) and decodes with FFmpeg's `smk` and `bink`
demuxers and decoders, into the game's 16-bit buffer: Smacker through its
palette, Bink from BT.601 YUV. A frame is due at the movie's rate on the
game's clock; a late frame is shown late rather than skipped. The whole
frame is the changed rectangle. `BinkGetSummary` reports the playing time
on the game's clock and no decoding cost, which the game's first-start
speed test reads as a machine fast enough for Bink. A movie's sound is
decoded whole when it opens and plays as a voice of the mixer from the
same moment, so picture and sound keep to the same clock; it pauses,
loops and stops with the movie.

### Sound

The Miles calls of `soundmgr.cpp` go to a mixer of voices
([Audio.h](../src/Platform/Audio.h)). Samples are the WAV files of the
sound archives in memory (PCM, 8 or 16 bits); music streams are the MP3
files of `mp3/`, decoded whole by FFmpeg when the game opens them.
Volumes run from 0 to 127 as in Miles and scale the amplitude. A stream
position is a frame of the decoded music; the game only hands back what
it was given.

A voice's progress is reckoned from the game's clock, not from what the
host has played. The game waits for its sounds to end, so it must do
the same thing whether or not anyone listens, and a replay must stay the
same run. Whenever the game services its sound or pumps messages, the
mix is rendered up to the clock at 44.1 kHz in stereo and goes to SDL3's
default playback device, which gets at most the last 200 ms of a mix
that fell behind. With `HOMM3_AUDIO_RENDER` naming a file, the mix goes
to that WAV file instead, every millisecond of the game's clock, and no
device is opened; that is the test mode for runs without speakers. The
game's sound threads are tasks like the others, so nothing of the sound
needs a thread of its own.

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

The build is 32-bit: CMake adds `-m32` on a 64-bit compiler and stops if
that cannot link. The game sources are compiled with `-fsigned-char
-fwrapv -fno-strict-aliasing`, Microsoft's extensions (for the `i64`
literal suffix), and without the overflow checks distribution compilers
add (`_FORTIFY_SOURCE`, the stack protector): the game was built without
them, and they stop the program where its readers write past a buffer
into the next field. The flake turns nixpkgs' `fortify` and
`stackprotector` hardening off for the same reason.

### Floating point

VC6 computes on the x87 at the 53-bit precision Windows sets, and the
game's `/Op` rounds each value to its declared type when it is stored.
The port builds with SSE2 (`-msse2 -mfpmath=sse`), whose double
arithmetic is IEEE double, the same as the x87 at 53 bits inside the
range of normal numbers, and evaluates float expressions as double
(`-ffp-eval-method=double`), rounding them to float where VC6 does: at
assignments, casts and calls. Contraction into fused multiply-adds is
off. The x87 at 53 bits was the other choice; Clang keeps float values
in registers across statements without `/Op`'s rounding, so it would
match less often. The C library's transcendental functions may still
differ from Microsoft's in the last place.

| Test | Checks |
| --- | --- |
| `platform` | `msvcRand` against the runtime's published first values for seeds 1 and 0, wrapping, per-thread state; path resolution; the `stricmp` and `_fullpath` shims |
| `resources` | every archive: entry count, directory CRC-32, CRC-32 over all expanded members; text tables, a palette, pictures, a font and `radar.def` |
| `resources_repeatable` | two runs print the same bytes |
| `gameplay` | the replays below, each run twice: the same screenshots, the same rendered sound and the same player folder (saved games, registry) |
| `languages` | the [language switch](localization.md#tests) with the packs of `HOMM3_LANGUAGES`; skipped without them |

## Replays and screenshots

`HOMM3_INPUT_REPLAY` names a script of timed input
([InputReplay.h](../src/Platform/InputReplay.h)). While it runs, the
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
```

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
sound and the player folders; it turns off address randomization with `setarch -R`
where it can, so that the saved fields below come out the same.

### What a save holds from uninitialized memory

These bytes of a saved game hold what the memory held before, on Windows
as on the port. They differ between runs unless the addresses do not
(address randomization off, the same environment):

| Bytes | Source |
| --- | --- |
| 32 reserved bytes after the header's version and game type (offsets 16 to 47) | `t_save_game_header::save` writes a stack buffer it never fills |
| the file-name field after the name's terminator (351 bytes in all) | the same function copies the name into a stack buffer and writes all of it |
| a town's `threatening_heroes` byte, until the AI has counted threats for it | `town::save`; only the AI's turn sets it |

A saved game's gzip CRC covers only the data after the last empty list
it writes: `save_vector` passes an empty vector's null pointer to
`gzwrite`, and zlib 1.1.3's `crc32` returns 0 for a null buffer. The game
does not check the CRC when it loads. This is the original arithmetic,
not a port difference, and `gzip -t` reports such a save as damaged.

## What is still on the shim

Everything below still goes through the Win32 shim. Each use moves to an
interface of `include/Platform` when its stage comes (Next steps).

| Use | Where | On the port |
| --- | --- | --- |
| Window, message pump, input, cursor | `kbwin.cpp`, `inputmgr.cpp`, `mousemgr.cpp` | `user32.cpp` over the platform window |
| DirectDraw surfaces | `wingraph.cpp`, `mousemgr.cpp`, `smackmgr.cpp` | `ddraw.cpp`: memory surfaces, the primary is the window's screen |
| Smacker and Bink | `smackmgr.cpp`, `binkmanager.cpp` | `rad.cpp` over the FFmpeg movies and the mixer |
| Miles sound | `soundmgr.cpp` | `miles.cpp` over the mixer |
| Files, folders, attributes | `winfile.cpp`, `game.cpp`, `misc.cpp`, `singleselectionwindow.cpp`, `customcampaign*.cpp` | `kernel32.cpp`, `io.cpp` over the game paths |
| Registry | `misc.cpp` | `advapi32.cpp`: `registry.reg` in the player's folder |
| Threads, events, critical sections, `Sleep`, `timeGetTime` | `soundmgr.cpp`, `singleselectionwindow.cpp`, `kbwin.cpp` | `kernel32.cpp` over the tasks and clock |
| DirectPlay, COM, Windows Sockets | `dxplay.cpp`, `multiplayerwindow.cpp`, `mainmenu.cpp`, `remote.cpp` | `dplay.cpp`: no class is registered, `CoCreateInstance` fails and `WSAStartup` reports no network, so multiplayer is not available |
| Immersion force feedback | `forcefeedback.cpp` | `IFC.h`: no device initializes |
| About box, WinHelp, menus, `ShellExecute` | `kbwin.cpp` | do nothing: the port has no Windows resources or help file |
| `MessageBoxA` | error reports | standard error, and an SDL message box outside replays |
| Victor PCX files | loose `.pcx` files, `SHOT*.PCX` | stops the program with a message: no archive resource uses it |
| `stricmp`, `strrev`, `_fullpath`, `__min`, `__int64` and other runtime names | throughout | `msvcrt.h`, `msvcrt.cpp` |

`min` and `max` are the `windows.h` macros until `includes.h` removes
them, as on Windows; the shim reads the host's standard headers before
it defines them. `includes.h` adds templates for compilers other than
VC6, which ranks every integer to `int` conversion above integer to
`double` and so gives any two integers to its `int` overloads.

## Shared-source edits

The port changed shared sources only where the host's library or a
Windows path needs it; each keeps the Windows behaviour.

- Vector iterators are spelled `std::vector<T>::iterator` where VC6's
  STL let a raw pointer stand for them, and `setp` takes two arguments.
- `rand` and `srand` are `platform::msvcRand` and `msvcSrand` in every
  shared source the game compiles; the random map generator seeds with
  `platform::currentTime`. A grep for `rand(` and `srand(` not preceded by
  `.`, `>`, `:` or an identifier character finds none left in `src/Game`,
  `src/ResourceManager`, `src/Editor/rmg*.cpp` and the headers.
- Game paths open through `platform::openFile` (`winfile.cpp`'s text
  files, `misc.cpp`'s `FileSize`, the resource manager) and
  `platform::openGzFile` (`gzfile.cpp`), and the POSIX `open` calls of
  `game.cpp` and `misc.cpp` are the runtime's `_open`.
- `type_map_square::remove` and `remove_object` test the vector's
  capacity where they tested the iterator as a pointer; that is the
  same test, which every library allows.
- `gzinflatebuf.cpp` includes `<string.h>`, which VC6's `<string>` gave
  it, and `TSpreadsheetResource`'s destructor and `font.h` were fixed
  earlier for the host library.

## Divergences from the original

| Behaviour | Original | Port | Why |
| --- | --- | --- | --- |
| `type_map_square::remove` and the generator's `remove_object` of an object they do not hold | `erase(end())` copies elements from beyond the vector until it meets the end again | the host library's `erase(end())` drops the last element | undefined in both; the test that reaches it is unchanged |
| Movies | RAD decoders, the picture following the sound | FFmpeg decoders; picture and sound both on the game's clock | no RAD libraries on the host |
| Sound timing | a sample ends when the sound card has played it | a sample ends when the game's clock has passed its length | the game waits for its sounds; it must not depend on the host |
| Music resume positions | Miles' file positions | frames of the decoded music | the game only stores and returns them |
| Network play | DirectPlay and Windows Sockets | not available | no transport yet |
| Force feedback | an iFeel mouse if present | never present | no device on the host |

## 32-bit assumptions met so far

- `font::TFontSpec` is read from a `.fnt` file with `sizeof`. It holds
  five pointers and `unsigned long` fields.
- `SpriteDataHeader` is copied from DEF bytes with `sizeof`. It holds two
  pointer fields.
- The shim's `DWORD` and `LONG` are `long`, as on 32-bit Windows; `long`
  and `int` both have 32 bits in `includes.h`'s overload choice.
- `byteorder.h` assumes little-endian data.
- File sizes come from `ftell` into `int`, and `_findfirst` returns a
  pointer as a `long` handle.
- The random map generator keeps its `time` seed in a `long`.

## Next steps

1. Remove the Win32 shim from the window, input, drawing, files,
   registry, threads and audio: interfaces of `include/Platform` whose
   Windows versions are the original calls.
2. The browser: wasm32 with Asyncify for the nested loops and fibers for
   the tasks, saves in IndexedDB, data packaged from the player's own
   installation.
3. Sanitizers and a ledger of retail bugs they find.
4. Languages: the French release's text entry, and Chinese
   ([languages](localization.md)).
5. Network play.

## Open questions

- How long must `new-world` compile with VC6? Shared code is still
  C++98 with VC6's library: `std::auto_ptr`, `throw()` specifications and
  iterator assumptions. libc++ (Emscripten, the Android NDK) removes
  `auto_ptr` in C++17 unless `_LIBCPP_ENABLE_CXX17_REMOVED_AUTO_PTR` is
  defined.
- Loose PCX files: port Victor's reader, or write a small one?
- Case matching covers ASCII letters only. Localized installations with
  non-ASCII file names would need byte-exact names.
- The enum bit-fields of `mapcell.h` are signed on every compiler where
  their enum has a negative value. `ScholarInfo::primary_skill` is a
  3-bit `TPrimarySkill`, which has none: VC6 reads it as signed, Clang as
  unsigned. The game stores only 0 to 3 there.
