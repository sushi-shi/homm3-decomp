# The language switch (docs/localization.md), on an installed game and the
# language packs of PACKS, one folder per pack as tools/language_pack.py
# writes them. Each pack in turn: start in English, press the language
# button of System Options once, take the screens of language-end.replay in
# that language, then start the game again on the same player folder: it
# must come up in that language. Then all packs at once: press the button
# until English comes back. Those screens must be the same as those of a
# run without packs that clicked the same places.
#
#   cmake -DPROGRAM=heroes3 -DDATA=/path/to/Heroes3 -DPACKS=dir
#         -DREPLAYS=dir -DWORK=dir -P languages.cmake
if(NOT DATA)
  message("skipped: HOMM3_DATA is not set")
  return()
endif()
if(NOT PACKS)
  message("skipped: HOMM3_LANGUAGES is not set")
  return()
endif()
file(GLOB settings RELATIVE "${PACKS}" "${PACKS}/*/pack.ini")
set(codes "")
foreach(file IN LISTS settings)
  get_filename_component(code "${file}" DIRECTORY)
  list(APPEND codes "${code}")
endforeach()
list(SORT codes)
if(NOT codes)
  message("skipped: no language pack in ${PACKS}")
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
file(READ "${REPLAYS}/language-start.replay" start)
file(READ "${REPLAYS}/language-end.replay" end)

# run(<name> <presses> [<pack>...]): the replay with that many presses of
# the language button, in a fresh player folder holding the packs named.
function(run name presses)
  set(directory "${WORK}/${name}")
  file(MAKE_DIRECTORY "${directory}/shots" "${directory}/user/languages")
  foreach(code IN LISTS ARGN)
    file(COPY "${PACKS}/${code}" DESTINATION "${directory}/user/languages")
  endforeach()
  set(replay "${start}")
  foreach(press RANGE 1 ${presses})
    string(APPEND replay "+500 click 514 309\n+1500 shot 06-language-${press}\n")
  endforeach()
  string(APPEND replay "${end}")
  file(WRITE "${directory}/input.replay" "${replay}")
  play("${directory}" "${directory}/input.replay")
  fought(${name})
endfunction()

# fought(<run>): fail unless the script's clicks led through a battle and
# opened its two windows. The screen's last four rows are the frame of the
# resource bar on the map, also below a dialog, and that of the control panel
# in a battle. Each window covers a place where the battle showed bare ground.
function(fought run)
  bottom(${run} 12-map map 9600)
  foreach(shot 33-battle 34-creature 35-results)
    bottom(${run} ${shot} rows 9600)
    if(rows STREQUAL map)
      message(FATAL_ERROR "${run}: ${shot} does not show a battle; the clicks of language-end.replay missed")
    endif()
  endforeach()
  ground(${run} 33-battle 160 495 bare)
  ground(${run} 34-creature 160 495 creature)
  if(creature STREQUAL bare)
    message(FATAL_ERROR "${run}: 34-creature shows no creature's information")
  endif()
  ground(${run} 33-battle 400 520 bare)
  ground(${run} 35-results 400 520 results)
  if(results STREQUAL bare)
    message(FATAL_ERROR "${run}: 35-results shows no results")
  endif()
endfunction()

# A hundred pixels of a screen, from this one to the right.
function(ground run shot x y result)
  math(EXPR offset "54 + (599 - ${y}) * 2400 + ${x} * 3")
  file(READ "${WORK}/${run}/shots/${shot}.bmp" pixels OFFSET ${offset} LIMIT 300 HEX)
  set(${result} "${pixels}" PARENT_SCOPE)
endfunction()

# restart(<name> <run>): start the game again on the player folder <run>
# left, to the main menu.
function(restart name from)
  set(directory "${WORK}/${name}")
  file(MAKE_DIRECTORY "${directory}/shots")
  file(COPY "${WORK}/${from}/user" DESTINATION "${directory}")
  play("${directory}" "${REPLAYS}/language-restart.replay")
endfunction()

function(play directory replay)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env
      "HOMM3_DATA=${DATA}" "HOMM3_USER_DATA=${directory}/user"
      "HOMM3_INPUT_REPLAY=${replay}"
      "HOMM3_SCREENSHOT=${directory}/shots/" "HOMM3_AUDIO_RENDER=${directory}/mix.wav"
      SDL_VIDEODRIVER=dummy
      ${prefix} "${PROGRAM}"
    WORKING_DIRECTORY "${directory}"
    RESULT_VARIABLE status
    OUTPUT_FILE "${directory}/output.txt" ERROR_FILE "${directory}/output.txt"
    TIMEOUT 900)
  if(NOT status EQUAL 0)
    file(READ "${directory}/output.txt" output)
    message(FATAL_ERROR "${directory}: the replay ended with ${status}\n${output}")
  endif()
endfunction()

function(compare first second shot result)
  execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
    "${WORK}/${first}/shots/${shot}.bmp" "${WORK}/${second}/shots/${shot}.bmp"
    RESULT_VARIABLE differs)
  set(${result} ${differs} PARENT_SCOPE)
endfunction()

# The status line and the date: the 46 rows at the bottom of the screen,
# the first rows of the bottom-up 800 by 600 BMP after its 54-byte header.
# Or as many bytes of them as given.
function(bottom run shot result)
  set(bytes 110400)
  if(ARGC GREATER 3)
    set(bytes ${ARGV3})
  endif()
  file(READ "${WORK}/${run}/shots/${shot}.bmp" rows OFFSET 54 LIMIT ${bytes} HEX)
  set(${result} "${rows}" PARENT_SCOPE)
