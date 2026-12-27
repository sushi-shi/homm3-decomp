# What the makers of Complete's maps wrote

The events, quests, messages, rumours, biographies and conditions of victory and loss of every map and campaign
of Heroes III Complete, in the [text form](../docs/formats/map-texts.md) that `homm3-oracle texts` writes.
`compile-texts` turns each text into the same unpacked bytes again.

| folder | from | files | maps |
|---|---|---:|---:|
| [scenarios](scenarios) | `Maps/*.h3m` and `Maps/Tutorial.tut` | 160 | 160 |
| [campaigns/H3bitmap](campaigns/H3bitmap) | the `.h3c` members of `Data/H3bitmap.lod` | 14 | 113 together |
| [campaigns/H3ab_bmp](campaigns/H3ab_bmp) | the `.h3c` members of `Data/H3ab_bmp.lod` | 14 | |

A text has the name of its file. Six campaigns are in both archives with the same text (`Evil1`, `Evil2`, `Good1`,
`Good2`, `Good3`, `Neutral1`). `Secret1` is in both with another prologue for its third map.

`at` gives the map inside the file, from 0, and the offset in the unpacked map. Objects of which the maker said
nothing are left out; `texts --all` prints them too. What the maps say without effect is listed in
[the doubts](../docs/formats/map-texts.md#doubts-about-the-maps).

## Writing them again

With `GAME` as the folder of the installed game:

    cd tools && cargo build --release -p homm3-oracle && cd ..
    oracle=tools/target/release/homm3-oracle
    for map in "$GAME"/Maps/*; do
        name=$(basename "$map")
        $oracle texts "$map" > "maps/scenarios/${name%.*}.txt"
    done
    for archive in H3bitmap H3ab_bmp; do
        for campaign in $($oracle --lod "$GAME/Data/$archive.lod" list | awk 'tolower($1) ~ /\.h3c$/ { print $1 }'); do
            $oracle --lod "$GAME/Data/$archive.lod" texts "$campaign" > "maps/campaigns/$archive/${campaign%.*}.txt"
        done
    done
