# Bugs in the original game

[Source guide](README.md) | [Shadow of Death and Complete](versions.md) | [Dead code](dead-code/README.md)

The source keeps the original game's mistakes and marks each one with a
comment that starts `Retail bug:`. There are more than 300, so this page
lists the ones you can notice while playing or making maps. To see the
rest:

```sh
grep -rn "Retail bug:" src include
```

The [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/blob/engine-complete-4.0/docs/optional-fixes.md)
branch can fix some of them with a build option.

## Heroes and the adventure map

- **Every Castle lighthouse helps every hero at sea**, enemies included.
  The mines of that name only help their owner. (`GetMobility`,
  [hero.cpp](../src/Game/hero.cpp))
- **A Seer's Hut can double your spell points** when its reward should
  take away more than the hero has. (`GiveReward`,
  [seerhut.cpp](../src/Game/seerhut.cpp))
- **A seer who wants primary skills shows a negative number of days** when
  the quest has no deadline. (`do_progress_dialog`,
  [seerhut.cpp](../src/Game/seerhut.cpp))
- **A quest ends one day before the day its maker chose.** The map editor
  counts the days of a deadline from 0, the game counts turns from 1. A
  deadline on the first day is over before anybody can meet it.
  (`deadline_expired`, [seerhut.cpp](../src/Game/seerhut.cpp))
- **A quest for resources never says that it has a deadline.** Quests for
  artifacts and creatures say it once and leave it out when the hero comes
  back. (`do_proposal_dialog`, `do_progress_dialog`,
  [seerhut.cpp](../src/Game/seerhut.cpp))
- **The tavern's Grail rumour only looks at one coordinate.** It says
  northwest, center or southeast, whichever corner the Grail is in.
  (`SetSpecialRumour`, [game.cpp](../src/Game/game.cpp))
- **The first line of the tavern's rumour table is never shown.** The game
  marks one rumour as used and shows a different one. (`SetCannedRumour`,
  [game.cpp](../src/Game/game.cpp))
- **The 257th customised monster on a map** gets the message and treasure
  of the first. (`readMonsterData`, [mapcell.cpp](../src/Game/mapcell.cpp))
- **Only Gelu may carry Armageddon's Blade**, says the campaign, but the
  check looks at the item being replaced. Another hero can be given the
  blade and then cannot swap it for something else.
  (`handle_artifact_click`, [swapmgr.cpp](../src/Game/swapmgr.cpp))
- **"Defeat this monster" calls the whole middle of the map central**, even
  when the monster is at the top or bottom edge.
  ([newgame.cpp](../src/Game/newgame.cpp))

## Towns and trading

- **The Artifact Merchant can quote the wrong price.** After you scroll the
  backpack, it still prices the artifact that was in that place before.
  (`ComputeTradeRatios`, [tradpost.cpp](../src/Game/tradpost.cpp))
- **The tavern can show an empty portrait.** This happens when only the
  second hero is left to hire. (`DoTavern`,
  [townmgr.cpp](../src/Game/townmgr.cpp))
- **The altar can lose your artifacts.** When a turn runs out while the
  window is open, only the artifact on the cursor comes back. Troops left
  in the Skeleton Transformer are lost in the same way. (`ExitDialog`,
  [sacrifice_window.cpp](../src/Game/sacrifice_window.cpp))
- **"All Artifacts" at the altar needs something in the backpack**, even if
  the hero is wearing artifacts, and it always skips the fifth
  miscellaneous slot. (`set_artifact_mode`, `all_artifacts`,
  [sacrifice_window.cpp](../src/Game/sacrifice_window.cpp))
- **A Golem Factory or Elemental Conflux has the wrong icon** in the
  Kingdom Overview. A condition there assigns a value where it should
  compare one. (`TOverviewWindow`, [overview.cpp](../src/Game/overview.cpp))

## Combat

- **The damage preview ignores Basic Forgetfulness.** Half the shooters
  fire, but the preview counts all of them. (`get_estimated_damage`,
  [drawing.cpp](../src/Game/drawing.cpp))
- **A stronger Slayer over a weaker one adds no strength.** The stack keeps
  the bonus of the first cast. (`SetSpellInfluence`,
  [army.cpp](../src/Game/army.cpp))
- **Earthquake can waste hits** on a wall that is already going to fall.
  (`Earthquake`, [spells.cpp](../src/Game/spells.cpp))
