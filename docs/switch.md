# Nintendo Switch

The Switch build is the [POSIX port](porting.md) compiled for the console's
64-bit ARM processor as a homebrew program, `homm3.nro`. It needs a console
that runs homebrew and an installed Heroes III Complete.

Status: it builds and links. The same game sources with 64-bit pointers run
on ARM64 Linux: new game, load, walking, a battle, a month of computer turns
and a random map. The full `ctest` suite has not been completed there, and
`assets_sounds` fails with Debian's FFmpeg 7.1, which rounds IMA ADPCM with
a multiplication; the port's decoder gives the format's exact samples for
all 1,232 sounds, and the game does not use FFmpeg's for them. It has run on a
console, where the speed of the freely scrolled map was measured: 60 frames a
second, 1064 wide. **The controls have not been checked on a console since
they became shared with the desktop's gamepads**, nor has every other part
that only the console has (the files of `src/Platform/Switch`, SDL's Switch
drivers).

## Build

Only Docker is needed:

```sh
tools/switch/build.sh        # build/switch/Game/homm3.nro
```

`--title NAME` and `--icon FILE` set what the homebrew menu shows, "Heroes
III" and libnx's icon by default. The icon is a 256x256 baseline JPEG, which
has no transparency:

```sh
tools/switch/build.sh --title "My title" --icon ~/icon.jpg
```

Later builds keep both, and an empty value brings the default back. In CMake
they are `HOMM3_TITLE` and `HOMM3_ICON`.

The [image](../tools/switch/Dockerfile) is devkitPro's devkitA64 with Clang
19. Clang compiles because GCC has no `-mms-bitfields` for AArch64 and
the saved games depend on it; devkitA64's GCC links
([cmake/switch.cmake](../cmake/switch.cmake)). By hand, with those tools:
`cmake --preset switch && cmake --build --preset switch`.

## Install

```text
sdmc:/switch/homm3/
    homm3.nro
    Data/ Maps/ Mp3/     copied from the installed game
    log.txt              the host's messages of the last run
sdmc:/switch/homm3-saves/
    <profile>/           one for each user of the console, made by the game
        Games/           saved games; those of a PC can be copied here
        registry.reg     settings
        profile.txt      the user's nickname
```

The user is the one that the console asked for as it started the program, or
the only one it has. Else the system's window asks, and without an answer the
game ends. A user who is deleted and made again is another one to the console;
the old folder stays, and its files can be moved to the new one.

Start it as an application (hold R while opening a game to reach the
homebrew menu), not from the album. If it stops, `log.txt` and
Atmosphère's `atmosphere/crash_reports` say where; keep
`build/switch/Game/heroes3.elf` of the same build to name the addresses.

## Controls

| Control | Does |
| --- | --- |
| Left stick | the pointer: slow and exact while it leans a little, and faster after half a second all the way over. It brakes for a moment at a button, an enemy or another thing to click |
| Right stick | moves the adventure map and the world view; scrolls a list, in the lists of maps and saved games with the chosen row staying in view, or a long text, and turns the pages of the spell book, which takes the frame of the cross away; in battle, on an enemy, the side to attack from |
| A | after the cross: uses what that has marked, wherever the pointer is. After a stick: left button. On a save, a map, a skill, a reward or a bonus that is chosen already it loads, saves, begins or says OK, and so it does while a message is open and the pointer is on none of its buttons, and in the lists of saved games while it is on nothing else |
| ZR | on the adventure map the hero goes on along the path that is set; elsewhere left button at the pointer |
| ZL | right button, on the same thing as A; hold it for a description |
| X | on the adventure map the kingdom overview, which it closes too; held for 0.6 s it ends the turn. In the lists of saved games it deletes the chosen one, once the game has asked |
| B | Escape: closes or cancels the window. Nothing on the adventure map; the options (Plus) lead to the main menu |
| Plus | opens the options on the adventure map and in battle, and closes them. In the world view it opens the puzzle map; elsewhere Return, which closes that |
| Y | opens the spell book on the adventure map and in battle, and closes it. In the world view underground and back |
| L, R | on the adventure map the next hero and the next town; held for 0.4 s they open the hero or the town that is chosen. In a town the previous and the next town, in the window of a hero the hero before and the next one, in battle wait and defend, in the world view a smaller and a larger scale, in the kingdom overview the heroes and the towns. Nothing elsewhere |
| Cross | marks the next thing of a window, with a thin gold frame where the game does not mark it itself. It starts at what is under the pointer, if anything is. The pointer stays where it is, and a stick takes the frame away. In the lists of maps and saved games up and down choose, on a slider and a volume left and right change it (with nothing above or below it, up leaves it to the left and down to the right), and between a few skills, rewards, heroes or creatures left and right choose. In a town it goes through the buildings, which the game outlines, and the places below. In battle it moves the pointer from hex to hex, starting at the creature that is to act, and below the field to the buttons; an enemy is attacked from the side that it comes from. It moves the world view, as the right stick does. On the adventure map and where nothing lies further that way, the arrow keys. Held, it repeats |
| Press the left stick | on the adventure map the hero visits the place it stands on once more; elsewhere Backspace, which repeats when held |
| Press the right stick | Tab, for the chat line and its codes |
| Minus | opens the world view from the adventure map and closes it. Elsewhere, and while a chat line is written, the software keyboard with the text of the active field, as a click on the field opens it; Plus then sends a chat line |
| Touch: tap | left click, which leaves the pointer where it was |
| Touch: rest 0.4 s | right button |
| Pointer at the screen's edge | scrolls the adventure map, unless a stick or a finger does; so do Ctrl and the arrow keys of a keyboard. With smooth scrolling the edge moves the world view too |
| Touch: move | scrolls the adventure map, the world view, a list or a long text and runs out when let go in motion; turns a page of the spell book; elsewhere the left button is held |
| Touch: two fingers | closing in on the adventure map opens the world view and there makes the scale smaller; spreading makes it larger, and beyond the largest returns to the map at that place |

