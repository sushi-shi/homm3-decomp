# Windows pictures

[Format index](README.md) | [Game pictures](images.md)

A map object's DEF and a toolbar bitmap enter the original program at
different times. The resource compiler read the toolbar when the editor was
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

The pictures are not in this repository; they are in your own copies of the
programs. On the engine branch,
[retail_inputs.py](https://github.com/sushi-shi/homm3-decomp/blob/engine-complete-4.0/tools/retail_inputs.py)
reconstructs the files from them, and its
[resource table](https://github.com/sushi-shi/homm3-decomp/blob/engine-complete-4.0/cmake/resource-formats.tsv)
has one row per picture with dimensions, color depth, hotspot and byte sizes.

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
