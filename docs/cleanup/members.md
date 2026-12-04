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

Dispositions are recorded here as they are worked.
