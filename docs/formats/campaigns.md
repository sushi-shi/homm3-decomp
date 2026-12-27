# H3C campaigns

[Format index](README.md) | [Scenario maps](maps.md) | [Campaign saves](saves.md) | [Text export](editor-text.md)

A campaign has two orders. The header describes **every region** on the
chosen background. The data after the header holds **only the maps**.
A blank region still occupies a row in the header.

## Finding a map

[The game](../../src/Game/customcampaign.cpp) first looks in Maps, then
in the bitmap archives. Extract any [outer LOD member](archives.md#lod)
before using campaign offsets. Finish the first [gzip member](archives.md#zlib-and-gzip)
and keep the position in the compressed input.

```text
   example       bytes 0..249        250..849        850..1299
              +------------------+---------------+---------------+
   H3C        | gzip header data | gzip map A    | gzip map C    |
              +------------------+---------------+---------------+
                   |             ^               ^
                   |             |               |
   region 0   A.H3M  size 600 ---+               |
   region 1   empty  size   0 -------------------+
   region 2   C.H3M  size 450 -------------------+

   start[i] = end of compressed header + sum of earlier map sizes
```

Region 1 and region 2 have the same starting offset. The game tests
`get_size() > 0` before using it. To play C, seek to 850 and inflate
450 bytes as a member containing an [H3M](maps.md). Each map has its
own version. The campaign number 6 and the map number 28 can both be
correct in one file.

## Header

All bare fields occupy one byte. A `str` is a four-byte length and
that many bytes. The [region table](../../src/Game/campaignmap.cpp)
supplies N. There is no separate scenario count in the file.

```text
   version:i32    region map    name:str    description:str
   variable difficulty    [music if version >= 5]
   N * scenario descriptor

   region map     1   2   3   4   5   6   7   8   9  10
   N              3   4   3   7   4   3   3   4   4   4

   region map    11  12  13  14  15  16  17  18  19  20
   N              4   3   8   4   5   4   4   4  12   4
```

Index 0 is reserved. The Complete game rejects versions below 4.
For version 4 it reads the difficulty choice and supplies music 0x25
itself. The [campaign editor](../../src/CampaignEditor/CampaignFile.cpp)
accepts a different set of file versions.

```text
   file   Complete game    editor reads   music byte   creatures  artifacts
      3   rejects          yes            absent           18         17
      4   reads            no             absent           19         17
      5   reads            yes            present          19         17
      6   reads            yes            present          19         18
```

The last two columns are mask sizes in **bytes**. The editor has a
round-trip bug for version 3. Its writer adds the music byte and writes
the full 19-byte creature mask. Its own loader expects neither extra
byte. See `saveCampaign` and [TScenarioCrossover](../../src/CampaignEditor/Campaign.cpp).
An older descriptor path in `TScenarioRecord::read` stops after the
prerequisites for versions below 2. The document loader filters those
versions out before reaching that code.

### Original RoE files

The [original-media survey](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/formats/resource-format-matrix.md)
also describes version 1. Its compact header is stored directly ahead
of the gzip map members. There is no header member to inflate.

```text
   01 00 00 00   region map   name:str   description:str
   N * [map filename:str   compressed size:u32   prerequisites:u8]
   first compressed map ...
```

This accounts for an old file on disc. Opening it in Complete stops
at the version check.

## Scenario descriptor

```text
   map filename:str    compressed map size:u32
   prerequisites[ceil(N/8)]
   region color    difficulty    region text:str
   prologue present    [video   audio   subtitles:str]
   epilogue present    [video   audio   subtitles:str]
   retain flags    creature mask    artifact mask
   starting options
```

Each movie has its own presence byte. The video and audio bytes are
indices. The media themselves live outside the campaign. In the
prerequisites, bit i requires completion of region i. Map 19 has 12
regions, so requiring regions 0 and 9 gives the two bytes `01 02`.

```text
   retain flags   7   6   5   4   3   2   1   0
                  -   -   -   A   B   S   P   X
   A artifacts    B spell book    S secondary skills
   P primary skills               X experience
```

Even when no flags are set, read both masks. The bits choose the
individual creatures and artifacts that can cross over.

## Starting options

[The two tag lists](../../include/Game/campaignmap.h) are nested. Only
option 1 uses bonus tags. The player byte appears once in option 1,
and once per choice in options 2 and 3.

```text
   option tag    following bytes
      0          none, no count
      1          player   count   count * bonus
      2          count    count * [player   source scenario]
      3          count    count * [player   hero:i16]

   bonus tag     following bytes                              size after tag
      0 spell       hero:i16   spell                                  3
      1 troops      hero:i16   creature:i16   quantity:u16            6
      2 building    building                                          1
      3 artifact    hero:i16   artifact:i16                           4
      4 scroll      hero:i16   spell                                  3
      5 primary     hero:i16   attack   defense   power   knowledge   6
      6 secondary   hero:i16   skill   mastery                        4
      7 resource    resource:i8   amount:i32                          5
```

Two negative numbers illustrate why the field matters. In a hero
selector, -3 chooses the most powerful hero and -2 the generated hero.
In a resource selector, -3 grants both wood and ore and -2 grants the
same amount of mercury, sulfur, crystal and gems.

```text
   01  00  01   07  FD  05 00 00 00
    |   |   |    |   |       |
    |   |   |    |   |       +-- five of each
    |   |   |    |   +---------- wood and ore (-3)
    |   |   |    +-------------- resource bonus
    |   |   +------------------- one choice
    |   +----------------------- player 0
    +--------------------------- bonus menu
```

Progress through a campaign, completed scenarios and the actual
crossover heroes belong to the [saved game](saves.md).

## Translations

This port can add a campaign's texts in other languages as one more gzip
member at the end of the file. No offset changes, as the header's sizes count
from the start, so the original game and campaign editor read the file as before.
The campaign editor saves the campaign without it.

```text
   | gzip header | gzip map A | gzip map B | gzip: catalog, footer of 20 bytes |
```

The catalog and its footer are those of a [scenario](maps.md#translations); its
codes start with `campaign.` or with `scenario.<n>.` for the n-th scenario,
counted from 1 with the blank regions. See [the texts of maps](../map-texts.md).
