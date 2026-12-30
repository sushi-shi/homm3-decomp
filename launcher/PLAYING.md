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
3. The launcher looks for your game and your HD mod. If it says "Files
   ready", go on. If not, open **Installation**:
   - **Game build** is the folder you unpacked.
   - **Heroes III Complete** is the installed game, the folder with `Data`
     and `Maps`.
   - **HD mod** is the folder that holds `_HD3_Data`. Often it is the same
     as the installed game.

   Press **Apply changes**. The right side tells what is still missing.
4. Choose **HD+** for everything, or **HD** for the larger screens and
   the new windows with the rules of Complete. **Complete** is the game
   as it was.
5. Press **Play**. The first start copies about 30 MB from the HD mod and
   takes a moment longer.

## Settings

- **Screen**: the size of the game's screen, how the picture is shown, and
  window or full screen. *Automatic* fits your monitor. A smaller size
  makes everything larger. F4 switches between window and full screen
  while you play.
- **Interface**: the map, towns, battles, keys and saved games. Click a
  line to read what it does.
- **Colours**: brighter, darker or stronger colours. They need one of the
  two OpenGL modes.

The first time, your settings are copied from your HD mod. After that the
two do not touch each other. Close the game before you change settings.

## Saved games

They are in `Games` in the folder of your installed game, together with
those of the original. **Home > Saved games** shows the path. Every player
of a network game needs the same choice between HD and HD+.

## If something goes wrong

| What you see | What to do |
| --- | --- |
| "is not the one built from this branch" | You chose the folder of the original game as **Game build**. Choose the folder you unpacked. |
| "Read-only: ... The game must be able to write to these files in Data" | The files in `Data` are read-only, or belong to another user. Make them writable, or choose a copy of the game that belongs to you. |
| The game starts small and without the HD windows | **Home** says "Complete". Choose **HD** or **HD+**; if that opens Installation, choose the folder of your HD mod there. |
| Windows says that `VCRUNTIME140.dll` is missing | Install Microsoft's Visual C++ Redistributable, the x86 version. |
| A black picture or an error about the display | Choose another graphics mode under **Screen**. On Linux also try **Wine desktop** under **Installation**. |
| The game crashed | `HD_CRASH_LOG.TXT` lies in the folder `hd` of the launcher's own folder, which **Installation** shows. |
| Full screen says there is no such mode | Modes 0, 1 and 4 (DirectDraw and plain GDI) change the display. Choose a scaled mode, or a size your monitor has. |
| "Another launcher is open" | Close the other one, then press **Retry**. |

To start afresh, close the launcher and delete `sod.ini` in
`hd/_HD3_Data/Settings` of the launcher's own folder. To remove everything
the launcher has made, delete that folder. Your saved games are not in it.
