# Reuse the game's compiled units. Delay loading the optional media and
# force-feedback imports in this console test only.
add_executable(EraIntegration EXCLUDE_FROM_ALL
  "${era_root}/tests/integration.cpp" $<TARGET_OBJECTS:Heroes3>)
set_target_properties(EraIntegration PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/integration"
  OUTPUT_NAME "EraIntegration" SUFFIX ".exe")
target_compile_options(EraIntegration PRIVATE /MT /Gr /W3 /GX /O2 /DNDEBUG /D_WINDOWS)
target_include_directories(EraIntegration PRIVATE "${era_gen}" "$<TARGET_PROPERTY:Heroes3,INCLUDE_DIRECTORIES>")
get_target_property(era_test_libraries Heroes3 LINK_LIBRARIES)
target_link_libraries(EraIntegration PRIVATE ${era_test_libraries} delayimp.lib)
target_link_options(EraIntegration PRIVATE /SUBSYSTEM:CONSOLE /MAP:integration/EraIntegration.map /INCREMENTAL:NO /NODEFAULTLIB:LIBC
  /OPT:REF "/LIBPATH:${HOMM3_RETAIL_DIR}/imports"
  /DELAYLOAD:mss32.dll /DELAYLOAD:smackw32.dll /DELAYLOAD:binkw32.dll /DELAYLOAD:IFC20.dll)
