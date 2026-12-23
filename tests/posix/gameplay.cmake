# The game, driven twice by each replay in tests/posix/replay: a new game
# that ends a turn, saves as porttest and quits, then a start that loads
# that save. The two runs of a replay must write the same screenshots,
# the same mix of sound and music (mix.wav beside them) and the same saved
# games. Each run gets a fresh player folder in WORK. Then the recording:
# the new game's input given as the host's and recorded, and the
# recording replayed, which must give the same screenshots, sound and
# saved games again.
#
#   cmake -DPROGRAM=heroes3 -DDATA=/path/to/Heroes3 -DREPLAYS=dir -DWORK=dir
#         -DCOMPARE_SAVES=homm3_compare_saves -P gameplay.cmake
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

# run(<name> <replay> [<player folder to start from>]); RUN_ENV adds
# variables to the game's environment.
function(run name replay)
  set(directory "${WORK}/${name}")
  file(MAKE_DIRECTORY "${directory}/shots" "${directory}/user")
  if(ARGC GREATER 2)
    file(COPY "${ARGV2}/" DESTINATION "${directory}/user")
  endif()
  if(NOT IS_ABSOLUTE "${replay}")
    set(replay "${REPLAYS}/${replay}")
  endif()
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "HOMM3_DATA=${DATA}" "HOMM3_USER_DATA=${directory}/user"
      "HOMM3_INPUT_REPLAY=${replay}" ${RUN_ENV}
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

# same_games(<first folder> <second folder> <what>): like same, but the
# saved games may differ in the bytes from uninitialized memory.
function(same_games first second what)
  file(GLOB_RECURSE files RELATIVE "${first}" "${first}/*")
  foreach(file IN LISTS files)
    if(file MATCHES "\\.[Gg][Mm][0-9]$")
      execute_process(COMMAND "${COMPARE_SAVES}" "${first}/${file}" "${second}/${file}"
        RESULT_VARIABLE differs OUTPUT_VARIABLE report)
    else()
      execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${first}/${file}" "${second}/${file}"
        RESULT_VARIABLE differs)
    endif()
    if(differs)
      message(FATAL_ERROR "${what}: ${file} differs between the runs\n${report}")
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

# The replay of the recording is recorded too, and its recording must
# equal the first. The two runs differ in when the input waits, and so in
# what the stack held before; their saves are compared apart from that.
configure_file("${REPLAYS}/new-game.replay" "${WORK}/recording-0.replay" COPYONLY)
set(RUN_ENV "HOMM3_INPUT_RECORD=${WORK}/recording-1.replay")
run(record-1 "${WORK}/recording-0.replay")
set(RUN_ENV "HOMM3_INPUT_RECORD=${WORK}/recording-2.replay")
run(record-2 "${WORK}/recording-1.replay")
set(RUN_ENV "")
same("${WORK}/record-1/shots" "${WORK}/record-2/shots" "recorded and replayed screenshots and sound")
same_games("${WORK}/record-1/user" "${WORK}/record-2/user" "recorded and replayed player folder")
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
  "${WORK}/recording-1.replay" "${WORK}/recording-2.replay" RESULT_VARIABLE differs)
if(differs)
  message(FATAL_ERROR "the replay of the recording recorded different input")
endif()
if(NOT EXISTS "${WORK}/record-2/user/Games/porttest.GM1")
  message(FATAL_ERROR "the replayed recording did not save porttest")
endif()

# Effects are heard with the music off: a walk's hoofbeats, and nothing
# before it but the map's own sounds; with both volumes off, nothing.
foreach(volume 5 0)
  set(folder "${WORK}/walk-start-${volume}")
  file(COPY "${WORK}/new-1/user/" DESTINATION "${folder}")
  file(READ "${folder}/registry.reg" settings)
  string(REGEX REPLACE "(\"Music Volume\"=dword:)[0-9a-f]+" "\\100000000" settings "${settings}")
  string(REGEX REPLACE "(\"Sound Volume\"=dword:)[0-9a-f]+" "\\10000000${volume}" settings "${settings}")
  file(WRITE "${folder}/registry.reg" "${settings}")
  run(walk-${volume} walk.replay "${folder}")
endforeach()
# expect(<loud|silent> <run> <from> <to>), in milliseconds.
function(expect how name from to)
  execute_process(COMMAND "${ASSETS}" ${how} "${WORK}/${name}/shots/mix.wav" ${from} ${to}
    RESULT_VARIABLE wrong OUTPUT_VARIABLE report)
  message(STATUS "${report}")
  if(wrong)
    message(FATAL_ERROR "${name} is not ${how} from ${from} to ${to} ms")
  endif()
endfunction()
expect(loud walk-5 25100 27000)
expect(silent walk-0 0 27900)

foreach(name walk-5 walk-0 new-1 new-2 load-1 load-2 record-1 record-2)
  file(SIZE "${WORK}/${name}/shots/mix.wav" bytes)
  if(bytes LESS 1000000)
    message(FATAL_ERROR "${name}: no sound was rendered")
  endif()
  file(REMOVE "${WORK}/${name}/shots/mix.wav")
endforeach()
