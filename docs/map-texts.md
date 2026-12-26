# The texts of maps

[Languages](localization.md) | [Scenario maps](formats/maps.md) | [Campaigns](formats/campaigns.md)

A map shows its texts in the language the player selected: its name and
description, messages, signs, rumours, quests, the names of its heroes and
towns, and a campaign's texts between the scenarios. One map file can carry
any number of languages, and the maps of the game have theirs in the
[language packs](localization.md#language-packs).

[What the game does](#in-the-game) / [For authors](#translate-a-map) /
[Codes](#codes) / [File formats](#a-catalog) / [Code pages](#the-code-page-of-a-map) /
[The game's own maps](#the-games-own-maps) / [Limits](#what-keeps-its-language)

## In the game

The bytes of a map never change. The loaded map, a saved game and the messages
of a network game hold the author's texts, so a save works in any language and
in the original game, and players of one network game can each read another
language. [MapText](../include/Game/maptext.h) looks a translation up at the
moment a text is shown, which makes a switch of the language in a running or a
loaded game change the map's texts too.

```text
   the text of the map
        |  its mark (a hash of its bytes) and its kind (sign, message, ...)
        v
                                 selected language   English
   the map's own section                 1.             4.
   NAME.lang beside the map              2.             5.      the first that
   the language pack                     3.             6.      has the text
                                                                is shown
   the map's own text, with its letters          7.
```

- Each text is chosen by itself. A Russian map with French and English texts
  shows a German player its English ones, and the Russian original of a text
  that has no English. A player whose language is the map's own reads the
  original. For a map that brings translations and is in another language than
  the player's, the log has one line: `Island.h3m: the map is in ru and has en,
  fr; of its 7 translated texts, 0 are shown in de, 6 in en and 1 in ru`.
- A translation belongs to one original. If the author changes a text, its old
  translation is not used, and the log names it.
- One English text can have two translations in one map ("Empty" of a chest and
  of a barrel). Then the kind of the text decides, the scenario of a campaign,
  and last the nearest place on the map.
- A new game, and the lists of scenarios, campaigns and saved games, show and
  sort the translated names. A network game sorts by the original names, as the
  players refer to a scenario by its number in the list.
- Names of heroes and towns are translated where they are shown; the rules
  compare the original ones.
- The game reports a map's text that it drew in the map's language although it
  has a translation or an English text, a translation whose original is gone, a
  damaged section, and a letter that no installed font has. An unattended run
  ends with an error then. If most of a pack's translations for a file are of
  other originals, it is another map with the same name: that is one line in
  the log and no error.

## Translate a map

[map_texts.py](../tools/map_texts.py) needs Python 3 and nothing else.

```sh
python3 tools/map_texts.py extract Island.h3m --to fr   # writes Island.fr.po
# translate Island.fr.po in Poedit or another editor of .po files
python3 tools/map_texts.py check  Island.h3m Island.fr.po --data ~/.local/share/homm3/languages/fr
python3 tools/map_texts.py insert Island.h3m Island.fr.po Island.de.po
python3 tools/map_texts.py show   Island.h3m
```

- `insert` puts the translations into the map. With `--beside` it writes them to
  `Island.lang`, which the game reads next to the map. That is the better form
  while the map is still being drawn: **the map editor drops the section when it
  saves**, as it knows nothing of it.
- `merge` takes the texts of a localized copy of the same map, where all but
  the text is the same: `merge Island.h3m Ostrov.h3m --to ru`.
- `check` finds braces that are not in pairs (`{` and `}` color a text), `%`
  sequences that differ, names of heroes over 12 letters, texts over the
  game's limits, and with `--data` letters that the language's fonts have not.
  `insert` does the same first.
- `extract` again after a change of the map: a translation stays while its
  original does; the others are listed.
- `--language ru` tells the language of the map's own texts, if it is not
  English. A map with a section never needs a guess of its
  [code page](#the-code-page-of-a-map).

## Codes

Each text has a code from its place, so that it stays the same when something
else in the map changes ([map_text.py](../tools/map_text.py)):

| Code | Text |
| --- | --- |
| `map.name`, `map.description` | the scenario |
| `player.1.start.name`, `player.1.hero.<id>.name` | a player's starting hero in the scenario's options, and the others |
| `hero.<id>.name`, `.biography` | a hero that the map changes for all |
| `rumour.<n>`, `event.<n>.message` | in the order of the file, from 1 |
| `object.<x>.<y>.<z>.sign.text`, `.bottle.text` | |
| `object.<x>.<y>.<z>.<kind>.message` | `artifact`, `box`, `event`, `monster`, `resource`, `scroll` |
| `object.<x>.<y>.<z>.hero.name`, `.biography` | also `prison` |
| `object.<x>.<y>.<z>.seer.proposal`, `.progress`, `.completion` | also `guard` |
| `town.<x>.<y>.<z>.name`, `town.<x>.<y>.<z>.event.<n>.message` | |
| `campaign.name`, `campaign.description` | |
| `scenario.<n>.region`, `.prologue`, `.epilogue` | a campaign's scenario |
| `scenario.<n>.map.name`, `scenario.<n>.object...` | the scenario's own map |

`event.<n>.name`, `rumour.<n>.name` and the names of a town's events are for the
editor only; no player sees them and no translator gets them.

The reader has one way to read a string, and it wants a code. What follows the
last event must be the end of the map, so a field that nobody thought of makes
the map unreadable instead of going unnoticed. The tests read every map and
campaign of the installed game that way.

## A catalog

`Island.lang`, a pack's `maps/arrogance.h3m.lang` and the section in a map are
the same UTF-8 text ([map_catalog.py](../tools/map_catalog.py) writes it,
[maptext.cpp](../src/Game/maptext.cpp) reads it). Fields are separated by a tab;
`\n`, `\t`, `\r` and `\\` stand for themselves in a text, and a line that starts
with `#` is a comment.

```text
HOMM3 MAP TEXTS 1
map        en   1252                                the map's own language, its code page
language   fr
map.name                  ae36c856d1f487d8   L'Archipel des Pirates
object.5.22.0.sign.text   c03fcdadc9152590   Au nord s'étend la belle ville d'Elysium.
language   de
...
code                      mark of the original: 64-bit FNV-1a of its bytes
```

In a scenario the section follows the map's data in the same gzip stream. A
campaign is a chain of gzip streams, and the section is one more at its end,
because the sizes in the campaign's header count from its start:

```text
   Island.h3m   | gzip: map data | 124 zero bytes | catalog | footer |

   Isles.h3c    | gzip: header | gzip: map A | gzip: map B | gzip: catalog, footer |

   footer, 20 bytes at the end of the last stream:
      catalog size:u32   CRC-32 of the catalog:u32   version:u32 = 1   "H3MTEXTS"
```

The lists of maps would take long if every map were unpacked to its end to look
for a section. A gzip file from the map editor, which drops sections, starts
with `1f 8b 08 00 00 00 00 00 00 0b`. The game reads only the header of such a
map for its name and description, if both are in ASCII and neither `NAME.lang`
nor the language pack has texts for it. `insert` therefore starts a map with a
section with `ff` in place of `0b`, and every other start means that the map is
read whole. A map that an earlier `insert` wrote shows its own name in the lists
until it is chosen; insert the texts once more to mend that.

The original programs read a map to its last event and a campaign by its sizes,
and never look further. Tried on a map and a campaign with nine languages:

| Program of Complete 4.0 | |
| --- | --- |
| `HEROES3.EXE` | starts the map, shows its messages, a sign and an event, ends turns, saves, and loads the save after a restart; lists and starts the campaign. The port loads that save and shows its texts in the player's language |
| `h3maped.exe` | opens the map; the file it saves has no section |
| `h3ccmped.exe` | opens the campaign |

## The code page of a map

A map says nowhere in which code page its author wrote. The game takes, in this
order:

1. the page that the map's section or `NAME.lang` names;
2. the page the player chose. Under the title of a scenario whose text
   has letters outside ASCII, a button shows the page with some of its letters
   (`1251  Абв`); each press shows the next one. The choice is kept for the
   file's name, in the settings under `MapCodePages`;
3. the page that the letters point to ([codepage.cpp](../src/ResourceManager/codepage.cpp)):
   the character pairs of a Chinese page, runs of Cyrillic letters, the
   letters that only Polish or only Czech has, or those of Western Europe;
4. otherwise the page of the selected language, and the button has a question
   mark: `1252  Äéñ ?`.

The log says which page a map got and why, for 3 and 4: `code page 1251: 537 of
546 letters stand beside another`. On 1,114 maps of eight releases no page was
wrong; 31 with one or two such letters were left open.

A letter that the selected language's fonts lack is drawn with those of an
installed language that has it. `letters=` of each pack lists what its fonts
draw, as Polish and Czech share a code page but not a set of letters. In the
game's strings such a letter is a byte 0x11 to 0x15 for the page and then
its one or two bytes ([charset.h](../include/ResourceManager/charset.h)).

## The game's own maps

`locales/maps/<language>/<file>.po` has the official translations of the maps
and campaigns of Complete, and the build of a pack puts them into its `maps`
folder. [release_maps.py](../tools/release_maps.py) makes them from the
releases that the player or this project has. The original is
the game's, so a PO file has its mark in place of it. Without
`locales/maps` everything works the same and the maps stay in English.

A text is taken only where the release's map is proved to be the same map:
everything in it but the texts is equal, or the part that holds the text is.
What differs is in the PO file without a translation and with the reason.
`missing.tsv` lists the maps that a release does not have, and why.

| Language | Maps and campaigns | Translated | The same as English | No translation | In maps the release lacks |
| --- | --- | --- | --- | --- | --- |
| Czech | 175 of 181 | 4,590 | 591 | 75 | 105 in 6 |
| German | 119 of 181 | 2,661 | 371 | 1 | 2,328 in 62 |
| Spanish | 56 of 181 | 1,189 | 95 | 4 | 4,073 in 125 |
| French | 181 of 181 | 4,748 | 608 | 5 | none |
| Italian | 56 of 181 | 1,219 | 65 | 4 | 4,073 in 125 |
| Polish | 180 of 181 | 4,354 | 636 | 1 | 370 in 1 |
| Russian | 179 of 181 | 4,900 | 30 | 15 | 416 in 2 |
| Simplified Chinese | 181 of 181 | 5,283 | 76 | 2 | none |
| Traditional Chinese | 118 of 181 | 2,517 | 144 | 2 | 2,698 in 63 |

These are texts that a player can see, 5,361 in 181 files. "The same" are names,
mostly. The table of a pack, `coverage.tsv`, has each of them.

- German: the German Armageddon's Blade was sold with the English disc, so all
  its maps and campaigns were English.
- Spanish and Italian: only the first game was translated with its maps.
- Czech lacks six maps, Polish one, Russian one and a campaign (`neutral.h3c`), and
  Traditional Chinese those of Armageddon's Blade and one more.
- The releases translate one text differently from place to place, or leave it;
  about 70 texts have more than one translation in one map.

No other release and no fan translation was used.

## What keeps its language

- A name that a player typed is shown as typed. The texts that the game itself
  put into a saved game [follow the language](localization.md#the-games-own-texts-in-a-saved-game).
- The list of best scores holds the original name of a scenario; the name is
  shown in the selected language if a pack has a map with that name.
- In English without a Western European pack, small letters with accents in a
  title are drawn from the damaged glyphs of the game's
  [`bigfont.fnt`](localization.md#code-pages-and-fonts).
- The code page button has no text of its own to explain it on a right click, as
  no release has one.
