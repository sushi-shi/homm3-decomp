add_library(MapText STATIC MapFile.cpp)
homm3_game_cpp(MapText)
target_link_libraries(MapText PRIVATE Platform zlib)
