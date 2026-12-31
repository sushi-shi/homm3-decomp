# Play ERA Rules on Heroes III Complete

Use your own English Heroes III Complete 4.0 installation.
Start a **fresh profile and a new game**.
Keep earlier installations, packs and saves together if you want to finish
those games. Phase 1 options, scripts and saves have no migration path.

## What you need

- **Heroes III Complete**, installed, the English version 4.0 that GOG
  sells. The maps, pictures and sounds come from it, and it stays as it is.
  On Linux and a Mac you can install it with GOG's installer and Wine once,
  or copy the folder of the installed game from a computer with Windows. The
  game itself needs no Wine.
- **Windows 10** from version 1903 on, or Linux with **SDL3** (3.4 or newer)
  and **FFmpeg** from your distribution.
- For **WoG** and **Advanced Classes** the [mods' files](#choose-a-profile).
- If you like, the **HD mod** for Heroes III, installed into the folder of that
  game, for a [larger screen](#display). The mod itself is not started.

None of them is part of this package.

## First launch

1. Extract the complete ZIP into its own folder. Keep the launcher, the
   game (`heroes3` on Linux, `Heroes III.exe` on Windows) and `era.pack`
   together.
2. Start `era-launcher.exe`, or on Linux `./Play.sh`. If Linux says
   "permission denied", run `chmod +x Play.sh era-launcher heroes3` once.
3. Open **Installation**. **ERA build** is the extracted folder. For
   **Heroes III Complete**, choose the folder of the installed game with
   **Data** and **Maps** in it. Apply your changes.
4. Choose **ERA** for a first game with standard creatures or **WoG** for
   the larger set with expansion resources. Click **Play**. Choose a
   single-player scenario or local hot seat. Network games do not work yet.

If you already use an earlier ERA launcher, set `H3ERA_HOME` to a new
absolute folder before starting this one. Set `H3ERA_RESOURCES` to the
existing folder containing the expansion's `Mods` directory. For example
on Linux, from the extracted directory,

```sh
H3ERA_HOME="$HOME/.local/share/h3era-rules" \
H3ERA_RESOURCES="$HOME/.local/share/h3era/resources" ./Play.sh
```

Omit the resources variable if that folder does not exist. On Windows the
earlier folder is `%LOCALAPPDATA%\H3ERA`.

## Choose a profile

| Preset | Rules | What to try |
| --- | ---: | --- |
| Vanilla | 0 | Complete without the rule runtime |
| ERA | 80 | Project loans, training, trading, exploration, enemy heroes and creature abilities |
| WoG | 209 | Commanders, henchmen, stack experience, caves, spell research and map generation |
| Advanced Classes | 143 | Career choices, higher skill ranks, officers, equipment and war machines |

The pack offers 339 features in total. Presets overlap. **Scripts** lets
you change individual features. Use **Duplicate** to try a different set
with separate saves. **Rules** on the play screen shows the enabled set.
Order has no effect. Project Credit and Market Loans are alternative
lenders. Switch off one to use the other.

**WoG** and **Advanced Classes** need `hmm35wog.pac`. The launcher looks
in the installation's `Data` and `Mods/WoG/Data`, then in the selected
resources directory. From a source checkout, `nix run .#install-era-resources`
installs optional resources separately. **File check** reports missing
files. The ZIP leaves the original game archives and expansion media with you.

## In the game

- Open **Active rules** to read the descriptions for this profile. Edit
  the selection in the launcher before starting another game.
- In a town with a Marketplace, click the **gold income** display. A loan
  can cover just the resources missing for an eligible building. Review the
  price, balance and future charges before signing. Building still consumes
  the town's daily construction opportunity.
- On the hero screen, click the **experience icon**. Depending on the hero
  and selected rules you can choose a career, recruit Rogues automatically,
  promote a companion or retire a whole creature kind for daily income.
  Retirement removes those troops and must leave the hero an army.
- On the map, visit a **Learning Stone** for a level-based award. Each
  underground gate or two-way monolith crossing costs 100 gold times the
  current week before discounts. Decline to stay at the entrance.
- Turn on **Mana Shrines** in **Scripts** to restore 5, 10 or 15 spell
  points after a normal shrine lesson, up to your hero's maximum. The
  first visitor to accept a refill uses the day's charge. Visitors with a
  full pool and those who decline leave it for the next hero.
- With **Fishing Well**, a magic well still offers its ordinary spell-point
  refill. Casting a line spends up to 5,000 movement. The well holds an
  unclaimed catch for another visit that month. Each month brings three
  different catches. Generated maps add a fourth possible catch, a tunnel.
  Fighting is a separate choice.
- With **WoG**, a generated map may replace matching scenery with an
  **Adventure Cave**, **Artificer** or **Emerald Tower**. Placement depends
  on available sites. An existing map needs the corresponding objects.
  At the cave, win the entrance fight and choose either passage. The two
  paths share one reward. At a Tower, review the troops and resources you
  will give up. The trained species improves for **every** owner.
- A companion earns up to four credits per battle from permanent enemies.
  At 30 credits, choose a **Seer** for an opening bolt or a **Warden** who
  takes half physical damage. A rematch discards the first attempt's progress.

A preview or a cancelled offer costs nothing. A paid cast is complete
before the catch is offered. Leaving the catch does not refund the cast.

## Display

**Without the HD mod** the presets with rules open at 1280 × 720, and
battles use the sides for the turn order and your spells. To go back to
800 × 600, open **Installation**, choose **Classic** under **ERA battles**
and apply changes. Vanilla always has 800 × 600.

**With the HD mod** its settings choose the size, the colours and the
filters, for Vanilla too, and **ERA battles** makes no difference. HD's own
row of creatures under the battlefield shows the turn order. The mod is found
in the folder of the installed game, or in the folder of
[this profile](#profiles-and-saves).

This launcher does not change HD's settings. A profile begins with those in
the installed game's `_HD3_Data/Settings/sod.ini` and has a file of its own as
soon as one is changed. To change them for a profile, copy its path with
**Copy profile path**, start the **HD launcher** with `HOMM3_USER_DATA` set to
that path, make your changes and close it. For example, on Linux,

```sh
HOMM3_USER_DATA="$HOME/.local/share/h3era/profiles/0123456789abcdef" ./hd-launcher
```

F4 switches between the full screen and a window while you play. The window
can be resized.

## Profiles and saves

Use **Installation → Copy profile path** to locate the active profile. Its
folder has everything that the game writes: `Games` with the saved games,
`random_maps`, the chosen scripts in `era.cfg`, the scripts' own log
`era.log`, the game's settings in `registry.reg`, and `sessions` with a log
of the last starts. With the HD mod the game keeps its settings with HD's, in
`_HD3_Data/Settings`. So each profile has its own sound volume, hero speed and
high scores too. A Vanilla profile has no `era.cfg`.

Keep the **same gameplay rules and selection** to resume a modded save. A new
translation of the descriptions, messages, receipts or choice captions is
fine. Changes to Luau code or gameplay definitions, even for an inactive
rule, can invalidate a save. Keep the old build folder when trying new rules.

The launcher keeps the profiles in the folder `profiles` of

| System | Folder |
| --- | --- |
| Windows | `%LOCALAPPDATA%\H3ERA` |
| Linux | `~/.local/share/h3era`, or `h3era` in `$XDG_DATA_HOME` |
| Mac | `~/Library/Application Support/h3era` |

`H3ERA_HOME` names another. The game without this launcher uses a folder of
its own, so its saved games are not in a profile. Saved games in `Games` of
the installed game are in the list of every profile, and stay where they
are. Language packs belong into the folder `languages` beside `Data` in the
installed game, where every profile finds them (`docs/localization.md` in the
matching source tree).

A profile can be played once at a time. Close its game before you change its
scripts, or use **Duplicate**.

## If something goes wrong

| What you see | What to do |
| --- | --- |
| "is not an ERA Rules build" | You chose another game. Choose the folder you extracted. |
| "is the game for Windows", "for Linux" or "for a Mac" | You chose the build for another system. |
| "Script API versions differ" | The game and `era.pack` are from different builds. Use the two that came together. |
| The game is small although the HD mod is installed | **File check** says whether it was found. `_HD3_Data` belongs into the folder of the installed game. |
| "is being played" | A game still has this profile open. Close it, or use **Duplicate**. |
| "The scripts did not start" | The end of `era.log` in the profile's folder says why. |
| "Cannot start", or the game ends at once on Linux | SDL3 or FFmpeg is missing, or has another version. Start `./heroes3` in a terminal to read which. |
| Windows says that `VCRUNTIME140.dll` is missing | Install Microsoft's Visual C++ Redistributable, the x64 version. |
| The game crashed | The newest folder in `sessions` of the profile's folder has `crash.txt`, the log and what you did. |
| "Another launcher is using these profiles" | Close the other one and start again. |

## Scope of this build

The focus is ordinary map play, AI turns, local hot seat and battle retry.
Campaign transfer of custom progress, the full original WoG option set,
unrestricted map scripts, and support for old mods are outside this build.
For new mods see `era/AUTHORING.md` in the matching source tree.
