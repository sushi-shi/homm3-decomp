# Windows pictures and the Victor image library

[Format index](README.md) | [Game pictures](images.md)

A map object's DEF and a toolbar bitmap enter the program at different
times. The resource compiler reads the toolbar when the editor is
built. The game reads the DEF when it needs the object.

## Resource scripts, BMP, ICO and CUR

The [game](../../src/Game/heroes3.rc), [map editor](../../src/Editor/MapEditor.rc)
and [campaign editor](../../src/CampaignEditor/CampaignEditor.rc)
use Windows resource scripts. A line binds a numeric ID, a resource
type and a filename. Look up both ID and type. For example, 128 in
the campaign editor can mean the icon or the toolbar.

```text
   .rc line        file on disk               executable resource
   BITMAP          BMP header + DIB     -->   RT_BITMAP = DIB
   ICON            ICO directory + DIBs -->   RT_GROUP_ICON + RT_ICONs
   CURSOR          CUR directory + DIBs -->   RT_GROUP_CURSOR + RT_CURSORs
```

[retail_inputs.py](../../tools/retail_inputs.py) can reconstruct the
files from a local executable. The [resource table](../../cmake/resource-formats.tsv)
has one tab-separated row per picture with dimensions, color depth,
hotspot and byte sizes. Without the pictures it supplies the same
layout for placeholders. The `bytes` column counts the DIB only.

### BMP and DIB

```text
   file header, 14 bytes
   "BM"   file size:u32   reserved[4]   absolute pixel offset:u32

   Windows DIB, offsets from byte 14
     0   header size:u32 = 40
     4   width:i32    height:i32
    12   planes:u16   bits per pixel:u16
    16   compression:u32    image bytes:u32
    24   pixels per meter x:i32   y:i32
    32   colors used:u32    important colors:u32
    40   [color table of blue, green, red, reserved bytes]
   ...   pixel rows
```

For an uncompressed DIB, row stride is
`4 * ceil(width * bitsPerPixel / 32)`. A positive height puts the
bottom row first. The campaign toolbar is 64 by 15 at 4 bits. Its
rows take 32 bytes each. The 40-byte header, 16 four-byte colors and
480 pixel bytes make a 584-byte DIB, or 598 bytes as a BMP.

[Victor's BMP reader](../../vendor/victor-4.11/savebmp.c) also recognizes
the 12-byte OS/2 core header (size:u32, width, height, planes and depth
as u16) with palette triples. For RLE8, a nonzero count repeats the next
index. For RLE4 it alternates its high and low nibbles. With count zero,
the next byte selects end of row (0), end of bitmap (1), a following
x,y delta (2) or a literal pixel count (3 and up). Literal data ends
on a two-byte boundary.

### Icon and cursor directories

```text
   0:u16   kind:u16   count:u16             kind 1 icon, 2 cursor
   count * entry[16]
   images at the listed absolute offsets

   one entry
   +0    width   height   color count   reserved
   +4    planes:u16     depth:u16            icon
         hotspot x:u16  hotspot y:u16        cursor
   +8    image bytes:u32
   +12   file offset:u32
```

The DIBs used here include a color image and a one-bit AND mask.
Their DIB height is twice the displayed height. For a 32 by 32 icon
at 4 bits, the color rows take 512 bytes and the mask 128. The header
and palette add 104, giving 744 bytes for the first campaign icon.

In the executable the group entries use 14 bytes apiece. The final
four-byte file offset becomes a two-byte resource number. A cursor
resource begins with the two hotspot words. The file builder moves
them into the directory, subtracts four from the image size and halves
the group height.

## Other Victor readers

These are formats implemented by the bundled image library. The game's
loose bitmap and screenshot paths use [PCX](images.md#loose-pcx-file).
The presence of a library reader alone does not make its extension a
substitute for a LOD entry.

### TGA

[The TGA reader](../../vendor/victor-4.11/savetga.c) uses an 18-byte
header. The descriptor controls orientation and attribute depth.

```text
   0    ID length   palette type   image type
   3    palette start:u16   entries:u16   bits per entry
   8    origin x:u16   y:u16   width:u16   height:u16
  16    pixel depth   descriptor
  18    ID bytes   [palette]   pixels

   packet header   bit 7   bits 6..0
                     0     N-1          N literal pixels
                     1     N-1          one pixel repeated N times
```

Types 1, 2 and 3 describe indexed, true-color and grayscale data.
Adding 8 selects their packet forms. The optional 26-byte footer has
extension and developer offsets (u32 each) followed by
`TRUEVISION-XFILE.` and a zero. Victor writes both offsets as zero.

### JPEG

[The JPEG code](../../vendor/victor-4.11/savejpg.c) uses big-endian
marker lengths. A segment length includes the two length bytes.
The marker itself precedes them.

```text
   FF D8    start of image
   FF E0    length   "JFIF" 00 ...              application header
   FF DB    length   quantization tables
   FF C0    length   precision  height:u16  width:u16  components
                     each component = ID  sampling  quantization table
   FF C4    length   Huffman tables
  [FF DD    length   restart interval:u16]
   FF DA    length   component count  pairs of ID and tables  scan fields
            entropy-coded data
   FF D9    end of image
```

This shows the baseline writer's sequence. There can be several table
segments. Inside scan data, FF 00 encodes a literal FF. Restart markers
FF D0 through FF D7 and the start and end markers have no length word.

### TIFF

[The TIFF code](../../vendor/victor-4.11/savetif.c) follows image file
directories. The first pair selects the integer byte order, II for
little-endian and MM for big-endian.

```text
   byte order[2]   42:u16   first directory offset:u32

   directory
     entry count:u16
     count * [tag:u16   type:u16   element count:u32   value/offset:u32]
     next directory offset:u32   (0 ends the chain)
```

Data of four bytes or fewer fits in the value field. Longer arrays use
an absolute offset. Width and height use tags 256 and 257. Strip offsets
(273) and byte counts (279) locate the pixel data. Compression (259)
selects the decoder. Victor has paths for uncompressed data, CCITT
runs, Group 4 and [PackBits](../../vendor/victor-4.11/pack.c).
The LZW option remains in the tables but its routines are stubs.

```text
   PackBits control as i8     action
       0..127                 copy the next control + 1 bytes
    -127..-1                  repeat the next byte 1 - control times
        -128                  no output
```
