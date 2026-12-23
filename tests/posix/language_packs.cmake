# Nothing is forgotten in a language pack: tools/validate_pack.py on each
# folder of PACKS, against the installed game of DATA and the reviewed
# exceptions of locales/exceptions.
#
#   cmake -DPYTHON=python3 -DDATA=/path/to/Heroes3 -DPACKS=dir -DTOOLS=dir
#         -P language_packs.cmake
if(NOT DATA OR NOT PACKS)
  message("skipped: HOMM3_DATA or HOMM3_LANGUAGES is not set")
  return()
endif()
file(GLOB settings "${PACKS}/*/language.ini")
set(folders "")
foreach(file IN LISTS settings)
  get_filename_component(folder "${file}" DIRECTORY)
  list(APPEND folders "${folder}")
endforeach()
if(NOT folders)
  message("skipped: no language pack in ${PACKS}")
  return()
endif()
execute_process(
  COMMAND "${PYTHON}" -B "${TOOLS}/validate_pack.py" --english "${DATA}" ${folders}
  RESULT_VARIABLE status)
if(NOT status EQUAL 0)
  message(FATAL_ERROR "a language pack is incomplete or wrong")
endif()
