# HD graphics modes

The HD edition can show the game in seven ways. They need the HD data
folder, `_HD3_Data`, beside the executable; without it the game uses
16-bit DirectDraw as it always did. Settings are keys of
`_HD3_Data\Settings\sod.ini`.

[Modes](#modes) · [Window and full screen](#window-and-full-screen) ·
[GDI filters](#filters-of-the-gdi-modes) · [OpenGL](#the-opengl-modes) ·
[Pointer](#pointer)

## Modes

Setting: `Graphics.v2.Mode`, read when the game starts. -1 (the shipped
value) means 5, or 6 for a copy from Steam. A copy from GOG with
`Sys.UnlockGogOverlay = 1` gets 6 unless 3 is set, because the Galaxy
overlay draws only over OpenGL.

| Mode | Shown with | Colours | Window | Full screen |
| --- | --- | --- | --- | --- |
| 0 | DirectDraw, as the original | 16 bits | fixed size | changes the display mode |
| 1 | GDI, pixel for pixel | 16 bits | fixed size | changes the display mode |
| 2 | GDI, scaled | 16 bits | resizable | covers the monitor |
| 3 | OpenGL, scaled | 16 bits | resizable | covers the monitor |
| 4 | DirectDraw | 32 bits | fixed size | changes the display mode |
| 5 | GDI, scaled | 32 bits | resizable | covers the monitor |
| 6 | OpenGL, scaled | 32 bits | resizable | covers the monitor |

In the 32-bit modes the game itself draws with all its colours: palettes,
shadows, fades and text keep 8 bits a channel.

A mode whose full screen changes the display mode needs a mode of the
game's size (`Graphics.Resolution`). When the display has none, F4 says so
and the game stays in its window.

## Window and full screen

F4 or the Display menu switches between them. The resizable modes keep the
picture's proportions and fill the rest with black bars.

| Setting | Default | |
| --- | --- | --- |
| `Graphics.MaximizedMode` | 0 | 1: a resizable window starts maximised. |
| `Graphics.Fullscreen.Minimize` | 0 | 0: Shift+Esc minimises a full-screen game. 1: it minimises when it loses the focus. |
| `UI.ClipCursor` | 1 | Keeps the pointer in the window's picture: 0 never, 1 while Ctrl is held, 2 Ctrl+Enter switches it. |

## Filters of the GDI modes

`Graphics.DD.Scaling` for mode 2: 0 bilinear, 1 sharper, 2 twice as sharp
(default), 3 three times.

`Graphics.GDI.Scaling` for mode 5: 0 none, 1 Linear Sharper, 2 Linear
2xSharper (default), 3 Linear + Sharpen, 4 BSA 2xSharper, 5 BSA + Sharpen,
6 Custom (shows none). Ctrl and the number pad's + or - take the next or
the previous one while the game runs; the chat lines of the adventure map
name it. `Graphics.Threads` is the number of processors that scale, 0 for
all of them up to 16.

## The OpenGL modes

The graphics card scales the picture, on a thread of its own, so the game
does not wait for the display. On a machine without OpenGL modes 3 and 6
are shown as modes 2 and 5.

### The menu bar

In a window the menu bar is

| Menu | |
| --- | --- |
| Display | Renderer (Auto, OpenGL 1, 2 or 3), Full Screen, Enable VSync, Benchmark, Show FPS |
| Image | Scaling (the filters below), Color Adjustment, Keep Aspect Ratio |
| Help | the manual, the game's About box, and About OpenGL with the version of OpenGL that draws |

Every change shows at once and is saved. What the graphics card cannot do
is grey.

| Setting | Default | |
| --- | --- | --- |
| `Graphics.OpenGL.Scaling` | -1 | The filter, 0 to 10. -1 becomes 3, or 8 for a copy from Steam. |
| `Graphics.OpenGL.Aspect` | 1 | 0: stretch the picture to the whole window. |
| `Graphics.OpenGL.VSync` | 1 | 0: show a picture without waiting for the monitor. |
| `Graphics.OpenGL.ShowFPS` | 0 | 1: how many pictures a second are shown, at the top left. The game shows one only when something moves. |
| `Graphics.OpenGL.Benchmark` | 0 | 1: show the same picture again as fast as possible, with the counter in light blue. |
| `Graphics.OpenGL.Renderer` | 0 | 0 the newest OpenGL there is; 1, 2 and 3 draw with no more than that version. |
| `Graphics.OpenGL.UseSingleWindow` | 0 | 1: draw into the game window instead of a child window over it. Always so under Wine except on a Mac; -10 and -11 insist on 0 and 1. |
| `Graphics.OpenGL.ChildResizeMode` | -1 | The size of that child window: 0 that of the client area, 1 that of the monitor. -1 is 1 from Windows Vista on. |

### Filters

| Value | Name | |
| --- | --- | --- |
| 0 | None | The nearest pixel. |
| 1 | Linear | Blends the four pixels around a place. |
| 2 | Linear + Sharpen | The same, sharpened. |
| 3 | Hermite | Blends only close to the edge between two pixels. Default. |
| 4 | Cubic | 4 x 4 pixels, Catmull-Rom. |
| 5 | Lanczos | 6 x 6 pixels, Lanczos-3. |
| 6 | BSA + Sharpen | Doubled with 2xSaI, then scaled and sharpened. |
| 7 | BSA + RCAS | Doubled with 2xSaI, then sharpened with FSR's RCAS. |
| 8 | FSR | AMD FidelityFX Super Resolution 1.0. |
| 9 | FSR Heroic | FSR changed by the HD edition's author to leave the letters alone. |
| 10 | Custom | A second such change. |

With OpenGL 3, Ctrl and the number pad's + or - step through them, named
in the chat lines. OpenGL 2 has 0 to 5, OpenGL 1 has 0 and 1. A picture
that needs no scaling is shown as it is.

6 and 7 need 2xSaI and 7 to 10 need FSR, which are not part of this
repository: the build with Nix fetches them
([flake.nix](../flake.nix)). A build without them shows Hermite instead.
9 and 10 are read from the HD edition's `HD_VGL2.dll`, when it lies beside
the game; without it they are shown as 8.

### Color Adjustment

The dialog changes the colours of the whole window: the hue, the
saturation, and for red, green, blue and all three together the levels.
"Input L" and "Input R" are the levels that become black and full,
"Gamma" brightens or darkens what lies between, "Output L" and "Output R"
are the darkest and the brightest level that is shown. The diagram counts
how often each level occurs; the mouse wheel over it makes low bars higher
or lower. Reset gives the game's own colours, Auto stretches each channel
over the whole range. The picture shows each change; Cancel takes them
back.

The keys are `Graphics.OpenGL.Colors.HueSat` and, for each of `Rgb`,
`Red`, `Green` and `Blue`, `...Input`, `...Gamma` and `...Output`, in
thousandths; a key for two values has the second one times 65536 added.
OpenGL 1 has no colour adjustment.

At either end of the hue the channels have changed places: red, green and
blue show as blue, red and green at 180, and as green, blue and red at -180.

## Pointer

`Graphics.SystemCursors = 1` (default) shows the game's pointers as
Windows cursors: they move at once, whatever the game is doing, and have
the picture's scale. With 0 the game draws its pointer into the picture.
Mode 5 always uses Windows cursors. Under Wine in gamescope (Steam Deck)
the game always draws the pointer itself.
