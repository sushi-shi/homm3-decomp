# Languages

The port switches the game's language while it runs, from System
Options. Every translated word comes from an official localized release
of the game, taken from the player's own copy of it: we write no text and
translate none. A string that a release does not translate stays in
English and is listed below. The rules of the game stay Complete's in
every language.

| Language | Release (GOG 28740 installer) | Code page | Pack from it |
| --- | --- | --- | --- |
| Russian | Buka's 2003 Complete ("Полное собрание") | 1251 | 50 text resources, 9 fonts, 124 pictures, 44 compiled strings, keyboard |
| Polish | CD Projekt's 2004 Złota Edycja (SoD 3.2) | 1250 | 50 text resources, 9 fonts, 124 pictures, 12 compiled strings |
| French | the French Shadow of Death 3.1 | 1252 | 49 text resources, 6 fonts, 116 pictures, 20 compiled strings |

The three releases are separate builds of the game's source, not the
English program with other data ([retail versions](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/reference/retail-versions.md)).
That is why a pack takes words and pictures from them and nothing else.

## Language packs

A pack is a folder of `languages`, either in the player's folder
(`$HOMM3_USER_DATA/languages`, `~/.local/share/homm3/languages`) or beside
the installed game's `Data` folder. The game lists both, as it lists
saved games ([game paths](porting.md#game-paths)).

```text
languages/ru/language.ini   name=, codepage=, release=, keyboard=
languages/ru/lang.lod       the localized members, in the LOD format
languages/ru/strings.txt    English<TAB>translation, one compiled string a line
languages/ru/report.txt     what the tool took and what stayed English
```

[tools/language_pack.py](../tools/language_pack.py) makes one from two
installations:

```sh
python3 tools/language_pack.py --english /path/to/Heroes3 \
    --english-exe /path/to/HEROES3.EXE \
    --localized /path/to/localized/Heroes3 \
    --out ~/.local/share/homm3/languages
```

`--english-exe` is the GOG Complete 4.0 program this tree reproduces; the
localized program is found beside the localized `Data`. The tool reads the
release's language from its `goggame-*.info` and knows the three above.
It never runs either program.

**`lang.lod`.** The tool compares each member of the four Complete
archives (`H3bitmap`, `H3ab_bmp`, `H3sprite`, `H3ab_spr`, in the game's
search order) with the English one and takes those that differ:

- the text resources the game reads with `GetText` and `GetSpreadsheet`,
  merged with the English file. The pack's file has the English rows and
  cells; a text cell takes the release's text, a number stays English, and
  a row or cell the release lacks stays English. Cells are matched by kind
  (number, empty, text), so a column a release adds does not shift the
  others. A release that breaks a quoted field with CR LF gets it joined
  with LF, as the English files have it;
- the fonts (`.fnt`);
- the pictures (`.pcx`, `.def`), most of them with words drawn in.

It never takes the files that hold only rules (`ballist`, `building`,
`cranim`, `movement`, `rand_trn`, `rmg`, `walls`), the campaign files
(`.h3c`, which hold their scenarios' maps), the editors' text, masks or
anything else. `report.txt` lists every cell that kept English and why.

**`strings.txt`.** Strings compiled into the programs are paired by their
place in the two programs' data. Both are builds of the same source, so
their string literals come in the same order. A string that occurs once
in each program and is the same in both anchors the two lists; between
two anchors that follow each other in both, the strings pair by position,
or by kind (printf arguments, file name) where the counts differ. A pair
must take the same printf arguments. Build paths, the settings' registry
key and pairs whose English side is not ASCII are dropped.

**Language names.** The switch shows each language by the name its
release's installer gives it: the GOG installers' language list reads
English, Français, Polski and Русский (the Inno Setup header of each of
the three installers). The tool writes the name into `language.ini` in the
release's code page; `English` is compiled in.

The repository holds no text of the releases. The short catalogs of
compiled strings could be committed (`locales/<code>.txt`) so that a pack
would need only the localized archives. That would put about 5 KB of each
release's text into the tree; it is the owner's call.

## The switch

When at least one pack is installed, System Options shows one more
button, below the check boxes: the scenario list's plain button
(`gspbutt.def`, 200 by 20) with the selected language's name in
`smalfont.fnt`. Each press selects the next language: English, then the
packs in the order of their folders. Nothing else is drawn, and without a
pack the window is the original one.

Selecting a language:

1. opens the pack's `lang.lod` as an archive searched before the game's
   own (`ResourceManager::SelectLanguageArchive`), or closes it;
2. loads again each cached resource that the old or the new pack holds and
   exchanges the two copies' contents, so every holder of the cached
   object sees the new language: text resources, spreadsheets, fonts,
   bitmaps and sprites (frame by frame, or all frames when the two copies
   differ in their frames, as Buka's `sysob12.def` does). The old contents
   stay allocated until the game ends, because tables may still point into
   them;
3. points the text tables at the new rows (`RebindText` and the other
   `Initialize*Text` functions) and gives the traits tables the new names
   (`Refresh*Text`): each of these loads its sheet, keeps the new strings
   and restores every other field from before, so creature, artifact,
   spell, hero, class, skill and object rules never change;
4. selects the pack's `strings.txt` for `language::Tr` and the pack's
   keyboard for text entry, and follows the save dialog's default name;
5. saves the pack's folder name in the settings: the registry value
   `Language` of the game's key (`registry.reg` on the port).

System Options then gives its own labels the new text and draws itself;
the adventure screen is drawn again when it closes. Other windows show the
change when they open. The game always loads its English data first and
switches to the saved language after, so the rules come from English
data even when the game starts in another language.

What the game already holds keeps its language: the names of heroes and
towns of a game in progress (they are saved with it, as in the original),
the names a map gives, and a widget's copy of a string until its window
opens again. The memory of the replaced contents is not given back.

## Strings compiled into the game

`language::Tr("...")` returns the selected pack's translation or the
string itself; with no pack it is the literal. These are routed through
it, with the releases that translate them:

| String | Where | ru | pl | fr |
| --- | --- | --- | --- | --- |
| `The %s readies %s (press F to cast)`, `The %s ready %s (press F to cast)` | `army.cpp` | yes | | |
| `%s are always lucky` | `armygrp.cpp` | yes | | |
| `Select a Campaign` | `customcampaignwindow.cpp` | yes | yes | yes |
| `Acid breath reduces the defense of the %s by %i` | `spells.cpp` | yes | yes | yes |
| `Golems`, `Elementals` (kingdom overview) | `overview.cpp` | yes | | |
| `You have defeated all of the monsters plaguing this land!`, `You have managed to survive!` | `kb.cpp` | yes | | yes |
| `Startup error`, `Initialization failed!`, `Unable to initialize resources - possible disk problem.`, `Files from Heroes III are missing.   Please reinstall Heroes III.`, `Unexpected Program Termination`, `\n%s\n\nHeroes III encountered an error\n\n` | `kb.cpp` | | yes | yes |
| `Player` (default player name, and the test for it) | `misc.cpp`, `game.cpp` | yes | yes | yes |
| `NEWGAME.gm1` (the save dialog's first name) | `language.cpp` | yes | yes | |

An empty cell stays English in that language. These compiled strings are
not routed:

| String | Why |
| --- | --- |
| `Heroes of Might and Magic III is already running.`, the 65536-colour warning (pl, fr) | `kbwin.cpp`, the Windows layer the port replaces; the port shows neither |
| DirectPlay errors: `Authentication failed` ... `Already initialized` (ru) | `dxplay.cpp`; the port has no network play |
| `Random Map` and the generated description (ru, fr) | `rmg.cpp`, shared with the map editor; the text is written into the map |
| menus, About box, dialogs of `heroes3.rc` | the port has no Windows resources |
| `Generate` | debug build only |

The port adds no text of its own to the game's screens.

## Code pages and fonts

Each release's text and fonts use its Windows code page: Cyrillic in
1251, Polish in 1250, French in 1252. The game draws bytes as glyph
numbers of the selected fonts, as each release does, so a pack's text is
right only with its own fonts, which it brings. Text is never converted.

- Saved games, maps and campaigns store names as bytes. A game saved in
  Russian loads in any language; its Cyrillic names then show as the
  selected fonts' glyphs for those bytes, as they would in the English
  release.
- File names are bytes too. The Russian default save name is
  `НОВАЯ ИГРА.gm1` in 1251, and the port writes those bytes as the file's
  name on the host. Case matching covers ASCII only.
- Text entry: Buka's Russian release passes each typed character through a
  table of the Russian keyboard unless Ctrl is held, after giving Shift
  with `[` and `]` their braces (the table makes them `Х` and `Ъ`). The
  tool takes the 128-byte table from the program (`keyboard=`) and
  `language::Typed` applies the same rule. The Polish release's
  `AsciiConvert` is the English one. The French release maps the keys of an AZERTY keyboard and
  has its own Shift table for the number row and accents; the port does
  not reproduce it yet, so French text entry types as the English release.

Chinese is out of scope. It would need the Chinese build's double-byte
handling ([version notes](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/versions/sod-3.1-chs.md)):
the HZK font loader (`CHZFont`), measurement and wrapping that keep byte
pairs at 0xa0 and above together and may break between characters, the
16-pixel font substitution, and a catalog paired against the English SoD
3.1 program rather than Complete's.

## Differences of the localized builds

None of these reaches the port's rules: the English data is loaded first
and the traits tables keep their numbers on a switch.

| Release | Difference | In the port |
| --- | --- | --- |
| Buka 2003 | `crtraits.txt` has a third name column for each creature; the program's creature traits are 4 bytes larger | the column is ignored |
| Buka 2003, CD Projekt 2004 | `hctraits.txt` writes the classes' aggression with a decimal comma (`0,80`), which `atof` in the C locale reads as 0 | English numbers |
| Buka 2003, CD Projekt 2004 | `randtvrn.txt` has 256 rumours, Complete 354 | rumours 256 to 353 stay English |
| Buka 2003 | messages composed from fragments in English are whole formats in Russian (`Отряд %s`, `Построить %s`, `Поменять местами %s и %s` and five more), with no English counterpart | not used: the port composes the English way with the release's fragments |
| Buka 2003 | the settings live under `SOFTWARE\Buka\3DO\...`; a `BukaLogo` video is added | not used |
| CD Projekt 2004 | creature costs and statistics of SoD 3.2: Angels and Archangels cost no gems, Lizardmen, Serpent and Dragon Flies, Cerberi, Pit Lords, Ogre Magi, Master Genies and the elementals' wandering groups differ | Complete's numbers |
| CD Projekt 2004 | Dragon Utopia's guards and rewards of SoD 3.2 (`crbanks.txt`) | Complete's numbers |
| CD Projekt 2004 | `mineevnt.txt` breaks its quoted messages with CR LF, which the game's reader counts as rows | joined as in English |
| French SoD 3.1 | Shadow of Death pictures (main menu, scenario screens); no `introrim.pcx` | the release's pictures |
| French SoD 3.1 | AZERTY scan codes and its own Shift table | not reproduced |

`report.txt` of each pack lists every cell behind these rows.

## Tests

`ctest --preset linux -R languages` runs
[languages.cmake](../tests/posix/languages.cmake) with the packs of
`HOMM3_LANGUAGES` (a folder of packs) and skips without them. For each pack
it starts a new game in English, presses the language button once and
takes the screens of [language-end.replay](../tests/posix/replay/language-end.replay):
the map, the hero's quick view, the end-of-turn question, the save dialog
with its default name and typed text, the main menu and the scenario
list. The save dialog, main menu and scenario list must differ from
English. Then, with all packs installed, it presses the button until
English comes back and requires those screens to equal a run without
packs that clicked the same places. Without packs the game's frames,
sound and player folder are those of the build before the switch.
