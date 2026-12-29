# Reuse the game's compiled units. Delay loading the optional media and
# force-feedback imports in this console test only.
set(wog_config "${era_root}/tests/wog.cfg")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${wog_config}")
file(READ "${wog_config}" wog_preset)
string(REPLACE "\n" "\\n\"\n\"" wog_preset "${wog_preset}")
file(GENERATE OUTPUT "${era_gen}/wog_preset.h"
  CONTENT "static const char wogPreset[] =\n\"${wog_preset}\";\n")

set(era_cases "${era_root}/tests/reference/suite.py")
set(era_reference "${era_gen}/era_reference.h")
add_custom_command(OUTPUT "${era_reference}"
  COMMAND "${Python3_EXECUTABLE}" "${era_cases}" "${era_reference}"
  DEPENDS "${era_cases}" "${era_root}/ports.tsv" "${era_root}/tests/reference/era-2.306.tsv"
  VERBATIM)
set(rule_groups "${era_gen}/rule_groups.h")
add_custom_command(OUTPUT "${rule_groups}"
  COMMAND "${Python3_EXECUTABLE}" "${era_root}/rule_groups.py" "${rule_groups}"
  DEPENDS "${era_root}/rule_groups.py"
  VERBATIM)
add_executable(EraIntegration EXCLUDE_FROM_ALL "${era_reference}" "${rule_groups}"
  "${era_root}/tests/integration.cpp" $<TARGET_OBJECTS:Heroes3>)
set_target_properties(EraIntegration PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/integration"
  OUTPUT_NAME "EraIntegration" SUFFIX ".exe")
homm3_cpp(EraIntegration)
target_compile_options(EraIntegration PRIVATE /Gr /O2)
target_include_directories(EraIntegration PRIVATE "${era_gen}" "${era_root}")
if(HOMM3_CXX17)
  target_sources(EraIntegration PRIVATE $<TARGET_OBJECTS:Win32Runtime>)
endif()
get_target_property(era_test_libraries Heroes3 LINK_LIBRARIES)
target_link_libraries(EraIntegration PRIVATE ${era_test_libraries})
if(NOT HOMM3_CXX17)
  target_link_libraries(EraIntegration PRIVATE delayimp.lib)
endif()
target_link_options(EraIntegration PRIVATE /SUBSYSTEM:CONSOLE /MAP:integration/EraIntegration.map /INCREMENTAL:NO /NODEFAULTLIB:LIBC
  /OPT:REF "/LIBPATH:${HOMM3_RETAIL_DIR}/imports"
  /DELAYLOAD:mss32.dll /DELAYLOAD:smackw32.dll /DELAYLOAD:binkw32.dll /DELAYLOAD:IFC20.dll)