The maps scroll by whole squares, and heroes walk in two to four jumps for a
square, as in the original. A build with `HOMM3_SMOOTH_MAP` moves both by the
pixel at the same pace, on the player's turn and on the others', and glides to
the hero or town that is chosen or begins the turn. A map that a
finger, a stick, the edge or a key has moved settles on a whole square. With
`HOMM3_FREE_MAP_SCROLL`, which turns `HOMM3_SMOOTH_MAP` on, it stays where it
stops, also between two squares; a click goes to the square that is seen there:

```sh
tools/switch/build.sh -DHOMM3_SMOOTH_MAP=ON         # OFF by default
tools/switch/build.sh -DHOMM3_FREE_MAP_SCROLL=ON    # OFF by default
tools/switch/build.sh -DHOMM3_WIDE_SCREEN=OFF       # 800 x 600; ON by default
```

Later builds keep the options.

[Switch/Controls.cpp](../src/Platform/Switch/Controls.cpp) reads the pads and
the panel through libnx and opens the software keyboard.
[Hosted/Controls.cpp](../src/Platform/Hosted/Controls.cpp) makes the game's
input of what it read, and knows nothing of the console.

The test `controls` runs this code on Linux with buttons, sticks, fingers
and a keyboard of its own (`tests/posix/controls.cpp`). The test `redraw`
scrolls the adventure map and the world view on an installed game,
compares each picture with a complete one and checks where the maps go
(`tests/posix/scrolling.py`).

## SDL2 in place of SDL3

The port is written for SDL3, of which devkitPro has an unreleased branch
only (`switch-sdl-3.4`). Until it is released, the console uses devkitPro's
SDL2 package: [src/Platform/Sdl2](../src/Platform/Sdl2/Sdl.cpp) stands in
SDL3's place on the include path and carries its calls out through SDL2, so
the sources of `src/Platform/Hosted/Sdl3` are the same in every build. To go back,
configure with `-DHOMM3_SDL2=OFF` and an SDL3 in the image, then delete the
folder and the option. On Linux `-DHOMM3_SDL2=ON` tests the adapter.

Two things in it are more than another spelling:

- SDL2 has no pixel-art scaling. The picture is doubled without blending,
  then scaled to the screen with it.
- SDL2 asks for a time-critical sound thread, and its Switch code gives
  that the lowest priority (0x3b, the game's main thread has 0x2c), so a
  busy game would starve it. The sound callback moves its thread to core 1
  with priority 0x2b.

## The wide adventure map

The display is 16:9, so the game's screen is 1064 x 600 here
([porting.md](porting.md#the-width-of-the-screen)).

## Memory errors of the original

The game read and wrote outside its data in a few places, which the PC
survived by luck of its memory layout. The address and undefined-behaviour
sanitizers found the ones that the test replays reach, and they are fixed in
every build. `HOMM3_FIX_MEMORY` turns on those of the `HOMM3_FIX_BUGS` fixes
that are about memory alone. The `switch` preset sets it; it is off elsewhere,
as every [optional fix](optional-fixes.md) is. The fixes that change how the
game plays stay with `HOMM3_FIX_BUGS`, which is off here too. Comments that
start `Retail bug:` still name some faults that no replay has reached.

## 64-bit pointers

The Switch has 64-bit pointers and a 64-bit `long`, like 64-bit Linux and
the Mac; [Integer types](integer-types.md#64-bit-programs) describes how the
game keeps its records. `TObjectType` gets a gap there, and the map
editor's obstacle brush compares whole objects with `memcmp`, so the gap is a member that
is always zero. The preset `linux64` builds and tests the same sources
without a console.

## Differences from the Linux build

- The program contains two zlibs, the game's and FFmpeg's.
  [ZlibNames.h](../src/Platform/Switch/ZlibNames.h) renames the game's.
- `thread_local` goes through libgcc's emulation (`-femulated-tls`): libnx
  keeps the thread pointer where Clang does not look.
- The game's tasks get 1 MB of stack; libnx's default is 128 KB. The main
  thread has the homebrew loader's 1 MB; the replays pass on ARM64
  Linux with 256 KB.
- No session recordings: the card is slow to write to.
- Network play is missing, as on the other ports.
