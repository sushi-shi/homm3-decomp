# Unused and unfinished mechanics

What the finished game still remembers about ideas that were planned,
started or dropped. This page starts where the [dead code survey](dead-code.md)
stops. It looks at the game's code, its text tables, its picture and sound
archives, the shipped maps and the older releases of the game.

Every find is split in two. "What is there" is what the files prove. "What it
hints at" is our reading, with a confidence: high, medium or low. Where a dull
explanation fits as well, it is named.

"RoE" is Restoration of Erathia, "AB" Armageddon's Blade, "SoD" Shadow of
Death. Row numbers of text tables count from 0. "No program names it" means
that the name is in none of these: the game (RoE 1.0, the RoE demo, SoD 3.1,
Complete) and the map and campaign editors.

## The short version

- **The ninth town was the Forge, and two tables still say so.** The siege
  wall table and the random map template table call the ninth town "Forge".
  The game uses those very rows for the Conflux ([1](#1-the-ninth-town-is-still-called-forge-in-two-tables)).
- **Centaurs were going to throw their spears.** Both Centaurs have a finished
  throwing animation, with an empty hand after the throw, a firing sound and
  missile launch points. In the game they only fight hand to hand
  ([2](#2-centaurs-as-spear-throwers)).
- **Beholders and Gold Golems had a second way to die.** The Beholder's big eye
  bursts, with its own sound. The Gold Golem melts into a puddle. The game
  always plays the ordinary death ([3](#3-special-deaths)).
- **Many upgraded creatures have a "special ability" animation nobody sees.**
  The Minotaur King's horns glow, the Harpy Hag spins, the War Unicorn's horn
  flashes. Seven of them have a sound to go with it that is never loaded
  ([4](#4-special-ability-animations-and-sounds)).
- **The Market of Time was finished far enough to stand on a map.** Its picture
  ships, and one is still placed on the shipped map "Titans Winter". Walking
  into it does nothing ([5](#5-the-market-of-time-stands-on-a-shipped-map)).
- **Angel Wings and the Ring of the Wayfarer were planned as movement
  bonuses**, like better Boots of Speed, not as flight and combat speed
  ([6](#6-angel-wings-and-the-ring-of-the-wayfarer-as-movement-bonuses)).
- **Good luck was a rainbow, and bad luck had a sound.** Both are carried over
  from Heroes II, and neither is ever seen or heard ([7](#7-the-luck-rainbow-and-the-bad-luck-sound)).
- **Stone Gaze had its own effect**: a pair of yellow eyes opening over the
  victim ([8](#8-the-stone-gaze-eyes)).
- **Favorable Winds was to have its own battlefield**
  ([9](#9-a-favorable-winds-battlefield)).
- **A "Neutral Town" was planned as a map object**
  ([10](#10-a-neutral-town-on-the-map)).
- **A second high score list, where a lower score is better**, is complete in
  the game's data ([11](#11-a-second-high-score-ranking)).
- **The functions of SoD that nothing calls hold no new rule.** Those that look
  like game mechanics come from Heroes II, which still uses them
  ([13](#13-functions-nothing-calls)).
- **Players already knew about many of the pictures and sounds**, but we found
  nobody who mentions the tables and the code
  ([14](#14-what-players-already-knew)).

## 1. The ninth town is still called "Forge" in two tables

**What is there.**

- `Walls.txt` gives the siege walls of each town their hit points. Rows 162 to
  180 are the ninth town, and the heading in row 162 is "Forge". The RoE table
  stops after eight towns, so the block was added for the first expansion.
- `Rmg.txt`, the template table of the random map generator, has the heading
  "Forge" over column 66, the last of the "Monsters" columns. The town columns
  of the same table call the ninth town "Elemental" (column 31).
- The game reads both by position. `combatManager::LoadWallTraitsTable`
  ([cmbtmgr.cpp](../../src/Game/cmbtmgr.cpp) line 733) fills one block per town
  type, so the "Forge" block becomes the walls of the Conflux. The random map
  generator reads one monster column per town type from column 57
  (`RMG_TEMPLATE_COLUMN_ALLOWED_MONSTERS`, [rmg.cpp](../../src/Editor/rmg.cpp)
  line 197), so "Forge" decides whether Conflux creatures may guard a zone.
- The heading is skipped, so no player ever sees the word.

**What it hints at.** The ninth town was called Forge when these tables were
made for the expansions, and became the elemental town later. High. Nothing
more is left of it: no creature, building, hero, picture or sound with that
name was found in the text tables, archives and programs checked.

## 2. Centaurs as spear throwers

**What is there.**

- `ccentr.def` and `cecent.def`, the Centaur and the Centaur Captain, contain
  the three shooting animations (groups 14 to 16, `cs_range_*` in
  [csprite.h](../../include/ResourceManager/csprite.h)). They have frames of
  their own, separate from the melee attack. The centaur rears up, throws the
  spear and stands there with an empty hand.
- `CRANIM.TXT` gives both of them a missile launch point (10, -70) and the nine
  missile angles from 90 to -90. Other creatures without a shot have zeros
  there, apart from the Arch Devil.
- `CNTRSHOT.WAV`, a Centaur shooting sound, is in `Heroes3.snd`. The game loads
  a "shot" sound only for shooters, the Ballista, the Master Genie and the Ogre
  Mage (`army::LoadResources`, [army.cpp](../../src/Game/army.cpp) line 332,
  0x43d9f0). So it is never loaded.
- The Centaur is not a shooter in the creature table
  ([creaturetype.cpp](../../src/Game/creaturetype.cpp) line 43), and `CRTRAITS.TXT`
  gives it no shots.

The pictures and the table rows are already in RoE. No RoE sound archive was at
hand to check the sound. There is no spear among the missile pictures.

One trace can still be glimpsed. The moving creature picture in the recruit and
army windows picks a random animation, and each throwing pose has a 1% chance
(`iconWidget::NextRandomFrame`, [iconwdgt.cpp](../../src/Game/iconwdgt.cpp)
line 421, 0x4eb060).

**What it hints at.** The Rampart was to have a first-level shooter. High that
it was started, since art, sound and table rows agree. The attack climax frame
is still 0, so it was dropped before anyone tuned it. High. The idea came from
Heroes II, where Centaurs do shoot.

**Also there.** The Arch Devil has the same launch point and angles in
`CRANIM.TXT`, and the plain Gremlin's `AGRMSHOT.WAV` ships although only the
Master Gremlin shoots. Neither has a shooting animation of its own. They may be
the rest of the same kind of plan, or copied rows and files. Low.

## 3. Special deaths

**What is there.**

- The game's list of creature animations has a number 6, `cs_specdeath`, "special
  death" ([csprite.h](../../include/ResourceManager/csprite.h) line 21). The name
  is original: it is in the Dreamcast symbols and in the SoD 3.1 program. Only
  the two functions that turn names into numbers mention it. Nothing plays it.
- Exactly three creatures have pictures for it, all in RoE already:
  - `cbehol.def` and `ceveye.def`: the big eye of the Beholder and the Evil Eye
    bursts and the tentacles collapse;
  - `cggole.def`: the Gold Golem melts down. In its normal death it breaks into
    pieces.
- `BHDRDETH.WAV` and `EVLIDETH.WAV`, two extra death sounds for the Beholder and
  the Evil Eye, ship next to the ordinary "kill" sounds. No program contains the
  ending "deth".

**What it hints at.** Some creatures were to die in another way in some cases.
High that it was planned. What would have caused it is not recorded. A golem
melting from fire or a strong spell is a guess. The remake VCMI plays it when a
shot kills the stack, which is a guess too. Low. Dull alternative: extra
art that was never asked for.

## 4. Special ability animations and sounds

**What is there.** Animation groups 17 to 19 are called `cs_special_*`. The game
plays them in two cases only: a dragon's breath that also hits the hex behind
the target ([army.cpp](../../src/Game/army.cpp) line 1782), and a creature that
casts a spell (`army::cast_spell`, line 4556, 0x448260). Many creatures that do
neither still have finished frames of their own for it:

| Creature | What the frames show | Own unused sound |
| --- | --- | --- |
| Minotaur King | the horns glow | `MINKSHOT` |
| Harpy Hag | a spinning dance | `HHAGSHOT` |
| War Unicorn | the horn flashes | `WUNCSHOT` |
| Vampire Lord | a glow at the face | `NOSFSHOT` |
| Efreet Sultan | a burst of light | `ESULSHOT` |
| Manticore, Scorpicore | wings and tail raised | `MANTSHOT`, `SCRPSHOT` |
| Zealot | a glow over the hands | |
| Dendroid Soldier | sparkles | |
| Dread Knight, Cyclops King, Efreeti | a separate pose with a glow or flash | |
| Basilisk, Greater Basilisk | the eyes glow | |

The sounds are in `Heroes3.snd`. They are never loaded, because these creatures
are not in the list in `army::LoadResources` (see section 2). The Dragon Fly has
such a sound too (`FDFLSHOT`), but no animation.

**What it hints at.** Upgraded creatures were to show, and perhaps to use, a
special ability as a separate move. High that the art was made for that.
Whether it was an order the player gives or only a picture shown when the
ability strikes is open. Medium. Some of these creatures have a fitting ability
in the game that works without a picture: the War Unicorn blinds, the Vampire
Lord drains life, the Scorpicore paralyzes, the basilisks petrify, the Dendroid
binds. For the Minotaur King, the Zealot and the Cyclops King there is no such
ability in the game.

Not every group counts. The hydras and the Psychic and Magic Elemental reuse
their attack frames, and the Beholders their shooting frames.

**A bug found on the way.** The Faerie Dragon casts without its own sound.
`FAERSHOT` ships in both sound archives, but `army::LoadResources` names only the
Master Genie and the Ogre Mage as casters with a sound. The sound of the spell
itself is still heard.

## 5. The Market of Time stands on a shipped map

The survey already lists the Market of Time (object 50) as a name without
anything behind it. There is more.

**What is there.**

- `AVXmktt0.def` in `H3sprite.lod`, RoE and Complete: a finished, animated map
  picture of three market tents with sparkles, 64x64, 8 frames. No program and
  no text table names it.
- The shipped map "Titans Winter" uses that picture for an object of type 50, at
  column 54, row 102 on the surface. It is there in RoE, SoD 3.0 and Complete.
  RoE 1.0 had one on "Warmongers" as well (38, 61). Later releases took it out.
- `Objects.txt`, the list the editor offers, has no entry for type 50.
- `advManager::DispatchEvent` ([events.cpp](../../src/Game/events.cpp) line 3804)
  has no case for type 50 and no default case. A hero who enters it gets nothing,
  not even a message. The pointer shows the name.

**What it hints at.** The object was in the map editor while the first maps were
made, and was removed before release. High. What it did is not recorded
anywhere. The name and the tents suggest trading something for time, or for
days. Low.

## 6. Angel Wings and the Ring of the Wayfarer as movement bonuses

**What is there.** `Movement.txt` has a block "Item / Artifact Bonuses", the same
in RoE and Complete:

| Row | Item | Bonus | Used for |
| ---: | --- | ---: | --- |
| 2 | Equestrian Gloves | 300 | the gloves |
| 3 | Ring of the Wayfarer | 600 | **Boots of Speed** |
| 4 | Necklace of Ocean Guidance | 1000 | the necklace |
| 5 | Angel Wings | 600 | **nothing** |
| 6 | Stables | 400 | the stables |
| 7 | Lighthouse | 500 | lighthouses and the Sea Captain's Hat |

The rows are read in `initialize_move_constants`
([hero.cpp](../../src/Game/hero.cpp) line 463). The value of the Angel Wings row
is stored (line 500) and never used. The field is called `m_seaCaptainsHatBonus`
in our source, which is a name of ours. In the finished game the Ring of the
Wayfarer gives one point of combat speed (line 5850), and the Angel Wings let
the hero fly.

**What it hints at.** Both artifacts once simply added 600 movement points.
High for the table, medium to high for the plan. Later the ring's bonus went to
the Boots of Speed. The computer player still files the wings under "movement"
([ai_player.cpp](../../src/Game/ai_player.cpp) line 4405), but that also fits
flying.

## 7. The luck rainbow and the bad luck sound

**What is there.**

- `combatManager::DoLuck` ([spells.cpp](../../src/Game/spells.cpp) line 3822,
  SoD 3.1 0x6a5fd0) draws an arc from the top or the side of the screen to the
  lucky stack. It uses the colour mode `BOLT_COLOR_SPECTRUM`: all colours next to
  each other, a rainbow. Nothing calls it. The game shows the Fortune effect.
- `BADLUCK.WAV` (29,060 bytes) ships in `Heroes3.snd` beside `GOODLUCK.wav`. The
  good one is played ([army.cpp](../../src/Game/army.cpp) line 2019). No program
  names the bad one.

**What it hints at.** Good luck was first shown as in Heroes II, with a rainbow.
High. Bad luck was to happen in combat, with a sound. High, together with the
unused message and the computer player's "half damage" that the survey lists.
Dull alternative for the sound: it came along with the other Heroes II sounds.

## 8. The Stone Gaze eyes

**What is there.** `sp13_.def` (117x91, 19 frames, RoE and Complete) shows two
yellow eyes that open and flash. The effects of the creature abilities are
`sp01_` to `sp12_`, and their names run through the alphabet from Age to
Regenerate ([spelldefs.cpp](../../src/Game/spelldefs.cpp) lines 228 to 318).
Number 13 is the next in line, and no program names it. Stone Gaze is the first
creature ability in the spell table (line 190). It has no picture, and borrows
the sound "Paralyze.wav".

**What it hints at.** This is the lost effect of Stone Gaze. "Stone" follows
"Regenerate" in the alphabet, the picture fits, and the slot is empty. High
that it is unused, medium to high that it belongs to Stone Gaze.

## 9. A Favorable Winds battlefield

**What is there.** `CmBkFW.pcx` in `H3bitmap.lod`, SoD 3.0 and Complete, not in
RoE. It has the size of a battlefield, 800x556, and shows a plain grass field
with "Favorable Winds" in big red letters. The game has a list of battlefields
for the special terrains, `CmBkHG` for Holy Ground, `CmBkCF` for Clover Field
and so on ([cmbtmgr.cpp](../../src/Game/cmbtmgr.cpp) line 1623, 0x63d2c8).
`CmBkFW` is not in it. In the game Favorable Winds only makes sailing cheaper
([findpath.cpp](../../src/Game/findpath.cpp) line 181).

**What it hints at.** Favorable Winds was planned as a terrain that can be
fought on, like the other seven new ones. High that a battlefield was planned,
low on what it would have done in combat. Dull alternative: one placeholder was
made for every new terrain before anyone thought about which ones lie at sea.

## 10. A "Neutral Town" on the map

**What is there.** `AVCneut0.def` in `H3sprite.lod`, RoE and Complete: a
placeholder, not a drawing. It is a grid of coloured squares with the words
"Neutral Town", red where the hero cannot walk, yellow for the entrance. No
program and no table names it. The file names of the real towns on the map begin
in the same way (`AVC...`). The survey already found the texts of a tenth town,
`BldgNeut.txt`.

**What it hints at.** A tenth kind of town, belonging to no faction, was planned
far enough to reserve its place on the map. Medium. Dull alternative: a stand-in
for the random town, as The Cutting Room Floor has it, or for a town without an
owner.

## 11. A second high score ranking

**What is there.** The game turns a score into a creature with a table that
climbs from the weakest creature to the best. Right next to it lies a second
table with 62 entries that nothing reads
(`g_highScoreCreatureTableDescending`, [hiscore.cpp](../../src/Game/hiscore.cpp)
line 182, 0x67f3d4). It runs the other way: 9999 is a Halberdier, and 0 is the
best creature. It holds the upgraded creatures of the eight RoE towns.

**What it hints at.** One list was to be ranked by a number that should be
small, such as days. Heroes II ranked its campaigns by days. Medium to high.

## 12. Smaller finds

| What is there | Where | Hint | Confidence |
| --- | --- | --- | --- |
| Yellow placeholder pictures for "Diplomat's Suit", "Mire of Neutrality" and "Ironfist of the Ogre" | `AVA0142.def` to `AVA0144.def`, `H3sprite.lod`, not in RoE | the three unused combination artifacts were to lie on the map | high |
| Pictures "Art 3" and "Art 4" | `AVA0003.def`, `AVA0004.def` | artifacts 3 and 4 are the Catapult and the Ballista: war machines lying on the map | medium |
| Recruit window backgrounds in three sizes | `RECQ160.PCX`, `RECQ320.PCX`, `RECQ480.PCX`; no program names them | one window each for one, two and three creatures, fitting the unused dwellings 18 and 19 | medium |
| Network messages for one dragged artifact, one backpack item and one creature stack | `RS_ARTIFACT_DROP`, `RS_BACKPACK_DROP`, `RS_MONSTER_DROP`, [netmsg.h](../../include/Game/netmsg.h) line 89; never sent | an online trade between two players, sent item by item | medium |
| A music choice "none, CD, MIDI" | `MUSIC_TYPE_*`, [systemoptionswindow.h](../../include/Game/systemoptionswindow.h) line 45, with empty help rows | the music option of Heroes II | medium |
| Multipliers for Logistics, Navigation (up to double) and Archery | [global.cpp](../../src/Game/global.cpp) line 138; never read | the rules of Heroes II, with the same numbers | high |
| 51 heights of a moving wave | [spells.cpp](../../src/Game/spells.cpp) line 4307, 0x6422fc; only the Linux port reads it | a screen ripple effect | medium |
| The skill of the tower archers is read, then ignored | [cmbtmgr.cpp](../../src/Game/cmbtmgr.cpp) line 2260 | left from Heroes II, where the hero's attack skill and the target's defense count for towers | high |
| The "Attributes" column, for reference only, calls Hell Hound and Cerberus flyers | `CRTRAITS.TXT`; no program checked treats them so | they flew at some point before release | medium |
| "max is 3" for wall hit points, while all walls have 2 | `Walls.txt` row 1; the wall lists have room for more | tougher walls for some towns | medium |
| A crypt picture in the style of the campaign stills | `CslReS5a.pcx`; no program names it | a campaign scene that was cut | medium |
| Pictures for nearly every artifact and spell in the campaign bonus style | `BoArt000.pcx` to `BoArt126.pcx`, `Bo01SumB.pcx` and on, AB archive | any artifact or spell as a campaign start bonus | medium |
| A water wheel for the Fortress town screen, 34 frames | `TBFRWTRW.DEF` | a building that was dropped or redrawn | medium |
| A mine lying on snow and its explosion | `SGTWMTA.def`, `SGTWMTB.def` | older art for the Tower's mines; the game uses the Land Mine art | high |
| Older map pictures: a red-roofed manor, a red obelisk, a pagoda, older Fortress and Inferno towns, a second Angel dwelling | `AvXThrn.def`, `AvXOblR.def`, `AvArtif.def`, `AVCftrc0.def`, `AVCinfc0.def`, `AVG2ang0.def` | replaced art; the manor and the pagoda match no known object | low |
| An unused effect "Poof", a puff of smoke | `poof.def`, [spelldefs.cpp](../../src/Game/spelldefs.cpp) line 317 | a creature or object that vanishes | low |
| Sounds with Heroes II names | `ARMGEDN`, `COLDRAY`, `COLDRING`, `DRGNSLAY`, `MIRRORIM`, `LICHATK2`, `TELPTIN` and others in `Heroes3.snd` | carried over, not planned spells | high |
| RoE's help table already has a "Custom Campaign" button | RoE `Help.txt`; the RoE game has no such button | custom campaigns were planned for the first game | medium |

## 13. Functions nothing calls

SoD 3.1 was built without optimization, so it still contains the functions that
nothing calls. Complete dropped them. Our source has them all: about 1,300, most
of them tiny or made by the compiler, and 182 of more than 26 bytes. The
[survey](dead-code.md#1-functions-nothing-calls) lists the notable ones. Do any
hold a mechanic that was planned for Heroes III?

**No.** The ones that look like game rules are left over from Heroes II, and
there they are in use:

| Function | What it does | What Heroes II uses it for |
| --- | --- | --- |
| `armyGroup::DamageGroup` | every soldier has the given chance to die; one of the first stack is spared | battles of the computer player, which are calculated and not fought: the winner loses that share of the army |
| `playerData::BuildingsOwned` | counts a player's towns that have a building | the computer player values a dwelling 5% less for each one it already owns |
| `hero::GiveRandomArtifact` | a random artifact, or 1000 gold when none is left | rewards after guarded places and from the Daemon Cave |
| `combatManager::CombineGroups` | moves one army into another | a hero in a castle under attack adds the garrison to their own army |
| `combatManager::DoLuck` | the rainbow | good luck ([7](#7-the-luck-rainbow-and-the-bad-luck-sound)) |
| `army::Strength` | fight value of a stack | the computer player's choices in combat |
| `army::GetBestDirection` | the best of the six directions to a target | walking and flying to an attack |
| `game::GetSideDesc` | "You and your ally ..." | the description of a scenario with alliances |

Heroes III replaced each of them with other code. Its computer player simulates
a battle, for example, instead of rolling for each soldier.

These have no counterpart in Heroes II, and hint at little:

| Function | What it does | Hint | Confidence |
| --- | --- | --- | --- |
| `game::record_player_death` | records that a player is out, for the replay of the other players' turns | the replay was to show it | high |
| `combatManager::DrawCreatureAlpha` | draws a creature see-through on the battlefield | an effect such as a ghost or a clone; none uses it | low |
| `Bitmap16Bit::GrabAndBlur` | copies a part of the screen and blurs it | a blurred background, for example behind a window | low |
| `CNetPlayerHandler::SetComputer` | gives a person's seat in a network game to the computer | a choice for the host before the game | medium |
| `hero::reset_artifacts` | takes all artifacts but the spell book and the catapult | a hero who starts the next scenario of a campaign without them | low |

The rest are helpers for drawing, files, windows, network and the random map
generator.

## 14. What players already knew

Compared with the page [Unused Content](https://heroes.thelazy.net/index.php/Unused_content)
of the Heroes 3 wiki, with search results from
[The Cutting Room Floor](https://tcrf.net/Heroes_of_Might_and_Magic_III:_The_Restoration_of_Erathia/Unused_Graphics_&_Animations)
and [The Heroes Round Table](https://www.celestialheavens.com/forum/topic/11233),
and with VCMI's [list of animations](https://github.com/vcmi/vcmi/blob/develop/docs/modders/Animation_Format.md),
in December 2026.

**Known:** the throwing Centaurs, the special deaths, the special ability
animations with their sounds, the Market of Time and its place on the two maps,
the Stone Gaze eyes, bad luck and its sound, the Favorable Winds battlefield, the
"Neutral Town" picture, the three combination artifacts, the placeholder war
machines, the Fortress water wheel, the red obelisk, the Faerie Dragon's sound,
the two victory conditions the editor lacks, and the artifacts that had a price in
RoE.

**Not found:** "Forge" as the heading of the ninth town in `Walls.txt` and
`Rmg.txt`, the +600 movement of the Angel Wings and the Ring of the Wayfarer, the
second high score table, and the functions in section 13. A search can miss a
forum post, so "not found" does not mean that nobody noticed. The other finds
were not looked up.

## 15. Looked at, nothing there

- **Videos.** All 180 videos in both archives are named by the game's tables.
- **Hidden creature abilities.** The creature flags of RoE 1.0, the demo, AB 2.0
  and Complete were compared. No unreleased ability hides there.
- **Missile pictures.** Every one is used, and there is no spear.
- **Other "shooting" animations.** Angels, Wights, Wraiths and Hydras have them
  too, but every frame is a copy from the melee attack.
- **The cheat menu and the editors' menus and dialogs.** Nothing beyond what the
  survey lists. A quick read of the editors' menus and texts found no cut
  options.
- **Town hall backgrounds per town** (`TPTHBK..`). The same picture in several
  files.
- **`Serial.txt`**, `CrGenerc.txt` and `objtmplt.txt`. Test and sample data.

Not searched: the Dreamcast, Linux and Mac picture archives, the fields of the
map format that the game reads and ignores, and the contents of the campaign
files.
