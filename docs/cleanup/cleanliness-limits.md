# Limits of the cleanliness board

`homm3.cleanliness.board` counts patterns that often hide a mistake in the
reconstruction. A build fails when a count rises above its limit in
`config/cleanliness/baseline*.tsv`. The limits go down by themselves.
Raising one takes a review and `board --update`. This page records the
reviews.

## 2026-12-26

The game's code had changed for two weeks without the board, while the last
functions reached a full match. Eight counts of the game and three of the map
editor were above their limits. Every site was read.

Changed in the source, without changing the compiled code:

- Two C-style casts, in `netmsg.cpp` and `resourcemanager.cpp`.
- Four Mac keypad codes in `advmgr.cpp` now use `H3_NATIVE_KEY_CODE` with the
  name of the key, like the four diagonal keys beside them.

Six casts in `mapcell.h` and `mapcell.cpp` turn an enum bit field into its own
type. They look empty, but they stay: CodeWarrior reads such a field as a
plain number and refuses to compile without the cast. Five of them also keep
the constructor of `TCampaignBrief` exact and are a
[flagged lever](levers.md).

Admitted in `native_spellings.tsv`: three column checks of the spell table
that the Loki map editor has as text.

New limits:

| Count | Program | Before | Now | What the sites are |
| --- | --- | ---: | ---: | --- |
| `reinterpret_cast` | game | 222 | 263 | A window message carries text as a number (`msg.extra`). DirectPlay messages, packets and old map cells arrive as raw bytes. Pixel rows are a number of bytes apart. |
| Casts to enum types | game | 48 | 138 | A number becomes an enum once: read from a file, unpacked from a map cell, drawn at random, or stepped in a loop. No cast goes from one enum to another. |
| Casts to enum types | map editor | 0 | 5 | The map cell and the object placer return road, river and terrain types as numbers. |
| Names inside `std` | game | 0 | 2 | `std::_cpp_max` and `std::_cpp_min`. The SoD game calls both by these names. They are imported once, in `includes.h`. |
| Classes in a `.cpp` | game | 1 | 11 | Small records that one file uses: tables and noise values of the random map generator, a button rectangle, a sound still playing. |
| Classes in a `.cpp` | map editor | 76 | 79 | The same, and two exception and helper classes of one file. |
| Enums in a `.cpp` | game | 43 | 55 | Column numbers, limits and widget numbers that one file uses. 40 of them belong to the random map generator. |
| Unnamed numbers compared | game | 0 | 11 | Counts and positions: every fourth digit takes a comma, the blast hits on frame 5, a recruit window has positions 0 to 3, the steps of the lightning's edge, 29 seconds, the 6-bit green mask, two columns of the spell table that Complete moved by one. |
| C-style casts | map editor | 45 | 47 | A pixel blend and a byte offset. The first follows its neighbours in the same class. The second is a flagged lever. |

A class or enum used by a second file belongs in a header. A new unnamed
number still needs a name, unless it is a plain count or position.
