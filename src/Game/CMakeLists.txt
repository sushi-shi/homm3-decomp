if(HOMM3_PLATFORM STREQUAL "POSIX")
  # The game for the host (docs/porting.md): the same units as the Win32
  # program, the platform layer instead of the Windows libraries.
  add_executable(Heroes3)
  set_target_properties(Heroes3 PROPERTIES OUTPUT_NAME "heroes3")
  homm3_posix_cpp(Heroes3)
else()
  homm3_executable(Heroes3 HEROES3.EXE game)
  homm3_cpp(Heroes3)
  target_compile_options(Heroes3 PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/O2;/Oy-;/Gr>")
  if(NOT HOMM3_CXX17)
    target_compile_options(Heroes3 PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Op>")
  endif()
endif()

target_sources(Heroes3 PRIVATE
  adventuremapwindow.cpp
  adventureoptionswindow.cpp
  advmgr.cpp
  objnames.cpp
  advspells.cpp
  ai.cpp
  ai_combat.cpp
  ai_player.cpp
  ai_tactical.cpp
  army.cpp
  armygrp.cpp
  artifact.cpp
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
  castle.cpp
  cmbtmgr.cpp
  combatcontrolsubwindow.cpp
  combatoptionswindow.cpp
  combatresultswindow.cpp
  combatwindow.cpp
  command.cpp
  creature_bank.cpp
  creaturetype.cpp
  ../ResourceManager/csequence.cpp
  ../ResourceManager/csprite.cpp
  ../ResourceManager/cspriteframe.cpp
  cursor.cpp
  customcampaignwindow.cpp
  customcampaign.cpp
  dialogbox.cpp
  diff.cpp
  dimensiondoorwindow.cpp
  dpnetwin.cpp
  drawing.cpp
  dxplay.cpp
  error.cpp
  event_record.cpp
  events.cpp
  exec.cpp
  findpath.cpp
  fly.cpp
  ../ResourceManager/font.cpp
  forcefeedback.cpp
  game.cpp
  gametypewindow.cpp
  ../ResourceManager/genericresource.cpp
  global.cpp
  gzinflatebuf.cpp
  gzfile.cpp
  hero.cpp
  herodefs.cpp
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
  ../Editor/rmg_support.cpp
  ../ResourceManager/lodfile.cpp
  ../ResourceManager/messages.cpp
  mainmenu.cpp
  mapcell.cpp
  maptext.cpp
  misc.cpp
  monframeinfo.cpp
  mousemgr.cpp
  multiplayerwindow.cpp
  netmsg.cpp
  newgame.cpp
  ../Editor/objecttype.cpp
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
  ../Editor/rmg.cpp
  ../Editor/random_object_placer.cpp
  recruit.cpp
  remote.cpp
  ../ResourceManager/resource.cpp
  resourcedisplay.cpp
  ../ResourceManager/resourcemanager.cpp
  ../Editor/rmg_river.cpp
  ../Editor/rmg_road.cpp
  sacrifice_window.cpp
  ../ResourceManager/sample.cpp
  scenarioinfo.cpp
  search.cpp
  seerhuttext.cpp
  seerhut.cpp
  singleselectionpopups.cpp
  singleselectionwindow.cpp
  slider.cpp
  smackmgr.cpp
  soundmgr.cpp
  spellbookwindow.cpp
  spelldefs.cpp
  spells.cpp
  strip.cpp
  subwindow.cpp
  swapmgr.cpp
  systemoptionswindow.cpp
  ../Editor/rmg_terrain.cpp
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
  ../Editor/rmg_voronoi.cpp
  widget.cpp
  window.cpp
  winfile.cpp
  wingraph.cpp
  winmgr.cpp)

if(HOMM3_PLATFORM STREQUAL "POSIX")
  target_sources(Heroes3 PRIVATE redrawcheck.cpp redrawcombats.cpp ../ResourceManager/drawprobe.cpp)
  target_compile_definitions(Heroes3 PRIVATE HOMM3_CHECK_GAME_DISC=0)
  target_link_libraries(Heroes3 PRIVATE PosixMain zlib)
  if(EMSCRIPTEN)
    # heroes3.html, .js and .wasm: the page of web/shell.html.
    target_link_libraries(Heroes3 PRIVATE WebLink)
    set_target_properties(Heroes3 PROPERTIES SUFFIX ".html")
    target_link_options(Heroes3 PRIVATE "SHELL:--shell-file ${PROJECT_SOURCE_DIR}/web/shell.html")
    set_property(TARGET Heroes3 APPEND PROPERTY LINK_DEPENDS "${PROJECT_SOURCE_DIR}/web/shell.html")
  elseif(APPLE)
    # "Heroes III.app". A Mac runs only signed programs; "-" signs without
    # a developer's name, which is enough where the program was built.
    set_target_properties(Heroes3 PROPERTIES
      MACOSX_BUNDLE TRUE OUTPUT_NAME "Heroes III"
      MACOSX_BUNDLE_INFO_PLIST "${PROJECT_SOURCE_DIR}/src/Platform/Mac/Info.plist.in")
    add_custom_command(TARGET Heroes3 POST_BUILD
      COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:Heroes3>" VERBATIM)
  endif()
  return()
endif()

target_sources(Heroes3 PRIVATE ../Platform/Windows/WinMain.cpp)

target_link_libraries(Heroes3 PRIVATE
  Platform
  version.lib
  winmm.lib
  mss32.lib
  smackw32.lib
  ddraw.lib
  wsock32.lib
  kernel32.lib
  user32.lib
  gdi32.lib
  winspool.lib
  comdlg32.lib
  advapi32.lib
  shell32.lib
  ole32.lib
  oleaut32.lib
  uuid.lib
  odbc32.lib
  odbccp32.lib
  binkw32.lib
  ifc20.lib
  dxguid.lib
  Victor
  zlib)
target_link_options(Heroes3 PRIVATE "/LIBPATH:${HOMM3_RETAIL_DIR}/imports")
homm3_resources(Heroes3 game heroes3.rc)
