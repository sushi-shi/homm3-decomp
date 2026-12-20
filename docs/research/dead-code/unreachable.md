<!-- Full working notes behind ../dead-code.md (lane DC, 2026-12-10). -->

# Unreachable branches in retail Complete (survey item 2)

Method: source reading of the reconstructed C++ (byte-exact or near-exact
for every function cited), writer searches over `src/Game` + `include/Game`,
and for every "never written" claim a raw scan of the pinned retail
`HEROES3.EXE` `.text` for the global's absolute address (opcode byte before
the address tells read `a1`/`8b`/`39` from write `a3`/`89`/`c6 05`/`c7 05`).
SoD 3.1 comparisons read the unoptimized Chinese build
(`versions/sod-chs-2000/Heroes3.exe`) by address; nothing was executed.

Confidence: **high** = writer scan of retail bytes plus source; **medium** =
source only (member fields, which a raw address scan cannot find).

## A. Debug features with no way to switch them on

### A1. `giDebugLevel` - the whole "debug level" feature (high)

`giDebugLevel` (0x6989c8, `src/Game/global.cpp:109`) has exactly one writer
in retail: `mov [0x6989c8], ebx` at 0x4f06bc inside `InterpretCommandLine`
(0x4f0690, `src/Game/kb.cpp:1913`), which sets it to 0. Every reader is
therefore dead on its non-zero arm:

| Function (VA) | Source | What it would do |
| --- | --- | --- |
| `advManager::QuickInfo` (0x4137c0) | advmgr.cpp:6963 | append `"\n\nX: %3d - Y: %3d - Z: %3d"` (map coordinates) to every right-click info popup |
| `advManager::StartLocalPlayerTurn` (0x419e00) | advmgr.cpp:8759 | once per game, pop up GENRLTXT row 333 "Someone has their debug level set!" (the twin of the reachable row 332 "Someone is cheating!") |
| `advManager::HideRoute` (0x419300), inlined into `DoAdvCommand`, `ProcessKeyPress`, `ProcessSelect`, `ProcessDeSelect`, `SetTownContext`, `SetHeroContext`, `ShowRoute` (19 retail read sites) | advmgr.cpp:8340 | keep the green movement-path arrows alive on an AI player's turn while `giShowComputerRoute` is set; `philAI` sets that flag to 1 just before each AI hero move (philai.cpp:726) and 0 after (philai.cpp:2176) - i.e. "watch the computer's planned routes" |
| `oldmain` (0x4ee3e0) | kb.cpp:1070-1073 | level > 0 enables `GlobalTimer`; level >= 9 skips `CheckMem` |

**SoD 3.1 could set it.** The /Od build's `InterpretCommandLine`
(od 0x58f330) has a `switch` over 'I'..'S' with five live arms (jump table
0x58f5ed, index table 0x58f605): `/I<d>` intro, `/N...` NWCGRAIL, `/S<d>`
sound, **`/P<d>` stores the digit into od 0x825bd0**, and **`/K` clears the
byte at od 0x810adc**. Od 0x825bd0 is read by SoD's `QuickInfo`,
`HideRoute`, `StartLocalPlayerTurn` and `oldmain` (od 0x439d1b, 0x43f172,
0x440475, 0x58c837/45) - the four giDebugLevel readers above - so
`/P<digit>` was the debug-level switch. Complete's switch keeps only I, N, S
(source and retail agree). The usage text (GENRLTXT 444) only ever
documented `/S0` and `/I0`. Cut debug feature.

### A2. `/K` - DirectPlay keep-alive switch (high)

The SoD `/K` byte (od 0x810adc) is read only by
`TMultiPlayerWindow::HostSession` (od 0x5c0b20). Complete's counterpart is
`gbKeepAlive` (0x681628, `multiplayerwindow.cpp:119`, initialized `true`),
read in `HostSession` (0x50fab0, multiplayerwindow.cpp:1033) to OR in
`DPSESSION_KEEPALIVE`. With the switch gone nothing writes it; the
"host without keep-alive" path is dead. Debug/network leftover.

