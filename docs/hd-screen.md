# HD screen size and pictures

With the HD data folder (`_HD3_Data` beside the executable) the game runs
at the screen size chosen in `_HD3_Data\Settings\sod.ini`, and its
screens use HD's own pictures from `_HD3_Data\Common`. Without the folder
the game has its 800 x 600 screen and its own pictures. A screen whose HD
picture is missing from the player's folder keeps the game's picture and
the places that belong to it.

## Screen size

`Graphics.Resolution` names the size, from 800 x 600 to 4000 x 4000
(`UI.HiRezCore = 0` keeps 800 x 600). `1x1`, as shipped, chooses it: 664
rows, and as many columns as the shape of the monitor gives, the one the
window was last on. With `Graphics.MaximizedMode` on, the shape is that of
the inside of a maximised window: the monitor without the taskbar, the
window's frame, its caption and its menu.

## Resource bar

The adventure map's resource bar is one strip as wide as the screen, with
the seven amounts at the left end and the date at the right one
(`aresbar2_l`, `aresbar2_m` and `aresbar2_r`, the middle part repeated).
Without these pictures the strip is made from the game's own bar, whose
date box then gets longer.

On a screen at least 912 pixels wide, or 830 x 664, the date has no box and
stands 50 pixels from the end. HD shows the button of its online lobby
there, always, whether the lobby is used or not; no setting turns it off.
Our game has no lobby, so the place stays empty.

In every bar of the high-resolution layout a resource's help belongs to
its amount. Of the icons only the first one has any, and it is the
gold's, as in HD.

## Radar

The frame on the radar marks the part of the map the view really shows,
in View World at the chosen zoom, and is drawn with HD's dashed lines
(`radar_h`, `radar_v`) at every screen size. Without these pictures a
white frame stands in on larger screens and the game's own frames at
800 x 600. A frame that would be twice the radar's size is left out.

Rocks and reefs are as dark on the radar as the other obstacles. The
original leaves these two out, and they look like open ground.

On a large map three squares share four pixels. HD draws the first row of
each three twice, as the first column, and a click goes to the square shown
under it. The original draws the last row twice, so that a click there can
go one row too high.

In View World a drag past the radar's right or bottom edge goes to the
edge of the map on every map size. In the original it jumps back to the
middle of a small map.

## Puzzle map

The puzzle opens as an 800 x 582 dialog over the adventure map, lined up
with the map's cells, on HD's picture (`HD_Puzzl`) or on the upper part
of the game's.

## Campaign briefing

The briefing is a popup up and to the left of the screen's centre, with a
shadow. With HD's pictures (`CampBr_u`, `CampBr_l`, `CampBr_d`,
`CampBr_r`) it is 791 pixels wide and has a frame of its own round the
region map; without them it is the game's 800 x 600 screen.

## Town, guilds and kingdom overview

On a screen of at least 808 x 608 pixels these windows open in a frame.
They then use HD's pictures, whose last rows hold the status line, and
with it move:

| Screen | Picture | Resource bar |
| --- | --- | --- |
| Town | `HD_TownS` | Above the status line, without the date (`HD_kRes4`) |
| Town hall | `HD_THBCs`, `HD_THBRm`, `HD_THBTw` | As in the town |
| Fort, citadel, castle | `HD_TPCa7`, `HD_TPCa8` | As in the town |
| Mage guild | `HD_TPMag`, with a title bar | None |
| Thieves' guild | `HD_TPRan` | None |
| Kingdom overview | `HD_OvCas` | Above the status line, without the date (`HD_kResB`) |

The status line's own picture is `HD_TStat`; the garrison window uses it
at every screen size. The scrolls of the mage guild hang 22 pixels lower,
below the title. With the pointer outside the window of either guild the
status line keeps its text.
