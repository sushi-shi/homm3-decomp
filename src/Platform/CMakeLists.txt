# The platform interfaces of include/Platform and their POSIX backend.
add_library(Platform STATIC
  Random.cpp
  Posix/File.cpp)
target_include_directories(Platform PUBLIC "${PROJECT_SOURCE_DIR}/include")
homm3_posix_port(Platform)