### A3. `giLimitPlayer` - run the AI for one player only (high)

`giLimitPlayer` (0x6994f0, kb.cpp:95) is written only by
`InterpretCommandLine` (0 at 0x4f06c8). `philAI::DoAI` (0x525e80,
philai.cpp:2139) tests `if (!giLimitPlayer || whichPlayer == giLimitPlayer)`
around the whole AI turn; non-zero would make every other computer player
skip its turns. Already dead in SoD 3.1 (od 0x826d48 is only zeroed there
and read by `DoAI` od 0x5e61c0). Debug leftover.

### A4. FPS counter (medium)

`advManager::DebugShowFPS` is written only `false` in `advManager::advManager`
(advmgr.cpp:547). `advManager::CompleteDraw` (0x40f3f0, advmgr.cpp:4154)
would average 100 frame times and print `"FPS: %10.2f"` into the chat line.
Its sibling `DebugViewAll` IS reachable (cheat menu "View enemy towns").
Debug leftover.

### A5. Low-memory mode (high)

`gbLowMemory` (0x699560, kb.cpp:213) has four retail reads and no writer.
`advManager::DoAdvCommand` (0x407b80, advmgr.cpp:1148-1153, 1761-1776)
would move the adventure "environment origin" off-map before opening the
hero screen / kingdom overview and restore it afterwards (frees the
adventure-map sound/graphics environment). Dead configuration path.

### A6. AI "negative resources" warning (reachable only on an internal error)

`type_AI_player::end_turn` (0x428dd0, ai_player.cpp:643-653) shows an
English, untranslated dialog `"Warning!  AI player has %i %s.\n"` when the
AI ends its turn with a negative stock. The AI spending code should never
let that happen, so this is an assert-style debug check left in release,
not a branch the data can provably never take. Confidence that players
normally never see it: medium.

### A7. Logging compiled out (high)

`CLogFile::Log` and `InitLogFile` (include/Game/remote.h:84-89) are empty
in both release builds, so every `logFile.Log("We are the MPlayer host.")`,
`"We were launched by a DirectPlay lobby!!!"` etc. is dead text (the format
strings are still in `.rdata` because the call sites pass them).

## B. Multiplayer / hotseat paths with no trigger

### B1. Mplayer.com launch (high)

`gbMPlayer` (0x699550) and `gbMPlayerHost` (0x699551), kb.cpp:205-206: the
only retail write is `mov byte [0x699550], 0` at 0x4f06af
(`InterpretCommandLine`); `gbMPlayerHost` has no writer at all. So:

- `TestIfLobbyLaunched` (0x555920, remote.cpp:1805) never returns early,
- `LobbyLaunchConnect` (0x555ef0, remote.cpp:1917) never calls
- `HandleMPlayerLaunch` (0x555aa0, remote.cpp:1839), which would force
  TCP, then either host an `"MPlayer Session"` (4..8 players) or enumerate
  and join one - the integration with the Mplayer.com online service.

Same in SoD 3.1 (od 0x826da8 only zeroed). Cut network feature.

### B2. "No blackout between hotseat turns" (high)

`gbBlackoutPlayer` (0x6993dc) is written three times, always 1
(kb.cpp:1921, advmgr.cpp:753, 773; retail 0x4f06a2, 0x40758b, 0x407645).
The `!gbBlackoutPlayer` early return in `game::WaitForPlayer` (0x4ca840,
game.cpp:8518) and the `gbBlackoutPlayer &&` test at game.cpp:7068 can never
skip the black "Player X's turn" screen. Leftover option (no switch in SoD
3.1 either).

### B3. CD-ROM-missing warning (high)

`SetupCDRom` (inlined into `oldmain` 0x4ee3e0, kb.cpp:742) shows GENRLTXT
249 only `if (giTCPHostStatus)`; `giTCPHostStatus` (0x6976dc) has one retail
read (0x4ee4e1) and no writer. The message is never shown - which is as
well, since its text is Heroes II's: "Unable to access CD-ROM Drive.
Without a CD-ROM drive and a Heroes 2 CD-ROM you will only be able to play
as the guest in a multi-player game." Leftover.

