# LOD, SND, VID and compressed streams

[Format index](README.md) | [Sprites](sprites.md) | [Media](media.md)

For a loose file, byte zero is the first byte on disk. For a resource
inside an archive, retrieve the directory entry, read its stored span
and expand it if necessary. Only then start counting offsets inside
the resource. A DEF frame offset and a LOD directory offset have
different origins.

## LOD

[LODHeader and LODEntry](../../include/ResourceManager/lodfile.h)
define the on-disk records. [LODFile](../../src/ResourceManager/lodfile.cpp)
searches the directory and reads the member.

```text
   absolute     length   contents
   0x00              4   identifier beginning with "LOD"
   0x04              4   version
   0x08              4   N = live entry count
   0x0C             80   reserved
   0x5C           N*32   directory
   ...                possible unused directory space
   offset                stored data of the selected member

   directory entry, offsets relative to this row
   +00       +16       +20        +24       +28           +32
   | name[16] | offset  | size     | attrib  | csize        |
   +----------+---------+----------+---------+--------------+
               absolute   expanded              stored if > 0
```

All four numbers after the name occupy four bytes each. Preserve the
attribute word when copying an entry. The size decision comes from
`csize`.

```text
   csize == 0    read size bytes --------------------> member
   csize != 0    read csize bytes --> zlib inflate --> size bytes
```

For example, row 3 starts at 92 + 3 * 32 = 188. If it says
`offset=400000, size=1200, csize=350`, read bytes 400000 through
400349 and expect 1200 bytes from zlib. The entry after it need not
start at 400350.

The archive creator reserves space for 10000 entries, so the first
payload can start at 320092 even when the file contains only a few
items. Using the end of the live directory as the first payload offset
would read the unused slots. The [unused maintenance routines](../dead-code/resources.md)
also show why deleting a directory row need not remove its data.

## SND and VID

The [archive loaders](../../src/Game/smackmgr.cpp) read a four-byte
entry count followed by fixed-size records. Sound and movie data use
absolute file positions. They do not have a LOD header.

```text
   SND   u32 N   N * 48 bytes                         sound data
                 +0              +40       +44       +48
                 | name[40]       | offset  | size    |
                 +----------------+---------+---------+

   VID   u32 N   N * 44 bytes               video data
                 +0              +40       +44
                 | name[40]       | offset  |
                 +----------------+---------+
```

A SND entry carries its own byte count. The
[sample lookup](../../src/ResourceManager/resourcemanager.cpp)
drops the first period and everything after it in the requested name,
then compares without regard to case. Both `goodluck.82m` and
`goodluck.wav` therefore ask for the key `goodluck`. Inspect the
[member](media.md) to identify its encoding.

A VID entry runs up to the **next** offset, or to the end of the file
for the last one. Work in directory order before sorting by name.

```text
   directory offsets       200       620        850     EOF 1010
                           |---------|----------|---------|
   member                   0         1          2
   length                   420       230        160
```

## Zlib and gzip

The two wrappers can contain the same DEFLATE coding. They have
different headers, checksums and ways of finding the end.

```text
   zlib member in a compressed LOD entry
   +-----+-----+----------------------+----------------+
   | CMF | FLG | DEFLATE              | Adler-32 (BE)  |
   +-----+-----+----------------------+----------------+
    u8    u8    length bounded by csize

   gzip member
   +-------+----+-----+-------+-----+----+
   | 1F 8B | 08 | FLG | MTIME | XFL | OS |  10 fixed bytes
   +-------+----+-----+-------+-----+----+
     magic   CM   u8    u32     u8   u8
     [extra length:u16, extra bytes]   if FLG & 04
     [zero-terminated name]            if FLG & 08
     [zero-terminated comment]         if FLG & 10
     [header check:u16]                if FLG & 02
     DEFLATE bytes up to end of stream
     CRC32:u32   expanded size modulo 2^32:u32
```

The ordinary LOD stream has no preset dictionary. In a general zlib
header FLG bit 5 would put a four-byte dictionary identifier just
before DEFLATE. Gzip flags in the diagram are hexadecimal.

Count the bytes the inflater **consumed**. Read-ahead can already have
pulled the next member into the input buffer. This matters for
[campaigns](campaigns.md), which can have several gzip members back
to back. Searching compressed bytes for the next pair `1F 8B` can
stop in the middle of a map. A map inside a campaign inside a LOD
can pass through both wrappers.

Windows saves can have a [CRC covering only the end of the file](saves.md#gzip-checksum).
The expanded size still covers the whole member.

See the [game's gzip file](../../src/Game/gzfile.cpp),
[inflating stream buffer](../../src/Game/gzinflatebuf.cpp) and
[the bundled zlib](../../vendor/zlib-1.1.3).
