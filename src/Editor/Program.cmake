# The map editor's program (docs/editors.md): its windows over the model
# (Model.cmake) and the dialog library, as a library that the tests link too.
# The browser has no dialogs yet.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(EditorWindows STATIC)
homm3_game_cpp(EditorWindows)
target_sources(EditorWindows PRIVATE
  src/Editor/EraseToolkit.cpp
  src/Editor/FindDlg.cpp
  src/Editor/MainFrame.cpp
  src/Editor/MapDocDlgs.cpp
  src/Editor/MapEditor.cpp
  src/Editor/MapEditWnd.cpp
  src/Editor/MapFrameWnd.cpp
  src/Editor/MapView.cpp
  src/Editor/MapViewProperties.cpp
  src/Editor/MiniMapWnd.cpp
  src/Editor/NewMapDlg.cpp
  src/Editor/ObjectPaletteWnd.cpp
  src/Editor/ObstacleToolkit.cpp
  src/Editor/OptionsDlg.cpp
  src/Editor/PannerCtrl.cpp
  src/Editor/ProgramPictures.cpp
  src/Editor/RecentFiles.cpp
  src/Editor/RiverToolkit.cpp
  src/Editor/RoadToolkit.cpp
  src/Editor/SplashWnd.cpp
  src/Editor/TerrainToolkit.cpp
  src/Editor/TextCodePage.cpp
  src/Editor/TileHRuler.cpp
  src/Editor/TileVRuler.cpp
  src/Editor/ToolkitBase.cpp
  src/Editor/ToolkitWnd.cpp)
target_link_libraries(EditorWindows PUBLIC EditorDialogsEvents EditorDialogsQuests EditorDialogsSpecs
  EditorDialogsTowns EditorDialogsHeroes EditorModel EditorResources DialogTables Dialogs ResourceManager zlib)

add_executable(MapEditor src/Editor/Main.cpp)
homm3_game_cpp(MapEditor)
target_link_libraries(MapEditor PRIVATE EditorWindows DialogPainter PosixEditorMain)
set_target_properties(MapEditor PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/Editor")
homm3_platform_program(MapEditor "Heroes III Map Editor")
homm3_licences(MapEditor)
include(tests/editor/map_window.cmake)
