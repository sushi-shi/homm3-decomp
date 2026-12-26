# Optional engine fixes

[`HOMM3_FIX_BUGS`](../CMakeLists.txt) enables the fixes below together
for the game, both editors and their libraries. Its default is `OFF`.
The [physical CD check](disc.md) is independent and also defaults to `OFF`.

In `nix develop` or with the [toolchains configured](../README.md#build-without-nix),
use two build directories to compare the same trigger with fixes off and on.

```sh
cmake -S . -B build/original -G Ninja
cmake -S . -B build/fixed -G Ninja -DHOMM3_FIX_BUGS=ON
cmake --build build/original
cmake --build build/fixed
```

For C++17, add `-DHOMM3_CXX17=ON` to both configure commands in fresh
directories. To switch back, configure with `-DHOMM3_FIX_BUGS=OFF` and
rebuild. The earlier per-fix flags no longer select any behavior.
In Visual Studio, set [`Homm3FixBugs=1`](visual-studio.md#settings). For other
direct builds, define `HOMM3_FIX_BUGS=1` for all projects to enable the fixes. Leaving it undefined or setting it to `0` keeps the defaults.

Use separate copies of the same save for a comparison. All peers should
use the same setting because fixes can change game state and AI decisions.

## Heroes and towns

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Tavern portrait | [Tavern](../src/Game/townmgr.cpp) with only the second offer left. Hover over Hire, click the empty portrait, then hover again. | The portrait can be blank and the hint uses the empty slot. | Both show the remaining recruit when hiring is available. Clicking the empty slot keeps the selection. |
| Tavern rumours | In [SetCannedRumour](../src/Game/game.cpp), mark rows 0 and 1 used and roll 1. Also try a fresh table and roll 256. | Marks row 2 but shows row 1. A roll of 256 reads past the table. | Shows the marked row, 2 or 255 respectively, with one draw. |
| Dwelling icons | Open [Kingdom Overview](../src/Game/overview.cpp) while owning a Golem Factory or Elemental Conflux. | Opening the window overwrites the dwelling class and uses a single-creature icon. | Keeps the four-creature class and shows its own icon. |
| Unowned prisons | [Load a map](../src/Game/mapcell.cpp) containing a prison with a fixed hero and owner −1. | Reads the four bytes before `startingHero` and overwrites them if they encode −1. | Leaves the player array and preceding bytes untouched. The prisoner stays reserved. |
| Hero widgets | Open the [hero screen](../src/Game/hero.cpp) and inspect the first widget access. | Calls `back()` on an empty vector. | Initializes the unused pointer to null. |
| Town screen | Click Split for a stack in a [town](../src/Game/townmgr.cpp), then click another town. | Reads the stack through a null pointer and crashes. | Cancels the split. |
| Artifact Merchants | Put one artifact into the third backpack slot and leave the first two empty. Open the [Artifact Merchants](../src/Game/tradpost.cpp) and point at it. | Looks up the wrong slot and crashes, or names and sells another artifact. | Closes the gaps in the backpack when the window opens. The order stays. |
| Forbidden artifacts | Start a map that forbids every artifact a random draw can give ([GetRandomArtifactId](../src/Game/game.cpp)). | Never stops searching. | Draws from the forbidden artifacts. |

## Armies and AI

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Disguise | [Quick view](../src/Game/quickherowindow.cpp) a hero under Basic Disguise with a gap between stacks. | Compares the empty slot's creature at index −1. | Chooses the strongest occupied stack by AI value. |
| Hill Fort | Visit a [Hill Fort](../src/Game/hillfortwindow.cpp) with empty slots and an upgradeable stack. Use Upgrade All. | Reads traits for creature −1 and can consult uninitialized upgrade states. | Skips both trait lookups for empty slots and marks them unavailable. |
| Necromancy | [AI Necromancy](../src/Game/ai_combat.cpp) after defeating a single stack. | Reads six empty slots at creature index −1. | Uses the defeated stack alone, retaining the usual minimum and cap. |
| Hero recruitment | [AI hiring](../src/Game/ai_player.cpp) when only the first offer remains and the AI meets the hiring limits. | A stale second score can skip the first hero. | Evaluates the first hero for hire. |
| Reserve ranking | Inspect [calculate_reserve](../src/Game/ai_player.cpp) with one Castle offering 1 Pikeman, 1 Archer and 4 Archangels. | The Archangels score −30,432 and the AI reserves 160 gold. | Their score is 35,104 and the AI reserves 20,100 gold. |
| Single-stack reserve | Repeat with just 1 Pikeman. | Unsigned subtraction skips the town, reserving zero. | Reserves 60 gold. An empty town still contributes zero. |
| Angelic Alliance | Let a computer hero with the Angelic Alliance [weigh up a neutral stack](../src/Game/ai_player.cpp). | Asks for town −1 and crashes. | Leaves neutral creatures out of the alliance. |
| Splitting shooters | The [AI splits its shooters](../src/Game/ai_player.cpp) against a stack worth a multiple of 65,536 when taken five times. | Cuts the value to 16 bits and divides by zero. | Uses the whole value, so the AI also splits differently against strong enemies. |

## Battles

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Removed obstacles | [Remove](../src/Game/cmbtmgr.cpp) a Force Field or Fire Wall with a spell and cast a new one on the same hexes. | The old one still counts down. When its time is up, the new one lets everyone through. | Stops the countdown when the obstacle goes. |
| Pit Lords | Let a side have 20 stacks, none of them a dead summoned one, and [raise Demons](../src/Game/spells.cpp). | Crashes. | Refuses, as with a corpse that cannot be raised. |
| Faerie Dragons without a hero | Press F with a Faerie Dragon in a garrison without a hero ([InitiateSpell](../src/Game/spells.cpp)). | Asks a hero who is not there and crashes. | Checks the targets as without any magic skill, like the rest of the spell. |
| Faerie Dragon sound | Let a Faerie Dragon [cast its spell](../src/Game/army.cpp). | Never loads the sound that belongs to it. | Plays it. |
| First Aid Tent | Point at an enemy beside a [First Aid Tent](../src/Game/command.cpp) under your control. | Offers a strike the tent has no pictures for. | Offers nothing. |
| Defending twice | Raise a stack that defended last round and died before its turn, while others still wait ([Defend](../src/Game/command.cpp)). | Defend does nothing, and the computer orders it forever. | Ends the old defence first. |
| Ending Hypnotize | The [AI rates](../src/Game/ai_tactical.cpp) Dispel, Cure or Anti-Magic on a hypnotized stack beside Unicorns. | The neighbours keep a pointer to a temporary copy. | Unlinks the copy. |

## Names and movies

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Creature names | Pass the table count to [GetArmyName](../include/Game/creaturetype.h) in a release build. | Treats the one-past-end ID as a creature. | Returns an empty string. Applies to the game and both editors. |
| Glyph widths | Wrap text containing byte `0xee` from MEDFONT.FNT with [DrawBoundedString](../src/ResourceManager/font.cpp). | For a negative bearing the adjustment can use a negative glyph index. | Looks up the same unsigned byte for the check and the adjustment. |
| Measuring lines | Pass text with a newline to [LineWidth](../src/ResourceManager/font.cpp). | Never returns. | Skips the newline and returns the width of the other characters. |
| Team lists | [Show a team](../src/Game/kb.cpp) of three surviving players. | Lists `A, & B, & C`. | Lists `A, B, & C`. One- and two-person teams keep their wording. |
| Monster locations | Read a [defeat-monster objective](../src/Game/newgame.cpp) with the target near the top or bottom center of the map. | Always describes the middle column as central. | Uses the target's row to distinguish north, center and south. |
| Grail rumours | Get a [Grail location rumour](../src/Game/game.cpp) for the northeast corner. | Uses the column twice, so it says southeast. | Uses both coordinates and says northeast. The roll sequence is unchanged. |

## Multiplayer

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Save comparison | Compare equal eight-byte buffers in [CountSameBytes](../src/Game/diff.cpp). Also try one shorter buffer. | Reads one byte beyond the shorter buffer or both equal buffers. | Stops at the first end, keeping the run length and diff format. |
| Player 1's gold | Fight a network battle involving the first player and let the peer send back the result ([ReceiveHeroTownData](../src/Game/events.cpp)). | The first player's gold from the message is ignored, so the machines can disagree on it. | Takes the gold for every player. The message is unchanged. |
| Adventure control | In a network game let every human but one be defeated, with a computer player's turn just before that human's ([ComputeAdvNetControl](../src/Game/advmgr.cpp)). | The search skips the player after the current one and finds nobody. | Finds that human. Every other position gives the same answer as before. |
| Player names | Supply a 21-character [lobby name](../src/Game/remote.cpp) or [registry name](../src/Game/misc.cpp). | Keeps all 21 characters from the lobby and accepts registry reads up to 31 bytes. | Ends either name after at most 20 characters. The registry write and player fields remain 21 bytes. |
| Chat lines | [Send a chat line](../src/Game/remote.cpp) with at least 127 characters. | The last byte may remain uninitialized. | Terminates each line and includes separators and the final NUL in the display allocation. |
| Popup messages | [Poll a popup](../src/Game/remote.cpp) with a pending abort message and no status pointer. | Attempts to write the flag through a null pointer. | Keeps the message pending and returns without writing a flag. |
| Biographies | [Trade](../src/Game/events.cpp) with a player whose hero has a biography from the map. | Sends an address in the sender's memory, which can crash the receiver. | Sends an empty biography. The receiver keeps its own copy. The size of the message is unchanged. |
| Trade messages | Receive a message that the [trade window](../src/Game/swapmgr.cpp) does not know. | Frees it twice. | Frees it once. |
| Own address | Open TCP/IP while the computer's own name [cannot be looked up](../src/Game/multiplayerwindow.cpp). | Reads through a null pointer. | Leaves out the line with the address. |
| Turn replay | Watch a turn in which a hero dies and another hero of the same player then picks something up ([replay](../src/Game/event_record.cpp)). | Can put the dead hero back on the map without an owner. | Forgets the dead hero as the current one. |

The network preference has room for a full read and its terminator in
memory in both builds. That buffer is never written as a whole to a save
or sent to a peer.

## Drawing

These change pixels only. The [port](porting.md#drawing) always has them
([drawfix.h](../include/ResourceManager/drawfix.h)).

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Shadows in combat | Let stacks [turn, walk or fly](../src/Game/army.cpp) beside others. | A frame restores the old bounds, draws in the old and the new, and draws every neighbour whole over a picture that already shows it. Shadows blend two or more times and turn nearly black, with the bounds' straight edges. | The frame restores all of its bounds from the bare battlefield, and every picture is clipped to them. |
| Changes outside a frame's bounds | Move a stack away from a neighbour, or end a selection. | The neighbour's number moves aside only inside the bounds. A cut number, a strip of an outline or of a tail stays until the next whole frame. | The bounds take in every picture that differs from the one shown. |
| Chat in combat | Receive or let expire a [chat line](../src/Game/drawing.cpp). | Restores the box of the chat and draws all stacks again over the rest. All shadows darken once. An expired line stays until something draws over it. | Restores the whole battlefield. |
| Blasts on walls | Fire a [catapult](../src/Game/army.cpp) at a wall. | Each frame of the blast is drawn over the last one. | Restores the background under each frame. |
| Shots at a close target | Let a shooter or a tower shoot at a [target](../src/Game/cmbtmgr.cpp) less than half a step of its missile away. | The missile has no frame, and the background it never saved is drawn: a rectangle of whatever was in memory, until the next redraw there. | Draws nothing. |
| Earthquake | Cast [Earthquake](../src/Game/spells.cpp) in a siege. | Each frame of the blasts, with every wall and stack, is drawn over the last one. Shadows darken with each frame. A fallen wall is shown only inside its blast. | Each frame is a complete one, and all of it is shown. |
| Spell effects low on the battlefield | Hit a stack in the lowest rows with a tall [effect](../src/Game/drawing.cpp). | The picture runs on into the control panel, and appears when the panel is next shown. | The picture ends with the battlefield. |
| Pictures with one name | Have two of the 23 pairs of DEF files loaded that name different pictures alike, for example `scnrvict.def` and `scnrvl.def`, or `C15spE3.def` and `C15spE11.def`. | The [cache](../src/ResourceManager/resourcemanager.cpp) gives the second file the first one's pictures. | Each file has its own. |
| View World, farthest | Open [View World](../src/ResourceManager/cspriteframe.cpp) at its smallest scale. | A quarter-size shadow or flag run that ends between two samples shifts the rest of its row by a pixel; flags are twice too wide. | Every fourth pixel of the full picture. |
| General RLE drawn as a tile | Draw a sprite of [encoding 1](formats/sprites.md#method-1) through `DrawTile` or `DrawAdvObj`. No installed file reaches it. | Takes the width for the source column. | Draws the part asked for. |
| Bar of spell points | Cast a spell on the map. | The [hero's row](../src/Game/adventuremapwindow.cpp) is shown without its last 16 columns: the bar keeps the points from before. | Shows the whole row. |
| Panels over a stack or hero | With [creature information](../src/Game/combatcontrolsubwindow.cpp) on, rest the pointer on a stack or a hero in combat, then move it away. | The panel puts back what it saved when it appeared: old pictures of the stacks behind it, old shades and old lines of the chat, until something draws there again. | Shows the battlefield as it is now. |
| Hints in the tavern | Point at a hero or a button in the [tavern](../src/Game/townmgr.cpp) of a town. | The line below the window stays empty: the hint is drawn in memory and never shown, until something else shows the whole window. | Shows the hint. |
| Small leftovers | Open the chat's field in combat; end the tactics phase; play in solo mode (`gosolo`) until its dialog opens; point at the buttons of the [game type](../src/Game/gametypewindow.cpp) and [campaign](../src/Game/campaign.cpp) menus. | Six columns of the [log](../src/Game/combatwindow.cpp) stay beside the field, one frame keeps the [phase's shades](../src/Game/command.cpp), a computer's hero lacks its last step behind the [dialog](../src/Game/advmgr.cpp), the outer rows of the first and last button keep their last picture; in the [main menu](../src/Game/mainmenu.cpp) so do those of another language's larger buttons. | Drawn and shown whole. |
| Kingdom overview | Change the page or scroll the [overview](../src/Game/overview.cpp) after two rows of different kinds. | Single pixels of the last page stay beside the rows. | Draws the whole window. |
| Sleep/Wake Hero | Press the [button](../src/Game/adventuremapwindow.cpp), then open the system options, whose shadow lies over the hero's panel. | The message that draws the button draws every widget, the background last. The picture in memory loses the panel, the resources and the marked portrait, and the shadow of the window shows it so. The button to the underground does the same. | Draws the button. |
| Shades beside the grid | Let a [war machine](../src/Game/drawing.cpp) of yours have its turn. | Its hex lies outside the part that the game restores: the shade stays, and grows darker with each turn. | Restores the whole battlefield. |
| Order of stacks | Let two stacks that overlap [change their order](../src/Game/army.cpp) in depth without moving. | The old order stays outside the frame's bounds. | The bounds take in both stacks. |
| Marked hexes | With Show Combat Mouse Hex on, start an animation or change the shaded hexes. | The mark disappears, or restores the hex as it was before the shading changed. | The mark is taken off and put on again around the change. |

## Archive loading

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Archive cleanup | [Open resources](../src/ResourceManager/resourcemanager.cpp) in a disposable install missing the last LOD in its profile. | Keeps previously opened archives open until normal cleanup. | Closes the earlier archives in reverse order. Both paths return the same error to the caller. |

## Campaigns and random maps

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Missing campaign file | [Restart a scenario](../src/Game/kb.cpp), or win one, after its campaign file was removed. | Crashes. | A restart shows an error and returns to the main menu. A win skips the epilogue. |
| Rivers | Generate a map where a river [reaches neither a lake nor the sea](../src/Editor/rmg.cpp). | Can follow a tile it never reached off the map and crash. | Leaves the river out. |
| River mouths | Generate a map with [water at its east edge](../src/Editor/rmg.cpp). | Looks one tile past the edge, at the start of the next row. | Stops at the edge. |
| Starting zones | Choose a number of players for which a template has [too few starting zones with an owner](../src/Editor/rmg.cpp), such as 2SM2i(2) with four. | Counts zones without an owner too. A player can get no town, or the first template is used. | Counts each owner once and picks another template. |
| Roads | Generate a map without any place for a [road](../src/Editor/rmg.cpp) to go. | Reads targets from an empty list. | Draws no roads. |

## Saved games

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Gzip checksum | Start Arrogance and save with empty black market and university lists. Check the [gzip trailer](formats/saves.md#gzip-checksum) with `gzip -t`, then reload in the original game. | A null element buffer restarts the running checksum after the count. | The [game](../src/Game/game.cpp) skips empty element transfers on save and load. Counts and record layouts stay the same. |

## Map editor

| Fix | Trigger | Off | On |
| --- | --- | --- | --- |
| Inactive players | [Save a map](../src/Editor/GameMap.cpp) with fewer than eight players twice. Compare decompressed player records. | Inactive slots can contain uninitialized town flags. | Uses the inactive player's defaults for random town and, in SoD, custom town. Active slots are unchanged. |

## VC6 object lifetimes

Clang always uses the corrected lifetimes. With fixes enabled, VC6 uses
the same paths.

| Fix | Trigger | Off in VC6 | On |
| --- | --- | --- | --- |
| Campaign filenames | Open a [campaign briefing](../src/Game/campaignbrief.cpp) or [restart a campaign map](../src/Game/kb.cpp). | Takes the filename from a temporary string that expires before the header read. | Keeps the string alive through the read. |
| LOD arrays | Call the unused [LODFile::pack](../src/ResourceManager/lodfile.cpp) on an open archive in a scratch directory. | Frees two arrays with scalar delete. | Frees both arrays with `delete[]`. The shipped programs never call the packer. |
| TGA palettes | Read a TGA without a color map using [Victor's palette reader](../vendor/victor-4.11/savetga.c). | Attempts to close a handle even when no palette file was opened. | Closes the handle only on the palette path. |

## Always fixed here

The compilers of the other platforms give the original code of these three
another result, so every build of this branch has the fix.

| Fix | Trigger | Original | Here |
| --- | --- | --- | --- |
| Video loops | Give [either video decoder](../include/Game/smackmgr.h) an empty stem stored separately from the table's empty literal. | Treats the different address as a loop name. | Checks the first character. The 141 built-in descriptors keep the same behavior. |
| Briefing without a choice | Open the [briefing](../src/Game/customcampaign.cpp) of a custom campaign scenario that starts with a choice of heroes. | Reads the player in front of the list for the flags, whatever is there. | Shows the flags of the first choice's player. |
| Random map seeds | [Generate a random map](../src/Editor/rmg.cpp) with water or an underground twice from one seed. | Never sets the first border guard's color, nor the towns allowed in the water it adds. Leftover memory changes the map. | The first border guard has the first color and the added water allows no town. One seed gives one map. |

For invalid reads, inspect the index in a debugger or use a bounds
checker. An out-of-range access can appear to work. A crash is unnecessary
to confirm the difference.
