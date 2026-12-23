# The redraw check (docs/porting.md, Drawing) through recorded play: the
# game of new-game.replay, then three fights, a walk over the map and a town,
# then numbered battles. After each partial redraw the picture must equal
# a complete one, and no shadow may fall twice on a pixel.
#
#   cmake -DPROGRAM=heroes3 -DDATA=/path/to/Heroes3 -DREPLAYS=dir -DWORK=dir
#         -P redraw.cmake
if(NOT DATA)
  message("skipped: HOMM3_DATA is not set")
  return()
endif()

file(REMOVE_RECURSE "${WORK}")

# run(<name> <replay> [<variable of the game's environment>...])
function(run name replay)
  set(directory "${WORK}/${name}")
  file(MAKE_DIRECTORY "${directory}/shots" "${directory}/user" "${directory}/check")
  if(NOT name STREQUAL "start")
    file(COPY "${WORK}/start/user/" DESTINATION "${directory}/user")
  endif()
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "HOMM3_DATA=${DATA}" "HOMM3_USER_DATA=${directory}/user"
      "HOMM3_INPUT_REPLAY=${REPLAYS}/${replay}" ${ARGN}
      "HOMM3_SCREENSHOT=${directory}/shots/"
      SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
      "${PROGRAM}"
    WORKING_DIRECTORY "${directory}"
    RESULT_VARIABLE status
    OUTPUT_FILE "${directory}/output.txt" ERROR_FILE "${directory}/output.txt"
    TIMEOUT 900)
  if(NOT status EQUAL 0)
    file(READ "${directory}/output.txt" output)
    set(faults "")
    if(EXISTS "${directory}/check/redraw.txt")
      file(STRINGS "${directory}/check/redraw.txt" faults REGEX "pixels" LIMIT_COUNT 20)
      string(REPLACE ";" "\n" faults "${faults}")
    endif()
    message(FATAL_ERROR "${name}: ${replay} ended with ${status}\n${output}\n${faults}")
  endif()
endfunction()

# checked(<name> <kind of check> <least number>...): the run did what it
# is there for.
function(checked name)
  file(READ "${WORK}/${name}/check/checks.txt" checks)
  while(ARGN)
    list(POP_FRONT ARGN kind least)
    set(count 0)
    if(checks MATCHES "([0-9]+) ${kind}\n")
      set(count "${CMAKE_MATCH_1}")
    endif()
    if(count LESS least)
      message(FATAL_ERROR "${name}: ${count} checks of ${kind}, not ${least}\n${checks}")
    endif()
    message(STATUS "${name}: ${count} checks of ${kind}")
  endwhile()
endfunction()

run(start new-game.replay)
foreach(name battle panels spells walk town)
  run(${name} redraw-${name}.replay "HOMM3_REDRAW_CHECK=${WORK}/${name}/check")
endforeach()
checked(battle DrawFrame 100 PlayAnimation 100 Fly 50 "window: TCombatWindow" 50)
checked(panels battlefield 300 DrawFrame 300)
checked(spells DrawFrame 200 PowEffect 20 "window: TSpellbookWindow" 1)
checked(walk "adventure map" 200 "window: TViewWorldWindow" 1 "window: TPuzzleWindow" 1)
checked(town town 30 "window: TTownScreenWindow" 30)
run(battles redraw-battles.replay "HOMM3_REDRAW_CHECK=${WORK}/battles/check"
    HOMM3_REDRAW_COMBATS=1-9)
checked(battles DrawFrame 5000 PlayAnimation 1000 PowEffect 500)
