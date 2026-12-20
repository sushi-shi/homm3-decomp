# Save-game validation

All 18 Complete 4.0 saves in the December 2026 check reached the exact end
of the inflated stream. The reader counted 11 ordinary and seven campaign
files, 136,080 map cells, 29,061 placed objects, 2,808 regular hero records,
six crossover hero records and 408 recorded events. All 18 trailers checked
only part of the save. The [checksum rule](#which-bytes-the-crc-covers)
matters when interpreting a successful run.

## Reproduce the check

Use a private save directory. A save can contain a player name, map data,
uninitialized memory and a local path. Keep the files outside the repository.

```sh
cd tools
cargo run --offline --locked -p homm3-oracle -- --save /path/to/Games saves
cargo test --offline --locked -p homm3-archive -p homm3-save -p homm3-oracle
```

The command accepts a file or directory. It reports the number of full and
partial CRCs, with the covered length for each partial CRC on stderr.
Any failed file makes the command exit nonzero.

## Complete samples

The pinned [English GOG executable](../../README.md#pinned-executables)
ran under Wine 11 in a private installation with English Complete data and
maps. We saved through the game UI on 2026-12-20. The original executable
wrote 15 files. The project's `HEROES3.shipped.EXE` wrote the three marked
**rebuilt**. Both executables had SHA-256
`057c9d88e7206f6669a4615de2c6e02ab6c4e2d570a9e2badf07fe0bd6247274`.

Each save has protocol revision 42. The map version is a separate field.
The last two columns count expanded bytes. File sizes and CRCs can vary
between runs, even on the same map.

| File | Scenario and save point | Map version | Side | Expanded | Covered by CRC |
| --- | --- | ---: | ---: | ---: | ---: |
| GM1 | Arrogance, day 1 | 28 | 36 | 281,747 | 3,880 |
| GM1 | Arrogance, autosave after reloading | 28 | 36 | 281,747 | 3,880 |
| GM1 | Arrogance, day 2 | 28 | 36 | 281,303 | 3,540 |
| GM2 | Arrogance, two human players | 28 | 36 | 281,727 | 3,908 |
| GM3 | Arrogance, three human players | 28 | 36 | 281,782 | 3,928 |
| GM4 | Arrogance, four human players | 28 | 36 | 281,970 | 4,112 |
| GM5 | Myth and Legend | 14 | 144 | 1,609,429 | 14,026 |
| GM6 | Meeting in Muzgob | 21 | 108 | 618,417 | 9,547 |
| GM7 | Reclamation | 28 | 144 | 942,994 | 12,842 |
| GM8 | Realm of Chaos (Allies) | 14 | 72 | 574,260 | 8,418 |
| TGM | Tutorial | 14 | 36 | 252,714 | 1,158 |
| CGM | Homecoming, day 1 | 21 | 72 | 519,912 | 5,901 |
| CGM | Homecoming, victory | 21 | 72 | 521,009 | 5,901 |
| CGM | Guardian Angels, day 1 | 21 | 36 | 281,781 | 7,178 |
| CGM | Guardian Angels, immediate resave, **rebuilt** | 21 | 36 | 281,781 | 7,138 |
| CGM | Guardian Angels, autosave, **rebuilt** | 21 | 36 | 281,781 | 7,138 |
| CGM | Guardian Angels, day 2, **rebuilt** | 21 | 36 | 280,813 | 6,242 |
| CGM | Guardian Angels, day 2, immediate resave | 21 | 36 | 280,813 | 6,242 |

A separate raw-DEFLATE read checked the identifier, revision, scenario
name, dimensions, trailer size and CRC over the reported suffix of each file.
The GM and TGM samples use `H3SVG` and product 2. The CGM samples use
`H3SVC` and product 0. The game used the first starting bonus in both
scenarios of Long Live the Queen. The built-in victory command ended
Homecoming to exercise Christian's transfer into Guardian Angels.

## Which bytes the CRC covers

[game::Save](../../src/Game/game.cpp) writes 19 travel lists and the
university list between the extra tile array and the creature banks.
For each list, `save_vector` writes a short count and passes the first
element's address to [TGzFile::write](../../src/Game/gzfile.cpp), even
for a zero count. In the bundled zlib 1.1.3, [gzwrite](../../vendor/zlib-1.1.3/gzio.c)
always updates the CRC. [crc32](../../vendor/zlib-1.1.3/crc32.c) returns
zero for a null buffer. The trailer still contains the entire expanded size.

The first GM1 has CRC `b04fbd3d` over the last 3,880 bytes, starting
immediately after the empty university count at offset 277,865. The full
CRC would be `3674efd9`. An empty vector can retain storage after a map
change. The Arrogance hotseat games started after Homecoming in the same
process. On those saves the CRC begins earlier, after the last monolith
exit count. The later empty lists no longer reset it.

The [save reader](../../tools/homm3-save/src/lib.rs) records only the ends
of empty counts in those 20 lists. The [oracle](../../tools/homm3-oracle/src/save_gzip.rs)
requires a complete single deflate stream, the stored size and an exact
parse. It checks the full CRC first. Only the revision 42 Windows writer
header (`1f 8b 08 00 00 00 00 00 00 0b`) qualifies for a comparison at
the recorded boundaries. The save identifier and campaign flag must also
agree for revision 42. Maps and campaigns in H3M and H3C files keep their
usual gzip checks.

A damaged trailer, extra member, incomplete deflate block, incorrect save
kind or CRC over an arbitrary suffix fails. A changed byte in the reserved
header can still pass a partial CRC. Keep a separate whole-file digest for
integrity checks.

## Round trip

The rebuilt release loaded Guardian Angels, saved immediately, ended the
turn and saved on day 2. The original loaded the day 2 file with Christian
and the same army and saved it again. In the two immediate resaves the
expanded lengths and record counts agreed. The day 1 pair differed at
54 byte positions and the day 2 pair at 34. All changes were confined to
the 32 reserved header bytes, the 351-byte filename buffer and the high six
unused bits of the first [packed coordinate](../../include/Game/struct.h)
word in four hero records. The day 1 pair even has identical final 7,178
bytes with different CRC coverage.

## Remaining checks

- Obtain saves written by the original releases for protocols 16 through
  18 and 25 through 41. Generated streams cover all 21 accepted revisions.
  Playing an older map in Complete still produces a revision 42 save.
- Exercise the raw VC6 link with the required game disc. It asked
  for the disc during this run. The two release executables above are
  byte-identical, so the round trip gives no independent raw-link result.
- Check additional campaign crossover inventories and historical version
  transitions before claiming full serialization parity.
