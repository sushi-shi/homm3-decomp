# Checks of the platform layer, with no game data.
add_executable(homm3_platform_tests platform.cpp)
target_link_libraries(homm3_platform_tests PRIVATE Platform Win32Shim)
homm3_posix_port(homm3_platform_tests)
add_test(NAME platform COMMAND homm3_platform_tests)

# The resource layer on an installed game, named by HOMM3_DATA. Both
# tests report themselves skipped when it is empty.
add_executable(homm3_resources resources.cpp)
homm3_posix_cpp(homm3_resources)
target_link_libraries(homm3_resources PRIVATE ResourceManager zlib)
add_test(NAME resources COMMAND homm3_resources "${HOMM3_DATA}")
add_test(NAME resources_repeatable
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:homm3_resources>" "-DDATA=${HOMM3_DATA}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/repeatable.cmake")
set_tests_properties(resources PROPERTIES SKIP_RETURN_CODE 77)
set_tests_properties(resources_repeatable PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:")

# The game on an installed copy, driven by the replays in replay/. It
# takes a few minutes of the processor's time and none of a display.
add_test(NAME gameplay
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:Heroes3>" "-DDATA=${HOMM3_DATA}"
          "-DREPLAYS=${CMAKE_CURRENT_SOURCE_DIR}/replay" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/gameplay"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/gameplay.cmake")
set_tests_properties(gameplay PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" TIMEOUT 3000)

# The language switch with the packs of HOMM3_LANGUAGES, a folder of
# packs made by tools/language_pack.py (docs/localization.md). Skipped
# without packs.
set(HOMM3_LANGUAGES "$ENV{HOMM3_LANGUAGES}" CACHE PATH
    "Folder of language packs for the language test; empty skips it")
add_test(NAME languages
  COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:Heroes3>" "-DDATA=${HOMM3_DATA}"
          "-DPACKS=${HOMM3_LANGUAGES}" "-DREPLAYS=${CMAKE_CURRENT_SOURCE_DIR}/replay"
          "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/languages"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/languages.cmake")
set_tests_properties(languages PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:" TIMEOUT 3000)