endfunction()

# Screens with text of the text resources, which show the language, and the
# main menu's buttons. 13-confirm shows System Options, where only a run
# with packs has the language button.
set(localized 11-save 14-menu 15-scenarios 20-town-quick-view 21-town 22-hall
    23-marketplace 24-mage-guild 25-fort 26-recruit 27-hero-screen 28-overview
    30-spell-book 31-adventure-options 32-puzzle 34-creature 35-results
    36-high-scores 38-campaigns 39-advanced-options)
# 37-credits is not compared: CreditsWait copies the panel's background
# from the screen with a transparent blit, so the menu art's key-colour
# pixels keep what the new bitmap's memory held, which differs with any
# other allocation before it.
set(after 07-map 08-hero 09-end-turn 10-map 12-map 33-battle ${localized})
list(LENGTH codes count)
math(EXPR presses "${count} + 1")
run(english ${presses})
restart(english-again english)
bottom(english 06-language-1 english_bottom)

foreach(code IN LISTS codes)
  run(${code} 1 ${code})
  # At the press, the status line and the date below the window change too.
  bottom(${code} 06-language-1 rows)
  if(rows STREQUAL english_bottom)
    message(FATAL_ERROR "${code}: the status line kept its language at the switch")
  endif()
  # A screen for which the releases have nothing, with the reviewed reason:
  #   38-campaigns<TAB>screen<TAB>why
  set(untranslated "")
  set(exceptions "${CMAKE_CURRENT_LIST_DIR}/../../locales/exceptions/${code}.txt")
  if(EXISTS "${exceptions}")
    file(STRINGS "${exceptions}" untranslated REGEX "^[^#\t]+\tscreen\t.")
    list(TRANSFORM untranslated REPLACE "\t.*" "")
  endif()
  foreach(shot IN LISTS localized)
    compare(english ${code} ${shot} differs)
    if(NOT differs AND NOT shot IN_LIST untranslated)
      message(FATAL_ERROR "${code}: ${shot} is the English screen")
    elseif(differs AND shot IN_LIST untranslated)
      message(FATAL_ERROR "${code}: ${shot} is not the English screen, as locales/exceptions says")
    endif()
  endforeach()
  # The choice outlives the program.
  restart(${code}-again ${code})
  compare(english-again ${code}-again 02-scenarios differs)
  if(NOT differs)
    message(FATAL_ERROR "${code}: the game started again in English")
  endif()
  message(STATUS "${code}: switched; screens in ${WORK}/${code}/shots")
endforeach()

# A pack the game cannot show is refused with the reason and left out of the
# switch: an older format (language.ini), a newer one, an unknown code page.
set(directory "${WORK}/refused")
set(folders "${directory}/user/languages")
file(MAKE_DIRECTORY "${directory}/shots")
file(WRITE "${folders}/old/language.ini" "name=Old\ncodepage=1252\n")
file(WRITE "${folders}/new/pack.ini" "format=99\nname=New\ncodepage=1252\n")
file(WRITE "${folders}/page/pack.ini" "format=4\nname=Page\ncodepage=1253\n")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E env
    "HOMM3_DATA=${DATA}" "HOMM3_USER_DATA=${directory}/user"
    "HOMM3_INPUT_REPLAY=${REPLAYS}/language-restart.replay"
    "HOMM3_SCREENSHOT=${directory}/shots/" "HOMM3_AUDIO_RENDER=${directory}/mix.wav"
    SDL_VIDEODRIVER=dummy
    ${prefix} "${PROGRAM}"
  WORKING_DIRECTORY "${directory}"
  RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE output TIMEOUT 900)
foreach(line
    "old.language.ini: the pack has format 2 and this game reads format 4"
    "new.pack.ini: the pack has format 99 and this game reads format 4"
    "page.pack.ini: this game does not know the pack's code page 1253")
  if(NOT output MATCHES "${line}")
    message(FATAL_ERROR "no report \"${line}\" in\n${output}")
  endif()
endforeach()
if(status EQUAL 0)
  message(FATAL_ERROR "a refused language pack did not make an unattended run fail")
endif()

run(round ${presses} ${codes})
# With System Options still open, the whole screen is as before the first press:
# the player's colors, the lists and buttons behind the window, its shadow.
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files
  "${WORK}/round/shots/05-options.bmp" "${WORK}/round/shots/06-language-${presses}.bmp"
  RESULT_VARIABLE differs)
if(differs)
  message(FATAL_ERROR "back in English, System Options or the screen behind it"
                      " differs from before the first press")
endif()
bottom(round 06-language-${presses} rows)
if(NOT rows STREQUAL english_bottom)
  message(FATAL_ERROR "back in English, the status line differs from a run that never switched")
endif()
# A switch looks for nothing that neither archive holds.
file(READ "${WORK}/round/output.txt" output)
if(output MATCHES "[^\n]*could not find[^\n]*")
  message(FATAL_ERROR "round: ${CMAKE_MATCH_0}")
endif()
foreach(shot IN LISTS after)
  compare(english round ${shot} differs)
  if(differs)
    message(FATAL_ERROR "back in English, ${shot} differs from a run that never switched")
  endif()
endforeach()
restart(round-again round)
compare(english-again round-again 02-scenarios differs)
if(differs)
  message(FATAL_ERROR "back in English, the game started again in another language")
endif()
message(STATUS "through ${codes} and back: the English screens are the same")
