# Bugs in the original game

[Source guide](README.md) | [Shadow of Death and Complete](versions.md) | [Dead code](dead-code/README.md)

The source keeps the original game's mistakes and marks each one with a
comment that starts `Retail bug:`. There are more than 500, so this page
lists the ones you can notice while playing or making maps. Mistakes in
drawing are marked too, but [corrected](porting.md#corrected-drawing). To
see the rest:

```sh
grep -rn "Retail bug:" src include
```

The [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/blob/engine-complete-4.0/docs/optional-fixes.md)
branch can fix some of them with a build option. This branch has the same
option, and [some are always fixed here](optional-fixes.md#always-fixed-here). A second page lists
[bugs of the original that are still unfixed](unfixed-bugs.md).

## Heroes and the adventure map

- **Every Castle lighthouse helps every hero at sea**, enemies included.
  The mines of that name only help their owner. (`GetMobility`,
  [hero.cpp](../src/Game/hero.cpp))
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
- **Boots and the Admiral's Hat give endless movement.** Take the Boots of
  Speed off before you board a boat, put them on again before you land, and
  you gain points every time. (`HeroView`, [hero.cpp](../src/Game/hero.cpp))
- **A whirlpool can put two enemies on one tile.** If an enemy hero stands
  on the exit, there is no fight. (`do_event_whirlpool`,
  [events.cpp](../src/Game/events.cpp))
- **A dead hero can still get an event.** If a monster beside the event's
  tile kills the hero, the event is given all the same. (`MoveHero`,
  [cursor.cpp](../src/Game/cursor.cpp))
- **The same weeks and tavern heroes can come back.** The puzzle map, a new
  level and every fight start the random numbers again from a fixed value.
  (`SRand`, [misc.cpp](../src/Game/misc.cpp))
- **A flying hero can take a detour,** or find no way to a far tile, on a
  large map when the hero has very many movement points. (`PushPoint`,
  [findpath.cpp](../src/Game/findpath.cpp))
- **A Refugee Camp can switch to Pikemen** until the next week, when
  something beside it is added or removed. (`calc_cell_extra`,
  [mapcell.cpp](../src/Game/mapcell.cpp))
- **A guarded resource can start a fight without asking.** This happens when
  its maker wrote no message for it. A guarded artifact asks first.
  (`DoCustomResource`, [events.cpp](../src/Game/events.cpp))
- **Two players can have the same hero.** The hero you chose can also be
  drawn for a computer player or for a random hero of the map. (`start_map`,
  [game.cpp](../src/Game/game.cpp))
- **A hero can start with artifacts of an earlier map.** They stay in memory
  when the next map gives the hero fewer. (`HeroExtra::initialize`,
  [game.cpp](../src/Game/game.cpp))
- **The sound of a new day is started twice.** The game builds the panel with
  the day again when it selects your first hero, and the two copies play over
  each other. (`TBottomViewNewTurn`,
  [bottomviewsubwindow.cpp](../src/Game/bottomviewsubwindow.cpp))
- **A new point of Knowledge shows the wrong picture.** The level-up window
  has the one for spell points. (`TLevelUpWindow`,
  [levelupwindow.cpp](../src/Game/levelupwindow.cpp))

## Towns and trading

- **The Artifact Merchant can quote the wrong price.** After you scroll the
  backpack, it still prices the artifact that was in that place before.
  (`ComputeTradeRatios`, [tradpost.cpp](../src/Game/tradpost.cpp))
- **The tavern can show an empty portrait.** This happens when only the
  second hero is left to hire. (`DoTavern`,
  [townmgr.cpp](../src/Game/townmgr.cpp))
- **The cheat for complete towns stays on** after you load a game or start
  another scenario. The next town you open gets every building, and the game
  does not count you as a cheater. (`LoadGame`,
  [game.cpp](../src/Game/game.cpp))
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
- **Space can give your hero away.** Press it in an ally's town that has a
  hero in the garrison: your hero goes in and comes out as the ally's.
  (`townManager::Main`, [townmgr.cpp](../src/Game/townmgr.cpp))
- **Splitting a stack can crash the game.** Click Split and then another
  town in the list. (`SetupTown`, [townmgr.cpp](../src/Game/townmgr.cpp))
- **The Glyphs of Fear and the Blood Obelisk give each other's bonus.** The
  Glyphs promise defense and give attack. (`InitNonVisualVars`,
  [cmbtmgr.cpp](../src/Game/cmbtmgr.cpp))
- **A hero can lose the last creatures** of the army in the Kingdom
  Overview. While the hero visits a town, Dismiss is always offered there.
  (`ProcessIconSelect`, [overview.cpp](../src/Game/overview.cpp))

## Combat

- **The damage preview ignores Basic Forgetfulness.** Half the shooters
  fire, but the preview counts all of them, unless the stack is blessed or
  cursed. (`get_estimated_damage`, [drawing.cpp](../src/Game/drawing.cpp))
- **Forgetfulness also weakens hand-to-hand attacks.** Only half of a
  shooting stack strikes, although the spell is about shooting.
  (`ComputeBaseDamage`, [army.cpp](../src/Game/army.cpp))
- **A Mirror Image can stand half on top of its original,** if only the hex
  behind a two-hex stack is free. (`MirrorImage`,
  [spells.cpp](../src/Game/spells.cpp))
- **A stronger Slayer over a weaker one adds no strength.** The stack keeps
  the bonus of the first cast. (`SetSpellInfluence`,
  [army.cpp](../src/Game/army.cpp))
- **Earthquake can waste hits** on a wall that is already going to fall.
  (`Earthquake`, [spells.cpp](../src/Game/spells.cpp))
- **Dispel can be cast on a stack that only has Poison or Disrupting Ray**,
  which it cannot remove. (`SpellCastWorkChance`,
  [spells.cpp](../src/Game/spells.cpp))
- **Expert Cure leaves hypnotized troops with the enemy.** Cast on a single
  stack, the spell frees it. (`CastSpell`,
  [spells.cpp](../src/Game/spells.cpp))
- **Enchanters only check the first stack** when they decide whether a
  spell has a useful target. (`enchanterSpellHasTarget`,
  [army.cpp](../src/Game/army.cpp))
- **Shooting straight up plays the animation for shooting down**, and the
  other way round. (`GetMissileStartingPosition`,
  [cmbtmgr.cpp](../src/Game/cmbtmgr.cpp))
- **Your Cyclopes never run out of rocks for walls.** Shots at a wall are
  not counted. Under computer control they stop when they have no shots
  left. (`AttackWall`, [army.cpp](../src/Game/army.cpp))
- **Creatures that shoot twice do so with one shot left.** (`range_attack`,
  [army.cpp](../src/Game/army.cpp))
- **Necromancy also raises summoned creatures and clones,** which were never
  in the army. (`DoVictory`, [command.cpp](../src/Game/command.cpp))
- **Roland's Swordsmen get no bonus,** only his Crusaders do.
  (`g_heroSpecificAbilitiesImp`, [hero.cpp](../src/Game/hero.cpp))
- **Arrow towers do more damage than they show.** The window says 2 to 3 for
  each archer, but they deal 2 to 4. (`get_tower_string`,
  [command.cpp](../src/Game/command.cpp))
- **War machines make a surrender more expensive.** (`get_surrender_cost`,
  [command.cpp](../src/Game/command.cpp))
- **Advanced Forgetfulness hits every enemy.** Its description says one
  stack. ([spelldefs.cpp](../src/Game/spelldefs.cpp))
- **Faerie Dragons cast without their own sound.** It ships with the game,
  but is never loaded. (`LoadResources`, [army.cpp](../src/Game/army.cpp))
- **A stack with more than 2,147 million hit points counts as dead** for the
  computer. Raising its fallen gives it a negative number of troops.
  (`get_total_hit_points`, [army.cpp](../src/Game/army.cpp))
- **After 20 stacks nothing more can be summoned or cloned,** even if most
  of them are dead. (`AbleToSummonElemental`,
  [spells.cpp](../src/Game/spells.cpp))

## Computer players

- **They raise almost no skeletons** in battles that are calculated, not
  played. The defeated army is counted after its losses are taken off, so
  Necromancy usually finds nobody.
  (`do_aftermath`, [ai_combat.cpp](../src/Game/ai_combat.cpp))
- **They lose troops of very large stacks.** Above 32,767 troops the number
  turns negative when they exchange or rearrange an army, and above 65,535
  most of them can vanish. (`do_best_swap`, `AI_arrange_army`,
  [ai_player.cpp](../src/Game/ai_player.cpp))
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
- **Their spells ignore Magic Mirror** and Faerie Dragons. So do yours in
  automatic combat. (`type_AI_spellcaster::cast_spell`,
  [ai_tactical.cpp](../src/Game/ai_tactical.cpp))
- **They never cast Berserk on the battlefield,** although the game can judge
  the spell for them. (`consider_spell`,
  [ai_tactical.cpp](../src/Game/ai_tactical.cpp))
- **The Angelic Alliance can crash the game in their hands.** It happens when
  a computer hero with it looks at neutral creatures to take into the army.
  (`normalizeAlignment`, [ai_player.cpp](../src/Game/ai_player.cpp))
- **Shield, Air Shield and Armorer make a stack look weaker to them,** not
  stronger. (`get_unit_combat_value`, [army.cpp](../src/Game/army.cpp))
- **The behavior a map sets for them is never used.** Warrior, builder or
  explorer is drawn at random. (`start_map`,
  [game.cpp](../src/Game/game.cpp))
- **They get no credit for quests** to defeat a hero or monster, unless they
  win against a human player. (`DoCombat`,
  [events.cpp](../src/Game/events.cpp))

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
- **Your gold can be lost** when a computer player attacks a town of yours
  that has no hero in it. (`SendHeroTownData`,
  [events.cpp](../src/Game/events.cpp))

## Saved games

- **A full disk goes unnoticed.** The game reports that it saved, even when
  writing the file failed. (`SaveGame`, [game.cpp](../src/Game/game.cpp))
- **Player handicaps are never saved.** The colors are written twice
  instead, and after loading nobody has a handicap.
  (`SGameSetupOptions::save`, [game.cpp](../src/Game/game.cpp))
- **Ctrl+Delete on the save screen can crash the game.** It deletes the
  selected game, but nothing is selected while the name you typed belongs to
  no saved game. The game then asks about an empty or garbled name and
  crashes if you say yes. (`OnDeleteFile`,
  [singleselectionwindow.cpp](../src/Game/singleselectionwindow.cpp))

## Random maps

- **The same seed can give different maps.** The color of the first border
  guard is never set, so it depends on what was in memory. If that is not a
  color, the map has no border guards at all. On maps with water, the towns
  allowed in the zones added for the water are never set either. They decide
  whether one more random number is drawn, and that changes the rest of the
  map. (the constructors of `type_random_map_generator` and `type_map_zone`,
  `create_zones`, [rmg.cpp](../src/Editor/rmg.cpp))
- **The map description names the wrong towns.** It uses the player's
  number instead of the town that was chosen. (`write_header`,
  [rmg.cpp](../src/Editor/rmg.cpp))
- **Maps for Restoration of Erathia have no Fortress guards.** The
  generator meant to leave out Conflux and is off by one.
  (`readRmgTemplateZones`, [rmg.cpp](../src/Editor/rmg.cpp))
- **Maps without water can still have some,** as cut-off patches or in the
  bottom right corner. (`drawIrregularZoneBoundary`,
  [rmg.cpp](../src/Editor/rmg.cpp))
- **A prison can be empty** because its hero is one that a player started
  with. (`pick_hero`, [rmg.cpp](../src/Editor/rmg.cpp))

## Map and campaign editors

- **The campaign editor damages Restoration of Erathia campaigns.** It
  writes fields that it does not expect when it reads the file again.
  (`saveCampaign`, [CampaignFile.cpp](../src/CampaignEditor/CampaignFile.cpp))
- **A scenario loses a starting bonus when its map is read again:** the bonus
  for the hero that the map generates at the main town. (`setMap`,
  [Campaign.cpp](../src/CampaignEditor/Campaign.cpp))
- **The editor can freeze when you open a town's garrison page.** This happens
  if you changed the visiting hero in the same window before. Everything since
  the last save is lost. (`TTownPropsGarrisonPage`,
  [TownPropsGarrisonPage.cpp](../src/Editor/TownPropsGarrisonPage.cpp))
- **A map cannot be saved after its underground was deleted** if a main town or
  a victory or loss condition was down there and you had looked at the page with
  that setting before. The editor reads freed memory and crashes, or nothing
  happens. A player who had everything underground stays a player of the map.
  (`onOK`, [MapSpecsGeneralPage.cpp](../src/Editor/MapSpecsGeneralPage.cpp))
- **The editor can crash after you undo the deletion of the underground.** The
  map has its underground again, but the view of it stays empty, and painting
  obstacles there crashes the editor. (`OnUpdate`,
  [MapView.cpp](../src/Editor/MapView.cpp))
- **Obstacles can be lost without a question.** The map does not count as
  changed after you fill an area with obstacles. Close the editor right away,
  and it does not ask whether to save. (`OnToolsObstaclesPlace`,
  [MapView.cpp](../src/Editor/MapView.cpp))
- **A recovered map can be lost without a question.** After a crash the map
  editor offers to recover the map that it had saved by itself. That map does not
  count as changed. Closing the editor asks nothing and deletes the only file that
  has it. (`OnNewDocument`, [MapDoc.cpp](../src/Editor/MapDoc.cpp))
- **Cancel does not always keep the open map or campaign.** If it has changes and
  you open another file, both editors ask whether to save it. After Cancel they
  ask again, and any answer but a second Cancel opens a new map or campaign. The
  same happens if the file cannot be opened. (`_openDocument`, `OpenDocumentFile`,
  [MapEditor.cpp](../src/Editor/MapEditor.cpp),
  [CampaignEditor.cpp](../src/CampaignEditor/CampaignEditor.cpp))
- **Another owner for a town or a hero undoes other settings of the map.**
  Random dwellings that take the type of a random town are no longer linked to
  it, and quests to defeat the hero are cleared. If you choose the old owner
  again, the links and quests stay lost, and so does the main town.
  (`setTownOwner`, `setHeroOwner`, [GameMap.cpp](../src/Editor/GameMap.cpp))
- **Lord Haart comes back to maps of the expansions.** The Knight of the first
  game becomes available if you look at the heroes in the map's specifications
  and press OK. A player can then start with him or hire him. (`onOK`,
  [MapSpecsAvailableHeroesPage.cpp](../src/Editor/MapSpecsAvailableHeroesPage.cpp))
- **The quantity 0 for a monster or a resource undoes other changes.** It stands
  for a random quantity. When you leave its field, a message, disposition or
  check that you have just entered is gone. (`OnKillFocusQuantityEdit`,
  [MonsterPropsGeneralPage.cpp](../src/Editor/MonsterPropsGeneralPage.cpp),
  [ResourcePropsGeneralPage.cpp](../src/Editor/ResourcePropsGeneralPage.cpp))
- **Changes to a hero's custom spells are lost** if you clear the
  "customize" box and tick it again. The artifacts page keeps them. (`OnCustomizeCheck`,
  [HeroPropsSpellsPage.cpp](../src/Editor/HeroPropsSpellsPage.cpp))
- **OK accepts a hero with an empty custom army or a blank custom name** if
  the hero was like that when you opened it. The same goes for a hero whom no
  player may hire. (`onEnableOK`, [HeroPropsSheet.cpp](../src/Editor/HeroPropsSheet.cpp);
  `onInit`, [HeroPrototypePropsGeneralPage.cpp](../src/Editor/HeroPrototypePropsGeneralPage.cpp))
- **The editor shows another hero's experience** if you pick another hero and
  then tick the "customize" box of the experience and clear it. (`OnCustomizeExperienceCheck`,
  [HeroPropsGeneralPage.cpp](../src/Editor/HeroPropsGeneralPage.cpp))
- **The quantity 0 for a monster or a resource undoes other changes.** It stands
  for a random quantity. When you leave its field, the message, the disposition
  and the check boxes become what they were when the page came to the front.
  (`OnKillFocusQuantityEdit`,
  [MonsterPropsGeneralPage.cpp](../src/Editor/MonsterPropsGeneralPage.cpp),
  [ResourcePropsGeneralPage.cpp](../src/Editor/ResourcePropsGeneralPage.cpp))
- **Another owner for a town undoes other settings of the map.** Random
  dwellings that take the type of a random town are no longer linked to it,
  quests to defeat the town's visiting hero are cleared, and the old owner
  loses the main town. All of that happens as soon as you choose another
  player. If you choose the old one again and OK confirms some other change,
  it is still lost. (`OnSelChangePlayerCombo`,
  [TownPropsGeneralPage.cpp](../src/Editor/TownPropsGeneralPage.cpp))
- **Lord Haart comes back to maps of the expansions.** The Knight of the first
  game becomes available if you look at the heroes in the map's specifications
  and press OK. A player can then start with him or hire him. If the same OK
  makes a map of the first game one of an expansion, the heroes of the campaigns
  become available too. (`onOK`,
  [MapSpecsAvailableHeroesPage.cpp](../src/Editor/MapSpecsAvailableHeroesPage.cpp))
- **A player stays without a town or a hero** if both were in the underground,
  you delete that in the map's specifications, and the players' page was open
  before. (`onOK`, [MapSpecsPlayerSpecsPage.cpp](../src/Editor/MapSpecsPlayerSpecsPage.cpp))
- **A click on the gray "Computer" box** of a player changes nothing there, but
  sets the behavior to random. (`OnComputerPlayableCheck`,
  [MapSpecsPlayerSpecsPage.cpp](../src/Editor/MapSpecsPlayerSpecsPage.cpp))
- **A new rumor cannot be edited or removed at once.** It is selected, but the
  buttons stay gray until you click on a rumor. (`OnAddRumorButton`,
  [MapSpecsRumorsPage.cpp](../src/Editor/MapSpecsRumorsPage.cpp))
- **The map counts as changed after Cancel** in its specifications if you
  changed a hero's properties there. The hero is as before. (`wasModified`,
  [MapSpecsSheet.h](../include/Editor/MapSpecsSheet.h))
- **A "bring creatures" quest can ask for eight stacks**, one more than a
  hero can carry. (`setQuest`,
  [EditQuestDlg.cpp](../src/Editor/EditQuestDlg.cpp))
- **OK accepts a blank text of a quest** if it was blank when you opened the
  properties of the seer's hut or quest guard. (`onInit`,
  [QuestLocationPropsDlg.cpp](../src/Editor/QuestLocationPropsDlg.cpp))
