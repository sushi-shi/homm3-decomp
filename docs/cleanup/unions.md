# Unions

A union is correct source when the original stored alternative record
variants in one place (a map cell's per-object extra data, a message's
integer or text payload, a socket address family). It is reconstruction debt
when it only gives the same bytes a second type so that a reader or writer
compiles: an alternate view of a field whose one real type serves every
use.

Measured by `homm3 debt` (row `unions`: union definitions, named or
anonymous); `homm3 debt --sites unions` lists them. Owner: lane D.

## Member-resolution census

For each union: which members are read and written, by whom, and whether
the members are real variants (the code dispatches on a discriminator, or
different objects store different members) or views of one value. A view
union is resolved by giving the storage its one type and removing the other
members, with every function's MAX unchanged; a variant union is kept and
gets a kept row in `config/reviews/debt.tsv` with the reason.

Most of the tree's unions are not record variants: they give one field a
second type so that a reader or writer needs no cast, because the board
bans casts into enum types and ratchets `reinterpret_cast`. Such a union is
cast debt moved into a declaration. Its resolution is the cast the original
wrote, at the uses (a `reinterpret_cast` or enum cast, which needs the
owning lane's verdict and, for a ratcheted kind, a reviewed floor change),
or the one real type when every use agrees.

### Resolved (2026-12-04)

| Union | Was | Resolution | Build |
| --- | --- | --- | --- |
| `advmgr.cpp` `DrawRolloverText` | local `{char* m_pointer; int m_value;}` | `reinterpret_cast<int>(text)` | advmgr: no MAX change |
| `hero.cpp` portrait locator (two functions) | local `{const char*; int}` | `reinterpret_cast<int>(portrait name)` | hero: no MAX change |
| `swapmgr.cpp` rollover text | local `{char*; int m_payload}` | `reinterpret_cast<int>(gText)` | swapmgr: no MAX change |
| `GetIPAddress` | `TIPv4SocketAddress` | Use the SDK’s `sockaddr_in` and pass its address to `bind` as `const sockaddr*`. | multiplayerwindow |
| `TPalette16` | `Palette[256]` and `m_colors` | The single 256-word array supplies the player colors. RemapGraphics and SaturateGraphics call MSL memcpy at Mac 0x152598 and 0x1528cc. | palette, border, advmgr, resourcemanager |
| `NewmapCell::TObjectCell` | unused raw offset byte | Dreamcast record 0x63fd contains only the two signed coordinate nibbles at +2 and Height at +3. | mapcell, viewwrld, advmgr |
| `NewmapCell::type` | raw integer alias | Record 0x6174 gives the field the type TAdventureObjectType. Only the serialized map value needs conversion. | mapcell, events, advspells, kb |
||||||| parent of 3039842c0 (Restore the native bitmap row pointers and byte-pitch arithmetic)
| `Bitmap16MapPointer` and `Bitmap16ConstMapPointer` | 16-bit pixel, 32-bit pixel-pair and byte pointer views | Use the native pixel pointers. Convert to bytes for pitch arithmetic and to 32-bit pixel pairs in the screen fades. | Game bitmap16 and winmgr, both editors' bitmap16: identical VC6 code and relocation tables before and after. |
| `THeroTraits` | word alias over three availability flags | Complete’s RMG and editor read individual booleans. The table’s 163 initializers reproduce all eight retail bytes at +0x38..+0x3f in each row. | herodefs and rmg, editor herodefs, Hero and GameMap |
| `TSeerReward` | byte and word arrays over the reward payload | Each reward switch arm now names the selected quantity. There are no raw-array consumers. | seerhut 136/136 exact |

Each passed a text or image-name pointer through `BroadcastMessage`'s
`int extra` (a Dreamcast-proven `int` parameter); Dreamcast's
`DrawRolloverText` records no local at all. The tree's eight other such
broadcasts already wrote `reinterpret_cast<int>`. The board's
`reinterpret_cast` floor rises 24 -> 28 in a separate reviewed commit.

### Census of the remaining unions

| Union | Members | Kind | Disposition |
| --- | --- | --- | --- |
| `editor/GameMapHeader.h:47` | nine victory-condition records | variant: the map's victory type selects one | keep |
| `editor/GameMapHeader.h:86` | three loss-condition records | variant: the loss type selects one | keep |
| `editor/MapDoc.h:122` | update params, object-removed params, revision | variant: the hint's `m_type` selects one | keep |
| `mapcell.h:509` | `m_value` and 25 per-object extra-info bit-field records | variant: the cell's object type selects one; `m_value` is the saved word | keep |
| `mapcell.cpp:1002` `LegacyUpgradeExtraInfo` | `m_value` and seven legacy records | variant, the old map format's | keep |
| `herospec.h:100` | `m_subject`, `m_skill`, `m_creature` | variant by `m_type`, plus the raw `m_subject` the initializer table writes | keep the variant; `m_subject` is an int view of the table's initializers |
| `TSeerReward::m_value` | reward-specific scalars and records | The reward tag selects the interpretation. The save and load routines transfer the complete twelve-byte reward directly. | keep |
| `NewmapCell::cellFlags` | packed word and thirteen named bits | Dreamcast records 0x6174 and 0x63b1 place both views at +0x0c. Retail reads the whole word and individual bits. | keep |
| `armygrp.h:693` | `TSpellSchool m_school`, `unsigned int m_schoolBits` | cast view: the loader ORs bits into the enum | enum cast (lane C2) |
| `armygrp.h:920` | `int m_armies[7]`, `TCreatureType armies[7]` | cast view: int-typed slot writes, enum-typed reads | enum cast or retyped writers (lane C2); `armygrp.h` reaches most units |
| `message_record.h:23` | `int extra`, `const char* m_extraText` | cast view: text messages carry a pointer in `extra` | `reinterpret_cast` at the 131 `m_extraText` uses, or keep |

The header unions reach dozens of units in every image; a change to one
of those headers moves exact functions elsewhere (see
[SDK constants](sdk-constants.md): any edit of `dxplay.h` dipped four), so
each needs a full includer build in every image. The cast views wait for
the cast verdicts of their families ([casts](casts.md)).
