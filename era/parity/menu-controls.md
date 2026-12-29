# Menu and hero controls in ERA 2.306

The picture cases use the English `released` preset on `towns` at 800 × 600.
They run in the [oracle sandbox](../tests/oracle/README.md), which keeps
preferences local to each game. To repeat a comparison after building
`EraOracle`, pass the picture files to the runner.

```sh
python3 era/tests/oracle/oracle.py --jobs 1 era/tests/oracle/pictures/menu-*.txt
python3 era/tests/oracle/oracle.py --jobs 1 era/tests/oracle/pictures/help-*.txt
python3 era/tests/oracle/oracle.py --jobs 1 --exact-pictures era/tests/oracle/pictures/system-options-game.txt
python3 era/tests/oracle/oracle.py --jobs 1 era/tests/oracle/pictures/ten-skills.txt
```

Look at each frame in `build/oracle/pictures/<case>.tsv`. The report lists
the remaining differences and the PNGs show the original above the port.
The menu can show different version labels. The comparator checks each
label separately.

## Notifications and System Options

* `Interface_MainMenuAPI.era` at 0x10017EB0 takes the click on the link
  in the notification title. A text widget can send a selection in place
  of the original mouse message. Both paths go to the confirmation. The
  `dialog_input` checks exercise address handling without opening links.
  [The limits on external targets](accepted.tsv) still apply.
* In `menu-language` the right arrow selects the second notification. Key 6
  hides the panel and key 6 restores the same notification. Both games
  show the same page. A changed language reloads the labels and current
  notification, as at 0x10018290. This case declines the language change.
* `menu-notifications` hovers over the link, turns both ways and dismisses
  the two notes in turn. Pressing 6 restores the most recent page. Hide All
  resets it to the first. The comparison passes without opening a link.
* In `menu-released` key 3 opens System Options and keys 2 and 3 visit
  Adventure Map and Combat. All three pages pass the picture comparison.
  `ERA_SystemOptionsExtension.era` builds the border from the far corners
  (0x10006430), fills each heading from the top left of DIBOXBCK
  (0x1000E0A0) and keeps Language above the scrolling list (0x10015FA0).
  The return button accepts O, Enter and Escape (0x100140F0).
* `menu-controls` toggles spell book animation, map scrolling and the
  combat grid. It selects the tenth battle speed and returns to the
  third, opens Language, then closes and reopens System Options.
* `system-options-game` opens System Options on the map and in battle.
  The map case checks right-click help and declines Load, Main Menu and
  Quit. In battle it tries the unavailable Queue, Save and Quick Combat
  controls. The map asks about Restart after closing the window. In battle
  declining Restart leaves the window open until the player presses O.

The menu settings and both in-game entry points pass. The comparison
includes the visible labels and right-click descriptions. All eleven
battle frames match pixel for pixel. All thirteen adventure map frames,
including the Show Move Path hints at x = 365 and 366, agree apart
from the port's grouping of the gold supply as `20 000` for `20000`.

## Help

The menu opens Help with key 4. F1 goes through `AppCommand` (0x4F8751)
when ERA is installed. It follows the original game's WinHelp path
otherwise. In `help-global` the runner sends F1 to the game window on
the adventure map. The game opens Help, selects Creatures and closes with
Escape. A second F1 checks the saved page. The `interface` case
`the help with the keys` also passes. It exercises both opening and
closing Help with F1.

