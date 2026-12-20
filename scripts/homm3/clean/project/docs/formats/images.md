# Pictures, palettes, fonts and object masks

[Format index](README.md) | [Sprites](sprites.md) | [Maps](maps.md)

## Two kinds of PCX

An image taken from a LOD and a loose picture with the same extension
enter different readers. [GetBitmap816 and GetBitmap24](../../src/ResourceManager/resourcemanager.cpp)
show both paths.

### Archived bitmap

```text
   +0           +4        +8         +12
   | size:u32   | W:u32   | H:u32    | pixels[size] ...
   +------------+---------+----------+-------------------

   indexed      size = W*H      then 256 * [red green blue]
   packed       size = W*H*3    end of member
```

The size is the number of pixel bytes. The indexed palette adds another
768 bytes after them. For a 2 by 2 indexed image the first pixel is at
12, the palette starts at 16, and the total length is 784. The same
dimensions in packed color occupy 24 bytes including the header.

The [24-bit drawing loop](../../src/ResourceManager/bitmap24.cpp)
takes blue from pixel byte 0, green from byte 1 and red from byte 2.
The palette after an **indexed** image uses RGB order. The
[indexed drawing path](../../src/ResourceManager/bitmap816.cpp)
converts the palette to the display's 16-bit pixel format.

### Loose PCX file

The [Victor PCX code](../../vendor/victor-4.11/savepcx.c) reads a
128-byte header. Width and height include both ends of the coordinate
range. Honor the per-plane line length even when a row ends in padding.

```text
   byte    contents
     0     manufacturer 0A, version, encoding, bits per plane (4 x u8)
     4     xmin, ymin, xmax, ymax (4 x u16)
    12     horizontal and vertical resolution (2 x u16)
    16     16 RGB triples
    64     reserved byte, plane count, bytes per line:u16
    68     palette information and remaining header bytes
   128     image rows, plane by plane within each row
    ...    [0C followed by 256 RGB triples for the extended palette]
```

For RLE, bytes below C0 are literals. The low six bits of a byte with
both high bits set give the repeat count for the following byte.
`C3 07 C1 C0` expands to `07 07 07 C0`. The last pair escapes a
literal C0. This RLE has its own rules, separate from DEF packets.

## PAL

[load_palette](../../src/ResourceManager/resourcemanager.cpp) skips
24 bytes, reads 256 four-byte entries and ignores any tail. In a RIFF
palette the prefix looks like this.

```text
    0   "RIFF"  file-size-minus-8:u32  "PAL "
   12   "data"  chunk-size:u32         version:u16  count:u16
   24   [red:u8 green:u8 blue:u8 flags:u8] x 256
 1048   optional remaining data
```

[TPalette24](../../include/ResourceManager/palette.h) keeps only the
first three components. Its Windows RGBQUAD conversion also reverses
the blue and red positions. A DEF embeds 256 triples directly.

## FNT

[TFontSpec](../../include/ResourceManager/font.h) describes the fixed
0x1020 bytes. The [drawing code](../../src/ResourceManager/font.cpp)
uses a byte per pixel in the following glyph data.

```text
   offset    field
   0x0000    first:u8  last:u8  depth:u8  xSpacing:i8
   0x0004    ySpacing:i8  height:u8  baseline:i8  padding:u8
   0x0008    palette count:u32
   0x000C    five 32-bit palette slots
   0x0020    256 * [A:i32  B:u32  C:i32]
   0x0C20    256 * offset:u32
   0x1020    first byte of glyph data

   character c
   metrics at 0x20 + 12*c    offset at 0xC20 + 4*c
   pixels  at 0x1020 + offset[c], for B * height bytes

           A    B pixels     C
          |..|###########|...|
          ^                  ^
          pen                next pen
```

A and C are signed bearings. The advance is A + B + C even when a
bearing is negative. With A = -1, B = 7 and C = 1 the glyph starts one
pixel left of the pen and the next pen is seven pixels to the right.
Pixel 00 leaves the destination alone, FF draws the foreground, and
any other nonzero value draws the shadow. The palette slots are raw file
words. Never interpret them as addresses in the process reading the file.

## MSK

The [object reader](../../src/Game/mapcell.cpp) takes the image name
from the map and looks for its MSK in the sprite archives. The mask
describes what appears on the map. The H3M object template separately
describes movement and interaction.

```text
   MSK (14 bytes)        +0     width in cells
                         +1     height in cells
                         +2     6 bytes of placement bits
                         +8     6 bytes of shadow bits

   H3M template          after the image name
                         +0     6 bytes of passability bits
                         +6     6 bytes of trigger bits

   bit numbers           x distance left from anchor
                         7  6  5  4  3  2  1  0
   y distance up      5   0  1  2  3  4  5  6  7
                      4   8  9 10 11 12 13 14 15
                      3  16 17 18 19 20 21 22 23
                      2  24 25 26 27 28 29 30 31
                      1  32 33 34 35 36 37 38 39
                      0  40 41 42 43 44 45 46 47  <-- anchor
```

Within each byte, the first numbered bit is the low bit. The anchor at
the bottom right is bit 47, the high bit of the last byte. For a cell
two tiles left and one tile up, use 47 - 2 - 8 = 37, or bit 5 of byte 4.
A set passability bit permits travel. A trigger bit marks a cell where
the object can be activated. The editor uses the same
[bit coordinates](../../include/Editor/objecttype.h).

The saved game has to restore the object's state without reopening all
the original map resources. Its [saved template](save-world.md) keeps
all four masks together.
