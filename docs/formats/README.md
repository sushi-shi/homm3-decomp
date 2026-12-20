# File formats

[Source guide](../README.md) | [Version differences](../versions.md)

Start with the file you have. If it came from an archive, read the
directory first. Each link below leads to a 7-bit ASCII layout, the
reader or writer in this tree, and the places where versions differ.

```text
   disk                first step                next step

   .LOD  --------> find entry, expand if packed ----> .DEF, .PCX, .TXT ...
   .SND  --------> offset and length ---------------> WAV sound
   .VID  --------> offset to next offset or EOF ----> SMK or BIK movie

   .H3C  --------> campaign header + map sizes --+
                                                 |
   .H3M / .TUT --> expand map <------------------+
                     |         |
                     |         +-- templates -----> .DEF + .MSK
                     +------------ objects -------> payload by class

   .GM1 / .CGM --> expand save
                     |         |
                     |         +-- changed world, players, towns, heroes
                     +------------ saved header             |
                                                          replay
```

A campaign can itself be inside a LOD. A saved game carries its own
world state. Its embedded header and object records follow different
rules from the map that started it.

## Maps, campaigns and saved games

| File or record | Start here |
| --- | --- |
| H3M, TUT | [Map versions, player slots, objectives, terrain and events](maps.md) |
| H3M object | [Payload by class, including variants that take no bytes](objects.md) |
| H3C | [Campaign headers, regions, maps and bonuses](campaigns.md) |
| GM1 through GM8, CGM, TGM | [Save versions, setup, campaign progress and stream order](saves.md) |
| Saved cells and objects | [World, object pools, quests, travel and creature banks](save-world.md) |
| Saved people and towns | [Players, towns, heroes, armies and equipment](save-heroes.md) |
| Recorded actions | [Event tags, payloads and replay order](replay.md) |
| Multiplayer messages, RMT*.BIN, orig.dat, diff.dat | [DirectPlay payloads and save transfer](network.md), [working filenames](settings.md#multiplayer-working-files) |
| HiScore.dat and preferences | [Score records, registry settings and editor profiles](settings.md) |

## Archives and resources

| File or record | Start here |
| --- | --- |
| LOD, SND, VID | [Directories and member boundaries](archives.md) |
| zlib, gzip | [Compression wrappers and trailers](archives.md#zlib-and-gzip) |
| DEF | [Frame directories, cropping, offsets and all four encodings](sprites.md) |
| PCX, PAL, FNT, MSK | [Archive bitmaps, loose PCX, palettes, fonts and object footprints](images.md) |
| WAV, 82M, MP3, XMI | [Sound names, RIFF data, music streams and IFF chunks](media.md) |
| SMK, BIK, IFR | [Movie and force-feedback data passed to libraries](media.md#smk-and-bik) |
| TXT | [Row splitting, quotes, text resources and spreadsheet names](text.md) |
| Gameplay tables | [Creature, hero, spell, artifact, movement, building and siege columns](tables.md) |
| OBJECTS, HEROES, OBJTMPLT, RAND_TRN, RMG | [Object masks, obstacle scores, zones and connections](generator.md) |
| Editor text exports | [Translation files for maps and campaigns](editor-text.md) |
| RC, BMP, DIB, ICO, CUR | [Windows resources and image files](windows-images.md) |
| TGA, JPEG, TIFF | [Other image formats in the Victor library](windows-images.md#other-victor-readers) |

## Reading a layout

Numbers are decimal unless written as hex bytes or prefixed with
`0x`. Ranges include both ends. Offsets and table indices start at
zero. Multi-byte integers use little-endian order in the Windows
formats. A page calls out exceptions, including IFF chunk lengths.

```text
   u8, u16, u32       unsigned integers, 1, 2 and 4 bytes
   i8, i16, i32       signed integers of the same widths
   pad[3]             consume three bytes
   name[8]            fixed field, consumes eight even when empty
   str16              two-byte length followed by that many bytes
   str32              four-byte length followed by that many bytes
   [optional part]    present under the condition on that page

   03 00 00 00  61 62 63  2A 00
   | length 3 |  a  b  c  | 42 |    str32 followed by u16
```

String lengths count bytes. The ASCII restriction applies to these
diagrams. The strings in the game can use a local Windows code page.
Use the layout for the version in the file. Complete still writes
the Shadow of Death map version, and a save carries several distinct
version numbers.

## Build inputs

The three tab-separated files in `cmake/` help reproduce the Windows
build. A line starting with `#` is a comment. The resource and import
tables also have a heading line. These files stay with the build tools.

```text
   line-numbers.tsv       file  digest  source line  original line
   vendor-imports.tsv     image  DLL  symbol  hint  imported
   resource-formats.tsv   image  path  kind  entry  dimensions  DIB fields
```

The [compiler driver](../../cmake/vc6-wine.py) uses the first 16 hex
digits of the SHA-256 digest in the [line table](../../cmake/line-numbers.tsv)
to recognize unchanged files. [The input tool](../../tools/retail_inputs.py)
uses [DLL imports](../../cmake/vendor-imports.tsv) to build import
libraries and [image layouts](../../cmake/resource-formats.tsv) to
size placeholder pictures. The tables contain no picture pixels.

## Scope and evidence

These pages describe the game and editor data, down to the bytes the
programs hand to external libraries. Sound and movie decoding, the
inside of an Immersion project and DirectPlay transport are handled by
those libraries. The [resource survey](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/formats/resource-format-matrix.md)
lists the installed data sets checked with independent readers. The
[LOD and DEF notes](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/formats/lod-def-formats.md)
cover the unusual sprite frames in detail. See also the
[codec notes](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/formats/codec-module.md).

The save layouts follow the Windows game code. Checking them against
a collection of [real saves from different versions](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/todos/save-game-oracle.md)
remains open. A test file built from a reader's own assumptions can
miss a field-size error.
