# Text resources and spreadsheets

[Format index](README.md) | [Gameplay columns](tables.md) | [Generator inputs](generator.md) | [Editor text exchange](editor-text.md)

The extension `.txt` covers several readers. Start at the call site.
`ResourceManager::GetText` produces one string per row.
`GetSpreadsheet` produces an array of cells per row. The
[constructors](../../src/ResourceManager/textresource.cpp) split the
bytes in place. The object table and random generator also have
[their own parsers](generator.md).

## Line and cell boundaries

```text
   TAB = 09     LF = 0A     CR = 0D

   File      A  TAB  TAB  B  TAB  CR LF   C  CR LF
   hex      41   09   09 42   09  0D 0A  43  0D 0A

   GetText                         GetSpreadsheet
   row 0   A<TAB><TAB>B            row 0    "A"   ""   "B"   ""
   row 1   C                       row 1    "C"
                                            col 0   1    2     3
```

Both count CR bytes, read up to CR and advance past the following
byte, assuming CR LF. End the last row with CR LF too. An LF inside
a row survives as part of the text. A file with only LF separators
has no counted rows.

A text row drops trailing tabs. A spreadsheet row has one more cell
than it has tabs. Its width may differ from that of the previous row.
Even an empty row has one empty cell. Row and column indices in these
notes start at zero.

## Quotes

The opening quote signals a wrapper. The reader skips the first byte
and drops the last byte of that field, assuming it was the closing
quote. For text this happens after locating the end before trailing
tabs. Both paths collapse a run of consecutive quote marks to one.

```text
   text row bytes                       result
   "A""B" TAB CR LF                     A"B
   A""""B CR LF                         A"B
   "A LF B" CR LF                       A, embedded LF, B

   sheet row bytes                      cells
   "A""B" TAB C TAB CR LF               A"B   | C | empty
   A TAB TAB B CR LF                    A     |   | B
```

Spaces between tokens in the diagram separate labels. A literal tab
still splits a spreadsheet cell within quotes. This is important when
exporting from a spreadsheet program that uses CSV-style escaping.
Keep the original byte encoding and any required heading rows.
The diagrams here use ASCII. The game strings can contain local
code-page bytes.

## Choosing a reader

