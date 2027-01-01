# A folder of packs made by tools/language_pack.py (docs/localization.md).
set(HOMM3_LANGUAGES "$ENV{HOMM3_LANGUAGES}" CACHE PATH
    "Folder of language packs for the language tests; empty skips them")

if(HOMM3_PLATFORM STREQUAL "Web")
  # The browser build: the page in a headless Chromium, driven by the same
  # replays as the gameplay test below, with the installed game served
  # from HOMM3_DATA and the player's folder in IndexedDB. HOMM3_CHROMIUM
  # names the browser and HOMM3_WEB_REFERENCE, if set, a finished
  # gameplay run of the Linux build to compare the screenshots with, with its
  # language run beside it. The test reports itself skipped without data or
  # without a browser.
  set(HOMM3_CHROMIUM "$ENV{HOMM3_CHROMIUM}" CACHE FILEPATH "Chromium for the browser test")
  set(HOMM3_WEB_REFERENCE "$ENV{HOMM3_WEB_REFERENCE}" CACHE PATH
      "The Linux build's tests/gameplay folder to compare the browser's screenshots with")
  find_program(HOMM3_NODE node REQUIRED)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME browser
    COMMAND "${HOMM3_NODE}" "${PROJECT_SOURCE_DIR}/web/test/browser-test.mjs"
      --page "$<TARGET_FILE_DIR:Heroes3>" --data "${HOMM3_DATA}" --chromium "${HOMM3_CHROMIUM}"
      --python "${Python3_EXECUTABLE}"
      --replays "${CMAKE_CURRENT_SOURCE_DIR}/replay" --work "${CMAKE_CURRENT_BINARY_DIR}/browser"
      --languages "${HOMM3_LANGUAGES}" --reference "${HOMM3_WEB_REFERENCE}")
  set_tests_properties(browser PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" RESOURCE_LOCK browser TIMEOUT 3600)
  return()
endif()

# Checks of the platform layer, with no game data.
add_executable(homm3_platform_tests platform.cpp)
target_include_directories(homm3_platform_tests PRIVATE
  "${PROJECT_SOURCE_DIR}/vendor/zlib-1.1.3")
target_link_libraries(homm3_platform_tests PRIVATE Platform)
homm3_port_cpp(homm3_platform_tests)
add_test(NAME platform COMMAND homm3_platform_tests)

# The order of names and the absolute form of paths, as in the runtime that
# the original called.
add_executable(homm3_names names.cpp)
target_link_libraries(homm3_names PRIVATE Platform)
homm3_port_cpp(homm3_names)
add_test(NAME names COMMAND homm3_names)

# The delays between the player and the game, recording and not. They are
# real time, so no other test runs beside them.
add_executable(homm3_timing timing.cpp)
target_link_libraries(homm3_timing PRIVATE Platform)
homm3_port_cpp(homm3_timing)
foreach(way record plain)
  add_test(NAME timing_${way}
    COMMAND homm3_timing "${CMAKE_CURRENT_BINARY_DIR}/timing-${way}" ${way})
  set_tests_properties(timing_${way} PROPERTIES RUN_SERIAL TRUE TIMEOUT 120)
endforeach()

# The window on the host's own screen, for a person or a screenshot to
# judge. The test only opens it on SDL's dummy screen.
add_executable(homm3_window window.cpp)
target_link_libraries(homm3_window PRIVATE Platform)
homm3_port_cpp(homm3_window)
add_test(NAME window COMMAND homm3_window 0)
set_tests_properties(window PROPERTIES ENVIRONMENT SDL_VIDEODRIVER=dummy)

# The text layer: double-byte characters, line breaking and messages.
add_executable(homm3_text_tests text.cpp)
homm3_game_cpp(homm3_text_tests)
target_link_libraries(homm3_text_tests PRIVATE ResourceManager zlib)
add_test(NAME text COMMAND homm3_text_tests)

# Every string the game shows is behind a code, and the tools of the
# languages catch what they are for (docs/localization.md).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME messages
  COMMAND "${Python3_EXECUTABLE}" -B "${PROJECT_SOURCE_DIR}/tools/check_messages.py")
add_test(NAME language_tools
  COMMAND "${Python3_EXECUTABLE}" -B "${PROJECT_SOURCE_DIR}/tests/test_language_tools.py")
# With an installed game it also reads every map there.
add_test(NAME map_texts
  COMMAND "${Python3_EXECUTABLE}" -B "${PROJECT_SOURCE_DIR}/tests/test_map_texts.py" "${HOMM3_DATA}")

