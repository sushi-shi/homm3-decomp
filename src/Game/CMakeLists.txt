homm3_executable(Heroes3 HEROES3.EXE game)
homm3_cpp(Heroes3)
target_compile_options(Heroes3 PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/O2;/Oy-;/Gr>")
if(NOT HOMM3_CXX17)
  target_compile_options(Heroes3 PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Op>")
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
  armyshortcuts.cpp
  artifact.cpp
  artifactpicture.cpp
  backpackwindow.cpp
  basemgr.cpp
  binkmanager.cpp
  ../ResourceManager/bitmap16.cpp
  ../ResourceManager/bitmap24.cpp
  bitmap8.cpp
  ../ResourceManager/bitmap816.cpp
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
  crashreport.cpp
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
  gamefolders.cpp
  gdipresenter.cpp
  gametypewindow.cpp
  ../ResourceManager/genericresource.cpp
  global.cpp
  gzinflatebuf.cpp
  gzfile.cpp
  hdbutton.cpp
  hdheropicker.cpp
  hdini.cpp
  hdoptions.cpp
  hdscenario.cpp
  hdtext.cpp
  hdwindow.cpp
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
  levelupwindow.cpp
  ../Editor/rmg_support.cpp
  ../ResourceManager/lodfile.cpp
  mainmenu.cpp
  mapcell.cpp
  mapconsistency.cpp
  mirroredmap.cpp
  misc.cpp
  monframeinfo.cpp
  mousemgr.cpp
  multiplayerwindow.cpp
  netmsg.cpp
  newgame.cpp
  ../Editor/objecttype.cpp
  openglcolors.cpp
  opengldrawing.cpp
  openglmenu.cpp
  openglpresenter.cpp
  openglrenderer.cpp
  openglshaders.cpp
  overview.cpp
  ../ResourceManager/palette.cpp
  path.cpp
  philai.cpp
  presenter.cpp
  profile.cpp
  puzzlewindow.cpp
  questlogwindow.cpp
  quickherowindow.cpp
  quickinfowindow.cpp
  quicktownwindow.cpp
  ../Editor/rmg.cpp
  ../Editor/rmg_mirror.cpp
  ../Editor/random_object_placer.cpp
  recruit.cpp
  remote.cpp
  ../ResourceManager/resource.cpp
  resourcedisplay.cpp
  ../ResourceManager/resourcemanager.cpp
  ../Editor/rmg_river.cpp
  ../Editor/rmg_road.cpp
  sacrifice_window.cpp
  scalers.cpp
  ../ResourceManager/sample.cpp
  scenarioinfo.cpp
  screenbuffers.cpp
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
  spelldefs.cpp
  spells.cpp
  strip.cpp
  subwindow.cpp
  swapmgr.cpp
  systemcursors.cpp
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
  u2dvers.cpp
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

target_link_libraries(Heroes3 PRIVATE
  version.lib
  winmm.lib
  mss32.lib
  smackw32.lib
  ddraw.lib
  wsock32.lib
  kernel32.lib
  user32.lib
  gdi32.lib
  opengl32.lib
  comctl32.lib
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

# Graphics.GDI.Scaling 4 and 5 ("BSA") enlarge the picture with 2xSaI,
# which is GPL and never kept in this tree: flake.nix fetches it, edits it
# with cmake/2xsai-hd.sed and names the result here. Without it those two
# settings use the bilinear filters.
set(HOMM3_2XSAI_SOURCE "" CACHE FILEPATH
    "2xSaI.cpp of VisualBoyAdvance-M 2.1.4 edited by cmake/2xsai-hd.sed (optional)")
if(HOMM3_2XSAI_SOURCE)
  target_sources(Heroes3 PRIVATE "${HOMM3_2XSAI_SOURCE}")
  set_source_files_properties("${HOMM3_2XSAI_SOURCE}" PROPERTIES COMPILE_OPTIONS "/w")
  target_compile_definitions(Heroes3 PRIVATE HOMM3_HAS_2XSAI=1)
endif()

# The filters of the OpenGL modes that are not ours either: 2xSaI again, as
# a shader (cmake/2xsai-glsl.sed), and AMD's FidelityFX Super Resolution 1.0
# (MIT, cmake/shader-lines.sed). flake.nix makes 2xsai_glsl.inc and
# fsr1_glsl.inc, which openglshaders.cpp includes. Without them "BSA" and
# FSR are shown with the filter Hermite.
set(HOMM3_2XSAI_GLSL "" CACHE FILEPATH
    "2xsai_glsl.inc made of 2xSaI.cpp by cmake/2xsai-glsl.sed (optional)")
if(HOMM3_2XSAI_GLSL)
  get_filename_component(directory "${HOMM3_2XSAI_GLSL}" DIRECTORY)
  target_include_directories(Heroes3 PRIVATE "${directory}")
  target_compile_definitions(Heroes3 PRIVATE HOMM3_HAS_2XSAI_GLSL=1)
endif()
set(HOMM3_FSR1_GLSL "" CACHE FILEPATH
    "fsr1_glsl.inc made of ffx_a.h and ffx_fsr1.h of FidelityFX FSR 1.0.2 (optional)")
if(HOMM3_FSR1_GLSL)
  get_filename_component(directory "${HOMM3_FSR1_GLSL}" DIRECTORY)
  target_include_directories(Heroes3 PRIVATE "${directory}")
  target_compile_definitions(Heroes3 PRIVATE HOMM3_HAS_FSR1=1)
endif()
homm3_resources(Heroes3 game heroes3.rc)
