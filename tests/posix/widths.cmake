# The width of the screen is the player's view and nothing else: a week with
# the computer players (replay/week.replay) on screens of several widths, and
# on one that changes on the way, must end with the same saved games. The
# picture that the changed one saves on, where nothing moves, must be that of
# a screen which always had its width, and all its redraws must be whole
# (HOMM3_REDRAW_CHECK).
#
#   cmake -DPROGRAM=heroes3 -DDATA=/path/to/Heroes3 -DREPLAYS=dir -DWORK=dir
#         -P widths.cmake
if(NOT DATA)
  message("skipped: HOMM3_DATA is not set")
  return()
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(READ "${REPLAYS}/week.replay" script)
string(REPLACE "#~ " "" script "${script}")
file(WRITE "${WORK}/change.replay" "${script}")

foreach(width 800 932 1000 1064 1400 change)
  set(replay "${REPLAYS}/week.replay")
  set(start "${width}")
  if(width STREQUAL "change")
    set(replay "${WORK}/change.replay")
    set(start 800)
  endif()
  set(directory "${WORK}/${width}")
  file(MAKE_DIRECTORY "${directory}/shots" "${directory}/user" "${directory}/check")
  set(check "")
  if(width STREQUAL "change")
    set(check "HOMM3_REDRAW_CHECK=${directory}/check")
  endif()
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "HOMM3_DATA=${DATA}" "HOMM3_USER_DATA=${directory}/user"
      "HOMM3_INPUT_REPLAY=${replay}" "HOMM3_SCREEN_WIDTH=${start}" ${check}
      "HOMM3_SCREENSHOT=${directory}/shots/"
      SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
      "${PROGRAM}"
    WORKING_DIRECTORY "${directory}"
    RESULT_VARIABLE status
    OUTPUT_FILE "${directory}/output.txt" ERROR_FILE "${directory}/output.txt"
    TIMEOUT 600)
  if(NOT status EQUAL 0)
    file(READ "${directory}/output.txt" output)
    message(FATAL_ERROR "${width}: ended with ${status}\n${output}")
  endif()
  foreach(name porttest AUTOSAVE)
    file(GLOB save "${directory}/user/[Gg][Aa][Mm][Ee][Ss]/${name}.GM1")
    if(NOT save)
      message(FATAL_ERROR "${width}: no ${name}.GM1")
    endif()
    file(SHA256 "${save}" sum)
    if(width EQUAL 800)
      set(${name} "${sum}")
    elseif(NOT sum STREQUAL "${${name}}")
      message(FATAL_ERROR "${width}: ${name}.GM1 is not the one of the original's width")
    endif()
  endforeach()
endforeach()
file(READ "${WORK}/change/output.txt" output)
if(NOT output MATCHES "screen 1400x600.*screen 1000x600")
  message(FATAL_ERROR "the screen did not change its width\n${output}")
endif()
file(SHA256 "${WORK}/1000/shots/21-save-name.bmp" always)
file(SHA256 "${WORK}/change/shots/21-save-name.bmp" changed)
if(NOT always STREQUAL changed)
  message(FATAL_ERROR "another picture after the screen changed its width")
endif()
message(STATUS "the same saved games at every width")
