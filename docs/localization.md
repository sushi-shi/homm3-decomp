# Languages

The port switches the game's language while it runs, from System
Options. Every translated word comes from an official localized release
of the game, taken from the player's own copy of it: we write no text and
translate none. A string that a release does not translate stays in
English and is listed below. The rules of the game stay Complete's in
every language.

| Language | Release (GOG 28740 installer unless named) | Code page | Pack from it |
| --- | --- | --- | --- |
| Russian | Buka's 2003 Complete ("Полное собрание") | 1251 | 50 text resources, 9 fonts, 124 pictures, 65 messages, its keyboard |
| Polish | CD Projekt's 2004 Złota Edycja (SoD 3.2) | 1250 | 50 text resources, 9 fonts, 118 pictures, 12 messages |
| French | the French Shadow of Death 3.1 | 1252 | 49 text resources, 6 fonts, 111 pictures, 39 messages, its keyboard |
| Traditional Chinese | Shadow of Death 3.2, April 2001 (disc) | 950 | 50 text resources, 13,473 glyphs in 4 sizes, 79 pictures, 23 messages |
| Simplified Chinese | Shadow of Death 3.1, July 2000 (disc) | 936 | 50 text resources, 7,438 glyphs in 3 sizes, 109 pictures, 48 messages |

The releases are separate builds of the game's source, not the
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
languages/ru/pack.ini       format=, name=, codepage=, release=, place.*=, scancodes=, shift=, keyboard=
languages/ru/lang.lod       the localized members, in the LOD format
languages/ru/messages.mo    the messages compiled into the game, by their codes
languages/ru/messages.po    the same for people, with the places in the two programs
languages/ru/untranslated.txt   what stays English and is seen, with the reason
languages/ru/coverage.tsv   every message and text cell, its status and its origin
languages/zh-tw/characters.bin  the characters and glyphs of a double-byte page
languages/ru/report.txt     what the tool took and what stayed English
```

**The format.** `format=` in `pack.ini` is 3. The game reads that format
only, and only the code pages of the known releases (1250, 1251, 1252, 936
and 950). It leaves any other pack out of the switch and reports the
file and the reason, as "the pack has format 2 and this game reads format 3.
Make the pack again with this version's tools/language_pack.py". Packs up to
format 2 had `language.ini` in place of `pack.ini` and no number, so a
game from before this rule finds nothing in a newer pack and does not
list it. Raise `PACK_FORMAT` in the tool and `kPackFormat` in
[language.cpp](../src/Game/language.cpp) together.

[tools/language_pack.py](../tools/language_pack.py) makes a pack from two
installations (it needs Python 3 with numpy, as `nix develop .#linux` has):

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

A text that the game passes to `printf` must take what the game passes; see
[arguments](#messages-compiled-into-the-game).

**Pictures.** A localized picture either puts the release's words on the
English art (a button, a title, a label) or is other art (the Shadow of
Death main menu and scenario screens of the SoD-based releases). By
default the tool takes the first kind only, so that a language does not
change the edition's art; `--pictures all` takes every picture that
differs. The decision compares each picture with the English one:

- both must have the same frames and sizes, give or take two pixels, or
  the window's layout would change (Buka's random map strength buttons are
  a pixel wider, which is the same button);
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
  start with the same two letters.

**Buttons on the title picture.** The buttons of the main menu, the new
game and load game menus and the choice of campaigns, and the words over
the title in the first two (`newgame.pcx`, `loadgame.pcx`), are not cut out:
each holds a piece of the title it was made for, with its shadow and the
light of its highlighted state mixed in. The French, Polish and Chinese
releases made theirs for the Shadow of Death title, so on Complete's they
stood in dark plates. [tools/button_layers.py](../tools/button_layers.py)
takes them off their own title and puts them on Complete's:

