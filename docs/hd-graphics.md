# HD graphics modes

With the HD mod's folder `_HD3_Data` the player chooses the size of the
game's screen, how many colours it has and how it is scaled to the window.
The settings are keys of `_HD3_Data\Settings\sod.ini`, which the game writes
in [the player's folder](porting.md#game-paths) and reads when it starts.
Without `_HD3_Data` the screen is the original's 800 x 600 in 16 bits (or
1280 x 720 with the [ERA rules](era-and-hd.md#screen)), and the window scales
it with nearest pixels.

[Modes](#modes) · [Window and full screen](#window-and-full-screen) ·
[Filters](#filters) · [Colours](#colours) · [Pointer](#pointer) ·
[What differs from the HD branch for Windows](#what-differs-from-the-hd-branch-for-windows)

## Modes

Setting: `Graphics.v2.Mode`. The HD mod has seven ways to draw, with names
like "32-bit GDI (resizable)" in its launcher. Here all of them draw through
[SDL3](porting.md#the-window) into the same window. The number still says how
many colours the screen has and which key names the filter.

| Mode | The mod's name | Colours | Filter |
| --- | --- | --- | --- |
| 0 | 16-bit DirectDraw (original) | 16 bits | nearest pixels |
| 1 | 16-bit DirectDraw | 16 bits | nearest pixels |
| 2 | 16-bit DirectDraw (resizable) | 16 bits | `Graphics.DD.Scaling` |
| 3 | 16-bit OpenGL (resizable) | 16 bits | `Graphics.OpenGL.Scaling` |
| 4 | 32-bit DirectDraw | 32 bits | nearest pixels |
| 5 | 32-bit GDI (resizable) | 32 bits | `Graphics.GDI.Scaling` |
| 6 | 32-bit OpenGL (resizable) | 32 bits | `Graphics.OpenGL.Scaling` |

-1 (the shipped value) and any other number mean 5, or 6 for a copy of the
game from Steam.

In the 32-bit modes the game itself draws with all its colours: palettes,
shadows, fades and text keep 8 bits a channel.

## Window and full screen

The window can have any size. The picture keeps its proportions, and black
bars fill the rest. A new window has the size of the game's screen
(`Graphics.Resolution`, [HD screen size](hd-screen.md#screen-size)), or less
when the display has no room for it. F4 switches to full screen, which covers
the monitor without changing its display mode.

| Setting | Default | |
| --- | --- | --- |
| `Graphics.MaximizedMode` | 0 | 1: the window starts maximised. |
| `Graphics.Fullscreen.Minimize` | 0 | 0: Shift+Esc minimises a full-screen game. 1: it minimises when it loses the focus. |
| `Graphics.OpenGL.Aspect` | 1 | 0: stretch the picture to the whole window. Modes 3 and 6. |
| `UI.ClipCursor` | 1 | Keeps the pointer in the window: 0 never, 1 while Ctrl is held, 2 Ctrl+Enter switches it. In full screen it is kept there anyway, unless `UI.AdvMgr.DragMap` is 2. |

## Filters

| Key | Mode | Values |
| --- | --- | --- |
| `Graphics.DD.Scaling` | 2 | 0 Linear, 1 Sharper, 2 2xSharper (default), 3 3xSharper |
| `Graphics.GDI.Scaling` | 5 | 0 none, 1 Linear Sharper, 2 Linear 2xSharper (default), 3 Linear + Sharpen, 4 BSA 2xSharper, 5 BSA + Sharpen, 6 Custom (shows none, as in the mod) |
| `Graphics.OpenGL.Scaling` | 3, 6 | the table below; -1 becomes 3, or 8 for a copy from Steam |

| Value | Name | |
| --- | --- | --- |
| 0 | None | The nearest pixel. |
| 1 | Linear | Blends the four pixels around a place. |
| 2 | Linear + Sharpen | The same, sharpened. |
| 3 | Hermite | Blends only close to the edge between two pixels. |
| 4 | Cubic | 4 x 4 pixels, Catmull-Rom. |
| 5 | Lanczos | 6 x 6 pixels, Lanczos-3. |
| 6 | BSA + Sharpen | Doubled with 2xSaI, then scaled and sharpened. |
| 7 | BSA + RCAS | Doubled with 2xSaI, then sharpened with FSR's RCAS. |
| 8 | FSR | AMD FidelityFX Super Resolution 1.0. |
| 9 | FSR Heroic | FSR changed by the HD mod's author to leave the letters alone. |
| 10 | Custom | A second such change. |

In modes 3, 5 and 6, Ctrl with + or - on the number pad steps through the
mode's filters that this computer has. The chat lines of the adventure map
name the new one. In modes 3 and 6 `sod.ini` keeps it.

SDL's own renderer draws nearest and linear pixels. Every other filter is a
program for the graphics card in OpenGL 3.2
([Programs.cpp](../src/Platform/Sdl3/Programs.cpp)). The window is opened with
OpenGL when the settings ask for such a filter, and always in modes 3, 5 and 6,
where the player can choose one at any time.

| What is missing | What is shown |
| --- | --- |
| OpenGL 3.2, or the game runs in the browser | Linear in place of every filter but None. Ctrl with + or - has only these two. |
| 2xSaI and FSR in this build | Hermite in place of the filters named BSA and of 7 to 10. They are not part of this repository: the build with Nix fetches them ([flake.nix](../flake.nix)), any other takes them from the folder in the CMake option `HOMM3_SCALING_FILTERS`. |
| `HD_VGL2.dll` of the HD mod | Hermite in place of 9 and 10. The game reads both from this library, which belongs beside `_HD3_Data`. It is never run. |

The [log](porting.md#sessions-and-recordings) has a line that begins with
`scaling:` when something is missing.

[Scaling.h](../include/Platform/Scaling.h) is what the game tells the window.
[scalers.h](../include/Game/scalers.h) has nothing to do with it: with these
the game enlarges a few pictures itself.

## Colours

In modes 3 and 6 the colours of the whole picture can be changed: the hue,
the saturation, and the levels of red, green and blue and of all three
together. There is no dialog for it; write the keys into `sod.ini`, for
example on the page Tweaks of the [launcher](../launcher/README.md).

| Key | Values | Default |
| --- | --- | --- |
| `Graphics.OpenGL.Colors.HueSat` | the hue, the saturation | 500, 500 |
| `Graphics.OpenGL.Colors.RgbInput` | the level that becomes black, the level that becomes full | 0, 1000 |
| `Graphics.OpenGL.Colors.RgbGamma` | how bright the levels between are; one value | 500 |
| `Graphics.OpenGL.Colors.RgbOutput` | the darkest and the brightest level that is shown | 0, 1000 |

`Red`, `Green` and `Blue` in place of `Rgb` name the same three keys for one
channel. The values are thousandths. A key for two values is one number: the
first plus 65536 times the second, so 0 and 1000 are 65536000, or
`0x3E80000`.

At either end of the hue the channels have changed places: red, green and
blue show as blue, red and green at 1000, and as green, blue and red at 0.

The colours need OpenGL 3.2 as the filters do. Without it the picture has the
game's own.

## Pointer

`Graphics.SystemCursors = 1` (default) gives the game's pointers to the
system: they move at once, whatever the game is doing, and have the picture's
scale ([Pointer.h](../include/Platform/Pointer.h)). With 0 the game draws its
pointer into the picture. Mode 5 always uses the system's. When the system
does not take a picture for its pointer, the game draws it.

## What differs from the HD branch for Windows

The branch [hd-complete-4.0](https://github.com/sushi-shi/homm3-decomp/tree/review/hd-complete-4.0)
has these features in the original program for Windows, as the HD mod has
them. Here the system and SDL do some of this, and these are gone:

- DirectDraw, GDI, display modes and windows of a fixed size;
- the window's menu bar with the filters, the dialog for the colours and the
  choice of an OpenGL version;
- waiting for the monitor (VSync), the frame counter and the benchmark of the
  OpenGL modes;
- threads that scale the picture or draw the adventure map, and the choice of
  one processor;
- remembering the monitor and the place of the window;
- the crash dump of Windows. The game writes [its own
  report](porting.md#sessions-and-recordings).

The keys of these settings stay in `sod.ini` and do nothing
([the list](../launcher/README.md#settings-without-effect)).
