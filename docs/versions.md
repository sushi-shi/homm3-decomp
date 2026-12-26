# Shadow of Death and Complete

[Source guide](README.md) | [Dead code](dead-code/README.md) | [Formats](formats/README.md)

There are two different steps between **Shadow of Death 3.1** and
**Complete 4.0**. Many changes had already shipped with English Shadow
of Death 3.2. A smaller group, including the arrow tower damage fix,
first appears in Complete among the Windows builds compared here.

The engine in Complete is based on 3.2. Its product name, its engine
version, the rules selected for a particular map, and the numbers stored
in maps and saves answer different questions. In particular, both games
can read a Shadow of Death map with file version 28.

```text
                            English Windows releases
                       SoD 3.1    SoD 3.2    Complete 4.0

   tower vs shield       divide     divide      multiply
   ballista estimate     divide     divide      multiply
   Conflux Grail         all *      Wisdom      Wisdom
   AB spell byte FF      error      empty       empty
   misc. page button     page 0     page 1      page 1
   AB install probe      yes        yes         no
   initial audio         mono       mono        stereo

   * All enabled spells, for a hero who can use the guild.
```

[Only in Complete](#changes-first-seen-in-complete) |
[Already in 3.2](#changes-already-in-shadow-of-death-32) |
[Chinese 3.1](#the-simplified-chinese-31-build) |
[Shared behavior](#shared-behavior)

## Changes first seen in Complete

### Siege damage and computer targeting

Suppose an arrow tower rolls 30 damage and the defender's protection
multiplier is 0.75. Ignore other modifiers for this example.

```text
                       raw      protection      before truncation
   SoD 3.0/3.1/3.2     30    /     0.75      =        40
   Complete            30    *     0.75      =        22.5
```

The tower sums a roll of 2 to 4 per archer. In SoD, improving the
defender's protection can make the tower hit harder. Complete uses
the multiplier in the same direction as a creature attack.

Two separate places matter. [KeepAttack](../src/Game/cmbtmgr.cpp)
determines actual tower damage. Both passes of
[ChooseBallistaTarget](../src/Game/ai.cpp) make the same change to the
computer's estimate of a ballista shot. It can change which stack gets
picked. That second change concerns the choice of target.

### Installation, video and sound

| Input or event | Shadow of Death, including 3.2 | Complete |
| --- | --- | --- |
| [Startup](../src/ResourceManager/gamecontext.cpp) | Starts with SoD features. Also enables Armageddon's Blade (AB) content if all five files below are present. | Starts with all four feature bits set. The probe has an empty body. |
| [Opening videos](../src/Game/kb.cpp) | Plays IDs 28 and 29. | After both succeed, also plays ID 30 framed by `introrim.pcx`. |
| [Menu and campaign backdrop](../src/Game/kb.cpp) | Opens video 33 at y = 370. | Opens it at y = 0. |
| [Initial sound request](../src/Platform/Windows/Sound.cpp) | 22050 Hz, 16-bit mono. | 44100 Hz, 16-bit stereo. A later override can change this. |
| [Credits](../src/Game/smackmgr.cpp) | Allows Bink in 3.1 and 3.2 if preferred and supported by the installation. | The video table selects Smacker even when Bink is preferred. |
| [About box and version resource](../src/Game/heroes3.rc) | The 3.1 dialog and strings identify Shadow of Death 3.1. The numeric 3.1 resource still says 3.0.0.0. | The dialog identifies Complete 4.0 and the numeric resource says 4.0.0.0. |

The five names checked by the SoD installation probe are
`h3blade.exe`, `data/h3ab_bmp.lod`, `data/h3ab_spr.lod`,
`data/h3ab_ahd.snd` and `data/h3ab_ahd.vid`. The first missing file
ends the probe. This check is separate from looking for a game disc.

## Changes already in Shadow of Death 3.2

In the following cases, English SoD 3.2 and Complete agree. Follow
the linked functions to see the later rule in this tree.

### Spells and hero selection

- **Conflux Grail.** A hero with a spellbook visits a Conflux with a
  Mage Guild and the Grail. In 3.1 the Grail gives the hero every
  enabled spell. [GiveSpells](../src/Game/town.cpp) in 3.2 also checks
  `spell level < Wisdom rank + 3` and excludes Titan's Lightning Bolt.
  Without Wisdom the highest level is 2. At Basic, Advanced and Expert
  it is 3, 4 and 5 respectively. The ordinary guild loop is separate.
- **Second cast in one round.** In 3.1 the hero-tent command checks
  the already-cast flag after closing the book. Neither the book nor
  the casting routine checks it at entry. In 3.2 both
  [ViewSpells and InitiateSpell](../src/Game/spells.cpp) check it first.
  The former returns no spell without opening the window, the latter
  returns without casting. The debug override can suppress these checks.
- **Choosing a hero without a player.** In 3.1, passing -1 to
  [GetNewHeroId](../src/Game/game.cpp) can index outside the eight-player
  availability mask. Both the count and the selection pass in 3.2
  recognize -1 and accept unallocated heroes without testing a player bit.
- **A placed AB hero with no spells.** The one-byte override in
  [readHeroData](../src/Game/mapcell.cpp) has two different sentinels.
  The error in 3.1 is visible when loading an AB map, even though the
  running game is SoD. See [the hero record](formats/objects.md#heroes-and-prisons).

```text
   AB byte   signed    SoD 3.1                  SoD 3.2 and Complete
     FE        -2      keep starting spells      keep starting spells
     FF        -1      set bit -1 (range error)  clear spells, set no bit
     00..45    0..69   keep only this spell      keep only this spell
```

### Artifacts, lobby and saved games

| Case | 3.1 | 3.2 and Complete |
| --- | --- | --- |
| [Equip the final piece of a combination](../src/Game/hero.cpp) | Checks for assembly after successful equipment in any game type. | In a Restoration of Erathia (RoE) or AB game, skips both the offer and the assembly mark. |
| [Fifth miscellaneous slot](../src/Game/hero.cpp) | Accepts the nineteenth equipment slot ([index 18](formats/tables.md#artifacts)) even under the older rules. | Rejects that slot in a RoE or AB game. |
| [Kingdom overview](../src/Game/overview.cpp) | The equipment and miscellaneous buttons both select page 0. The highlight can change while the same nine items remain. | Stores page 0 or 1 according to the button and rebuilds the overview. The old single-row update has [no caller](dead-code/towns.md). |
| [Lobby handshake](../src/Game/singleselectionwindow.cpp) | Accepts equal versions and the 1.3 / 3.1 pair. | Also accepts any pairing within 1.4 / 3.2 / 4.0. The two groups remain separate. Both checks accept a local version string that sorts before 1.0. |
| [Icon for a saved campaign](../src/Game/singleselectionwindow.cpp) | Uses the scenario map's format. | Uses the campaign's edition. A campaign can contain a map from another edition. |

The [AI's garrison evaluation](../src/Game/philai.cpp) also changed
order. For its own fixed garrison the old path returned zero at the
removability test. The later path falls through to the same-team test
and returns zero there. This is a different route to the same valuation.

## The Simplified Chinese 3.1 build

The Chinese 3.1 executable preserves useful earlier code. It was also
built with debugging enabled. Comparing it to English 3.1 before comparing
it to Complete separates a change of edition from a change of language or
build settings. The links below point to the English implementations.

### Text, windows and messages

| Area | Chinese 3.1 | English releases |
| --- | --- | --- |
| [Fonts](../src/ResourceManager/font.cpp) | Loads 12 by 12 and 24 by 24 HZK glyphs and reuses a saved 16-pixel font for 20-pixel requests. The loading constructor leaves the new payload-size field unset. | Loads the requested font and records the size. |
| [Measuring and drawing](../src/ResourceManager/font.cpp) | Consumes a second byte for double-byte characters. A pair selects a glyph in a 94-column table. Some loops use `>= A0` and others `> A0` (hex). | Measures and draws individual bytes. The drawing code uses bearings to place characters and can back up to a space to wrap. |
| [Text entry](../src/Game/textntry.cpp) | LineLength adds two to the count and the non-scrolling edit subtracts two. | Compares the count directly. The limit agrees for the same breaks, though wrapping can yield different breaks. |
| [Normal dialogs](../src/Game/kb.cpp) | Starts at 612 by 356 and uses those minimum dimensions. The longest-word helper returns 300. A quick view without icons can start with an unset width. | Starts at 256 by 128, sets the initial icon width to 40 and measures the words. The frame contributes 60 pixels of height. |
| [Text widgets](../src/Game/textwdgt.cpp) | Can narrow a label that reaches the right edge to `800 - 2 * left` when positive. | Passes the widget's own width. |
| [Scholar exchange](../src/Game/events.cpp) | Puts the teacher before the verb and the learned spells. | Lists the learned spells before the teacher. |
| [Monster recruitment](../src/Game/events.cpp) | Passes the actual count to the creature name lookup in the plural dialog. | Passes 2 to request the plural. Both display the actual quantity, and one creature uses a separate dialog. |
| [Startup and Help](../src/Game/kbwin.cpp) | Localizes the instance and window names. Help contains About. The debug title adds the build date and time. | The Help menu also opens the online manual. |

The Chinese text changes reach beyond resource tables. For example, the
[generator](../src/Editor/rmg.cpp) writes a localized map name and
description, and the game has translated network, event and startup
messages in the executable itself. The [force feedback](../src/Platform/Windows/ForceFeedback.cpp)
library also differs. Chinese 3.1 uses IFC 2.1, the English games use
IFC 2.0.3. The game-level calls serve the same purpose.

### What the comparison cannot decide

These differences were observed in the Chinese executable. English
SoD 3.1 already agrees with Complete on the main behavior. A Chinese
release build or an English debug build from the same time would help
determine the reason.

- The [adventure](../src/Game/adventuremapwindow.cpp) and
  [combat](../src/Game/combatwindow.cpp) chat handlers call their code
  scanners without the intervening multiplayer check. This says what
  the handlers do once reached. It does not show that every session
  reaches them.
- [DoNormalDialog](../src/Game/kb.cpp) can reset out-of-bounds horizontal
  dimensions to x = 16, width = 768 and center a quick view. English
  builds pass the original dimensions through.
- [DirectDraw copies](../src/Game/wingraph.cpp) distinguish a busy
  surface from other unexpected failures in the Chinese build. English
  versions retry a lost surface and return for other errors.
- [Opening the adventure screen](../src/Game/advmgr.cpp) can reuse the
  existing menu handles in the Chinese build. The English release reloads
  the menu appropriate to multiplayer or the single-player cheat setting.
- The Chinese [icon painter](../src/Game/iconwdgt.cpp) rejects negative
  frames. Its [window redraw](../src/Game/window.cpp) disables the mouse
  during the widget walk. A debug origin for either check remains possible.
- The [AI attack-boost calculation](../src/Game/ai_tactical.cpp)
  multiplies the target value by duration before scaling by
  `sqrt(increase) - 1` in the Chinese build. The English calculation
  scales first. The order can affect rounding. A rule change has not
  been established.

## Shared behavior

Several tempting differences disappear when the inputs are held fixed.

- A [witch hut](../src/Game/game.cpp) starts from its own skill mask
  (all skills if empty), drops skills disabled by the map, then picks a
  surviving bit. Neither game draws freely from all skills on a restricted
  map.
- A [crossover hero](../src/Game/customcampaign.cpp) keeps a custom
  biography. Both games choose the latest completed scenario for a
  crossover slot by completion order.
- Before [save format 28](formats/saves.md), both readers copy seven
  legacy campaign completion flags and leave the eighth clear.
- The [command-line parser](../src/Game/kb.cpp) has debug-only cases
  for `/P` and `/K`. English SoD 3.1 already omits them in release
  builds. See [the inactive switches](dead-code/README.md#switches-with-no-route-to-the-on-position).
- The original disc check is separate from changes made to particular
  distributed executables after linking. A copy that skips the check
  does not establish a different rule in the source.

For the comparison by executable, including the English controls,
unresolved cases and differences confined to compiler output, see the
[version notes in the reconstruction project](https://github.com/sushi-shi/homm3-decomp/blob/ba56ccc28f2f331806f9fcdaf5581996b15f21dc/docs/versions/sod-3.1-chs.md).
