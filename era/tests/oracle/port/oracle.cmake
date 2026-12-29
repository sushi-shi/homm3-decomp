# The game with the harness of era/tests/oracle in place of its menu and mouse.
add_executable(EraOracle WIN32 EXCLUDE_FROM_ALL
  "${era_root}/tests/oracle/port/oracle.cpp" "${era_root}/tests/oracle/port/dump.cpp"
  $<TARGET_OBJECTS:Heroes3>)
set_target_properties(EraOracle PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/oracle/port")
homm3_cpp(EraOracle)
target_compile_options(EraOracle PRIVATE /Gr /O2 /Oy-)
target_include_directories(EraOracle PRIVATE "${era_gen}" "${era_root}")
if(HOMM3_CXX17)
  target_sources(EraOracle PRIVATE $<TARGET_OBJECTS:Win32Runtime>)
endif()
target_link_libraries(EraOracle PRIVATE ${era_test_libraries})
target_link_options(EraOracle PRIVATE /SUBSYSTEM:WINDOWS /MAP:oracle/port/EraOracle.map /INCREMENTAL:NO
  /NODEFAULTLIB:LIBC /OPT:REF "/LIBPATH:${HOMM3_RETAIL_DIR}/imports")
