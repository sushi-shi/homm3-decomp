# The functions the generated src/CMakeLists.txt and src/*/CMakeLists.txt
# call. Those files are written by `homm3 clean` from the same model as the
# .dsp files beside them: every unit with its own compiler profile, every
# program with its recovered link line.

set_property(GLOBAL PROPERTY HOMM3_COMPILERS "")

# homm3_compiler(<key> <cache variable> <description>)
#
# A compiler some units were built with besides Visual C++ 6.0 SP3. Its VC98
# directory is the cache variable (default: the environment variable of the
# same name); empty compiles those units with the default compiler.
function(homm3_compiler key variable description)
  set(${variable} "$ENV{${variable}}" CACHE PATH "${description}")
  set_property(GLOBAL APPEND PROPERTY HOMM3_COMPILERS "${key}")
  set_property(GLOBAL PROPERTY "HOMM3_COMPILER_${key}" "${variable}")
endfunction()

# homm3_image(<key> PROGRAM <name> SIZE <bytes> SHA256 <hash>)
#
# One of the three programs. tools/retail_inputs.py writes the files its
# resource script names beside the script (src/Game/heroes3.ico,
# src/Editor/res/...): the program's own pictures when HOMM3_<KEY>_EXE names
# your copy of it, placeholders in the formats of cmake/resource-formats.tsv
# when it is empty. For the game it also writes the vendor import libraries
# into HOMM3_RETAIL_DIR from cmake/vendor-imports.tsv, and a stamp there.
function(homm3_image key)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "PROGRAM;SIZE;SHA256" "")
  string(TOUPPER "${key}" upper)
  set(variable "HOMM3_${upper}_EXE")
  set(${variable} "$ENV{${variable}}" CACHE FILEPATH
      "Your ${arg_PROGRAM} (GOG Complete 4.0, ${arg_SIZE} bytes, SHA-256 ${arg_SHA256}) for its own pictures; empty for placeholders")
  set(exe "")
  if(${variable})
    if(NOT EXISTS "${${variable}}")
      message(FATAL_ERROR "${variable}: no such file: ${${variable}}")
    endif()
    set(exe "${${variable}}")
    set(comment "Writing ${arg_PROGRAM}'s pictures from ${exe}")
    message(STATUS "${arg_PROGRAM}: its own pictures, from ${exe}")
  else()
    set(comment "Writing placeholder pictures for ${arg_PROGRAM}")
    message(STATUS "${arg_PROGRAM}: placeholder pictures (set ${variable} to your "
                   "${arg_PROGRAM} for its own)")
  endif()
  set(check "")
  if(NOT HOMM3_CHECK_EXECUTABLES)
    set(check "--no-check")
  endif()
  set(runtime "")
  if(HOMM3_REPRODUCIBLE AND key STREQUAL "game")
    if(NOT HOMM3_VC6WINE_SHIMS)
      message(FATAL_ERROR "Reproducible builds use the VC6 Wine toolchain.")
    endif()
    foreach(toolchain HOMM3_MSVC5_DIR HOMM3_MSVC6_RTM_DIR)
      if(NOT IS_DIRECTORY "${${toolchain}}/bin")
        message(FATAL_ERROR "Set ${toolchain} for a reproducible game build.")
      endif()
    endforeach()
    set(runtime "${CMAKE_COMMAND}" -E env "VC6WINE_MSVC_DIR=${HOMM3_MSVC6_RTM_DIR}")
    list(APPEND check --vc6-lib "${HOMM3_VC6WINE_SHIMS}/lib")
  endif()
  # It runs on every build of the program: the pictures are in the source
  # tree, which another build directory may have given the other kind. It
  # rewrites only what differs and touches the stamp only then, and Ninja
  # rebuilds the resources only when the stamp changed.
  add_custom_target(retail_${key}
    COMMAND ${runtime} "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/retail_inputs.py"
            "--${key}" ${exe} --out "${HOMM3_RETAIL_DIR}" ${check}
    BYPRODUCTS "${HOMM3_RETAIL_DIR}/${key}.stamp"
    COMMENT "${comment}"
    VERBATIM)
  if(HOMM3_REPRODUCIBLE)
    add_dependencies(retail_${key} prepare_wine)
  endif()
endfunction()

