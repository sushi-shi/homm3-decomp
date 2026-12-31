# The ERA rules and the HD mod together

The game has two sets of additions. They work alone or together:

| | Comes from | Switched on by |
| --- | --- | --- |
| [HD features](hd-screen.md) | the folder `_HD3_Data` of an installed HD mod | the folder being there, in the [player's folder or the installed game](porting.md#game-paths) |
| [ERA and WoG rules](../era/README.md) | `era.pack`, for some rules also the mods' files | a profile of [ERA's launcher](../era/launcher/PLAYING.md) |

Without the folder and without a profile the game is the original one. Where
both change the same thing, HD's version stays, and the rules add to it what
they need.

## Screen

There is one screen, and HD's settings choose its size, colours and filters
([Screen](hd-screen.md#screen-size), [Graphics](hd-graphics.md)).

Without the HD mod, or with `UI.HiRezCore = 0` in its settings, a game with
rules opens at 1280 x 720 when **Wide panels** is chosen in ERA's launcher. It
has HD's layout with the original game's pictures. On a desktop without room
for it, and with **Classic**, the screen is 800 x 600.

## Battle

- **Turn order.** HD's row of creatures under the battlefield shows it, on
  screens at least 664 pixels high. With rules on, it follows them: Commanders,
  WoG's creatures and the rules can change who acts next. ERA's own bar at the
  right of the battle stands in for it where HD's row is missing or switched
  off (**Z**), if BattleQueue is installed. The two never show at once.
- **Marked spells.** ERA's bar of ten spells stands at the left of the battle.
- **Room for ERA's bars.** They need a screen of at least 1076 x 630. HD's
  automatic size (`1x1`) is wide enough on a 16:9 monitor, about 1180 x 664,
  but not on a 16:10 or 4:3 one. There, name a larger size in
  `Graphics.Resolution`.
- **Hero and creature panels** beside the battle are HD's. They move outwards
  to leave room for ERA's bars.

```text
  +------+---+---------------------+---+------+
  | HD   | E |                     | E | HD   |   E  ERA's bars: marked
  | hero | R |     battlefield     | R | hero |      spells at the left,
  | and  | A |                     | A | and  |      turns at the right
  | crea-|   |                     |   | crea-|      only without HD's row
  | ture |   +---------------------+   | ture |
  |      |   | HD's turn order     |   |      |
  +------+---+---------------------+---+------+
```

- **Quick combat.** HD's setting decides whether a battle starts that way, the
  rules decide how it is fought. A fresh HD mod has it switched on.
- **Fighting again.** The offer and its window are HD's, and the rules put back
  what they changed. A battle inside another battle is not offered again.
- **Buttons.** HD's row has a place for the choice of the attack. It then shows
  14 creatures instead of 15.

## Windows

- Where ERA only adds to a window (spell book, Town Portal, scenario list,
  random maps), the window is HD's, with ERA's additions in it.
- Where the rules need more than the window has, it is ERA's while rules run:
  ten skills and the Commander in the hero screen, experience and abilities in
  the view of a creature.
- **System Options** is ERA's while rules run, because it holds their settings.
  HD's switch for the turn order is then only the key **Z**.
- **Choosing an artifact or a hero.** HD's picker for artifacts is the only one.
  For the heroes and towns of a new game ERA's picker replaces HD's, as only it
  knows the heroes of the mods.
- **War machines.** Where a rule lets a hero have several of a kind, HD's
  buttons of the meeting screen move all of them.
- **Random maps.** HD's window has ERA's larger sizes too. Mirrored maps are not
  offered with mods installed: their objects would stand on one half only.

## Saved games

- A saved game holds the state of the rules it was played with, and needs the
  same rules again ([profiles and
  saves](../era/launcher/PLAYING.md#profiles-and-saves)). This goes for HD's
  own saves too: the daily ones, `BATTLE` and `GAME_BEGIN`.
- **Restart** and a new random map from the same settings start the rules afresh.
- A game without rules is saved as the HD features save it.

## Settings

Each profile of ERA's launcher is a player's folder of its own, so it has its
own HD settings. They begin as a copy of those in the installed game, and the
game changes only the copy. ERA's launcher does not edit them; the
[HD launcher](../launcher/README.md) does, when it is started with the
profile's folder in `HOMM3_USER_DATA`
([how](../era/launcher/PLAYING.md#display)). An HD mod in the folder of the
game's own player, such as `~/.local/share/homm3`, is not seen by a profile.

## Not offered

- Rules in network games. They are played by Complete's rules, with HD's
  features.
- Plugins of the original HD mod and of ERA. Both are rebuilt here as part of
  the game; their programs are not started.
- Both launchers in one: HD's starts a game without rules, ERA's one with a
  profile.
