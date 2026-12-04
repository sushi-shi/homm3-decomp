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

| Union | Members | Resolution |
| --- | --- | --- |
| `advmgr.cpp:2368` (anonymous) | `m_pointer`, `m_value` | pending |
| `hero.cpp:4279` (anonymous) | `m_pointer`, `m_value` | pending |
| `hero.cpp:4448` (anonymous) | `m_pointer`, `m_value` | pending |
| `mapcell.cpp:1002` `LegacyUpgradeExtraInfo` | `m_value` and seven per-object views | pending |
| `swapmgr.cpp:2209` (anonymous) | `m_pointer`, `m_payload` | pending |
| `armygrp.h:693` (anonymous) | `m_school`, `m_schoolBits` | pending |
| `armygrp.h:920` (anonymous) | `m_armies`, `armies` | pending |
| `bitmap16.h:13` `Bitmap16MapPointer` | `m_pixels`, `m_pixelPairs`, `m_bytes` | pending |
| `bitmap16.h:20` `Bitmap16ConstMapPointer` | `m_pixels`, `m_pixelPairs`, `m_bytes` | pending |
| `editor/GameMapHeader.h:47` (anonymous) | nine victory-condition records | pending |
| `editor/GameMapHeader.h:86` (anonymous) | three loss-condition records | pending |
| `editor/MapDoc.h:122` (anonymous) | `m_pUpdateParams`, `m_pObjectRemovedParams`, `m_revision` | pending |
| `herospec.h:100` (anonymous) | `m_subject`, `m_skill`, `m_creature` | pending |
| `herotraits.h:55` (anonymous) | `attributes` and a struct view | pending |
| `mapcell.h:509` (anonymous) | `m_value` and 25 per-object extra-info records | pending |
| `mapcell.h:906` (anonymous) | two struct views and `cellFlags` | pending |
| `mapcell.h:957` (anonymous) | `m_offsets` and a struct view | pending |
| `mapcell.h:976` (anonymous) | `type`, `m_typeValue` | pending |
| `message_record.h:23` (anonymous) | `extra`, `m_extraText` | pending |
| `multiplayerwindow.h:26` `TIPv4SocketAddress` | `m_internet`, `m_generic` | pending |
| `palette.h:78` (anonymous) | `Palette`, `m_colors` | pending |
| `seerhut.h:83` (anonymous) | `m_payload` and seven reward views | pending |
