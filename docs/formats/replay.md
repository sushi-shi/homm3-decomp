# Recorded adventure events

[Format index](README.md) | [Saved games](saves.md) | [Packed points](save-world.md#travel-and-banks)

The last list in a save lets another player watch the intervening
moves. [The replay loop](../../src/Game/event_record.cpp) starts from
the saved position, undoes actions in reverse order, then plays the
events forward. That explains the pairs of old and new values.

```text
   state before     A      B      C      saved state
         o -------->o----->o----->o
         |<--------- undo C, B, A |
         |---------- play A, B, C>|
```

The game suppresses recording while replaying shroud changes. An
empty list still ends the stream with a four-byte count of zero.

## Event records

```text
   count:i32
   repeat count times
      type:u8     acting player:i8     fields for this type
      |           |<----------- payload size below -------->|
      +-- excluded from size
```

A point is the four-byte packed adventure position. Other bare fields
take one byte. [Record types](../../include/Game/event_record.h) 2 and
4 reuse the writers for 1 and 3. The type byte is the only way to
distinguish each pair. The reader rejects zero and values above 11.

```text
   type   action          bytes    fields after acting player
      1   move hero         14     hero:i32  direction  from:point  to:point
      2   teleport          14     same as 1
      3   claim mine         7     mine:i32  old owner  new owner
      4   claim town         7     town:i32  old owner  new owner
      5   hide boat        2/8     boat ID  [occupants]
      6   show boat      10/16     boat ID  [occupants]  now:point  old:point
      7   erase object      17     point  class:i32  extra:u32  index:i32
      8   hide hero          7     hero:i32  new owner  packed old owner
      9   show hero         17     same as 8, then now:point  old:point
                                   on boat  previously on boat
     10   player death       2     eliminated player
     11   change shroud   3+8*N    N:i16  N * [point  old:u16  new:u16]
```

The hero ID alone takes four bytes here. A hero in the
[main hero pool](save-heroes.md#heroes) has a one-byte ID. A move
records direction but omits the previous facing, even though undo
uses it. There is no extra facing byte before the next record.

## Boat occupants

```text
   save revision   16..17   18   25..27   28   29..30   31..34   35..42
   extra bytes        0      6      6      0      6        0        6

   when present    previously occupied   occupied
                   previous hero:i16     current hero:i16
```

For the short form the reader assumes an empty boat becoming occupied
and initializes both hero IDs to none. Type 6 appends both locations
in either form. Revision 28 is a one-version exception.

## Hero ownership

For types 8 and 9, first interpret the previous owner as a signed
byte. Negative values remain unchanged and mean no garrison flag.
Otherwise bit 6 identifies a town garrison.

```text
   byte     7  6  5 4 3 2 1 0
            0  G  |  owner  |

   43 hex   0  1  0 0 0 0 1 1    player 3 in a garrison
   FF hex   1  1  1 1 1 1 1 1    -1, no garrison
```

## Walking a record

A shroud change with one tile takes 12 bytes including the type.

```text
   0B   02   01 00   05 00 07 04   00 00   04 00
    |    |     |           |          |       |
   tag actor  count     (5,7,1)      old     new
```

The next byte starts the next type, or the expanded save ends if this
was the last event. These replay records have their own type numbers.
[Network messages](network.md) use a different header.
