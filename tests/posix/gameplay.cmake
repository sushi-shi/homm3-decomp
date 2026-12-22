# The game, driven twice by each replay in tests/posix/replay: a new game
# that ends a turn, saves as porttest and quits, then a start that loads
# that save. The two runs of a replay must write the same screenshots,
# the same mix of sound and music (mix.wav beside them) and the same saved
# games. Each run gets a fresh player folder in WORK.
#
#   cmake -DPROGRAM=heroes3 -DDATA=/path/to/Heroes3 -DREPLAYS=dir -DWORK=dir
#         -P gameplay.cmake
#
# The runs disable address randomization where setarch can, so that the
# fields the game saves from uninitialized memory (docs/porting.md) come
# out the same too.
if(NOT DATA)
  message("skipped: HOMM3_DATA is not set")
  return()
endif()

find_program(SETARCH setarch)
set(prefix "")
if(SETARCH)
  execute_process(COMMAND "${SETARCH}" -R true RESULT_VARIABLE works OUTPUT_QUIET ERROR_QUIET)
  if(works EQUAL 0)
    set(prefix "${SETARCH}" -R)
  endif()
endif()

file(REMOVE_RECURSE "${WORK}")

# run(<name> <replay> [<player folder to start from>])
function(run name replay)
  set(directory "${WORK}/${name}")
  file(MAKE_DIRECTORY "${directory}/shots" "${directory}/user")
  if(ARGC GREATER 2)
    file(COPY "${ARGV2}/" DESTINATION "${directory}/user")
  endif()
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "HOMM3_DATA=${DATA}" "HOMM3_USER_DATA=${directory}/user"
      "HOMM3_INPUT_REPLAY=${REPLAYS}/${replay}"
      "HOMM3_SCREENSHOT=${directory}/shots/" "HOMM3_AUDIO_RENDER=${directory}/shots/mix.wav"
      SDL_VIDEODRIVER=dummy
      ${prefix} "${PROGRAM}"
    WORKING_DIRECTORY "${directory}"
    RESULT_VARIABLE status
    OUTPUT_FILE "${directory}/output.txt" ERROR_FILE "${directory}/output.txt"
    TIMEOUT 600)
  if(NOT status EQUAL 0)
    file(READ "${directory}/output.txt" output)
    message(FATAL_ERROR "${name}: ${replay} ended with ${status}\n${output}")
  endif()
endfunction()

# same(<first folder> <second folder> <what>)
function(same first second what)
  file(GLOB_RECURSE files RELATIVE "${first}" "${first}/*")
  if(NOT files)
    message(FATAL_ERROR "${what}: ${first} is empty")
  endif()
  foreach(file IN LISTS files)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${first}/${file}" "${second}/${file}"
      RESULT_VARIABLE differs)
    if(differs)
      message(FATAL_ERROR "${what}: ${file} differs between the runs")
    endif()
  endforeach()
  list(LENGTH files count)
  message(STATUS "${what}: ${count} files the same in both runs")
endfunction()

run(new-1 new-game.replay)
run(new-2 new-game.replay)
same("${WORK}/new-1/shots" "${WORK}/new-2/shots" "new game screenshots and sound")
same("${WORK}/new-1/user" "${WORK}/new-2/user" "new game player folder")
foreach(expected Games/porttest.GM1 Games/AUTOSAVE.GM1 registry.reg)
  if(NOT EXISTS "${WORK}/new-1/user/${expected}")
    message(FATAL_ERROR "the new game did not write ${expected}")
  endif()
endforeach()

run(load-1 load-game.replay "${WORK}/new-1/user")
run(load-2 load-game.replay "${WORK}/new-2/user")
same("${WORK}/load-1/shots" "${WORK}/load-2/shots" "load game screenshots and sound")

foreach(name new-1 new-2 load-1 load-2)
  file(SIZE "${WORK}/${name}/shots/mix.wav" bytes)
  if(bytes LESS 1000000)
    message(FATAL_ERROR "${name}: no sound was rendered")
  endif()
  file(REMOVE "${WORK}/${name}/shots/mix.wav")
endforeach()
