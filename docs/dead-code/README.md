# Dead code in the game and editors

[Source guide](../README.md) | [All topics](#by-topic) | [Reading the index](#reading-the-index)

A hero steps on a loose artifact. The game has dialogs for a hermit who
demands Wisdom, a soldier who wants Leadership and a merchant who will sell
it. Why does the hero just pick it up?

[RandomizeArtifact](../../src/Game/game.cpp) still rolls a number. For an
ordinary artifact it then replaces that number with zero. The visit code
in [events.cpp](../../src/Game/events.cpp) can handle the other prices, but
this roll can no longer select one.

```text
   Custom settings? ---- yes ---> keep the map's settings
          |
          no
          v
   draw 0..99
          |
          v
     set i = 0        possible branches in the code
          |
          +--------->  0..47   free             <-- always here
                      48..53   Wisdom
                      54..59   Leadership
                      60..79   pay for it
                      80..99   fight a guard if one is available
```

A roll of 90 used to reach guard selection in Restoration of Erathia 1.0
and 1.1. From 1.4 onward this roll leads to a free pickup. Removing the
draw would change the next random outcome. A guard set explicitly by a
map maker is a different case.

## By topic

Each page follows the order of the marked sites in each file. The
links in the first column take you to the comments in the source.
Repeated names identify different sites in that function. You can also
open the file linked in its heading and search for the symbol.

| Topic | Files | Sites |
| --- | ---: | ---: |
| [Map objects and random generation](generator.md) | 3 | 14 |
| [Adventure map and encounters](adventure.md) | 7 | 27 |
| [Combat, spells and AI](combat.md) | 14 | 35 |
| [Game state, heroes, campaigns and scores](world.md) | 15 | 53 |
| [Towns, trading and army management](towns.md) | 8 | 11 |
| [Application, input and windows](windows.md) | 12 | 35 |
| [Multiplayer and lobby](network.md) | 3 | 10 |
| [Graphics, sound, resources and image processing](resources.md) | 12 | 23 |
| Total | 74 | 208 |

The game no longer calls Windows on this branch ([porting](../porting.md)).
[Removed with the platform library](removed.md) lists the unreachable code
that went when those calls moved out of the game.

## Reading the index

Each row describes one marked passage in this source tree. One passage
can cover several variables. A single function can contain more than
one passage. For example, [repaint](windows.md#srcplatformwindowswindowcpp)
logs the paint rectangle only in debug builds. The rectangle still
determines what gets redrawn.

| Source label | Sites | Meaning here |
| --- | ---: | --- |
| Never read | 50 | The stored value does not reach a reader. The call, random draw or constructor producing it may still run. |
| Never called | 85 | There is no live path from the program in question to this routine. Unused routines can call each other. |
| Unused | 22 | A parameter, local, field, object or result has no effective consumer here. |
| Debug only | 25 | Debugging code, checks or supporting declarations disappear from normal play. |
| Redundant | 20 | An earlier operation or test already establishes the same result. |
| Unreachable | 9 | An earlier return, branch or forced value rules out this arm. |

The evidence column records where the passage is supported. **Complete**
means the English Complete build retains evidence of it. **SoD 3.1**
means the earlier Shadow of Death build preserves it and its presence in
Complete's original source remains uncertain. **Other** marks a reconstruction
without either confirmation in Complete or a specific SoD attribution.
All 211 sites are in this tree. Complete confirms 52 of them.
The other 159 could have been removed or compiled away. See
[the version comparison](../versions.md).

## Other ways a feature can disappear

### Luck and its animation

[army::CheckLuck](../../src/Game/army.cpp) clears the result and requires
a controller and positive luck. It rolls from 1 through 24 and succeeds
at or below the smaller of luck and 3. A stack with luck 2 succeeds on
1 or 2. At -2 the game never rolls for a bad strike. Negative luck can
still cancel a positive bonus, appear on screen and affect the
[computer player's estimate](../../src/Game/ai_tactical.cpp).

A successful roll plays the Fortune effect outside quick combat.
[DoLuck](../../src/Game/spells.cpp) contains a separate unused animation
that would bring a rainbow in from a screen edge.

### Switches with no route to the on position

| State | What the inactive path would do | Where to look |
| --- | --- | --- |
| `giDebugLevel` | Add coordinates to right-click text, warn at the start of a turn and allow the computer's route arrows to remain visible. Release startup sets zero. The debug parser accepts `/P` followed by a digit. | [Command line](../../src/Game/kb.cpp), [adventure map](../../src/Game/advmgr.cpp) |
| `giLimitPlayer` | Run just one computer player's turn. Startup clears the limit. | [AI turns](../../src/Game/philai.cpp) |
| `gbLowMemory` | Move the adventure view out of the way while the hero or kingdom screen is open. The flag stays clear. | [Adventure commands](../../src/Game/advmgr.cpp) |
| `DebugShowFPS` | Average 100 frames and print the rate in the chat area. The manager starts with the switch off. | [Drawing](../../src/Game/advmgr.cpp) |
| `gbMPlayer` | Host or join an Mplayer.com TCP/IP session. Normal startup never selects that launch path. | [Network setup](../../src/Game/remote.cpp) |
| `gbKeepAlive` | Host without DirectPlay keep-alives. Only the debug parser handles the switch that clears it. | [Session flags](../../src/Game/kb.cpp) |
| `gbBlackoutPlayer` | Skip the black handover screen between hot-seat players if cleared. The game only writes 1. | [Player change](../../src/Game/game.cpp) |
| `gbGoSoloTest` | Show computer-versus-computer battles in solo spectator mode. The test switch stays off. | [Combat dispatch](../../src/Game/events.cpp) |

### Names and numbers without a normal producer

- The Market of Time has object ID 50, but the shipped object list has no
  template for it and [DispatchEvent](../../src/Game/events.cpp) has no
  visit handler. Creature generators 18 and 19 also lack templates. The
  [map initializer](../../src/Game/game.cpp) asks for a single generator
  if it finds one.
- [Artifact setup](../../src/Game/artifact.cpp) disables IDs 141 through 143
  (Diplomat's Suit, Mired in Neutrality and Ironfist of the Ogre). Pickup
  text alone does not give them a combination recipe or a map sprite.
- Creature slots 122, 124, 126 and 128 have level -1. They drop out of
  normal selection. The arrow tower is a different case. Siege code
  constructs it even though no town recruits it.
- Spell 77 has a Thunderbolt entry. The Thunderbird's post-attack effect
  in [army.cpp](../../src/Game/army.cpp) uses Lightning Bolt. Creature
  abilities also have town weights in the table, but the guild generator
  stops before those rows.
- [Hero biographies](../../src/Game/hero.cpp) have extra rows. The
  campaign portrait can select row 156. The remaining rows, 157 through
  162, have no such reader.

### Rare but reachable

The map editor stops at victory type 10. The game can still win on
types 11 and 12. [NewSMapHeader::Read](../../src/Game/game.cpp) applies
these overrides after reading the map's victory condition. Scenario
numbers below start at one.

| Armageddon's Blade campaign ID in the source | Scenario | Win rule |
| --- | ---: | --- |
| `CAMPAIGN_FESTIVAL` | 3 | Defeat every monster. Normal victory is disabled. |
| `CAMPAIGN_FOOL` | 3 | Survive 112 days. |
| `CAMPAIGN_FIRE` | 1 | Defeat every monster. Normal victory also works. |

Similarly, the [map reader](../../src/Game/mapcell.cpp) converts object
IDs 219, 220, 221, 223 and 230 into other object types before dispatch.
The absence of a matching visit case does not make these objects dead.
A campaign movie loader can have no caller in the game and still be live
in the campaign editor. An unused replay writer does not make previously
saved events unreadable.

## Further reading

The [research survey](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/research/dead-code.md)
also follows the earlier releases. Its separate lists cover
[unreachable branches](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/research/dead-code/unreachable.md),
[unused data](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/research/dead-code/unused-data.md),
[unreferenced routines](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/research/dead-code/sod-and-unreferenced.md)
and [bugs players can encounter](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/research/dead-code/retail-bugs.md).