# The resource layer on an installed game, named by HOMM3_DATA. Both
# tests report themselves skipped when it is empty.
add_executable(homm3_resources resources.cpp)
homm3_game_cpp(homm3_resources)
target_link_libraries(homm3_resources PRIVATE ResourceManager zlib)
add_test(NAME resources COMMAND homm3_resources "${HOMM3_DATA}")
add_test(NAME resources_repeatable
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:homm3_resources>" "-DDATA=${HOMM3_DATA}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/repeatable.cmake")
set_tests_properties(resources PROPERTIES SKIP_RETURN_CODE 77)
set_tests_properties(resources_repeatable PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:")

# Every sound, movie, piece of music and picture of the installed game
# loads, checked against its own file and not against another run.
add_executable(homm3_assets assets.cpp)
homm3_game_cpp(homm3_assets)
target_link_libraries(homm3_assets PRIVATE ResourceManager zlib)
foreach(kind sounds movies music graphics)
  add_test(NAME assets_${kind} COMMAND homm3_assets ${kind} "${HOMM3_DATA}")
  set_tests_properties(assets_${kind} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 1500)
endforeach()

# Every frame of every sprite of the installed game, drawn whole, mirrored
# and cut at every edge, against a renderer of the test's own.
add_executable(homm3_sprites sprites.cpp)
homm3_game_cpp(homm3_sprites)
target_link_libraries(homm3_sprites PRIVATE ResourceManager zlib)
add_test(NAME sprites COMMAND homm3_sprites "${HOMM3_DATA}")
set_tests_properties(sprites PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 3000)

# Names the offsets at which two saved games differ.
add_executable(homm3_compare_saves compare_saves.cpp)
target_include_directories(homm3_compare_saves PRIVATE "${PROJECT_SOURCE_DIR}/include"
  "${PROJECT_SOURCE_DIR}/vendor/zlib-1.1.3")
target_link_libraries(homm3_compare_saves PRIVATE zlib)
homm3_port_cpp(homm3_compare_saves)

# The templates can be generated without any of the player's files.
add_test(NAME default_settings
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/default_settings.py"
          "$<TARGET_FILE:Heroes3>" "$<TARGET_FILE:MapEditor>" "$<TARGET_FILE:CampaignEditor>")
set_tests_properties(default_settings PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

set(fixes "")
if(HOMM3_FIX_BUGS)
  set(fixes --fixes)
endif()

# A settings change survives a forced stop before the game exits.
add_test(NAME settings
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/settings.py"
          "$<TARGET_FILE:Heroes3>" "${HOMM3_DATA}" ${fixes})
set_tests_properties(settings PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

# The game on an installed copy, driven by the replays in replay/. It
# takes a few minutes of the processor's time and none of a display.
add_test(NAME gameplay
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:Heroes3>" "-DDATA=${HOMM3_DATA}"
          "-DCOMPARE_SAVES=$<TARGET_FILE:homm3_compare_saves>"
          "-DASSETS=$<TARGET_FILE:homm3_assets>"
          "-DREPLAYS=${CMAKE_CURRENT_SOURCE_DIR}/replay" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/gameplay"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/gameplay.cmake")
set_tests_properties(gameplay PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" TIMEOUT 3000)

# The scenes of the comparison with the original game (tests/feel), played
# by the port alone: its pictures against the hashes of those that were the
# original's, pixel for pixel.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME pictures
  COMMAND "${Python3_EXECUTABLE}" -B "${PROJECT_SOURCE_DIR}/tests/feel/feel.py"
          --port "$<TARGET_FILE:Heroes3>" "--data=${HOMM3_DATA}"
          --work "${CMAKE_CURRENT_BINARY_DIR}/feel" check ${fixes})
set_tests_properties(pictures PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 1500)

# Every partial redraw against a complete one, through three fights, a walk,
# a town and nine numbered battles, three of them sieges, and the menus in
# English and in the packs of HOMM3_LANGUAGES.
add_test(NAME redraw
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:Heroes3>" "-DDATA=${HOMM3_DATA}"
          "-DREPLAYS=${CMAKE_CURRENT_SOURCE_DIR}/replay" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/redraw"
          "-DPACKS=${HOMM3_LANGUAGES}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/redraw.cmake")
set_tests_properties(redraw PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" TIMEOUT 5000)

# The first installed campaign supplies the map. This exercises the live
# header reader and keyboard independently of the optional language packs.
add_test(NAME utf8
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/utf8.py"
          "$<TARGET_FILE:Heroes3>" "${HOMM3_DATA}")
set_tests_properties(utf8 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)

# The language switch with the packs of HOMM3_LANGUAGES, a folder of
# packs made by tools/language_pack.py (docs/localization.md). Skipped
# without packs.
add_test(NAME language_packs
  COMMAND "${CMAKE_COMMAND}" "-DPYTHON=${Python3_EXECUTABLE}" "-DDATA=${HOMM3_DATA}"
          "-DPACKS=${HOMM3_LANGUAGES}" "-DTOOLS=${PROJECT_SOURCE_DIR}/tools"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/language_packs.cmake")
set_tests_properties(language_packs PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:")
add_test(NAME languages
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:Heroes3>" "-DDATA=${HOMM3_DATA}"
          "-DPACKS=${HOMM3_LANGUAGES}" "-DREPLAYS=${CMAKE_CURRENT_SOURCE_DIR}/replay"
          "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/languages"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/languages.cmake")
set_tests_properties(languages PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" TIMEOUT 3000)
add_test(NAME language_maps
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/maps.py"
          "--program=$<TARGET_FILE:Heroes3>" "--data=${HOMM3_DATA}" "--packs=${HOMM3_LANGUAGES}"
          "--work=${CMAKE_CURRENT_BINARY_DIR}/language_maps")
set_tests_properties(language_maps PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" TIMEOUT 3000)

# The sizes and offsets of the game's records: saved games and maps depend
# on Visual C++'s layout.
add_library(homm3_engine_types OBJECT "${PROJECT_SOURCE_DIR}/tests/engine_types.cpp"
  "${PROJECT_SOURCE_DIR}/tests/record_layouts.cpp")
homm3_game_cpp(homm3_engine_types)
include("${PROJECT_SOURCE_DIR}/tests/editor/resources.cmake")

include("${PROJECT_SOURCE_DIR}/tests/editor/campaign.cmake")