### B4. Network message handlers (checked: none dead)

Every `RS_*` case in `CAdvMgrNetMsgHandler::handleNetMsg` (advmgr.cpp:284)
and `CNetMsgHandler::HandleNetMsg` has a constructing sender: e.g.
`CGiftMsg`/`CGiftRequestMsg` from `type_AI_player::make_gift`
(ai_player.cpp:752/776) and tradpost.cpp:3359, `CTradeRequestMsg` from
events.cpp:4722, `CNormalWinMsg` kb.cpp:3114, `CPlayerActiveMsg`
remote.cpp:1283. No orphan handler.

Related oddity (reachable, no mechanic): when an allied AI with a
Marketplace is short of a resource, `make_gift` (0x429110,
ai_player.cpp:770-800) shows "%s would appreciate a gift of %s" (GENRLTXT
360/361) to its human ally, locally or over the network
(`HandleGiftRequestMsg` 0x406a20). Nothing lets the human answer: the
request is display-only. The reverse direction (AI gives surplus) is real.

## C. Gameplay switch arms and values nothing can produce

### C1. Gosolo "watch AI battles" (high)

`gbGoSoloTest` (0x691208, adventuremapwindow.cpp:45) has a single retail
reference, the read at 0x4ad56c in `advManager::DoCombat` (0x4ad470,
events.cpp:5799): `if (gbGoSolo && gbGoSoloTest) replay = true;`. With
`replay` true, a battle between two computer-controlled sides would be
fought on the combat screen instead of being resolved by
`AI_quick_combat`. Nothing sets it, so in "gosolo" mode (the chat command
that hands your side to the AI, adventuremapwindow.cpp:279) AI-vs-AI battles
are always auto-resolved. Cut debug/spectator feature.

### C2. Victory conditions 11 and 12 (high; reachable, not authorable)

`eVCDefeatAllMonsters` (11) and `eVCSurviveTime` (12)
(`include/Game/conditiontype.h:43-44`) are fully implemented:
`VictoryConditionStruct::CheckForDefeatedMonsterWin` (0x5f2390) scans the
map for any remaining monster, `checkForTimeSurvival` (0x5f2810) wins when
`get_current_turn() > m_numDays`, the map reader reads them
(`NewSMapHeader::readVictoryCondition` 0x4c3200, game.cpp:5416-5422) and kb.cpp
2806/2817 describe them. But the map editor's condition classes stop at
`TVCTransportArtifact` (10) (`include/Editor/VictoryCondition.h:20-30`); the
game only produces 11/12 by hard-coded overrides in `NewSMapHeader::Read`
(0x4c4390, game.cpp:6021-6042) for three Armageddon's Blade campaign
scenarios: `CAMPAIGN_FESTIVAL` map 2 (defeat all monsters, normal victory
off), `CAMPAIGN_FOOL` map 2 (survive 112 days), `CAMPAIGN_FIRE` map 0
(defeat all monsters, normal victory on). A hand-edited .h3m with condition
byte 11/12 would work. Hidden mechanic.

### C3. Market of Time (high)

