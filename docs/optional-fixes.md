# Optional engine fixes

Each [CMake switch](../cmake/options.cmake) defaults to `OFF`. Enabling
one defines the matching C++ macro in the affected targets. See the
[separate disc option](disc.md) for the startup check.
In `nix develop` or with
[`HOMM3_MSVC_DIR` set](../README.md#build-without-nix),
compare two clean build directories and repeat the same trigger in each.

```sh
cmake -S . -B build/original -G Ninja
cmake -S . -B build/fixed -G Ninja -DHOMM3_FIX_TAVERN_SELECTION=ON
cmake --build build/original --target Heroes3
cmake --build build/fixed --target Heroes3
```

Substitute the switch under test and the relevant target. To compare
C++17 builds, use two fresh directories with `-DHOMM3_CXX17=ON`.
To disable it in an existing build,
configure again with `-D<switch>=OFF`. For a direct compiler build,
leave disabled macros undefined. Run from separate copies of the same
save. Use the same switches on all peers because game state and AI
decisions can change.

## Heroes and towns

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_TAVERN_SELECTION` | [Tavern](../src/Game/townmgr.cpp) with only the second offer left. Hover over Hire, click the empty portrait, then hover again. | The portrait can be blank and the hint uses the empty slot. | Both show the remaining recruit when hiring is available. Clicking the empty slot keeps the selection. |
| `HOMM3_FIX_TAVERN_RUMOUR` | In [SetCannedRumour](../src/Game/game.cpp), mark rows 0 and 1 used and roll 1. Also try a fresh table and roll 256. | Marks row 2 but shows row 1. A roll of 256 reads past the table. | Shows the marked row, 2 or 255 respectively, with one draw. |
| `HOMM3_FIX_OVERVIEW_DWELLINGS` | Open [Kingdom Overview](../src/Game/overview.cpp) while owning a Golem Factory or Elemental Conflux. | Opening the window overwrites the dwelling class and uses a single-creature icon. | Keeps the four-creature class and shows its own icon. |
| `HOMM3_FIX_PRISON_OWNER` | [Load a map](../src/Game/mapcell.cpp) containing a prison with a fixed hero and owner −1. | Reads the four bytes before `startingHero` and overwrites them if they encode −1. | Leaves the player array and preceding bytes untouched. The prisoner stays reserved. |
| `HOMM3_FIX_HERO_SCREEN_WIDGET` | Open the [hero screen](../src/Game/hero.cpp) and inspect the first widget access. | Calls `back()` on an empty vector. | Initializes the unused pointer to null. |

## Armies and AI

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_DISGUISE_EMPTY_SLOTS` | [Quick view](../src/Game/quickherowindow.cpp) a hero under Basic Disguise with a gap between stacks. | Compares the empty slot's creature at index −1. | Chooses the strongest occupied stack by AI value. |
| `HOMM3_FIX_HILL_FORT_EMPTY_SLOTS` | Visit a [Hill Fort](../src/Game/hillfortwindow.cpp) with empty slots and an upgradeable stack. Use Upgrade All. | Reads traits for creature −1 and can consult uninitialized upgrade states. | Skips both trait lookups for empty slots and marks them unavailable. |
| `HOMM3_FIX_NECROMANCY_EMPTY_SLOTS` | [AI Necromancy](../src/Game/ai_combat.cpp) after defeating a single stack. | Reads six empty slots at creature index −1. | Uses the defeated stack alone, retaining the usual minimum and cap. |
| `HOMM3_FIX_AI_RECRUIT_SELECTION` | [AI hiring](../src/Game/ai_player.cpp) when only the first offer remains and the AI meets the hiring limits. | A stale second score can skip the first hero. | Evaluates the first hero for hire. |
| `HOMM3_FIX_AI_RESERVE_VALUE` | Inspect [calculate_reserve](../src/Game/ai_player.cpp) with one Castle offering 1 Pikeman, 1 Archer and 4 Archangels. | The Archangels score −30,432 and the AI reserves 160 gold. | Their score is 35,104 and the AI reserves 20,100 gold. |
| `HOMM3_FIX_AI_SINGLE_RESERVE` | Repeat with just 1 Pikeman. | Unsigned subtraction skips the town, reserving zero. | Reserves 60 gold. An empty town still contributes zero. |

## Names and movies

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_CREATURE_NAME_LIMIT` | Pass the table count to [GetArmyName](../include/Game/creaturetype.h) in a release build. | Treats the one-past-end ID as a creature. | Returns an empty string. Applies to the game and both editors. |
| `HOMM3_FIX_EMPTY_LOOP_STEM` | Give [either video decoder](../include/Game/smackmgr.h) an empty stem stored separately from the table's empty literal. | Treats the different address as a loop name. | Checks the first character. The 141 built-in descriptors keep the same behavior. |
| `HOMM3_FIX_FONT_GLYPH_INDEX` | Wrap text containing byte `0xee` from MEDFONT.FNT with [DrawBoundedString](../src/ResourceManager/font.cpp). | For a negative bearing the adjustment can use a negative glyph index. | Looks up the same unsigned byte for the check and the adjustment. |
| `HOMM3_FIX_TEAM_SEPARATORS` | [Show a team](../src/Game/kb.cpp) of three surviving players. | Lists `A, & B, & C`. | Lists `A, B, & C`. One- and two-person teams keep their wording. |
| `HOMM3_FIX_MONSTER_DIRECTION` | Read a [defeat-monster objective](../src/Game/newgame.cpp) with the target near the top or bottom center of the map. | Always describes the middle column as central. | Uses the target's row to distinguish north, center and south. |
| `HOMM3_FIX_GRAIL_DIRECTION` | Get a [Grail location rumour](../src/Game/game.cpp) for the northeast corner. | Uses the column twice, so it says southeast. | Uses both coordinates and says northeast. The roll sequence is unchanged. |

## Multiplayer

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_SAVE_DIFF_BOUNDS` | Compare equal eight-byte buffers in [CountSameBytes](../src/Game/diff.cpp). Also try one shorter buffer. | Reads one byte beyond the shorter buffer or both equal buffers. | Stops at the first end, keeping the run length and diff format. |
| `HOMM3_FIX_NETWORK_NAME_LENGTH` | Supply a 21-character [lobby name](../src/Game/remote.cpp) or [registry name](../src/Game/misc.cpp). | Keeps all 21 characters from the lobby and accepts registry reads up to 31 bytes. | Ends either name after at most 20 characters. The registry write and player fields remain 21 bytes. |
| `HOMM3_FIX_CHAT_TERMINATOR` | [Send a chat line](../src/Game/remote.cpp) with at least 127 characters. | The last byte may remain uninitialized. | Terminates each line and includes separators and the final NUL in the display allocation. |
| `HOMM3_FIX_POPUP_MESSAGE_STATUS` | [Poll a popup](../src/Game/remote.cpp) with a pending abort message and no status pointer. | Attempts to write the flag through a null pointer. | Keeps the message pending and returns without writing a flag. |

The network preference has room for a full read and its terminator in
memory in both builds. That buffer is never written as a whole to a save
or sent to a peer.

## Archive loading

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_ARCHIVE_ROLLBACK` | [Open resources](../src/ResourceManager/resourcemanager.cpp) in a disposable install missing the last LOD in its profile. | Keeps previously opened archives open until normal cleanup. | Closes the earlier archives in reverse order. Both paths return the same error to the caller. |

## Saved games

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_SAVE_VECTOR_CRC` | Start Arrogance and save with empty black market and university lists. Check the [gzip trailer](formats/saves.md#gzip-checksum) with `gzip -t`, then reload in the original game. | A null element buffer restarts the running checksum after the count. | The [game](../src/Game/game.cpp) skips empty element transfers on save and load. Counts and record layouts stay the same. |

## Map editor

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_INACTIVE_TOWN_FLAG` | [Save a map](../src/Editor/GameMap.cpp) with fewer than eight players twice. Compare decompressed player records. | Inactive slots can contain uninitialized town flags. | Uses the inactive player's defaults for random town and, in SoD, custom town. Active slots are unchanged. |

## VC6 object lifetimes

The Clang build always uses the defined lifetime. These switches let
the VC6 build take the same paths.

| Switch | Trigger | Off in VC6 | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_CAMPAIGN_FILENAME` | Open a [campaign briefing](../src/Game/campaignbrief.cpp) or [restart a campaign map](../src/Game/kb.cpp). | Takes the filename from a temporary string that expires before the header read. | Keeps the string alive through the read. |
| `HOMM3_FIX_LOD_ARRAY_DELETE` | Call the unused [LODFile::pack](../src/ResourceManager/lodfile.cpp) on an open archive in a scratch directory. | Frees two arrays with scalar delete. | Frees both arrays with `delete[]`. The shipped programs never call the packer. |
| `HOMM3_FIX_TGA_PALETTE_CLOSE` | Read a TGA without a color map using [Victor's palette reader](../vendor/victor-4.11/savetga.c). | Attempts to close a handle even when no palette file was opened. | Closes the handle only on the palette path. |

For invalid reads, inspect the index in a debugger or use a bounds
checker. An out-of-range access can appear to work. A crash is unnecessary
to confirm the difference.
