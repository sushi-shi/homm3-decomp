# The oracle's harness for two people at one computer.
add_executable(EraHotseat WIN32 EXCLUDE_FROM_ALL
  "${era_root}/tests/hotseat/port.cpp" "${era_root}/tests/oracle/port/dump.cpp"
  $<TARGET_OBJECTS:Heroes3>)
set_target_properties(EraHotseat PROPERTIES OUTPUT_NAME EraOracle
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/hotseat/port")
homm3_cpp(EraHotseat)
target_compile_options(EraHotseat PRIVATE /Gr /O2 /Oy-)
target_include_directories(EraHotseat PRIVATE "${era_gen}" "${era_root}")
if(HOMM3_CXX17)
  target_sources(EraHotseat PRIVATE $<TARGET_OBJECTS:Win32Runtime>)
endif()
target_link_libraries(EraHotseat PRIVATE ${era_test_libraries})
target_link_options(EraHotseat PRIVATE /SUBSYSTEM:WINDOWS /MAP:hotseat/port/EraOracle.map /INCREMENTAL:NO
  /NODEFAULTLIB:LIBC /OPT:REF "/LIBPATH:${HOMM3_RETAIL_DIR}/imports")
