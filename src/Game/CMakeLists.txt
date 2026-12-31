# The game (docs/porting.md): the units of the original program over the
# platform layer.

# What both editors need of the game too: the tables of artifacts, creatures,
# heroes and spells, the gzip streams and the code pages of maps. All three
# programs link these objects.
add_library(GameTables OBJECT)
homm3_game_cpp(GameTables)
target_sources(GameTables PRIVATE
  artifact.cpp
  creaturetype.cpp
  error.cpp
  gzinflatebuf.cpp
  herodefs.cpp
  mapcodepage.cpp
  spelldefs.cpp)

# What only the map editor needs besides (src/Editor/Model.cmake): the objects
# and the random map generator.
add_library(GameRules OBJECT)
homm3_game_cpp(GameRules)
target_sources(GameRules PRIVATE
  gzfile.cpp
  ../Editor/objecttype.cpp
  objnames.cpp
  ../Editor/random_object_placer.cpp
  ../Editor/rmg.cpp
  ../Editor/rmg_mirror.cpp
  ../Editor/rmg_river.cpp
  ../Editor/rmg_road.cpp
  ../Editor/rmg_support.cpp
  ../Editor/rmg_terrain.cpp
  ../Editor/rmg_voronoi.cpp)

add_executable(Heroes3)
homm3_game_cpp(Heroes3)

target_sources(Heroes3 PRIVATE
  adventuremapwindow.cpp
  adventureoptionswindow.cpp
  advmgr.cpp
  advspells.cpp
  ai.cpp
  ai_combat.cpp
  ai_player.cpp
  ai_tactical.cpp
  army.cpp
  armygrp.cpp
  armyshortcuts.cpp
  artifactpicture.cpp
  backpackwindow.cpp
  basemgr.cpp
  binkmanager.cpp
  ../ResourceManager/bitmap16.cpp
  ../ResourceManager/bitmap24.cpp
  bitmap8.cpp
  ../ResourceManager/bitmap816.cpp
  ../ResourceManager/charset.cpp
  ../ResourceManager/codepage.cpp
  border.cpp
  bottomviewsubwindow.cpp
  button.cpp
  campaign.cpp
  campaignbrief.cpp
  campaignmap.cpp
  campaignmovie.cpp
  campaignmusic.cpp
  campaignwindow.cpp
  canvas.cpp
  castle.cpp
  cmbtmgr.cpp
  combatcontrolsubwindow.cpp
  combatoptionswindow.cpp
  combatresultswindow.cpp
  combatwindow.cpp
  command.cpp
  creature_bank.cpp
  ../ResourceManager/csequence.cpp
  ../ResourceManager/csprite.cpp
  ../ResourceManager/cspriteframe.cpp
  cursor.cpp
  customcampaignwindow.cpp
  customcampaign.cpp
  dialogbox.cpp
  diff.cpp
  dimensiondoorwindow.cpp
  drawing.cpp
  ../ResourceManager/drawprobe.cpp
  event_record.cpp
  events.cpp
  exec.cpp
  findpath.cpp
  fly.cpp
  ../ResourceManager/font.cpp
  game.cpp
  gamefolders.cpp
  gametypewindow.cpp
  ../ResourceManager/genericresource.cpp
  global.cpp
  hdbutton.cpp
  hdheropicker.cpp
  hdini.cpp
  hdoptions.cpp
  hdscenario.cpp
  hdtext.cpp
  hdwindow.cpp
  hero.cpp
  hexcell.cpp
  hillfortwindow.cpp
  hiscore.cpp
  iconwdgt.cpp
  initialize.cpp
  inputmgr.cpp
  ../ResourceManager/gamecontext.cpp
  kb.cpp
  kbwin.cpp
  language.cpp
  levelupwindow.cpp
  ../ResourceManager/lodfile.cpp
  ../ResourceManager/messages.cpp
  mainmenu.cpp
  mapcell.cpp
  mapconsistency.cpp
  maptext.cpp
  mirroredmap.cpp
  misc.cpp
  monframeinfo.cpp
  mousemgr.cpp
  multiplayerwindow.cpp
  netmsg.cpp
  newgame.cpp
  overview.cpp
  owntext.cpp
  ../ResourceManager/palette.cpp
  path.cpp
  philai.cpp
  profile.cpp
  puzzlewindow.cpp
  questlogwindow.cpp
  quickherowindow.cpp
  quickinfowindow.cpp
  quicktownwindow.cpp
  recruit.cpp
  redrawcheck.cpp
  redrawcombats.cpp
  remote.cpp
  ../ResourceManager/resource.cpp
  resourcedisplay.cpp
  ../ResourceManager/resourcemanager.cpp
  sacrifice_window.cpp
  scalers.cpp
  ../ResourceManager/sample.cpp
  scenarioinfo.cpp
  screengeometry.cpp
  search.cpp
  seerhuttext.cpp
  seerhut.cpp
  singleselectionpopups.cpp
  singleselectionwindow.cpp
  slider.cpp
  smackmgr.cpp
  soundmgr.cpp
  spellbookwindow.cpp
  spells.cpp
  strip.cpp
  subwindow.cpp
  swapmgr.cpp
  systemcursors.cpp
  systemoptionswindow.cpp
  text.cpp
  textscroller.cpp
  textntry.cpp
  ../ResourceManager/textresource.cpp
  textwdgt.cpp
  tiles.cpp
  town.cpp
  towngatewindow.cpp
  townmgr.cpp
  tradpost.cpp
  university_window.cpp
  victorylossconditions.cpp
  viewarmywindow.cpp
  viewwrld.cpp
  widget.cpp
  window.cpp
  winfile.cpp
  wingraph.cpp
  winmgr.cpp)

target_link_libraries(Heroes3 PRIVATE GameRules GameTables PosixMain zlib)
# The scripted test driver (docs/hd-testing.md).
target_compile_definitions(Heroes3 PRIVATE HOMM3_TEST_DRIVER=$<BOOL:${HOMM3_TEST_DRIVER}>)
if(HOMM3_TEST_DRIVER)
  target_sources(Heroes3 PRIVATE testdriver.cpp testsetup.cpp)
endif()
homm3_platform_program(Heroes3 "Heroes III")