- **Dispel can be cast on a stack that only has Poison or Disrupting Ray**,
  which it cannot remove. (`SpellCastWorkChance`,
  [spells.cpp](../src/Game/spells.cpp))
- **Enchanters only check the first stack** when they decide whether a
  spell has a useful target. (`enchanterSpellHasTarget`,
  [army.cpp](../src/Game/army.cpp))
- **Shooting straight up plays the animation for shooting down**, and the
  other way round. (`GetMissileStartingPosition`,
  [cmbtmgr.cpp](../src/Game/cmbtmgr.cpp))
- **The help for a creature's speed label describes its health.**
  (`convertID2HelpID`, [viewarmywindow.cpp](../src/Game/viewarmywindow.cpp))

## Computer players

- **They raise almost no skeletons** in battles that are calculated, not
  played. The defeated army is counted after its losses are taken off, so
  Necromancy usually finds nobody.
  (`do_aftermath`, [ai_combat.cpp](../src/Game/ai_combat.cpp))
- **They can save up for the wrong creatures.** The value of a stack is cut
  to 16 bits, which ranks four Archangels below one Pikeman.
  (`calculate_reserve`, [ai_player.cpp](../src/Game/ai_player.cpp))
- **Dimension Door costs them no movement**, only spell points. (`attempt_teleport`,
  [ai_player.cpp](../src/Game/ai_player.cpp))
- **They never use the fifth miscellaneous slot** when they rearrange
  artifacts. (`remove_negative_artifacts`,
  [ai_player.cpp](../src/Game/ai_player.cpp))
- **They can keep paying a university** after their hero's eight skills are
  full. (`AI_visit_university`, [philai.cpp](../src/Game/philai.cpp))
- **They see no value in an Idol or a Fountain of Fortune.** The bonus is a
  fraction and gets rounded to zero. (`value_of_idol`,
  `AI_value_of_event`, [philai.cpp](../src/Game/philai.cpp))
- **The teal and pink players move less.** On the two highest difficulties
  the other computer players get extra movement.
  (`GetMobility`, [hero.cpp](../src/Game/hero.cpp))

## Network games

- **Cover of Darkness works backwards** on the other players' machines. It
  reveals the area to the visitor instead of hiding it from everyone else. (`HandleNetMsg`,
  [advmgr.cpp](../src/Game/advmgr.cpp))
- **Trading with another player can crash their game** when one of the
  heroes has a custom biography. The game sends the text's address in memory
  instead of the text. (`CTradeRequestMsg`,
  [netmsg.h](../include/Game/netmsg.h))
- **A team of three is listed as "A, & B, & C".** (`GetTeamNames`,
  [kb.cpp](../src/Game/kb.cpp))

## Saved games

- **A full disk goes unnoticed.** The game reports that it saved, even when
  writing the file failed. (`SaveGame`, [game.cpp](../src/Game/game.cpp))
- **Player handicaps are never saved.** The colors are written twice
  instead. (`SGameSetupOptions::save`, [game.cpp](../src/Game/game.cpp))

## Random maps

- **The same seed can give different maps.** The color of the first border
  guard is never set, so it depends on what was in memory. (the
  constructor of `type_random_map_generator`,
  [rmg.cpp](../src/Editor/rmg.cpp))
- **The map description names the wrong towns.** It uses the player's
  number instead of the town that was chosen. (`write_header`,
  [rmg.cpp](../src/Editor/rmg.cpp))
- **Maps for Restoration of Erathia have no Fortress guards.** The
  generator meant to leave out Conflux and is off by one.
  (`readRmgTemplateZones`, [rmg.cpp](../src/Editor/rmg.cpp))

## Map and campaign editors

- **The campaign editor damages Restoration of Erathia campaigns.** It
  writes fields that it does not expect when it reads the file again.
  (`saveCampaign`, [CampaignDoc.cpp](../src/CampaignEditor/CampaignDoc.cpp))
- **Changes to a hero's custom spells are lost** if you clear the
  "customize" box and tick it again. The artifacts page keeps them. (`OnCustomizeCheck`,
  [HeroPropsSpellsPage.cpp](../src/Editor/HeroPropsSpellsPage.cpp))
- **A "bring creatures" quest can ask for eight stacks**, one more than a
  hero can carry. (`setQuest`,
  [EditQuestDlg.cpp](../src/Editor/EditQuestDlg.cpp))