| Case | What it exercises in ERA_HelpDialog.era |
| --- | --- |
| `help-menu` | Ctrl+F, ID 7, result hint, clear, creature levels 1 and 2, reset. SearchObjectId and MatchesWords are at 0x1002CDD0 and 0x1002CF40. |
| `help-scopes` | Blank search, each of the eight scopes, result counts and first rows. |
| `help-shortcuts` | The level-zero spell filter, Everywhere hotkeys, Down and Enter in a search. |
| `help-plugins` | WoG's list of plugins and patches. The original enumerates names at 0x10032DB0, groups them at 0x10030B20 and appends the article after Hotkeys at 0x10034850. |
| `help-articles` | Working examples, object cards, guide and return. The original keeps a scroll position per article (0x1003B6D0 and 0x1003B720). |
| `help-catalogues` | The other catalogue tabs and Hotkeys, then return to the selected artifact category. Category counts respect filters (0x10029320). |
| `help-lists` | Pick WoG and its Hotkeys, then choose a sorting order and two filters with the keyboard. The lists act on key release (0x1003A390 and 0x10025990). |
| `help-previews` | Right-click a title, an illustrated article, two kinds of hotkey entry and a creature. Follow the creature result and return to the same query. |
| `help-creatures` | Inspect the Pikeman from Working examples at the menu, then open the quick view and army window from the catalogue during play. Check the stack experience medal before and after the map starts. |
| `translated-ranks` | Click the Pikeman directly, then open the medal and the translated table. The original shows the same empty status bar before and after the visit (frames 2 and 7). Opening the army window calls DoDialog (0x602AE0), which flushes pending input. In `help-creatures`, the quick view leaves the mouse move queued and Help fills the bar on return (0x10012363). |
| `help-plugin-notes` | Give both games the same notes for shipped plugin files. An exact relative path takes priority over a bare name (0x10030740). Check the hotkey contexts NONE and 0 under Other (0x10008FB1). |

The original binds Enter and Escape to the close button (0x1000D09E).
Both close Help even while a search is open. The town shortcut also
retains a quirk. The town constructor records its subject at 0x10003279.
The garrison view has the same window type, so F1 there can show the
last town. Opening Help elsewhere clears it (0x10013780).

The first eight menu cases in the table pass. Across the eight runs 107
frames are identical. The other 56 show the verified version labels or
gold formatting. In `menu-released` the five Help frames match pixel
for pixel. All three adventure map frames in `help-global` also match.

The quick guide can lose the ends of “click” and “not”. At 0x4A36C0
`era.dll` checks the slider pointer at offset 0x54 before the constructor
sets it. A nonzero value reserves 16 pixels for a slider, even in a short
article. The original shows both widths on the adventure map. The two
pictures differ by 74 ink pixels and 23 shadow pixels within x = 763–775
and y = 248–287. The port reserves the space at the menu and uses the
full width for a short article on the map.

The port carries the 73 released plugin filenames in source because those
plugins are built into the game. Extra mods supply filenames from their
own directories. The recorder itself appears as `oracle / Plugins` on
the original. The sandbox supplies that same directory entry to the port
for picture comparisons. The port never opens a plugin to display its
filename.

In `help-plugin-notes` the sandbox adds optional text for two real WoG
filenames. The original article gains three lines over `help-plugins`.
All seven Help pictures match exactly, including the notes and the
two extra hotkeys under Other.

## Ten skills and credits

The `EraIntegration` groups `dialog_input`, `skill_limit`, `ten_skills`
and `ten_skill_pages` pass 81 checks. They cover the eight-slot
fallback, the two extra groups of widget IDs 501–503 and 504–506, the
ten-skill cap on its own and paging with twelve learned skills.
`10SSkills.dll` at 0x1000133B hides the primary labels and two experience
labels. It leaves the specialty in place. The `ten-skills` picture cases
inspect the last two slots on the same row and right-click their icons.
All eight pictures from the three hero cases match pixel for pixel.
The third replaces Scouting with Ballistics
to check the map visible beside the hero window.

`credits_unlink.dll` at 0x10001000 keeps the previous tick between visits
to the credits. The port uses that timer only with mod resources open.
The original game's film path stays in place otherwise. The launcher
check `play.py --credits` enters twice, measures the first moving text
against the static wallpaper, dismisses the scroll by key and click, and
opens High Scores. The two buttons return to the main menu independently.
