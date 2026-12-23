# Languages

The port switches the game's language while it runs, from System
Options. Every translated word comes from an official localized release
of the game, taken from the player's own copy of it: we write no text and
translate none. A string that a release does not translate stays in
English and is listed below. The rules of the game stay Complete's in
every language.

| Language | Release (GOG 28740 installer) | Code page | Pack from it |
| --- | --- | --- | --- |
| Russian | Buka's 2003 Complete ("Полное собрание") | 1251 | 50 text resources, 9 fonts, 124 pictures, 44 compiled strings, its keyboard |
| Polish | CD Projekt's 2004 Złota Edycja (SoD 3.2) | 1250 | 50 text resources, 9 fonts, 103 pictures, 12 compiled strings |
| French | the French Shadow of Death 3.1 | 1252 | 49 text resources, 6 fonts, 110 pictures, 20 compiled strings, its keyboard |

The three releases are separate builds of the game's source, not the
English program with other data ([retail versions](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/reference/retail-versions.md)).
That is why a pack takes words and pictures from them and nothing else.

## Language packs

A pack is a folder of `languages`, either in the player's folder or
beside the installed game's `Data` folder. The game lists both, as it
lists saved games ([game paths](porting.md#game-paths)). On Linux the
player's folder is `~/.local/share/homm3` (`$XDG_DATA_HOME/homm3`), so a
pack in `~/.local/share/homm3/languages/ru` is found with no setting at
all; `HOMM3_USER_DATA` names another player's folder.

```text
languages/ru/language.ini   name=, codepage=, release=, scancodes=, shift=, keyboard=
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
- the pictures (`.pcx`, `.def`) that put the release's words on the
  English art, by the rule below.

A text that the game passes to `printf` must take what Complete passes:
where the release's conversions, by kind, do not begin the English ones,
the row stays English. Buka writes its level and class lines with the
class before the level (`%s %d уровня`) and passes them in that order;
Complete passes the level first, and the release's line would crash it.

**Pictures.** A localized picture either puts the release's words on the
English art (a button, a title, a label) or is other art (the Shadow of
Death main menu and scenario screens of the SoD-based releases). By
default the tool takes the first kind only, so that a language does not
change the edition's art; `--pictures all` takes every picture that
differs. The decision compares each picture with the English one:

- both must have the same frames and sizes, give or take two pixels, or
  the window's layout would change (CD Projekt's main menu buttons are
  SoD's, of other sizes; Buka's random map strength buttons are a pixel
  wider, which is the same button);
- a picture of 100,000 pixels or more is a background or an illustration.
  It is taken while at most 80% of its pixels changed: Buka's main menu
  changes 2% (its title), its loading screen 62% and its multiplayer
  picture 77% (the same art, its title, the art shifted a little), while
  the Shadow of Death art of the Polish and French releases changes 86% to
  99%;
- a smaller picture is a button, a label or a title strip, which is all
  words: Buka's Load Game button changes 88% of its pixels. It is taken;
- a screen must not mix languages: when a picture is left English for its
  size, so are its kin, the pictures its source file names whose names
  start with the same two letters. CD Projekt's main menu, new game menu
  and campaign buttons are all SoD's, so those three screens stay English
  in Polish rather than showing some Polish buttons.

It never takes the files that hold only rules (`ballist`, `building`,
`cranim`, `movement`, `rand_trn`, `rmg`, `walls`), the campaign files
(`.h3c`, which hold their scenarios' maps), the editors' text, masks or
anything else.

**What stays English.** The tool prints a summary and writes all of it to
`report.txt`, under "What stays English, and why": members of the English
archives the release does not have; text resources and fonts it left as
the English ones; the rows and cells it left in English words (proper
names mostly, and headings); rows and cells it lacks; texts whose printf
arguments differ; pictures not taken, each with its reason (other art,
other size, unreadable); and the compiled strings the game routes through
`Tr` that the release leaves in English, read from `src/Game` beside the
tool. Then the numbers the release changed, which the pack keeps English,
and the compiled strings it took.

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
   `Language` of the game's key (`registry.reg` in the player's folder on
   the port), so the game starts in that language next time.

Everything on the screen at that moment changes with it. System Options
draws the adventure screen around it again, with the status line showing
the System Options hint and the date in the new language, then gives its
own labels the new text and draws itself. The adventure window does not
take messages while System Options is open, so the window sets the status
line's text directly. When it closes, the adventure screen is drawn again
from scratch. Every other window builds its text when it opens, from the
tables the switch rebinds, and the pictures it uses were replaced in the
cache; the test visits each of them in each language. The game always loads its English data first and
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
- Text entry turns a key's scan code into a character in
  `inputManager::AsciiConvert`, through the table `MakeScanCodeTable`
  fills, a step to lower case without Shift and a switch of Shift cases.
  Each release compiled its own table and switch, and the tool reads both
  from its program (`scancodes=`, `shift=`); `language::TypedKey` then
  converts as that release does. On the port the character the player's
  own layout types comes first, where the language can write it, and
  these tables are the fallback ([porting](porting.md#the-window)); on
  Windows the game reads scan codes only and the layout plays no part.
  - Russian (Buka): the English table and switch, then each character
    passes through a table of the Russian ЙЦУКЕН keyboard (`keyboard=`),
    so the keys type Cyrillic. Holding Ctrl types Latin: the table is
    skipped. There is no key that switches layouts. Shift with `[` and `]`
    gives `{` and `}`, which the table makes `Х` and `Ъ` (not with Ctrl).
  - French: an AZERTY table (A and Q, Z and W, M and the punctuation
    swapped; the number row types `& é " ' ( - è _ ç à`) and a Shift
    switch that gives the digits, `° + ¨ £ % µ ? . / § >`.
  - Polish: the English table and switch. CD Projekt's program has no
    other keyboard handling (no AltGr combinations, no `ToAscii` or
    layout calls), so the Polish release types no Polish letters. The port
    does when the player's own layout does.

Chinese is out of scope. A double-byte language needs what the Chinese
SoD 3.1 build changed ([version notes](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/versions/sod-3.1-chs.md)):

- fonts: the HZK bitmap fonts (`HZK12` twice at 12 by 12, `HZK24h` at 24
  by 24) loaded by a `CHZFont` class on the first font's construction,
  every character from 0xa0 up given a 12- or 24-pixel cell, and the
  16-pixel font kept to stand in for 20-pixel requests;
- drawing: `DrawCharacter` reads a GB2312 pair for a lead byte of 0xa0 or
  more and draws a one-bit glyph from a 94-column table, read down each
  column; `DrawStringExecute` advances two bytes for such a glyph;
- measuring and wrapping: `get_string_width`, `LineWidth`,
  `LongestLineWidth`, `LineLength`, `LongestWrappedLineWidth` and
  `wrap_text` keep the two bytes together, and wrapping may break between
  any two characters, not only at spaces; `DrawBoundedString` breaks
  between glyphs and has no backward search for a space;
- text entry: `LineLength` counts two more lines and the edit field takes
  them off again, which must stay paired; typing double-byte text needs
  an input method the release did not have in the game;
- data: the Chinese text resources and pictures, a code page (936) for
  file names, and a catalog of compiled strings paired against the English
  SoD 3.1 program, the base of the Chinese build, rather than Complete's.

## Differences of the localized builds

None of these reaches the port's rules: the English data is loaded first
and the traits tables keep their numbers on a switch.

| Release | Difference | In the port |
| --- | --- | --- |
| Buka 2003 | `crtraits.txt` has a third name column for each creature; the program's creature traits are 4 bytes larger | the column is ignored |
| Buka 2003, CD Projekt 2004 | `hctraits.txt` writes the classes' aggression with a decimal comma (`0,80`), which `atof` in the C locale reads as 0 | English numbers |
| Buka 2003 | the hero's level and class lines take the class before the level (`%s %d уровня`) | those rows stay English |
| French SoD 3.1 | seer hut quests name the region too (`Des %s menacent la région %s`), with an argument Complete does not pass | those cells stay English |
| Buka 2003 | messages composed from fragments in English are whole formats in Russian (`Отряд %s`, `Построить %s`, `Поменять местами %s и %s` and five more), with no English counterpart | not used: the port composes the English way with the release's fragments |
| Buka 2003 | the settings live under `SOFTWARE\Buka\3DO\...`; a `BukaLogo` video is added | not used |
| CD Projekt 2004 | creature costs and statistics of SoD 3.2: Angels and Archangels cost no gems, Lizardmen, Serpent and Dragon Flies, Cerberi, Pit Lords, Ogre Magi, Master Genies and the elementals' wandering groups differ | Complete's numbers |
| CD Projekt 2004 | Dragon Utopia's guards and rewards of SoD 3.2 (`crbanks.txt`) | Complete's numbers |
| CD Projekt 2004 | `mineevnt.txt` breaks its quoted messages with CR LF, which the game's reader counts as rows | joined as in English |
| French SoD 3.1, CD Projekt 2004 | Shadow of Death pictures (main menu, scenario screens, multiplayer picture) and main menu buttons of other sizes | not taken: Complete's art and buttons |
| French SoD 3.1 | AZERTY scan codes and its own Shift table | reproduced in text entry |

`report.txt` of each pack lists every cell behind these rows.

## Tests

`ctest --preset linux -R languages` runs
[languages.cmake](../tests/posix/languages.cmake) with the packs of
`HOMM3_LANGUAGES` (a folder of packs, read when CMake configures, like
`HOMM3_DATA`) and skips without them. For each pack
it starts a new game in English and presses the language button once. At
the press, the status line and the date below System Options must change.
Then [language-end.replay](../tests/posix/replay/language-end.replay)
visits the screens that draw text: the hero's and the town's quick views,
the town with its hall, marketplace, mage guild, fort and a dwelling, the
hero screen, the kingdom overview, the spell book, the adventure options
and the puzzle map, a battle with a creature's information and the
results, the end-of-turn question, the save dialog with its default name
and text typed on the release's keyboard, the main menu, the high scores,
the credits, the campaign screen and the scenario list with its advanced
options. Each of these must differ from English. The game then starts
again on the same player folder and must come up in that language.

With all packs installed, the test presses the button until English comes
back: every screen after that must equal a run without packs that clicked
the same places, and the game must start again in English. Without packs
the game's frames, sound and player folder are those of the build before
the switch. The scenario's map has no quests, so its quest log button is
dimmed and the quest log is not visited.
