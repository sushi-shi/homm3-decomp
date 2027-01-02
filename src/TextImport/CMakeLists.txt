# Map text is decoded independently of any installed language packs.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(tables "${CMAKE_CURRENT_BINARY_DIR}/MapCharacters.inc")
set(generator "${PROJECT_SOURCE_DIR}/tools/map_characters.py")
add_custom_command(OUTPUT "${tables}"
  COMMAND "${Python3_EXECUTABLE}" -B "${generator}" "${tables}"
  DEPENDS "${generator}" "${PROJECT_SOURCE_DIR}/tools/character_set.py" VERBATIM)
add_library(TextImport STATIC Encoding.cpp MapFile.cpp "${tables}")
homm3_game_cpp(TextImport)
target_include_directories(TextImport PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_link_libraries(TextImport PRIVATE Platform MapText)
