# Multiplayer messages and save differences

[Format index](README.md) | [Saved games](saves.md) | [Replays](replay.md)

These layouts begin at the message the game gives to
[the network interface](../../include/Platform/Network.h). The original
gave them to DirectPlay, which framed them in its own way. Offsets and raw
class sizes below describe the original 32-bit Windows build.

The port identifies its protocol as `4.0-utf8`. Player names hold 20
Unicode scalar values and chat messages hold 127. A trade or hero update
uses two 1190-byte `THeroRecord`s, 2400 bytes including the header. Each
hero has 49 bytes for twelve UTF-8 characters and a terminator. The
[layout tests](../../tests/record_layouts.cpp) check these sizes.

## Game message

[The common header and subtype numbers](../../include/Game/netmsg.h)
are the same for fixed messages and for messages assembled through
[the memory stream](../../src/Game/netmsg.cpp).

```text
   +0          +4           +8         +12       +16       +20
   | player    | sender     | subtype  | size    | full    | body ...
   | i32       | DPID:u32   | i32      | u32     | u32     |
   +-----------+------------+----------+---------+---------+
   |<------------ size bytes including the header ------------->|
```

The player is a game position. The DPID identifies a network peer
even if that player changes seats. Both sizes include the 20 bytes.
When full is zero or equals size, the body is ready to read. Otherwise
[the network layer](../../src/Game/remote.cpp) inflates just the body
as [zlib](archives.md#zlib-and-gzip), from size - 20 to full - 20 bytes.
It sends the compressed form only when smaller.

Below, `word` denotes a four-byte field, `b` a byte and `point` the
[four-byte packed position](save-world.md#travel-and-banks). A dash
means the header suffices. Fixed messages include Windows structure
padding. A stream writer puts fields directly next to each other.

## Save transfer

[Transmit and receive](../../src/Game/game.cpp) can send the entire
save or just the changes from an earlier copy. The CRC covers the
file selected for transmission, including its compression wrapper.
When sending a difference, that file is `diff.dat`.

```text
   sender                                         recipient
      |------ 1000  size, CRC, transfer flags -------->|
      |------ 1001  block 0 -------------------------->|
      |<----- 1080  acknowledgement -------------------|
      |------ 1001  more blocks ---------------------->|
      |------ 1003  end, calendar, diff size --------->|
      |<----- 1002  request missing block n -----------|
      |------ 1001  resend n ------------------------>|
      |<----- 1081  confirm complete ------------------|

   1000   file bytes:u32   CRC32:u32   sender dead:u32
          difference:b   make original:b   pad[2]
   1001   block number:u32   block length:u32   data[length]
   1002   requested block number:u32
   1003   month type, month extra, week type, week extra (4 words)
          expanded difference size:u32
   1080   -
   1081   -
```

A block holds at most 996 bytes. A full message occupies 20 + 8 + 996
= 1024 bytes. Block n starts at n * 996 in the file. A file of 1993
bytes uses blocks 0, 1 and 2, the last just one byte long. The receiver
acknowledges block 0 and every thirtieth block on the first pass.
Each recipient confirms completion separately.

### orig.dat and diff.dat

The baseline `orig.dat` is a save written through the gzip file with
compression level zero. [CDiffMaker and CDiffFile](../../src/Game/diff.cpp)
compare and rebuild **file bytes**, including the save wrapper.
Expand `diff.dat` once to obtain this stream.

```text
   reconstructed file length:u32
   repeat until that many output bytes exist
       N:i32   K:i32   literal:b   pad[3]   [N bytes if literal]

   literal   input for the next N output bytes    old position advances
      0      old file at its current position              N
      1      bytes following the 12-byte record            K
```

The header has three padding bytes. A run of literal bytes has no
trailing alignment. The next header immediately follows the last
literal. K and N can differ if a name or message changed length.

```text
   old     A B C D E F
   runs    (2,0,0)    (3,1,1) "xyz"    (3,0,0)
   new     A B        x y z             D E F
```

Here the replacement consumes C and produces three bytes. The first
word of the difference is 8. The END message gives the length of the
**difference** itself after inflation. Those two sizes count different
things.

## Lobby and scenario selection

[The selection window](../../src/Game/singleselectionwindow.cpp)
defines these payloads. Its [cached entries](../../include/Game/singleselectionwindow.h)
mix raw Windows structures and fields written by the save code.

```text
   1024  list start       count:word   load mode:b   pad[3]
                           [version[20] in extended form]
   1023  list entry       random list:b   number:word   entry (below)
   1025  list end         -
   1026  setup            raw setup[460]   random map:b   pad[3]
                          8 words for size, levels, human players,
                          human teams, AI players, AI teams, water, guards
   1027  scroll           current map, current index (2 words)
   1028  selected map     saved map header
   1029  request          random list:b   pad[3]   number:word
   1030  filename         random list:b   pad[3]   number:word
                          name[64]   8 town type words   file time[8]
   1031  sort             column, direction (2 words)
   1032  filter           size:word
   1035  hero request     which:word
   1036  reply            position, portrait (2 words)
   1037  agreement        position, setting (2 words)
   1038  new host         DPID:word
   1039  player seats     network players[8]   computer players[8]
   1040  new player       player info[32]   version[20]
   1041  confirm request  -
   1042  confirm          -
   1043  click            widget ID:word
   1044  town             position, type (2 words)
   1045  launching        -
   1046  bad version      version[20]   error text[80]
   1047,1048  ping/reply  time:word
   1082  generating       -
   1083  random list      count:word
   1084  list request     -
```

The streamed entry for 1023 starts just after the one-byte flag and
four-byte number. No padding separates them.

```text
   NewSMapHeader::Save
   raw setup[460]    8 * was human:i32    hero availability[156]
   title[61]         description[301]     Windows file time[8]
   t_save_game_header::save
```

The raw [setup](../../include/Game/game.h) has full-width starting
hero IDs and separate handicap bytes. The
[436-byte saved version](saves.md#setup-and-header-tail) packs those
IDs and repeats the colors. Message 1028 contains just the
[saved map header](saves.md#saved-map-header).

A [player info record](../../include/Game/struct.h) holds DPID,
name[24] and installation level. Each seat in 1039 takes 124 bytes.
After the 32-byte player info come hero index, town, available count,
16 hero IDs, bonus, game position and network position, all words,
then handicap and three padding bytes.

## Combat and adventure

[Combat initialization](../../src/Game/events.cpp) uses a stream.
All five nested records are present. The flags select the participants
to install.

```text
   1005   point   left hero:b   right town:b   right hero:b
          seed:word   winner:b   retreat:b   surrender:b
          left owner:b   gold:word   right owner:b   gold:word
          left army[56]   right army[56]   town   left hero   right hero
   1006   action, extra, grid index, second grid index, seed (5 words)
   1008   -
   1009   quick combat:word
```

Use the [town and hero save writers](save-heroes.md) to find the end
of 1005. Message 1006 takes 40 bytes including its header. Restoring
the random seed lets both players resolve the same action.

```text
   1050   move             hero:b   direction:b   stop:b   point   pad[1]
   1051   teleport         hero:word   point
   1052   claim mine       mine:b   pad[3]   position:word
   1053   claim town       town:b   pad[3]   position:word
   1054   claim dwelling   dwelling:word   position:word
   1055   claim garrison   garrison:word   position:word
   1056   claim shipyard   point   position:word
   1057   build boat       point   position:word
   1058   erase            point
   1059   dead hero        hero:word   point
   1060   recruit          hero:word   point   position:word
   1061   dead player      position:word
   1062   hide hero        hero:word
```

The dispatch range includes marker values 1049 and 1063. A move and
a teleport both occupy 28 bytes but begin the point at offsets 23 and
24 respectively. A [replay move](replay.md) has yet another layout
because it must keep both endpoints for undo.

## Other messages

```text
   1004        chat                    bytes through the terminating zero
   1011        hero level              hero:word   skills[28]   primary[4]
                                       secondary count:word
   1012,1013   ready, all ready        -
   1014        dropped                 DPID:word
   1015        become host             -
   1016        turn                    position:word
   1017        drop update             DPID:word
   1018        eliminated              player:word
   1019        victory                 winner:word   victory structure[76]
   1020        loss                    loser:word    loss structure[36]
   1021,1022   reveal, cover           point   position:word   range:word
   1064,1066   trade, hero update      left hero[1170]   right hero[1170]
   1065,1070   trade done, request     -
   1071        player active           -
   1072,1073   ping, reply             time:word
   1074        gift                    giver, resource, amount (3 words)
   1075        request gift            requester, resource (2 words)
   1076        session lost            -
   1078        normal victory          winner:word
   1079        destroy player          DPID:word
```

In the original, [trade messages](../../src/Game/swapmgr.cpp) carry two
hero records, making a fixed 2360 bytes including the header. Victory and
loss likewise carry [whole structures](../../include/Game/victorylossconditions.h).
The enum also names 1007, 1010, 1033, 1034, 1067 through 1069 and
1077. A name alone gives no payload layout. The table covers the
concrete message writers in this tree.
