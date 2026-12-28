# DEF sprites and animation frames

[Format index](README.md) | [LOD](archives.md#lod) | [Palettes and masks](images.md)

A DEF stores a palette and groups of frames. The group number is the
animation ID. A creature that lacks some animations can have gaps in
those IDs. The fifth directory group need not be animation 4.

[GetSprite](../../src/ResourceManager/resourcemanager.cpp) imports a
whole expanded member. [CSprite](../../src/ResourceManager/csprite.cpp)
keeps the groups and [CSpriteFrame](../../src/ResourceManager/cspriteframe.cpp)
draws individual frames.

## Directory

```text
   offset   bytes   field
   0x000        4   resource type
   0x004        4   canvas width
   0x008        4   canvas height
   0x00C        4   number of groups
   0x010      768   256 triples of red, green, blue
   0x310        *   groups, in file order

   each group
   +0       +4       +8        +12       +16
   | id:u32 | N:u32  | word 2  | word 3  |
   +--------+--------+---------+---------+
   | name[13] | name[13] | ... N names   |
   | off:u32  | off:u32  | ... N offsets |
   +-------------------------------------+
```

The last two words of the group header are four bytes each. Their
meanings are uncertain. A group with two frames occupies
16 + 2 * 13 + 2 * 4 = 50 bytes. The two offsets come **after both
names**. Each offset counts from the start of the DEF.

## Three placements of the frame header

For types 64 (sprite), 66 (creature), 67 (adventure object), 68 (hero),
69 (tileset), 70 (pointer), 71 (interface) and 73 (combat hero), the
loader expects a cropped header at each directory offset. Types here
are decimal.

```text
   directory offset ---> +00  payload size in bytes
                         +04  encoding (0..3)
                         +08  full width       +12  full height
                         +16  stored width     +20  stored height
                         +24  x origin (i32)   +28  y origin (i32)
                         +32  payload byte zero

   (0,0) +------------------------------+  full frame
         |          (x,y)               |
         |            +------+          |
         |            |stored|          |
         |            +------+          |
         +------------------------------+
```

The blank margin need not occupy any pixel data. Draw the stored
rectangle at the signed origin. Keep the full dimensions when aligning
successive animation frames.

For the other types the loader advances through four-word **compact**
headers just after the group directories. The stored dimensions equal
the full dimensions, with origin (0,0). The directory offset points
to the payload itself.

```text
   compact       [directories][header 0][header 1] ... [pixels] ...
                          offset 0 ----------------------^
   header        [size:u32][encoding:u32][width:u32][height:u32]
```

There is a file-specific exception. Copies of `SGTWMTA.DEF` and
`SGTWMTB.DEF` on original media and in later installations use type
64 with the compact header **at** the directory offset. Their pixels
start 16 bytes later. Keep that distinction explicit if inspecting those
files. The game's ordinary type test still selects the cropped layout.

## Row and cell encodings

Offsets inside the payload are relative to its first byte, **including**
its offset table. Use the stored rectangle's width W and height H.

```text
   0  raw          H rows of W palette indices, no table
   1  general RLE  H x u32 row offsets                  then packets
   2  tile RLE     H x u16 row offsets                  then packets
   3  object RLE   H x (W / 32) x u16 cell offsets      then packets
```

### Method 1

Each packet starts with two bytes. A code other than FF repeats that
index. FF announces a literal run. Add one to the length byte in both
cases. The range is 1 through 256.

```text
   one row, width 6
   04 00 00 00    09 02    FF 02   03 04 05
   +---------+    +---+    +---+   +------+
   offset = 4     3 x 09   copy 3  indices
   result         09 09 09 03 04 05
```

### Methods 2 and 3

```text
   bit        7 6 5   4 3 2 1 0
             +-----+-----------+
   packet    | code| length - 1|
             +-----+-----------+

   code 7    copy the next 1..32 indices
   code 0..6 advance 1..32 pixels with the selected control
```

For example, E2 is binary `11100010`. It copies three bytes. A 1F
packet advances 32 pixels with control 0 and consumes no literal bytes.
In method 3 a new packet stream starts at every 32-pixel boundary.

```text
   W = 96, H = 2       x 0..31    x 32..63    x 64..95
   y = 0               offset 0   offset 1    offset 2
   y = 1               offset 3   offset 4    offset 5

   six u16 entries = 12 bytes before the first packet
```

A cell finishes at 32 pixels. The sprite width for this layout is a
multiple of 32. A clip starting at x = 40 can begin at entry 1 of
the row, then skip eight pixels within that cell.

## Drawing changes the meaning of a run

A packet describes how many pixels to consume. The selected draw routine
decides what reaches the screen. The ordinary tile path skips controls
0 through 6. The adventure object path can paint control 5 with a flag
color. A transparent general blit skips repeated-color runs but still
draws literals. Shadow, selection and scaled draws have their own rules.
A decoder that turns every control into an ordinary RGB color loses that
information.
