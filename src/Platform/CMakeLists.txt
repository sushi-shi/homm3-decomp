# The platform interfaces of include/Platform and their POSIX backend.
add_library(Platform STATIC
  Random.cpp
  Posix/File.cpp)
target_include_directories(Platform PUBLIC "${PROJECT_SOURCE_DIR}/include")
homm3_posix_port(Platform)

# Temporary: the Win32 and Microsoft runtime names that shared sources
# still use. Each goes when its callers move to an interface.
add_library(Win32Shim STATIC
  Win32Shim/msvcrt.cpp
  Win32Shim/victor_pcx.cpp
  Win32Shim/windows.cpp)
target_include_directories(Win32Shim PRIVATE
  "${PROJECT_SOURCE_DIR}/include/Platform/Win32Shim"
  "${PROJECT_SOURCE_DIR}/include/Game"
  "${PROJECT_SOURCE_DIR}/vendor/victor-4.11")
target_include_directories(Win32Shim PUBLIC "${PROJECT_SOURCE_DIR}/include")
homm3_posix_port(Win32Shim)
