# Building with Visual Studio

[src/Heroes3.sln](../src/Heroes3.sln) builds the game, the map editor and the
campaign editor with Visual Studio 2022 or 2026. Nobody has played these
builds yet.

## Install

- Visual Studio, any edition, with the workload "Desktop development with C++".
- MFC for the editors. It is the individual component "C++ MFC" for x86 and
  x64 and the latest build tools. When it is missing, the build of the editors
  stops with error MSB8041.
- [Python 3.8](https://www.python.org/downloads/windows/) or newer, or the
  Python that Visual Studio can install. It writes the files described below.

When something is missing, Visual Studio offers to install what
[src/.vsconfig](../src/.vsconfig) lists. Python is not in that list.

## Build

1. Open `src\Heroes3.sln`.
2. Choose Build > Build Solution.

The programs are `HEROES3.EXE`, `h3maped.exe` and `h3ccmped.exe` in
`build\vs`. To run them, put them into a copy of your game folder. They have the
names of the original programs and would replace those. They do not need the
Visual C++ Redistributable. Network games need DirectPlay, which Windows has
under "Turn Windows features on or off", "Legacy Components".

From a Developer Command Prompt at the root of the checkout:

```bat
msbuild src\Heroes3.sln /m /p:Configuration=Release /p:Platform=Win32
```

The first build runs [retail_inputs.py](../tools/retail_inputs.py). It writes
the icons and pictures and the import libraries for Miles, Bink, Smacker and
the mouse library. The repository does not contain these files.

## Settings

Set these as environment variables before you start Visual Studio, or pass
them to `msbuild` as `/p:Name=Value`. Rebuild the solution after a change.

| Name | Meaning |
| --- | --- |
| `Homm3FixBugs=1` | Turn on the [optional fixes](optional-fixes.md). |
| `Homm3CheckGameDisc=1` | Ask for the [CD](disc.md), like the original. |
| `HOMM3_GAME_EXE`, `HOMM3_H3MAPED_EXE`, `HOMM3_H3CCMPED_EXE` | The path of your own program. Its pictures replace the grey ones. |

The pictures are written once. Delete `build\vs\retail` to write them again.

## The keyboard

Every window can be [used with the keyboard](porting.md#windows-without-a-mouse),
as on the other platforms. The Visual C++ 6.0 build does not have this.
[FocusInput.cpp](../src/Platform/Windows/FocusInput.cpp) takes the keys from
Windows' messages, and [FocusGlow.cpp](../src/Platform/Windows/FocusGlow.cpp)
draws the light on DirectDraw's screen.

## Gamepads

The game can be played with a [gamepad](porting.md#gamepads) when SDL3 is there.
Put `SDL3.dll` beside `HEROES3.EXE`: the 32-bit one, from
`SDL3-<version>-win32-x86.zip` of [SDL's releases](https://github.com/libsdl-org/SDL/releases).
The build needs no part of SDL. Without the file only the gamepad is missing.

## What differs from the Visual C++ 6.0 build

[Heroes3.props](../src/Heroes3.props) holds the settings of all projects.

The project `Platform` ([src/Platform/Windows](../src/Platform/Windows)) has
every call to Windows, DirectDraw and the sound, movie and mouse libraries. The
game and the editors link it. It is the only project with the headers of those
libraries on its include path, and it compiles for `__cdecl`, which its
functions name with `PLATFORM_CALL`, because the game itself is compiled for
`__fastcall`.

**Floating point.** Visual C++ 6.0 computes on the x87 with 53 bits. The
projects use `/arch:IA32 /fp:precise`, which does the same. A test program
compared the two for 21 kinds of expression, most of them with 3000 random
values. That test and a search through the old object code found three
differences, which the sources now avoid:

- A function that returns `float` returned the unrounded value. Functions
  whose last step is a calculation now return `double`. Otherwise Learning
  gives 1049 instead of 1050 experience for a chest of 1000.
- A number too large for `i32` kept its low 32 bits. Newer compilers give the
  smallest `i32`. The code converts through `i64` where this happens.
- A `float` calculation was rounded when a function call interrupted it. The
  sources round there with a cast or a variable.

With SSE2, the default of Visual Studio, many more results change.

The last digit of `sin`, `cos` and `atan` can differ in the new runtime. The
game uses them only to draw spells and missiles.

**Order.** `std::sort` puts equal elements in another order when there are
more than 16. [originalSort](../include/original_sort.h) keeps the old order.
Two random draws in one expression can also change places, so each has its own
statement.

**Exceptions.** `catch (...)` no longer catches an access violation. No place
in the sources depends on that. After such a fault the program ends without
cleaning up.

**Errors.** `new` returns `NULL` when there is no memory, as before: the
game links `nothrownew.obj`, and MFC has its own `new`.
[invalid_parameter.cpp](../src/invalid_parameter.cpp) lets runtime functions
return an error for a bad argument. Without it the program would end.

**Safety checks.** The compiler's stack check (`/GS`) is on and ends the
program when a buffer on the stack overflows. The checks of the standard
library are off, because the original reads past the end of some vectors.

**Manifest.** The programs have none. With one, Windows would no longer
redirect files that a user without administrator rights writes to the game
folder.

**DirectPlay.** The current Windows SDK has no DirectPlay headers.
[vendor/directplay-6.1](../vendor/directplay-6.1/README.md) replaces them.

**Network messages.** Two messages send whole `hero` records. A hero contains
a `std::string`, which has 24 bytes in the new library instead of 16.
`THeroRecord` in [hero.h](../include/Game/hero.h) keeps the size of the
message.

**Mistakes of the original.** Some read memory outside a table or before it is
set, so the result depends on the compiler. For example:

- The computer's value for Hypnotize reads behind the battlefield's hexes.
- The first hero of a campaign with a choice of heroes is read from before
  the list until the player clicks a choice.
- The random map generator uses an unset rule for an object without a
  relative in the object table.

## Checks

[The workflow](../.github/workflows/visual-studio.yml) builds the solution
with the newest Visual Studio and with 2022, and once with both settings on.
It fails when a program is missing. The project `TypeChecks` compiles
[the checks](../tests) for sizes of records and types.