Object type 50 `MARKET_OF_TIME` (adventureobjecttype.h:66) is named in
ObjNames.txt row 50 ("Market of Time"), but `Objects.txt` (H3bitmap.lod) has
no template of type 50, `advManager::DispatchEvent` (0x4a84f0) has no arm
(its index table 0x4aa95c sends 50 to the default), and no game or editor
code references the value. Cut object. (Also no template/arm: 1, 40
(unnamed), 18/19 `CREATURE_GENERATOR_2/3`: `game::RandomizeEvents`
0x4c0cc0, game.cpp:4669-4688 has a developer MessageBox "CREATURE_GENERATOR_2
found at X:%03d ... Please replace it with the appropriate single
generator." for these, unreachable with shipped templates.)

Checked and NOT dead: the SoD variant templates 219 (garrison), 220
(abandoned mine), 221 (snow trading post), 223 (cursed ground) and 230
(magic plains) have no `DispatchEvent`/`readObject`/`get_special_terrain`
arms, but `NewfullMap::readObjectType` (0x503780, mapcell.cpp:3735)
rewrites every template's type through `akAdvObjectTypeTraits[].m_baseType`,
and objnames.cpp:47 maps {219->33, 220->53, 221->99, 223->21, 230->46}, so
they behave as the base objects.

### C4. Cheat-menu arms with no menu item (high)

`HandleAppSpecificMenuCommands` (0x4f4350, kb.cpp:3720) is reachable only
with `/NWCGRAIL` in single player. Arms that no menu resource can send
(menus 111/113 in `src/Game/heroes3.rc`):

- `APP_MENU_COMBAT_ORDINAL_B79E` (47006): an empty `case` - a removed combat
  cheat whose id stayed in the switch.
- Free artifacts accept 45000..45143 but the menu lists only 0..126 (and
  skips 1 Spell Scroll, 3 Catapult): Vial of Dragon Blood, Armageddon's
  Blade, all SoD combination artifacts (129..140) and the three disabled
  artifacts (141..143) are handled but not offered - the menu is RoE's.
- Free creatures accept 41000..41144; the menu skips 122/124/126/128 (the
  four unused creature slots).
- Spells accept 46000..46100; only 46000..46009 exist.

Menu items that work (for completeness): Free resources, View entire map,
View enemy towns (`DebugViewAll`), Extra hero mobility (299999 points),
Win/Lose game, all spells, secondary skills, and in combat: Disable
spellcasting limit, Show hidden objects, Show blocked hexes, Place all
obstacles, Current player wins/loses now. In multiplayer
`StartLocalPlayerTurn` (advmgr.cpp:763) always loads the plain menus.

### C5. Smaller dead arms found while reading

- `combatManager::choose_creature_spell` (0x420d20, ai.cpp:1401): the
  fall-through arm (neither Master Genie nor the other caster the test
  names) reads an uninitialized `value`; only `choose_spell_action` calls it
  with those two ids. Unreachable.
- `game::ConvertObject` (0x4c9990, game.cpp:8071): the `!is_trigger` path
  uses uninitialized `tempText`; `ProcessRandomObjects` only passes trigger
  cells. Unreachable.
- `type_AI_player::make_gift` (ai_player.cpp:740): `if
  (!gpGame->player[player_id].IsHuman()) return;` after the non-human case
  already returned - constant false.
- AI event valuation (philai.cpp:1124 note): a `moveCost <= movePoints`
  block is always true; VC6 folded the dead else (morale + half luck), so it
  is absent from retail bytes - not a retail branch.
- Campaign briefing right-click help
  ([`TCampaignBrief::message_handler`](../../../src/Game/campaignbrief.cpp),
  0x45b461). Only enabled and conquered regions write IDs to the hit
  buffer. `convertID2HelpID` maps each range to scenario numbers 0..31.
  Right-clicking a region therefore shows the scenario's own text.
  The fallback at 0x45b523 would read `gCampaignBriefHelp[helpID]`
  for indices of 100 or more. The table has only 62 entries.
  Chinese SoD 3.1 retains the same branch at 0x4a6d19 and the lookup
  at 0x4a6dc2.

## D. Checked, nothing dead

- Hero specialty kinds 0..7: every kind has table rows
  (`g_heroSpecificAbilitiesImp`, hero.cpp:89; 55 creature, 37 skill, 34
  spell, 13 resource, 11 creature-universal, 2 upgrade, 2 dragons, 1
  speed); every `GetHeroSpellBonus` arm (0x4e5ff0) has a hero with that
  spell specialty.
- Creature spell-casting arms (`army::can_cast_spell` 0x4476c0 and the
  cast switch): all ten casters exist in Complete.
- Network messages: see B4.
- Hero flags: every `HERO_FLAG_*` tested has a writer (the three
  undead-lair flags are passed as 0x200/0x400/0x800 into
  `do_event_undead_lair`).
