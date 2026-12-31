# Languages

The port switches the game's language while it runs, from System
Options. Every translated word comes from an official localized release
of the game, taken from the player's own copy of it: we write no text and
translate none. A string that a release does not translate stays in
English and is listed below. The rules of the game stay Complete's in
every language. The texts of maps and campaigns, and maps that carry several
languages, are in [the texts of maps](map-texts.md).

| Language | Releases, the preferred one first | Code page | Pack from them |
| --- | --- | --- | --- |
| Czech | the 2007 Complete | 1250 | 48 text resources, 8 fonts, 125 pictures, 26 messages |
| German | Shadow of Death 3.1 (2000), then Heroes Chronicles: Warlords of the Wasteland (2000) | 1252 | 47 text resources, 1 font, 88 pictures, 27 messages, its keyboard |
| Spanish | Heroes Chronicles: Warlords of the Wasteland (2000), then The Restoration of Erathia (1999) | 1252 | 48 text resources, 1 font, 59 pictures, 19 messages |
| French | Shadow of Death 3.1 (GOG 28740), then Heroes Chronicles: Warlords of the Wasteland (2000) | 1252 | 49 text resources, 1 font, 111 pictures, 37 messages, its keyboard |
| Italian | Heroes Chronicles: Warlords of the Wasteland (2000), then The Restoration of Erathia (1999) | 1252 | 49 text resources, 1 font, 51 pictures, 26 messages |
| Polish | CD Projekt's 2004 Złota Edycja, SoD 3.2 (GOG 28740) | 1250 | 50 text resources, 9 fonts, 118 pictures, 31 messages |
| Russian | Buka's 2003 Complete, "Полное собрание" (GOG 28740) | 1251 | 50 text resources, 9 fonts, 124 pictures, 38 messages, its keyboard |
| Simplified Chinese | Heroes Chronicles: Warlords of the Wasteland (May 2001, disc), then Shadow of Death 3.1 (July 2000, disc) | 936 | 50 text resources, 7,477 glyphs in 4 sizes, 120 pictures, 42 messages |
| Traditional Chinese | Shadow of Death 3.2 (April 2001, disc) | 950 | 50 text resources, 13,474 glyphs in 4 sizes, 79 pictures, 23 messages |