- the drawing (picture and letters) is the release's, pixel for pixel;
- around it, the release's button and its title give how much the shadow
  darkens and the light brightens the title at each pixel, and the same is
  done to Complete's title. Where the release's title is black no shadow can
  be measured, and the German and French light is cut off before it fades;
  there the mean of the same release's other buttons, or of the English
  light, at that distance is used;
- the drawing lies over the English button's drawing. When the release's is
  larger, as most Polish ones are, `pack.ini` gives its rectangle
  (`place.mmenulg.def=520,132,249,119`), and the button is drawn and pressed
  there.

A language whose release has Complete's title with its own words (Russian)
shows that title and that release's buttons as they are, and `--pictures
all` takes a release's title and buttons as one set; the two are never
mixed. As a proof, the buttons of the English Shadow of Death go through the
same steps and come out as Complete's English ones: over the pixels that a
button changes, the normal and the highlighted state differ by 8 of 255 on
average (the pressed main menu buttons more, because Complete presses
them to the right and the Shadow of Death to the left).

These 17 pictures are all there are. They were found by moving every button
and label that a release changed over each of the 120 large pictures of the
English game: an outline that agrees with a background (by less than 10 of
255) belongs to it. The others lie on panels which the releases have as
Complete does; of those only the campaign screen's button is wider in
French, and it gets its own rectangle too. `tools/validate_pack.py` draws
each of the 17 on the title that the pack shows and fails when its outline
stands out more than the worst English one's.

It never takes the files that hold only rules (`ballist`, `building`,
`cranim`, `movement`, `rand_trn`, `rmg`, `walls`), the campaign files
(`.h3c`, which hold their scenarios' maps), the editors' text, masks or
anything else.

**What stays English.** The tool prints a summary and writes all of it to
`report.txt`, under "What stays English, and why": members of the English
archives the release does not have; text resources and fonts it left as
the English ones; the rows and cells it left in English words (proper
names mostly, and headings); rows and cells it lacks; texts whose
arguments the game does not pass; pictures not taken, each with its reason (other art,
other size, unreadable); and the messages compiled into the game that
the release leaves in English. Then the numbers the release changed, which
the pack keeps English, and the messages it took with their addresses.

**`messages.po` and `messages.mo`.** See [messages](#messages-compiled-into-the-game).

**Language names.** The switch shows each language by the name its
release's installer gives it: the GOG installers' language list reads
English, Français, Polski and Русский (the Inno Setup header of each of
the three installers). The tool writes the name into `pack.ini` in the
release's code page; `English` is compiled in.

The two Chinese discs name their language nowhere. Their names are those
Windows gives the two scripts, 中文(繁體) and 中文(简体), which tell them
apart; this is the one place where the pack's text is not the release's.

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
4. selects the pack's `messages.mo` for `language::Tr` and its
   `characters.bin` for the text layer, and the pack's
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

## Messages compiled into the game

A source names a message by its code, `language::Tr("combat.luck.always")`.
[locales/messages.def](../locales/messages.def) holds each code with its
English text, the only copy, byte for byte the original's: 120 messages. A
code that no source defines, an unused one and a second one of the same name
fail the `messages` test, and so does **any other string literal with words**
in the game's sources that [locales/not_translated.txt](../locales/not_translated.txt)
does not cover with a reviewed reason (names of files and pictures, the
debug log, registry keys). Text of the game's own text files is not
repeated in the registry. Its code is its place, `genrltxt.txt:343` or
`help.txt:633:1` with a column.

A pack's `messages.po` is an ordinary PO file, with the code as context, and
`messages.mo` is GNU gettext's binary form of it in the language's code
page. The game reads it with a few lines of its own
([messages.cpp](../src/ResourceManager/messages.cpp)), as Visual C++ 6 has no
gettext. The packs stay outside the repository, so no build step runs
xgettext or msgfmt; the tool writes both files. A catalog whose English text
is not this version's is refused.

**Which text belongs to which code.** Both programs are builds of the same
source, so the instruction that uses a message is in both.
[tools/compiled_strings.py](../tools/compiled_strings.py) finds it by its
distance from its neighbours or by the instructions around it, and a table
of names by the instruction that names the table. `messages.po` gives both
addresses for each message. Order in the data is not enough: it once gave
Buka's list of colours shifted by one. Four Russian messages rest on order
alone, because Buka changed the code around them; the tool marks them, and
they were read. The Simplified program is an unoptimized build, so
[locales/places/zh-cn.txt](../locales/places/zh-cn.txt) gives the addresses,
from the [reconstruction of that program](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1).
The Traditional program is encrypted by its copy protection and was not
read; 23 messages have the same English words as a row of the text files
([locales/same_words.txt](../locales/same_words.txt)), and the pack takes the
release's words from there.

**Arguments.** A text the game passes to `printf` takes what the game
passes. A release that wants another order gets its arguments numbered:
Buka's `%s %d уровня` becomes `%2$s %1$d уровня`, and
`language::FormatText`, which `format_string` uses too, places them.
[locales/arguments.txt](../locales/arguments.txt) says where the game can do
that and where it passes more than the English text shows (the monster
quests pass the region that the French text names).

**Nothing forgotten.** [tools/validate_pack.py](../tools/validate_pack.py),
the `language_packs` test, puts each message and each text cell with words
in one of four classes: translated, the same as the English, missing in the
release, or rejected (arguments). Whatever is not translated needs a reason
in [locales/exceptions](../locales/exceptions): `common.txt` for headings
that nobody sees, and a file for each language. It also checks arguments,
pairs of braces, characters and glyphs, and lists labels that do not fit.

| | translated | same | missing | rejected |
| --- | --- | --- | --- | --- |
| Russian | 6,186 | 1,856 | 0 | 0 |
| Polish | 5,722 | 2,320 | 0 | 0 |
| French | 5,596 | 2,446 | 0 | 0 |
| Traditional Chinese | 6,086 | 1,858 | 98 | 0 |
| Simplified Chinese | 6,070 | 1,972 | 0 | 0 |

About 1,700 of "the same" are headings and names in the tables that every
release left alone. In the running game, a message that is shown in English
is noted once with its code, and so is an untranslated text that a field
shows as it is in the file; one without a reviewed reason is reported,
which makes an unattended run fail. A text put together from a format is
not recognized. A field that cannot hold its text is noted too ("cut off").

What a player still sees in English: in Traditional Chinese, the messages
that only its program has, among them "press F to cast", the acid breath and
two endings of a game; in Polish and French, "press F to cast", "always
lucky", "Golems" and "Elementals" in the kingdom overview; in Polish, two
endings and the random map's description too; in Russian, the messages of a
failed start and of a crash; in every language but Simplified Chinese,
"underground" in a quest.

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

## Double-byte languages

Text stays bytes in the language's code page, and nothing takes it apart by
bytes ([charset.h](../include/ResourceManager/charset.h)). `font` decodes a
string into cells, one for each character, and measures, wraps, clips,
colours and draws those; in a single-byte language a cell is a byte, so its
screens did not change by a pixel. Text entry moves, deletes and inserts
whole characters, and a copy into a fixed field ends between two.

A pack's `characters.bin` lists the characters of its code page with their
Unicode values and brings a sheet of glyphs for each of the game's fonts.
Western letters and digits stay the game's own.

| Font of the game | Rows | Traditional | Simplified |
| --- | --- | --- | --- |
| `tiny.fnt` | 11 | 11 pixels, no shadow | `HZK12`, 12 pixels, no shadow; lines touch |
| `smalfont.fnt` | 16 | 12 | `HZK12`, 12 |
| `MedFont.fnt` | 20 | 16 | `hzk16`, 16 |
| `bigfont.fnt` | 25 | 20 | `HZK24H`, 24 |
| `Calli10R.fnt` (world view), `Verd10B.fnt` | 17, 18 | 16 | 16 |
| `HiScore.fnt`, `Credits.fnt` | 25, 31 | 20 | 24 |

The last four have no Chinese glyphs in the releases. Of them only the
world view's 14 labels ever show the release's text, and the 16 pixels fit.

The rules follow the [code of the 2001 build](versions/chinese-2001.md): one
pixel before a glyph, the shadow one pixel right and below, a line may end
beside any Chinese character while a Western word stays whole, dialogs take
their size from their text. The port differs where that code is wrong:

- lines are counted with the widths they are drawn with, and braces have
  none, so centred titles are in the middle;
- a stop, comma or closing mark does not start a line, and an opening
  bracket does not end one;
- a highlight goes on over the end of a line;
- glyphs and their shadows stay inside the field;
- the Simplified release's program has no shadow, draws the medium font with
  12 pixels and its dialogs at least 612 pixels wide; the port does as in 2001.

A character without a glyph is drawn as `?` and reported, and a byte that is
no character is drawn as the Western letter and reported.
[tools/check_glyphs.py](../tools/check_glyphs.py) compares the glyphs with
an independent font: an order wrong by one place shows real characters too.

- Saved games: a name's second byte may be a backslash. A file's name on the
  host keeps the bytes, and a game saved as 龍功 loads in every language.
- Typing: the port takes the character that a key types in Unicode
  (`platform::encodeCharacter`). An input method composes several characters
  from many keys, which arrive as SDL's text input events; the port does
  not listen to those yet.

## Differences of the localized builds

None of these reaches the port's rules: the English data is loaded first
and the traits tables keep their numbers on a switch.

| Release | Difference | In the port |
| --- | --- | --- |
| Buka 2003 | `crtraits.txt` has a third name column for each creature; the program's creature traits are 4 bytes larger | the column is ignored |
| Buka 2003, CD Projekt 2004 | `hctraits.txt` writes the classes' aggression with a decimal comma (`0,80`), which `atof` in the C locale reads as 0 | English numbers |
| Buka 2003 | the hero's level and class lines take the class before the level (`%s %d уровня`) | taken, with numbered arguments |
| French SoD 3.1 | seer hut quests name the region too (`Des %s menacent la région %s`) | taken: the game passes it |
| Buka 2003 | messages composed from fragments in English are whole formats in Russian (`Отряд %s`, `Построить %s`, `Поменять местами %s и %s` and five more), with no English counterpart | not used: the port composes the English way with the release's fragments |
| Buka 2003 | the settings live under `SOFTWARE\Buka\3DO\...`; a `BukaLogo` video is added | not used |
| CD Projekt 2004 | creature costs and statistics of SoD 3.2: Angels and Archangels cost no gems, Lizardmen, Serpent and Dragon Flies, Cerberi, Pit Lords, Ogre Magi, Master Genies and the elementals' wandering groups differ | Complete's numbers |
| CD Projekt 2004 | Dragon Utopia's guards and rewards of SoD 3.2 (`crbanks.txt`) | Complete's numbers |
| CD Projekt 2004 | `mineevnt.txt` breaks its quoted messages with CR LF, which the game's reader counts as rows | joined as in English |
| French SoD 3.1, CD Projekt 2004 | Shadow of Death pictures (main menu, scenario screens, multiplayer picture) | not taken: Complete's art, with the release's buttons on it |
| French SoD 3.1 | AZERTY scan codes and its own Shift table | reproduced in text entry |

`report.txt` of each pack lists every cell behind these rows.

## Tests

`ctest --preset linux` runs `messages` (every string behind a code), `text`
(the text layer), `language_tools` (the tools on small cases) and
`language_packs` (nothing forgotten in the packs of `HOMM3_LANGUAGES`).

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
again on the same player folder and must come up in that language. Packs of
an older and a newer format and of an unknown code page must be refused
with the reason.

With all packs installed, the test presses the button until English comes
back: every screen after that must equal a run without packs that clicked
the same places, and the game must start again in English. Without packs
the game's frames, sound and player folder are those of the build before
the switch. The scenario's map has no quests, so its quest log button is
dimmed and the quest log is not visited.
