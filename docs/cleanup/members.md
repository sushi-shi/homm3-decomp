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

## Alignment members (lane D2, 2026-12-04)

Of the 98 `m_padding*`/`m_pad*` members, 89 sit where VC6's natural
alignment already places the next member (or rounds the record's size):
deleting each one leaves every record layout unchanged in a clang MS-ABI
`-fdump-record-layouts-complete` comparison (the other members' offsets and
every `sizeof`). They were removed, with the sentences of their comments
that only described the gap. Access labels left with an empty section were
removed. A pad with a positional initializer in a static table
(`creaturetype.cpp`, `herodefs.cpp`) takes the table edit with it.

A member declaration costs one VC6 declaration handle, so the removals move
the current score of a few functions whose own tokens are unchanged, through
the [period-64 handle effect](../vc6/handle-period.md). Their MAX holds;
they are listed in [link-layout.md](../reference/link-layout.md#count-sensitive-functions).
An earlier pass kept 21 pads to hold those scores; that steering was dropped.

Eight pads change the layout when deleted and are not alignment:

| Member | Disposition |
| --- | --- |
| `hero.h` `m_paddingBeforeObscuredType`, `m_paddingBeforeExtraInfo` | inside `#pragma pack(1)`: retail reads `type_point` unaligned at +0x07; kept |
| `combatcontrolsubwindow.h` `TCombatPlacementSubWindow::m_pad038[4]` | allocated (0x3c against the base's 0x38) and never read or written; kept |
| `herotraits.h` `m_pad3c[4]` | a retail-only dword before `m_name` (+0x40; Dreamcast +0x3c); no reader; kept |
| `singleselectionwindow.h` `m_pad358` | the pointer slot between `HeroPix[164]` and `randomTown`; no retail access located; kept |
| `smackmgr.h` `SVideoDescriptor::m_unknown[8]` | The last eight bytes in every 20-byte video descriptor are zero. Neither decoder reads them. Their original type and purpose remain unknown. |
| `strip.h` `m_pad00[0x1c]`, `m_pad30[0x34]` | untouched by the five retail `strip` bodies; the Dreamcast build has only a forward reference; kept |

Builds, against origin 0488df1d8 built from the same units: `homm3 build
--fast` over the 111 game units that reach the edited files; CUR moved in
`executive::CallManager`, `hero::GiveArtifact`, `initialize_game_data` (down)
and `game::TransmitSaveGame` (up), none of whose tokens changed. The h3maped
units with a comparable baseline (`GameMap`, `MapView`, `artifact`, the
editor dialogs that compiled in both builds) show the `GameMap` and
`artifact` rows of the count-sensitive table and several dialogs' CUR up; 60
h3maped units had no normalized baseline object in this worktree and were
compared only against the ledger (no MAX change on a changed function).
`homm3 --image h3ccmped build --fast` over its 24: no MAX change. The pad
bytes in the two static tables are zero either way.

## The remaining placeholders (lane D2, 2026-12-04)

None of them has a reader in the tree, and no native layout names them:
the Dreamcast build has no class record (or a smaller one) for each owner.
They are kept with rows in `config/reviews/debt.tsv`:

- **Never touched**, proven only by an allocation size or a record extent:
  `THallWindow::m_field60`, `TSwapWindow::m_field60`,
  `TTradingPost::m_field80`, `TCampaignBrief::m_field68`, `SBolt::m_field1c`,
  `t_campaign_type_window::m_unused`, the RMG remainders `m_unknown30`,
  `m_unknown05`, `m_unknown28`, `m_unknown14`, the hero page's
  `_m_unused`/`_m_unknown440`, and the TIFF default tag row's `m_reserved`.
- **Write-only**: `CNetPlayerHandler::m_unused` (set to -1 beside the seat
  positions), `TBlacksmithWindow::m_field68` (cleared by its
  constructor) and `THeroScreenWindow::m_field64` (stores `Widgets.back()`).
- **Bit-field remainders**: the twelve `mapcell.h` `m_unused : N` lanes of
  packed extra-info words. An unnamed bit-field would say the same; renaming
  or unnaming them is a token change in a header 98 units reach, left for a
  pass that builds them all.
- **Role names, not placeholders**: the editor's `_m_unusedSlots` (the
  hero's free artifact slots) and the high-score dialog's `field1` (its one
  text entry, paired with `header1` and `FIELD1_ID`).

Tail paddings (`m_tailPadding`, which the census now counts) and
`TWallTraits::m_paddingBeforeFilenames` are alignment too: the seven tails
in `cmbtmgr.h`, `creature_bank.h`, `rmg.h`, `singleselectionwindow.h`/`.cpp`,
`townmgr.h` and `rmg_terrain.cpp` and the wall pad were removed, and
`akWallTraits`' 162 rows lost their two positional zeros.

Every rename or removal here is a header edit: `cmbtmgr.h`, `hero.h`,
`mapcell.h` and `rmg.h` reach dozens of units in all three images, and
header token changes have moved exact functions elsewhere (see
[SDK constants](sdk-constants.md)), so each needs its includers built in
every image.