[The game's main text loader](../../src/Game/text.cpp) binds many
entries by position. Inserting a new row before a string can change the
meaning of every subsequent index. The tables below list the names
used at the game and editor call sites, grouped by the reader. Case
varies between callers.

### One string per row

| Files | Meaning and code |
| --- | --- |
| `GENRLTXT.TXT`, `ARRAYTXT.TXT` | [General strings and named runs](../../src/Game/text.cpp). ARRAYTXT uses heading rows between groups such as luck and morale. |
| `TERRNAME.TXT`, `OBJNAMES.TXT`, `RESTYPES.TXT`, `MINENAME.TXT`, `PLCOLORS.TXT` | Terrain, object, resource, mine and player names. The [object table](../../src/Game/objnames.cpp) supplies the class index. |
| `PRISKILL.TXT`, `SKILLLEV.TXT`, `HEROBIOS.TXT`, `TENTCOLR.TXT` | Primary skills, mastery levels, hero biographies and key colors. |
| `CASTINFO.TXT`, `TVRNINFO.TXT`, `HALLINFO.TXT`, `TCOMMAND.TXT`, `OVERVIEW.TXT`, `HEROSCRN.TXT` | [Town and hero window text](../../src/Game/text.cpp). |
| `MINEEVNT.TXT`, `CAMPBTTN.TXT`, `CREDITS.TXT` | Mine messages, campaign buttons and credits. |
| `ADVEVENT.TXT`, `ARTEVENT.TXT`, `RANDSIGN.TXT` | [Adventure visits, artifact stories and random signs](../../src/Game/events.cpp). |
| `RANDTVRN.TXT`, `XTRAINFO.TXT` | [Tavern rumors](../../src/Game/game.cpp) and [adventure information](../../src/Game/advmgr.cpp). |
| `CRGEN1.TXT`, `CRGEN4.TXT` | [Dwelling names](../../src/Editor/Generator.cpp) for the single and multiple creature lists. |
| `CAMPTEXT.TXT`, `CMPMOVIE.TXT`, `CMPMUSIC.TXT` | [Region text](../../src/Game/campaignmap.cpp), [movie choices](../../src/Game/campaignmovie.cpp) and [music choices](../../src/Game/campaignmusic.cpp). |
| `VCDESC.TXT`, `LCDESC.TXT`, `TURNDUR.TXT` | [Scenario victory, loss and turn-duration labels](../../src/Game/singleselectionwindow.cpp). |
| `JKTEXT.TXT` | [Window text](../../src/Game/window.cpp). |
| `EDITOR.TXT`, `CMPEDITR.TXT` | [Map](../../src/Editor/MapEditorText.cpp) and [campaign](../../src/CampaignEditor/CampaignEditorText.cpp) editor captions, menu and dialog strings. |
| `CRGENERC.TXT`, `TOWNTYPE.TXT` | [Generic creatures and town types](../../src/Editor/TownTypeTraits.cpp). |
| `GARRISON.TXT`, `MONOLITH.TXT` | [Editor object names](../../src/Editor/ObjectSpecializations.cpp). |

### Cells in rows

The [gameplay tables](tables.md) cover creatures, spells, heroes,
artifacts, movement, banks, walls and building costs. These other
sheets mostly provide labels or paired descriptions.

| Sheet | Row and column convention |
| --- | --- |
| `REGIONS.TXT` | Column 0 starting at row 1. |
| `CAMPHIGH.TXT` | Columns 1..4 give player, land, days and score. Standard defaults start at row 1, campaign defaults at 13. Compare [HiScore.dat](settings.md#hiscoredat), which stores score before days. |
| `BLDGNEUT.TXT` | Neutral names in column 0, descriptions in 1. The game reads 19 name slots and 28 description slots. |
| `BLDGSPEC.TXT`, `DWELLING.TXT` | Columns 0 and 1 give name and description. Faction groups advance by 11 and 14 rows respectively. |
| `TOWNNAME.TXT` | Town names in column 0, 16 rows per faction. |
| `CAMPDIAG.TXT` | Column 1 supplies the first 24 dialog strings. |
| `HELP.TXT` | Column 0 is rollover help, 1 is right-click help. Each section has heading rows. See [InitializeHelpText](../../src/Game/text.cpp). |
| `EDITRCMD.TXT`, `CMPEDCMD.TXT` | Status prompt and tooltip. The [map](../../src/Editor/MainFrame.cpp) and [campaign](../../src/CampaignEditor/MainFrame.cpp) command tables map IDs to rows. |

### Seer's hut and guard text

[SEERHUT.TXT](../../src/Game/seerhuttext.cpp) puts the variants side
by side. A [quest tag](objects.md#seers-huts-and-quest-guards) q from
1 through 9 selects five consecutive rows.

```text
   columns                     1  2  3       4  5  6
   speaker                     hut           guard
   row   1                     empty location
       5*q-3                   proposal
       5*q-2                   in progress
       5*q-1                   completion
       5*q                     description
       5*q+1                   quest log
         47                    deadline

   row 50 onward, column 0     names
```

For example, quest 5 (bring artifacts) uses rows 22 through 26.
The saved quest remembers which wording it used.

### Other text readers

`OBJECTS.TXT`, `OBJTMPLT.TXT` and `HEROES.TXT` describe object
templates. `RAND_TRN.TXT` and `RMG.TXT` drive random placement and
zone generation. See [object and generator inputs](generator.md).
The editors also produce [translation files](editor-text.md) in a
fixed traversal order, separate from the installed tables.
