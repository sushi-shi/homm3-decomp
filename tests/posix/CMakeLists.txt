# Checks of the platform layer, with no game data.
add_executable(homm3_platform_tests platform.cpp)
target_link_libraries(homm3_platform_tests PRIVATE Platform Win32Shim)
homm3_posix_port(homm3_platform_tests)
add_test(NAME platform COMMAND homm3_platform_tests)
