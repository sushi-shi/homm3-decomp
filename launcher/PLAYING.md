# Play ERA Rules on Heroes III Complete

Use your own English Heroes III Complete 4.0 installation.
Start a **fresh profile and a new game**.
Keep earlier installations, packs and saves together if you want to finish
those games. Phase 1 options, scripts and saves have no migration path.

## First launch

1. Extract the complete ZIP into its own folder. Keep the launcher,
   `H3ERA.EXE`, `EraLuau.dll` and `era.pack` together.
2. On Linux, run `./Play.sh` from that folder. You need a graphical desktop
   with Vulkan or OpenGL and Wine with 32-bit support. If extraction removed
   execute permissions, run `chmod +x Play.sh era-launcher`. For a Windows
   build, start `era-launcher.exe`.
3. Open **Installation**. **ERA build** is the extracted folder. For
   **Heroes III Complete**, choose the installed game directory containing
   **Data**, **Maps**, `binkw32.dll`, `smackw32.dll`, `mss32.dll` and
   `IFC20.dll`. Apply your changes. The launcher can use the installed
   digital media. Leave your original executable intact.
4. Choose **ERA** for a first game with standard creatures or **WoG** for
   the larger set with expansion resources. Click **Play**. Choose a
   single-player scenario or local hot seat. Network play uses Complete rules.

If you already use an earlier ERA launcher, set `H3ERA_HOME` to a new
absolute folder before starting this one. Set `H3ERA_RESOURCES` to the
existing folder containing the expansion's `Mods` directory. For example
on Linux, from the extracted directory,

```sh
H3ERA_HOME="$HOME/.local/share/h3era-rules" \
H3ERA_RESOURCES="$HOME/.local/share/h3era/resources" ./Play.sh
```

Omit the resources variable if that folder does not exist.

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

The presets with rules open at 1280 × 720. The game itself stays 800 × 600
in the middle, and battles use the sides for the turn order and your
spells. To go back, open **Installation**, choose **Classic** under
**ERA battles** and apply changes.

## Linux display

For a black screen or a DirectDraw mode error, open **Installation**,
choose **Wine desktop** and apply changes. This launches a temporary
Wine desktop. **System / fullscreen** starts the game directly. A custom
Wine executable selects direct launch, so a wrapper receives the game
path. If your runner also supports Wine Explorer you can select the window
again. If the Wine desktop closes early, check the profile log.

## Profiles and saves

Use **Installation → Copy profile path** to locate the active profile.
Each has its own `era.cfg`, `era.log`, `Games` and `random_maps` as needed.
A Vanilla profile omits the rule selection. Keep the **same gameplay
rules and selection** to resume a modded save. A new translation of the
descriptions, messages, receipts or choice captions is fine. Changes to
Luau code or gameplay definitions, even for an inactive rule, can
invalidate a save. Keep the old build folder when trying new rules.

The launcher keeps profiles in `%LOCALAPPDATA%\H3ERA` on Windows and
`$XDG_DATA_HOME/h3era` or `~/.local/share/h3era` on Linux. Use a short
absolute path that the game's Windows language settings can represent.

## Scope of this build

The focus is ordinary map play, AI turns, local hot seat and battle retry.
Campaign transfer of custom progress, the full original WoG option set,
unrestricted map scripts, and support for old mods are outside this build.
For new mods see `era/AUTHORING.md` in the matching source tree.