# homm3_project(<target> EXECUTABLE|LIBRARY <output file> [IMAGE <key>]
#               [COMPILER <key>])
function(homm3_project target kind output)
  cmake_parse_arguments(PARSE_ARGV 3 arg "" "IMAGE;COMPILER" "")
  get_filename_component(name "${output}" NAME_WLE)
  get_filename_component(suffix "${output}" LAST_EXT)
  if(kind STREQUAL "EXECUTABLE")
    add_executable(${target})
    if(arg_IMAGE)
      add_dependencies(${target} retail_${arg_IMAGE})
      set_property(TARGET ${target} PROPERTY HOMM3_IMAGE "${arg_IMAGE}")
    endif()
  else()
    add_library(${target} STATIC)
    set_target_properties(${target} PROPERTIES PREFIX "")
  endif()
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "${name}" SUFFIX "${suffix}"
                        LINKER_LANGUAGE CXX)
  if(HOMM3_REPRODUCIBLE)
    add_dependencies(${target} prepare_wine)
  endif()
  set(launcher "")
  if(HOMM3_REPRODUCIBLE AND (arg_COMPILER OR arg_IMAGE STREQUAL "game"))
    set(launcher "${CMAKE_COMMAND}" -E env "VC6WINE_PROFILE=${arg_COMPILER}${arg_IMAGE}")
  endif()
  if(arg_COMPILER)
    get_property(variable GLOBAL PROPERTY "HOMM3_COMPILER_${arg_COMPILER}")
    if(${variable} AND HOMM3_VC6WINE_SHIMS)
      if(NOT launcher)
        set(launcher "${CMAKE_COMMAND}" -E env)
      endif()
      list(APPEND launcher "VC6WINE_MSVC_DIR=${${variable}}"
           "VC6WINE_INCLUDE=${${variable}}/include" "VC6WINE_LIB=${${variable}}/lib")
      message(STATUS "${target}: compiled with ${arg_COMPILER} (${${variable}})")
    elseif(${variable})
      message(WARNING "${target}: ${variable} selects another compiler only with the "
                      "Wine toolchain; compiling with the default compiler")
    else()
      message(STATUS "${target}: retail compiled it with ${arg_COMPILER}; set "
                     "${variable} to use it, compiling with the default compiler")
    endif()
  endif()
  if(launcher)
    set_target_properties(${target} PROPERTIES C_COMPILER_LAUNCHER "${launcher}"
                          CXX_COMPILER_LAUNCHER "${launcher}")
  endif()
endfunction()

# homm3_include_directories(<target> <directory>...)
#
# The project's /I directories, in order, relative to the calling file.
function(homm3_include_directories target)
  target_include_directories(${target} PRIVATE ${ARGN})
endfunction()

# homm3_profile(<target> <name> <flag>...)
#
# A compiler profile of the project, as the unit manifests spell it. /nologo
# and /c come from CMake. The editor projects use /Yc and /Yu. The game
# uses /YX with either a named common header or a file's own includes.
function(homm3_profile target name)
  set(flags ${ARGN})
  list(REMOVE_ITEM flags /nologo /c)
  set_property(TARGET ${target} PROPERTY "HOMM3_PROFILE_${name}" "${flags}")
endfunction()

# homm3_units(<target> <source> <profile> [<source> <profile>]...)
#
# The project's units in link order, each compiled with exactly its profile.
function(homm3_units target)
  set(pch "${CMAKE_CURRENT_BINARY_DIR}/${target}.pch")
  set(pending ${ARGN})
  get_target_property(image ${target} HOMM3_IMAGE)
  set(prefixes "")
  while(pending)
    list(POP_FRONT pending source profile)
    get_property(flags TARGET ${target} PROPERTY "HOMM3_PROFILE_${profile}")
    if(NOT flags)
      message(FATAL_ERROR "${target}: no profile ${profile} for ${source}")
    endif()
    target_sources(${target} PRIVATE "${source}")
    if(HOMM3_REPRODUCIBLE AND image STREQUAL "game")
      # These inputs control the line numbers in the files CL sees.
      set_property(SOURCE "${source}" APPEND PROPERTY OBJECT_DEPENDS
                   "${PROJECT_SOURCE_DIR}/cmake/vc6-wine.py"
                   "${PROJECT_SOURCE_DIR}/cmake/vc6_lines.py"
                   "${PROJECT_SOURCE_DIR}/cmake/line-numbers.tsv")
    endif()
    if(flags MATCHES "(^|;)/Y[cu]")
      list(APPEND flags "/Fp${pch}")
      if(flags MATCHES "(^|;)/Yc")
        set_property(SOURCE "${source}" APPEND PROPERTY OBJECT_OUTPUTS "${pch}")
      else()
        set_property(SOURCE "${source}" APPEND PROPERTY OBJECT_DEPENDS "${pch}")
      endif()
    elseif(flags MATCHES "(^|;)/YX")
      get_filename_component(stem "${source}" NAME_WE)
      file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pch")
      set(automatic "${CMAKE_CURRENT_BINARY_DIR}/pch/${stem}.pch")
      # Developer Studio compiles the files in order into the project's one
      # .pch. A file that starts with the named header (/FI<h> /YX<h>)
      # reuses the file the previous such compile wrote; a file that
      # precompiles its own includes replaces it, and the next file of the
      # header writes it again. Each writer gets a file of its own here, so
      # that its readers can build in parallel. A reader numbers its own
      # symbols one higher than a writer, which changes code.
      set(reads FALSE)
      if(flags MATCHES "(^|;)/YX([^;]+)")
        string(MAKE_C_IDENTIFIER "${CMAKE_MATCH_2}" header)
        set(named "${CMAKE_MATCH_2}")
        set(forced "")
        foreach(flag IN LISTS flags)
          if(flag MATCHES "^/FI(.+)" AND NOT forced)
            set(forced "${CMAKE_MATCH_1}")
          endif()
        endforeach()
        string(TOLOWER "${forced}" forced)
        string(TOLOWER "${named}" named)
        if(forced STREQUAL named)
          set(reads TRUE)
        endif()
      endif()
      if(reads)
        if(DEFINED prefix_${header})
          set(automatic "${prefix_${header}}")
          set_property(SOURCE "${source}" APPEND PROPERTY OBJECT_DEPENDS "${automatic}")
        else()
          set(prefix_${header} "${automatic}")
          list(APPEND prefixes prefix_${header})
          set_property(SOURCE "${source}" APPEND PROPERTY OBJECT_OUTPUTS "${automatic}")
        endif()
      else()
        foreach(variable IN LISTS prefixes)
          unset(${variable})
        endforeach()
        set(prefixes "")
      endif()
      list(APPEND flags "/Fp${automatic}")
    endif()
    set_property(SOURCE "${source}" PROPERTY COMPILE_OPTIONS "${flags}")
  endwhile()
