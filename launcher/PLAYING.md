# Playing the game

## What you need

- **Heroes III Complete**, installed, the English version 4.0 that GOG
  sells. The maps, pictures and sounds come from it.
- **The HD mod** for Heroes III, installed. Its pictures, texts and random
  map templates come from it; the mod itself is not started. Without it
  you can still play, as plain Complete.
- On Linux, **Wine** with 32-bit support.

None of them is part of this package.

## First start

1. Unpack the whole archive into a folder of its own. Leave your installed
   game and your HD mod as they are.
2. Start `hd-launcher.exe`, or on Linux `./Play.sh`. If Linux says
   "permission denied", run `chmod +x Play.sh hd-launcher` once.
3. The window is that of the HD mod's launcher. If it opens on the page
   **Main Settings**, it has found everything. If it opens on **Launcher
   Settings**, something is missing, and the page says what:
   - **Game built from source** is the `HEROES3.EXE` you unpacked.
   - **Heroes III Complete** is the folder of the installed game, with
     `Data` and `Maps` in it.
   - **HD mod** is the folder that holds `_HD3_Data`. Often it is the same
     as the installed game.
4. Press **Play**. The first start copies about 30 MB from the HD mod and
   takes a moment longer.

The first time, your settings are copied from your HD mod. After that the
two do not touch each other.

## Settings

- **Renderer** is how the picture reaches the screen. The resizable ones
  scale it to a window of any size.
- **Source size** is the size of the game's screen. A smaller one makes
  everything larger. You can also type one.
- **Full-screen mode**: F4 switches while you play.
- **HD+** adds the changes to the game itself: more fixes, a changed random
  map generator, mirrored maps. Every player of a network game needs the
  same choice.
- **Plugins** are folders in `_HD3_Data\Packs` of your HD mod with other
  pictures and sounds. A lower one in the list wins.
- **Tweaks** has all settings as text. Change only what you know;
  **Default** brings the shipped ones back.

Close the game before you change settings. What is grey cannot be used with
this game; point at it to read why.

**Create shortcut** makes a file that starts the game without this window.

## Saved games

They are in `Games` in the folder of your installed game, together with
those of the original.

## If something goes wrong

| What you see | What to do |
| --- | --- |
| **Play** is grey | Point at it to read why. The page **Launcher Settings** shows it too. |
| "is not the game built from this branch" | You chose the program of the original game. Choose the `HEROES3.EXE` you unpacked. |
| "Read-only: ... The game must be able to write to these files in Data" | The files in `Data` are read-only, or belong to another user. Make them writable, or choose a copy of the game that belongs to you. |
| The game is small and has no HD windows | The HD mod was not found. Choose its folder on the page **Launcher Settings**. |
| Windows says that `VCRUNTIME140.dll` is missing | Install Microsoft's Visual C++ Redistributable, the x86 version. |
| A black picture or an error about the display | Choose another renderer. |
| Full screen says there is no such mode | The renderers that are not resizable change the display. Choose a resizable one, or a size from the list. |
| The game crashed | `HD_CRASH_LOG.TXT` lies beside the program that ran: in the folder `hd` of the launcher's own folder, which is `%LOCALAPPDATA%\H3HD` on Windows and `~/.local/share/h3hd` on Linux. |
| "Another launcher is open" | Close the other one and start again. |

To start afresh, close the launcher and delete `sod.ini` in
`hd/_HD3_Data/Settings` of the launcher's own folder. To remove everything
the launcher has made, delete that folder. Your saved games are not in it.