[tools/releases.py](../tools/releases.py) holds this list for the tool. The
German, Spanish, French and Italian Chronicles are on one official disc
(archive.org, `heroes-chronicles-warlords-of-the-wasteland-europe-enfrdeesit`);
the German Shadow of Death is `h3_german`, the Italian first game
`HeroesOfMightAndMagicIII` and the Spanish one
`heroesofmightandmagiciiispanishclonecdbyblad` there. The Spanish "The World
Tree (ESP)" and the collection `homm123pc` were not used: the first is a
fan translation, and nobody can say who made the second.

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
languages/ru/pack.ini       format=, name=, codepage=, letters=, release=, place.*=, smaller.*=, scancodes=, shift=, keyboard=
languages/ru/lang.lod       the localized members, in the LOD format
languages/ru/maps/*.lang    the translations of the game's maps and campaigns
languages/ru/messages.mo    the messages compiled into the game, by their codes
languages/ru/messages.po    the same for people, with the places in the two programs
languages/ru/untranslated.txt   what stays English and is seen, with the reason
languages/ru/coverage.tsv   every message and text cell, its status and its origin
languages/zh-tw/characters.bin  the characters and glyphs of a double-byte page
languages/ru/report.txt     what the tool took and what stayed English
```

**The format.** `format=` in `pack.ini` is 5. The game reads that format
only, and only the code pages of the known releases (1250, 1251, 1252, 936
and 950). It leaves any other pack out of the switch and reports the
file and the reason, as "the pack has format 4 and this game reads format 5.
Make the pack again with this version's tools/language_pack.py". Packs up to
format 2 had `language.ini` in place of `pack.ini` and no number, so a
game from before this rule finds nothing in a newer pack and does not
list it. Raise `PACK_FORMAT` in the tool and `kPackFormat` in
[language.cpp](../src/Game/language.cpp) together. Format 5 came
when messages of the layer over Windows left the game: a pack made before
carries their codes, which the game no longer knows.

[tools/language_pack.py](../tools/language_pack.py) makes a pack (it needs
Python 3 with numpy, as `nix develop .#linux` has). From one installed
release:

```sh
python3 tools/language_pack.py --english /path/to/Heroes3 \
    --english-exe /path/to/HEROES3.EXE \
    --localized /path/to/localized/Heroes3 \
    --out ~/.local/share/homm3/languages
```

`--english-exe` is the GOG Complete 4.0 program this tree reproduces; the
localized program is found beside the localized `Data`. The tool reads the
release's language from its `goggame-*.info` or knows it by its program.
From all the releases of a language, `--releases FOLDER --pack de` in place
of `--localized` takes the folders that `tools/releases.py` names. It never
runs any program.

**Several releases.** Only the Russian, Polish, Czech and French releases
have all of Complete's text. For the others a pack takes each text from the
first release that translates *the same English text*. The rows of the
files moved between the editions, so a row's number proves nothing: the
tool reads a release beside the English edition that it translates (the
English Chronicles, the American first game of 1999, the English Shadow of
Death 3.0), pairs that edition's rows with Complete's by their English
words, and takes a text only where the two English texts agree. The spelling
of a word may differ (the Chronicles write armour and artefact); a number or
an argument may not. A text that no release has at its place takes the
translation of the same English words in the same column or row, when there
is only one ("Blacksmith" of a town that came later). `coverage.tsv` names
the release of every text.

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
- the fonts (`.fnt`), by [the rule below](#code-pages-and-fonts);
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
- the campaign page of the high scores stays Complete's. It has no words, and
  the Simplified Chronicles' has fields for five campaigns in place of eleven
  rows (`OTHER_LAYOUT`);
- a smaller picture is a button, a label or a title strip, which is all
  words: Buka's Load Game button changes 88% of its pixels. It is taken;
- a picture that the release's own English edition has too is without words,
  and stays Complete's: the first game's artifacts, portraits and spells
  are drawn differently in places;
- what one window shows together comes from one release, the one that
  covers the most of it; another release fills only what that one lacks,
  and `report.txt` lists those windows;
- a screen must not mix languages: when a picture is left English for its
  size, so are its kin, the pictures its source file names whose names
  start with the same two letters.

**Buttons on the title picture.** The buttons of the main menu, the new
game and load game menus and the choice of campaigns, and the words over
the title in the first two (`newgame.pcx`, `loadgame.pcx`), are not cut out:
each holds a piece of the title it was made for, with the shadow and the
light of its icon and letters mixed in. The French, German, Polish and
Chinese releases made theirs for the Shadow of Death title, the Spanish and
Italian ones for that of the first game and the Simplified Chinese ones of
2001 for the Chronicles'. On Complete's title they stood in plates, with
specks of the old title around them.

A button is therefore built again from its layers, and only the letters are
taken from the language's release:

- **The icon** is the same drawing in all of them.
  [tools/button_plates.py](../tools/button_plates.py) finds it once for each
  button, normal and pressed: a pixel is `K * title + A`, and nineteen sets of
  buttons on eleven titles, with words in different places, tell K (what is
  left of the title: 1 beside the icon, less in its shadow, 0 on it) and A
  (what the icon adds). Complete's own two sets, the English and the Czech,
  settle the shadow beside the icon and where the title is bare. Where few
  show a pixel the release's own decides.
  [button_places.tsv](../tools/button_places.tsv) says where each set has its
  icon, and which have another drawing;
- **the letters** are what differs from the icon on the release's own title.
  Their solid pixels stay as they are. Their soft edges are mixed from the
  letters' color and what is now below them, and their shadow is drawn from
  their shape by the law measured on Complete's English and Czech letters
  ([tools/button_layers.py](../tools/button_layers.py)). No pixel that has the
  old title in it is copied;
- **the highlighted state** has a white light around icon and letters, by the
  law of the English buttons, over what little of the shadow Complete leaves
  in the light;
- a release with a smaller icon (Quit and Back of the French and the German
  one, the French Custom and the German New Game) gets Complete's, at
  Complete's size, below its letters. Strokes that have the color of the skull
  below them are found by the highlighted state: in it either the letters turn
  pale and the icon stays, or the other way round.

The drawing lies over the English button's. When the words need more room,
`pack.ini` gives the rectangle (`place.mmenulg.def=520,132,249,119`), and the
button is drawn and pressed there.

`tools/language_pack.py` leaves the icons in `button-plates.npz` beside the
packs and reads them from there the next time (`--plates` names another
file). They are made from the releases and the installed game, in about ten
minutes, and are no part of a pack or of this repository.

A release whose title is Complete's wherever a button lies gives its buttons
as they are. That is the Czech one, whose title differs only in the small
print. Russian has a title of its own; its buttons stood in
faint boxes on it, and are put on that title in the same way. `--pictures all`
takes a release's title and buttons as one set; the two are never mixed. As a
proof, the English buttons of the Shadow of Death go through the same steps
and come out as Complete's English ones.

These are fifteen buttons, `mmenung`, `mmenulg`, `mmenuhs`, `mmenucr`,
`mmenuqt`, `gtsingl`, `gtmulti`, `gtcampn`, `gttutor`, `gtback`, `csssod`,
`cssarm`, `cssroe`, `csscus` and `cssexit`, and the two pictures of words.
There are no others: every button and label that a release changed was
moved over each of the 120 large pictures of the English game, and an outline
that agrees with a background (by less than 10 of 255) belongs to it. The
rest lie on panels which the releases have as Complete does; of those only the
campaign screen's button is wider in French, and it gets its own rectangle
too.

`tools/validate_pack.py` looks at every pixel of these buttons that no letter
covers. It holds it against the icon, its shadow and its light on the title
that the pack shows, and fails on more than the worst English button has: the
worst pixel beside the icon (134 of 255), the number of specks on it (41) and
the difference of the title around it, bare or in the shadow (58). A mean
along the outline, the first check, had passed buttons with specks all around
the letters; it is still made. The Czech buttons, Complete's own as well, go a little over the
English ones and are in `locales/exceptions/cs.txt`.

**Flat plates.** Whoever put new words on a picture sometimes painted a
plate over the old ones, without the leather's or the metal's texture. In
all the releases only two buttons show one, High and Low of the video
quality (`sysob12.def`, `sysob13.def`) in the Simplified Shadow of Death;
the pack has the clean ones of 2001. The validator looks for such plates, flat
rectangles in the color of a panel that has texture in the English
picture, and fails on one.

It never takes the files that hold only rules (`ballist`, `building`,
`cranim`, `movement`, `rand_trn`, `rmg`, `walls`), the editors' text, masks or
anything else. Of maps and campaigns (`.h3m`, `.tut`, `.h3c`) it takes the
texts and never the files ([the game's own maps](map-texts.md#the-games-own-maps)).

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

The files of the other releases name their language nowhere. Those
names are the ones Windows gives: Čeština, Deutsch, Español, Italiano, and
中文(繁體) and 中文(简体) for the two Chinese scripts. This is the one place
where a pack's text is not the release's.

Of the releases' text the repository holds the translations of the maps,
`locales/maps` (13 MB), without which a pack is made all the same. Everything
else comes from the player's copy. The short catalogs of compiled strings
could be committed too (`locales/<code>.txt`), about 5 KB for each release; it
is the owner's call.

## The switch

When at least one pack is installed, System Options shows one more
button, below the check boxes: the scenario list's plain button
(`gspbutt.def`, 200 by 20) with the selected language's name in
`smalfont.fnt`. Each press selects the next language: English, then the
packs in the order of their folders. Nothing else is drawn, and without a
pack the window is the original one.

Selecting a language:

1. opens the pack's `lang.lod` as an archive searched before the game's
   own (`ResourceManager::SelectLanguageArchive`), or closes it. With the
   [ERA and WoG rules](../era/README.md) the archives of the mods still come
   before it, except for texts, and WoG's own versions of the game's texts
   stay English;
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

The texts of the map change with the switch ([more](map-texts.md)), and so do
the game's own texts in a game in progress (below). A widget's copy of a string
stays until its window opens again. The memory of the replaced contents is not
given back.

## The game's own texts in a saved game

When a game begins, the original copies some texts out of its tables, in the
language of that moment, and saves the copies. A saved game keeps those bytes, as
the original and other players' games need them. Only what is shown changes
([owntext.h](../include/Game/owntext.h)):

```text
saved "Orrin"  --->  hotraits.txt, row 2:  en Orrin, fr Orrin, ru ...
                                                     |
                     shown: the row in the selected language
```

The place in the table is known: a hero has a number, a town a type, a quest a
kind and a variant. The saved text is a default one if it is the text of that
place in one of the installed languages; the selected one is asked first, then
English. Every other text is the map's or a player's, and stays as it is. A hero
to whom a map gave the default name of that same hero counts as default.

| Saved or stored text | From | Shown |
| --- | --- | --- |
| Names of the heroes | `hotraits.txt`, by the hero | in the selected language |
| Names of the towns | `townname.txt`, by the town's type | in the selected language |
| Quest texts of a seer or a guard without the map's | `seerhut.txt`, by kind and variant, with creatures, artifacts, heroes, skills and players in them | made again in the selected language |
| The tavern's rumour | `randtvrn.txt`; the standings and the Grail, `genrltxt.txt` | in the selected language, with the player's color or name and the direction or the ground |
| Name and description of a random map | messages of the program | in the selected language, as far as its release has the messages |
| Texts of the map: name, description, messages, signs, rumours, names, biographies, quests | the map | [by the map's translations](map-texts.md) |
| High scores (`HiScore.dat`): the ten rows of the game and "Cheater" | `camphigh.txt`, `genrltxt.txt` | in the selected language |
| High scores: a player's row | the player | the name as typed, the scenario by the map's translations |
| The player's name (the settings, not a saved game) | a message of the program, "Player" | in the selected language, as long as nobody typed a name |

A saved game holds the rest as numbers, and the tables have the words: seers,
signs without a text, biographies, events, artifacts, spells, creatures. The
name of a saved game's file stays as it was typed.

The settings hold the player's name as the first start wrote it or as somebody
typed it. The game sends those bytes to other players and never rewrites them
for a language; each player reads "Player" of another language in their own. The
game replaces a default name with the player's color ("Red") in some messages. A
player who typed the name of the own color keeps it, as the settings have it.
Two names cannot be told from the game's: a typed "Player", "Spieler" or the
like counts as no name, as "Player" does in the original, and in a hot-seat
game a typed "Red" of the red player is shown as the color.

## Messages compiled into the game

A source names a message by its code, `language::Tr("combat.luck.always")`.
[locales/messages.def](../locales/messages.def) holds each code with its
English text, the only copy, byte for byte the original's: 53 messages. A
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
([messages.cpp](../src/ResourceManager/messages.cpp)) and needs no gettext
library. The packs stay outside the repository, so no build step runs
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
The Italian messages come from the Italian program of 1999, the German ones
from the official German patch 1.3 of the same year. The Spanish program of
1999 is the English one, byte for byte. The programs of the Traditional and
the German Shadow of Death and of the Chronicles are encrypted by their copy
protection and were not read; that of the Simplified Chronicles has English
messages. 23 messages have the same English words as a row of the
text files ([locales/same_words.txt](../locales/same_words.txt)); where the
program gives none, the pack takes the release's words from there.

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
pairs of braces, characters and glyphs, and fails on a label that its field
[cuts](#code-pages-and-fonts). Where a release spoiled a label and says it right
in another place, [locales/slips.txt](../locales/slips.txt) names both: the
German "Schwierig keit" of the difficulty, and an Italian label of the fort
with the four words of four labels. The pack then takes the words of the other
place, which are the release's own too.

| | translated | same | missing | rejected |
| --- | --- | --- | --- | --- |
| Czech | 5,888 | 2,154 | 0 | 0 |
| German | 5,548 | 2,481 | 10 | 3 |
| Spanish | 5,586 | 2,278 | 178 | 0 |
| French | 5,596 | 2,446 | 0 | 0 |
| Italian | 5,639 | 2,290 | 113 | 0 |
| Polish | 5,743 | 2,299 | 0 | 0 |
| Russian | 6,186 | 1,856 | 0 | 0 |
| Simplified Chinese | 6,143 | 1,899 | 0 | 0 |
| Traditional Chinese | 6,086 | 1,858 | 98 | 0 |

About 1,700 of "the same" are headings and names in the tables that every
release left alone. In the running game, a message that is shown in English
is noted once with its code, and so is an untranslated text that a field
shows as it is in the file; one without a reviewed reason is reported,
which makes an unattended run fail. A text put together from a format is
not recognized. A field that cuts its text is reported too ("cut off").

What a player still sees in English: in Spanish and Italian, the names of the
expansions' campaigns and of their lands, the Aurora Borealis, the last
button of a campaign, and of the program's messages the endings, the random
map's description and, in Spanish, "Golems" and "Elementals"; the choice
of campaigns has its English buttons, as the first game had no such
window; in German, the random map's description, the creatures' abilities and
one line of the quest log; in Czech, two endings and the random map's
description; in Traditional Chinese, the messages
that only its program has, among them "press F to cast", the acid breath and
two endings of a game; in Polish and French, "press F to cast", "always
lucky", "Golems" and "Elementals" in the kingdom overview; in Polish, two
endings and the random map's description too; in Russian, the messages of a
failed start and of a crash; in every language but Simplified Chinese,
"underground" in a quest.

## Code pages and fonts

Each release's text and fonts use its Windows code page: Cyrillic in 1251,
Polish and Czech in 1250, the languages of Western Europe in 1252. The game
draws bytes as glyph numbers of the selected fonts, as each release does. A
pack's text is never converted; a map's own text is, from
[its code page](map-texts.md#the-code-page-of-a-map).

**Which font.** The windows were made for Complete's fonts, so a language keeps
each of them that draws all of its letters, and a pack brings a font only
where letters are missing. That is decided for each font, by the letters the
pack's text has:

| Font of the game | French, German, Spanish, Italian | Czech, Polish, Russian |
| --- | --- | --- |
| `bigfont.fnt` | the Spanish releases' | the release's |
| `credits.fnt` | Complete's | the release's; Complete's in Czech |
| all others | Complete's | the release's |

Complete's own `bigfont.fnt` is damaged: in every English release the glyphs
from 0xDF to 0xFF, the small letters with accents, are pieces of other data.
Of several fonts that have the letters, the tool takes the one closest to
Complete's in height, baseline, width and weight. That is the one of the
Spanish releases, with the same serif letters; it has every letter of code page
1252, so French, German and Italian titles use it too (`fonts` in
[releases.py](../tools/releases.py)). The Italian releases and the German
Chronicles have a face of small capitals in its place, and the French and German
releases of the Shadow of Death the serif letters at 15 pixels instead of 25.

**A text that does not fit.** The French and German texts were made to fit
those smaller fonts, and labels of all releases are longer than the English
ones. Where a field cannot hold a text, wrapped between its words, in the
game's font, `font::drawFitted` looks for a way to show all of it. A face is a
font with the release's own lower one of that name (`medfont.fnt` and
`medfont2.fnt`; the Spanish and Italian releases of the first game have none for
`smalfont.fnt`, and take the German one):

```
in each face, from the text's own to the smallest:
    1. each size as it is              Niveau de     French: medfont2.fnt
                                       Difficulté
    2. without the blank lines before the text, which only move it down
    3. the lines closer, to 5/6 of the font's height, and then the spaces
       one pixel narrower too          Nivel de      Spanish: medfont2.fnt,
                                       Dificultad    14 rows apart, not 16
in all of them again:
    4. the lines closer still, to 3/4
in the smallest:
    5. words that are wider than the field divided, with a hyphen
                                       Donner-       German: tiny.fnt
                                       vogel
```

The next face of `bigfont.fnt`, whose texts are titles, is `medfont.fnt`, then
come `smalfont.fnt` and `tiny.fnt`; `pack.ini` names each step
(`smaller.medfont.fnt=medfont2.fnt`). In a double-byte language each font
takes the characters of the next lower size, and a line can end at any
character, so nothing is divided.

A word is divided behind its own hyphen, or else between syllables as far as
the letters tell them (`codepage::mayDivide`), and no letter is lost. The
original cuts such a word at the field's edge and leaves out a letter. This is a
choice of the typesetting and not a text of a release. It is needed for the
names of creatures in the popup of a starting town, 52 pixels wide, in six
languages (29 names in German, 14 in Russian, one or two in Spanish, French,
Czech and Polish). English is drawn as the original draws it.

The wide buttons of the scenario pages have an arrow on their left. Where a
label would reach it, all of these buttons of the page are shown in the
release's own lower size of the font, as the release shows them
(`TArrowButtons`). That is so in German, for "Verfügbare Szenarien anzeigen".
The Polish "Wyświetl listę zapisanych gier", for the saved games of several
players, begins on the arrow in the Polish release too, whose font the pack
uses, and stays so.

The validator measures the labels whose fields the sources give, the names
that the game puts into such a field (`NAMES_IN_FIELDS` in
[validate_pack.py](../tools/validate_pack.py): buildings, skills, spells,
creatures, heroes and towns) and labels made with a format, with the widest
names in it (`FORMATS_IN_FIELDS`). It goes the same way as the game, lists how
each label is shown, and fails on one that stays cut. None does. The game
reports any other text that it cuts, which ends an unattended run.

- Saved games, maps and campaigns store names as bytes. A game saved in
  Russian loads in any language and shows its texts in the selected one. A name
  that is neither the game's nor the map's shows as the selected fonts' glyphs
  for those bytes, as it would in the English release.
- File names are bytes too. The Russian default save name is
  `НОВАЯ ИГРА.gm1` in 1251, and the port writes those bytes as the file's
  name on the host. In the browser, whose file names are Unicode, each byte
  above 127 is the character of that number ([FileName.h](../src/Platform/FileName.h)).
  Case matching covers ASCII only.
- Text entry turns a key's scan code into a character in
  `inputManager::AsciiConvert`, through the table `MakeScanCodeTable`
  fills, a step to lower case without Shift and a switch of Shift cases.
  Each release compiled its own table and switch, and the tool reads both
  from its program (`scancodes=`, `shift=`); `language::TypedKey` then
  converts as that release does. On the port the character the player's
  own layout types comes first, where the language can write it, and
  these tables are the fallback ([porting](porting.md#the-window)). The original
  reads scan codes only, and the layout plays no part there.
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
| `tiny.fnt` | 11 | 11 pixels, no shadow | 11 pixels, no shadow |
| `smalfont.fnt` | 16 | 12 | 11 |
| `MedFont.fnt` | 20 | 16 | 16 |
| `bigfont.fnt` | 25 | 20 | 22 |
| `Calli10R.fnt` (world view), `Verd10B.fnt` | 17, 18 | 16 | 16 |
| `HiScore.fnt`, `Credits.fnt` | 25, 31 | 20 | 22 |

The last four have no Chinese glyphs in the releases. Of them only the
world view's 14 labels ever show the release's text, and the 16 pixels fit.

**Two releases for Simplified Chinese.** The Shadow of Death of 2000 looks
unlike the Traditional one of 2001: glyph files of the Chinese DOS (`HZK12`,
`hzk16`, `HZK24H`), without shadows and too high for the title bars, and its own
buttons. The Simplified Chronicles of 2001 come from the makers of the
Traditional release and have its look, fonts of the same kind included, and
a fuller text. So they come first, and the disc of 2000 gives what they lack: 506 texts
and messages, among them the expansions' campaigns. The fonts have
the characters of GB 2312; the text of 2001 has a few beyond it (殭纋榖菈坲鏣),
which its own program drew wrongly, and there the pack has the text of 2000.
No line mixes two fonts. These windows keep the pictures of 2000, as the
Chronicles do not have them: the new and load game menus and the choice of
campaigns, the campaign's map, the custom campaign, the scenario list with
the random map's options, the start of a network game, the random map's
objects in the advanced options and the loading screen.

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
- the Simplified program of 2000 draws the medium font with 12 pixels and its
  dialogs at least 612 pixels wide; the port does as in 2001.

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
(the text layer), `language_tools` and `map_texts` (the tools on small cases;
`map_texts` also reads every map of the installed game) and
`language_packs` (nothing forgotten in the packs of `HOMM3_LANGUAGES`).

`ctest --preset linux -R language_maps` runs [maps.py](../tests/posix/maps.py): it
plays a map of the installed game in each language of `HOMM3_LANGUAGES`, and
its screens must be those of a map that has the translation as its own text.
It does the same with translations in the map and beside it, in a campaign, with
a changed original, after a switch in the running game, after loading a
game saved in English, and in English with a map in each code page. The game's
own texts of a game that was begun in English (heroes, towns, players, the
rumour, each kind of quest, a random map, the high scores) must show as in one
begun in the language, and a typed name must stay.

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
