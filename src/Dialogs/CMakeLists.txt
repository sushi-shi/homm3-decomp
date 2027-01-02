# The dialogs of the editors (docs/dialogs.md). Dialogs knows no window: its
# tests link only it. DialogTables has the two editors' dialogs, menus and
# toolbars, and DialogPainter shows them in a window with Dear ImGui over
# SDL3.
add_library(Dialogs STATIC
  Canvas.cpp
  Control.cpp
  Desktop.cpp
  Dialog.cpp
  FileDialog.cpp
  Layout.cpp
  Lists.cpp
  MainWindow.cpp
  MessageBox.cpp
  Resources.cpp
  Script.cpp
  Sheet.cpp)
target_include_directories(Dialogs PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(Dialogs PRIVATE Platform)
homm3_port_cpp(Dialogs)

add_library(DialogTables STATIC
  ../CampaignEditor/Resources/Commands.cpp
  ../CampaignEditor/Resources/Dialogs.cpp
  ../Editor/Resources/Commands.cpp
  ../Editor/Resources/Dialogs.cpp)
target_link_libraries(DialogTables PUBLIC Dialogs)
homm3_port_cpp(DialogTables)

# Dear ImGui from its source folder, which the flake and the scripts in
# tools/mac and tools/windows name.
set(HOMM3_IMGUI "$ENV{HOMM3_IMGUI}" CACHE PATH "Source folder of Dear ImGui 1.93.1 or later")
if(NOT EXISTS "${HOMM3_IMGUI}/imgui.cpp")
  message(FATAL_ERROR "HOMM3_IMGUI names no source folder of Dear ImGui: \"${HOMM3_IMGUI}\"")
endif()
add_library(DearImGui STATIC
  "${HOMM3_IMGUI}/imgui.cpp"
  "${HOMM3_IMGUI}/imgui_draw.cpp"
  "${HOMM3_IMGUI}/imgui_tables.cpp"
  "${HOMM3_IMGUI}/imgui_widgets.cpp"
  "${HOMM3_IMGUI}/backends/imgui_impl_sdl3.cpp"
  "${HOMM3_IMGUI}/backends/imgui_impl_sdlrenderer3.cpp")
target_include_directories(DearImGui SYSTEM PUBLIC "${HOMM3_IMGUI}" "${HOMM3_IMGUI}/backends")
# Without what the dialogs have no use for: its own font, its date (whose
# localtime_r clashes with MinGW-w64's) and opening pages in a browser.
target_compile_definitions(DearImGui PUBLIC IMGUI_USE_WCHAR32 IMGUI_DISABLE_OBSOLETE_FUNCTIONS IMGUI_DISABLE_DEMO_WINDOWS
  IMGUI_DISABLE_DEFAULT_FONT IMGUI_DISABLE_TIME_FUNCTIONS IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
target_compile_options(DearImGui PRIVATE ${HOMM3_PLATFORM_CXX})
target_link_libraries(DearImGui PUBLIC SDL3::SDL3)

# The font as an array: Fonts/OFL.txt lets it be a part of a program.
set(font "${CMAKE_CURRENT_SOURCE_DIR}/Fonts/SourceSans3-Regular.ttf")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${font}")
file(READ "${font}" bytes HEX)
string(REGEX REPLACE "(................................)" "\\1\n" bytes "${bytes}")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
file(CONFIGURE OUTPUT Font.cpp @ONLY CONTENT
"#include \"Font.h\"
const unsigned char kFont[] = {
@bytes@};
const int kFontSize = sizeof(kFont);
")

# What is around the window in a page of a browser (ImGui/Browser.h).
set(browser ImGui/NoBrowser.cpp)
# The licences of both ask for their text with every copy of a program. The
# packages take the folder, a page links to it, and an application of the Mac
# has it inside.
set(licences "${PROJECT_BINARY_DIR}/licences")
if(HOMM3_PLATFORM STREQUAL "Web")
  set(browser ImGui/WebBrowser.cpp)
  set(licences "${PROJECT_BINARY_DIR}/Game/licences")
endif()
set(HOMM3_LICENCES "${licences}" CACHE INTERNAL "The licence texts of the editors")
configure_file("${HOMM3_IMGUI}/LICENSE.txt" "${HOMM3_LICENCES}/Dear ImGui.txt" COPYONLY NO_SOURCE_PERMISSIONS)
configure_file(Fonts/OFL.txt "${HOMM3_LICENCES}/Source Sans 3.txt" COPYONLY NO_SOURCE_PERMISSIONS)
function(homm3_licences target)
  set(texts "${HOMM3_LICENCES}/Dear ImGui.txt" "${HOMM3_LICENCES}/Source Sans 3.txt")
  target_sources(${target} PRIVATE ${texts})
  set_source_files_properties(${texts} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/licences)
endfunction()

add_library(DialogPainter STATIC
  ImGui/Canvas.cpp
  ImGui/CanvasPainter.cpp
  ImGui/ControlPainter.cpp
  ImGui/Painter.cpp
  "${browser}"
  "${CMAKE_CURRENT_BINARY_DIR}/Font.cpp")
target_include_directories(DialogPainter PRIVATE ImGui)
target_link_libraries(DialogPainter PUBLIC Dialogs PRIVATE DearImGui)
homm3_port_cpp(DialogPainter)

if(NOT HOMM3_PLATFORM STREQUAL "Web")
  add_subdirectory("${PROJECT_SOURCE_DIR}/tests/dialogs" tests)
endif()
