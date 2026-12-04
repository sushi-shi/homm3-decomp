# Placeholder and padding members

Members whose name records only a position or a placeholder role:
`m_unknownNN`, `m_unkNN`, `m_fieldNN`, `m_padding*`/`m_pad*`, `m_unused`
and `reserved*`. Each is named from its readers when the uses show the role,
or recorded as unused with the evidence (no reader in the game, either
editor, the Dreamcast or the Mac build), or as a file format's reserved
bytes.

Measured by `homm3 debt` (row `members`): class-scope declarations of those
names, and function-scope `reserved` buffers (a file format's reserved bytes
read into a local). `homm3 debt --sites members` lists them with their kind.
Owner: lane D.

Counted 2026-12-04:

| Kind | Sites | Notes |
| --- | ---: | --- |
| pad | 98 | explicit `char m_paddingBefore...[N]` alignment members |
| reserved local | 51 | reserved bytes of the editor's map records and the RMG writer, read or written as a block |
| unused | 17 | twelve `m_unused` bit-field remainders in `mapcell.h`; editor and game ints |
| field | 11 | `m_field1c`, `m_field60`, ... and the `field1`/`field2` edit members |
| unknown | 5 | `m_unknown05`, `m_unknown14`, `m_unknown28`, `m_unknown30`, `_m_unknown440` |
| reserved | 3 | `lodfile.h` `reserved[80]`, `victor.h` `m_reserved` (twice) |

An explicit padding member is reconstruction debt when VC6's natural
alignment gives the following member the same offset: removing it changes no
layout. It stays where the class is packed, where a constructor or a save
routine writes the span, or where a native layout (Dreamcast CodeView) shows
a member there. A file format's reserved bytes keep a `reserved` name; they
get kept rows in `config/reviews/debt.tsv`.

## Dispositions (2026-12-04)

Kept, with rows in `config/reviews/debt.tsv`: the 51 reserved locals (each
editor record's `aReserved[kNum...Reserved]` and the RMG writer's
`reserved` buffers, read or written as one block), `LODHeader::reserved[80]`
(Dreamcast `LODHeader::reserved`) and the PCX header's `m_reserved` byte.

Renamed: `CSwapMgrNetMsgHandler::m_field0c` is `m_exitRequested` (set when
the trade request completes or the other owner drops; the swap loop leaves
on it; swapmgr 24/24 exact). Kept: `multiplayerwindow.cpp`'s `field1` and
`field2`, the generic two-input dialog's edits beside `header1`/`header2`
and `FIELD1_ID`/`FIELD2_ID`.

Open, with what the source says about readers:

| Member | Readers in the tree | Note |
| --- | --- | --- |
| `SBolt::m_field1c` (cmbtmgr.h) | none | inside the 0x78-byte bolt record AddBolt and ResetBoltAngle fill |
| `THallWindow::m_field60` (townmgr.h), `TSwapWindow::m_field60` (swapmgr.h) | none | allocation-extent proof only |
| `TTradingPost::m_field80` (tradpost.h) | none | object-size proof only |
| `m_field68` (townmgr.h, campaignbrief.h) | `townmgr.cpp:4188` | one reader: name it from that use |
| `hero.h` `m_field64` | `hero.cpp:3820` | one reader |
| `hiscore.h` `field1` | the high-score dialog's edit | name by the edit it holds |
| `rmg.h` `m_unknown30`, `m_unknown05`, `m_unknown28`; `rmg_terrain.h` `m_unknown14` | none | bit-field and word remainders of RMG records |
| `HeroPropsGeneralPage.h` `_m_unknown440[4]`, `_m_unused` | none | editor dialog layout |
| `mapcell.h` twelve `m_unused : N` | none | bit-field remainders; an unnamed bit-field says the same |
| 98 `m_padding*` members | none | explicit alignment; removable where VC6's natural alignment gives the next member the same offset |

Every rename or removal here is a header edit: `cmbtmgr.h`, `hero.h`,
`mapcell.h` and `rmg.h` reach dozens of units in all three images, and
header token changes have moved exact functions elsewhere (see
[SDK constants](sdk-constants.md)), so each needs its includers built in
every image.
