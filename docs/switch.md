# Nintendo Switch

The original game at 800 x 600 as a homebrew program, from the
[POSIX port](porting.md).

`tools/switch/build.sh` makes `build/switch/Game/homm3.nro` and needs only
Docker. On the SD card:

```text
/switch/homm3/         homm3.nro, and Data, Maps and Mp3 of an installed Complete
/switch/homm3-saves/   saved games and settings
```

Start it from the homebrew menu opened over a game (hold R), not from the album.

A finger on the touch screen is the mouse with its left button. Held at the
picture's edge it scrolls the map. A touch on the black bars beside the picture
does nothing. On the first player's controller the left stick moves the pointer,
A is the left button and B the right one; the other buttons, and a single Joy-Con
held sideways, do nothing. SDL also reads a mouse and a keyboard on the console's
USB ports, which has not been tried.

Clang compiles, because GCC has no `-mms-bitfields` for AArch64 and the saved
games depend on it; devkitA64 links.

devkitPro has no released SDL3. [The image](../tools/switch/Dockerfile) builds a
fixed commit of its branch `switch-sdl-3.4`, with the fixes of
[sdl3.patch](../tools/switch/sdl3.patch) for the touch screen, the dock and the
sound's thread.

There is no log. After a crash Atmosphere writes a report to
`/atmosphere/crash_reports/`; its addresses are those of `heroes3.elf`, which the
same build leaves beside `homm3.nro`.
