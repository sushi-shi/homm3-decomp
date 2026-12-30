# HD screen size and pictures

With the HD data folder (`_HD3_Data` beside the executable) the game runs
at the screen size chosen in `_HD3_Data\Settings\sod.ini`, and its
screens use HD's own pictures from `_HD3_Data\Common`. Without the folder
the game has its 800 x 600 screen and its own pictures. A screen whose HD
picture is missing from the player's folder keeps the game's picture and
the places that belong to it.

## Resource bar

The adventure map's resource bar is one strip as wide as the screen, with
the seven amounts at the left end and the date at the right one
(`aresbar2_l`, `aresbar2_m` and `aresbar2_r`, the middle part repeated).
Without these pictures the strip is made from the game's own bar, whose
date box then gets longer.

In every bar of the high-resolution layout a resource's help belongs to
its amount. Of the icons only the first one has any, and it is the
gold's, as in HD.

## Radar

The frame on the radar marks the part of the map the view really shows,
in View World at the chosen zoom, and is drawn with HD's dashed lines
(`radar_h`, `radar_v`) at every screen size. Without these pictures a
white frame stands in on larger screens and the game's own frames at
800 x 600. A frame that would be twice the radar's size is left out.

In View World a drag past the radar's right or bottom edge goes to the
edge of the map on every map size. In the original it jumps back to the
middle of a small map.

## Puzzle map

The puzzle opens as an 800 x 582 dialog over the adventure map, lined up
with the map's cells, on HD's picture (`HD_Puzzl`) or on the upper part
of the game's.
