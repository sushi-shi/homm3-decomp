# Runs PROGRAM twice on DATA and fails unless both runs print the same.
#
#     cmake -DPROGRAM=homm3_resources -DDATA=/path/to/Heroes3 -P repeatable.cmake
if(NOT DATA)
  message("skipped: name an installed game (HOMM3_DATA) to read its archives")
  return()
endif()
foreach(run first second)
  execute_process(COMMAND "${PROGRAM}" "${DATA}"
    OUTPUT_VARIABLE output_${run} RESULT_VARIABLE result_${run})
  if(NOT result_${run} EQUAL 0)
    message(FATAL_ERROR "the ${run} run failed: ${result_${run}}")
  endif()
endforeach()
if(NOT output_first STREQUAL output_second)
  message(FATAL_ERROR "two runs printed different output")
endif()
string(LENGTH "${output_first}" length)
message("two runs printed the same ${length} bytes")
