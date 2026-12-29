# The game with a list of random maps in place of its menu (era/tests/oracle/random_maps.py).
add_executable(EraGenerator WIN32 EXCLUDE_FROM_ALL
  "${era_root}/tests/oracle/port/generator.cpp" $<TARGET_OBJECTS:Heroes3>)
set_target_properties(EraGenerator PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/oracle/port")
homm3_cpp(EraGenerator)
target_compile_options(EraGenerator PRIVATE /Gr /O2)
target_include_directories(EraGenerator PRIVATE "${era_gen}" "${era_root}")
if(HOMM3_CXX17)
  target_sources(EraGenerator PRIVATE $<TARGET_OBJECTS:Win32Runtime>)
endif()
target_link_libraries(EraGenerator PRIVATE ${era_test_libraries})
target_link_options(EraGenerator PRIVATE /SUBSYSTEM:WINDOWS /MAP:oracle/port/EraGenerator.map /INCREMENTAL:NO
  /NODEFAULTLIB:LIBC /OPT:REF "/LIBPATH:${HOMM3_RETAIL_DIR}/imports")
