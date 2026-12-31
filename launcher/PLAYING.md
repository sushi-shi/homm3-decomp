# Playing the game

## What you need

- **Heroes III Complete**, installed, the English version 4.0 that GOG
  sells. The maps, pictures and sounds come from it. On Linux and a Mac you
  can install it with GOG's installer and Wine once, or copy the folder of
  the installed game from a computer with Windows. The game itself needs no
  Wine.
- **The HD mod** for Heroes III, installed into the folder of that game. Its
  pictures, texts and random map templates come from it; the mod itself is
  not started. Without it you can still play, as plain Complete.
- **Windows 10** from version 1903 on, or Linux with **SDL3** (3.4 or newer)
  and **FFmpeg** from your distribution.

None of them is part of this package.

## First start

1. Unpack the whole archive into a folder of its own. Your installed game
   and your HD mod stay as they are.
2. Start `hd-launcher.exe`, or on Linux `./Play.sh`. If Linux says
   "permission denied", run `chmod +x Play.sh hd-launcher heroes3` once.
3. The window is that of the HD mod's launcher. If it opens on the page
   **Main Settings**, it has found everything. If it opens on **Launcher
   Settings**, something is missing, and the page says what:
   - **Game built from source** is the program you unpacked: `heroes3` on
     Linux, `Heroes III.exe` on Windows.
   - **Heroes III Complete** is the folder of the installed game, with
     `Data` and `Maps` in it.
   - **HD mod** says whether `_HD3_Data` was found. It belongs into the
     folder of the installed game. If you cannot write there, copy
     `_HD3_Data`, `HD_LauncherNative.dll` and `HD_VGL2.dll` into the folder
     that the line below shows.
   - **Settings and saves** is the folder where the game keeps what it
     writes.
4. Press **Play**.

The first time you see the settings of your HD mod. What you change is kept
apart: the HD mod and the original game never notice.

## Settings

- **Renderer** sets the number of colours and which filters there are. The
  OpenGL ones have the most filters, and Ctrl with + or - on the number pad
  changes the filter while you play. The window can always be resized.
- **Source size** is the size of the game's screen. A smaller one makes
  everything larger. You can also type one.
- **Full-screen mode**: F4 switches while you play.
- **HD+** adds the changes to the game itself: more fixes, a changed random
  map generator, mirrored maps.
- **Plugins** are folders in `_HD3_Data/Packs` with other pictures and
  sounds. A lower one in the list wins.
- **Tweaks** has all settings as text. Change only what you know;
  **Default** brings the shipped ones back. Those for the place of the
  window, for threads and for the version of OpenGL do nothing in this game.

Close the game before you change settings. What is grey cannot be used with
this game; point at it to read why.

**Create shortcut** makes a file that starts the game without this window.

## Saved games

New ones are in `Games` in the folder of **Settings and saves**. Those in
`Games` of your installed game are in the list too, and stay where they are.

| System | Folder |
| --- | --- |
| Windows | `%APPDATA%\homm3` |
| Linux | `~/.local/share/homm3` |
| Mac | `~/Library/Application Support/homm3` |

## If something goes wrong

| What you see | What to do |
| --- | --- |
| **Play** is grey | Point at it to read why. The page **Launcher Settings** shows it too. |
| "is not the game built from this branch" | You chose the program of the original game. Choose the one you unpacked. |
| "is the game for Windows", "for Linux" or "for a Mac" | You chose the build for another system. |
| "is not a whole HD mod" | Install the HD mod again into the folder of the game. If you removed it on purpose, move the folder that the message names away: it holds only your settings. |
| The game is small and has no HD windows | The HD mod was not found. The page **Launcher Settings** says where it belongs. |
| "Cannot start heroes3", or it ends at once on Linux | SDL3 or FFmpeg is missing, or has another version. Start `./heroes3` in a terminal to read which. |
| Windows says that `VCRUNTIME140.dll` is missing | Install Microsoft's Visual C++ Redistributable, the x64 version. |
| A black picture | Choose the renderer "32-bit DirectDraw", which asks the least of the graphics card. |
| The game crashed | The newest folder in `sessions` in the folder of **Settings and saves** has `crash.txt`, the log and what you did. |
| "Another launcher is open" | Close the other one and start again. |

To start afresh, close the launcher and delete `sod.ini` in
`_HD3_Data/Settings` of the folder of **Settings and saves**. Your saved
games are beside it in `Games`; keep them.