- **Town events mix up the Elementals of a Conflux.** What you enter for
  Water Elementals goes to the Air Elementals, and so on.
  (`kElementalGenerator1Traits`,
  [TownTypeTraits.cpp](../src/Editor/TownTypeTraits.cpp))
- **The Cage of Warlords and the Blood Obelisk have each other's name.**
  (`InitializeTownTypeTraitsTable`,
  [TownTypeTraits.cpp](../src/Editor/TownTypeTraits.cpp))
- **A new rumor cannot be edited or removed at once.** It is selected, but the
  buttons stay gray until you click on a rumor. (`OnAddRumorButton`,
  [MapSpecsRumorsPage.cpp](../src/Editor/MapSpecsRumorsPage.cpp))
- **A click on the gray "Computer" box** of a player changes nothing there, but
  sets the behavior to random. (`OnComputerPlayableCheck`,
  [MapSpecsPlayerSpecsPage.cpp](../src/Editor/MapSpecsPlayerSpecsPage.cpp))
- **The map counts as changed after Cancel** in its specifications if you
  changed a hero's properties there. The hero is as before.
  (`OnToolsMapSpecifications`, [MapView.cpp](../src/Editor/MapView.cpp))
- **The editor shows another hero's experience** if you pick another hero and
  then clear the "customize" box of the experience. It saves the right one.
  (`OnCustomizeExperienceCheck`,
  [HeroPropsGeneralPage.cpp](../src/Editor/HeroPropsGeneralPage.cpp))
- **Maps made with other programs** can have settings that the editor does not
  offer. It freezes when you open the page with one, such as a patrol radius
  over 10. OK also accepts a hero with a blank name or an army without
  creatures, a hero whom nobody may hire and a quest with a blank text, if they
  were like that before. (`onInit`,
  [HeroPropsGeneralPage.cpp](../src/Editor/HeroPropsGeneralPage.cpp))
