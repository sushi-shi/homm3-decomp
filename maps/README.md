# What the makers of Complete's maps wrote

The events, quests, messages, rumours, biographies and conditions of victory and loss of every map and campaign
of Heroes III Complete, as text. Heroes III has no script language: an event is a form with fixed fields, and
these are the filled forms.

| folder | from | files | maps |
|---|---|---:|---:|
| [scenarios](scenarios) | `Maps/*.h3m` and `Maps/Tutorial.tut` | 160 | 160 |
| [campaigns/H3bitmap](campaigns/H3bitmap) | the `.h3c` members of `Data/H3bitmap.lod` | 14 | 113 together |
| [campaigns/H3ab_bmp](campaigns/H3ab_bmp) | the `.h3c` members of `Data/H3ab_bmp.lod` | 14 | |

A text has the name of its file. Six campaigns are in both archives with the same text (`Evil1`, `Evil2`, `Good1`,
`Good2`, `Good3`, `Neutral1`). `Secret1` is in both with another prologue for its third map.

`at` gives the map inside the file, from 0, and the offset in the unpacked map. Objects of which the maker said
nothing are left out. The
[text form](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/formats/map-texts.md) has a
page of its own on the `decomp-complete-4.0` branch, with
[what the maps say without effect](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/formats/map-texts.md#doubts-about-the-maps).

## Writing them again

The texts start on `decomp-complete-4.0` and are copied to the other branches. `homm3-oracle` of that branch writes
them, and its `compile-texts` turns each text into the same unpacked bytes again. With `GAME` as the folder of the
installed game:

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