endfunction()

# homm3_source_includes(<target> <source> <directory>...)
#
# Directories one unit searches ahead of the project's, relative to the
# calling file. Retail kept a copy of the source in each project's folder,
# beside that project's own header of a shared name (each editor's Army.cpp
# beside its RawStream.h), where a quoted include finds it first; the tree
# shares the source and keeps the header in the project's include folder.
function(homm3_source_includes target source)
  set(directories "")
  foreach(directory IN LISTS ARGN)
    get_filename_component(directory "${directory}" ABSOLUTE
                           BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    list(APPEND directories "${directory}")
  endforeach()
  # A source's own directories stand ahead of its target's on the command line.
  set_property(SOURCE "${source}" TARGET_DIRECTORY ${target}
               PROPERTY INCLUDE_DIRECTORIES "${directories}")
endfunction()

# homm3_gog_patch(<target>)
#
# GOG changed the finished game, most of all its CD check. An ordinary build
# loses that check too, unless HOMM3_CHECK_GAME_DISC keeps it. A
# reproducible build stays as the linker wrote it and gets GOG's file
# beside it, compared with HOMM3_GAME_EXE when that is set.
function(homm3_gog_patch target)
  get_target_property(image ${target} HOMM3_IMAGE)
  if(NOT image STREQUAL "game")
    return()
  endif()
  set(command "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/gog_patch.py"
              "$<TARGET_FILE:${target}>")
  if(HOMM3_REPRODUCIBLE)
    list(APPEND command --out "$<TARGET_FILE_DIR:${target}>/HEROES3-GOG.EXE")
    if(HOMM3_GAME_EXE)
      list(APPEND command --compare "${HOMM3_GAME_EXE}")
    endif()
  elseif(HOMM3_CHECK_GAME_DISC)
    return()
  endif()
  add_custom_command(TARGET ${target} POST_BUILD COMMAND ${command} VERBATIM)
endfunction()

# homm3_link(<target> [LIBRARIES <file>...] [DEPENDS <target>...]
#            [OPTIONS <option>...] [LIBPATHS <directory>...])
#
# An executable links its libraries, then the archives of the projects it
# depends on, as Developer Studio does. A library depends on an archive by
# taking its members (LIB's input).
function(homm3_link target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "LIBRARIES;DEPENDS;OPTIONS;LIBPATHS")
  get_target_property(kind ${target} TYPE)
  if(kind STREQUAL "EXECUTABLE")
    target_link_libraries(${target} PRIVATE ${arg_LIBRARIES} ${arg_DEPENDS})
    foreach(directory IN LISTS arg_LIBPATHS)
      target_link_options(${target} PRIVATE "/LIBPATH:${directory}")
    endforeach()
    target_link_options(${target} PRIVATE ${arg_OPTIONS})
    if(HOMM3_LINK_MAP)
      target_link_options(${target} PRIVATE
        "/MAP:$<TARGET_FILE_DIR:${target}>/$<TARGET_FILE_BASE_NAME:${target}>.map")
    endif()
    homm3_gog_patch(${target})
  else()
    foreach(dependency IN LISTS arg_DEPENDS)
      add_dependencies(${target} ${dependency})
      set_property(TARGET ${target} APPEND PROPERTY STATIC_LIBRARY_OPTIONS
                   "$<TARGET_FILE:${dependency}>")
    endforeach()
  endif()
endfunction()

# homm3_resources(<target> <script> [INCLUDES <directory>...])
#
# The project's resource script, whose named files tools/retail_inputs.py
# writes beside it; INCLUDES are further directories the compiler searches.
function(homm3_resources target script)
  cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "INCLUDES")
  target_sources(${target} PRIVATE "${script}")
  set(options "")
  foreach(directory IN LISTS arg_INCLUDES)
    list(APPEND options "/i" "${directory}")
  endforeach()
  set_property(SOURCE "${script}" PROPERTY COMPILE_OPTIONS "${options}")
  get_target_property(image ${target} HOMM3_IMAGE)
  if(image)
    set_property(SOURCE "${script}" APPEND PROPERTY OBJECT_DEPENDS
                 "${HOMM3_RETAIL_DIR}/${image}.stamp")
  endif()
endfunction()
