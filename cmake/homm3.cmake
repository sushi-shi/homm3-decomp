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
  # It runs on every build of the program: the pictures are in the source
  # tree, which another build directory may have given the other kind. It
  # rewrites only what differs and touches the stamp only then, and Ninja
  # rebuilds the resources only when the stamp changed.
  add_custom_target(retail_${key}
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/retail_inputs.py"
            "--${key}" ${exe} --out "${HOMM3_RETAIL_DIR}" ${check}
    BYPRODUCTS "${HOMM3_RETAIL_DIR}/${key}.stamp"
    COMMENT "${comment}"
    VERBATIM)
endfunction()

# The game and both editors share headers, including the import SDKs.
# Preserve their search order. A few MFC files override it for RawStream.h.
function(homm3_cpp target)
  set(vendor "${PROJECT_SOURCE_DIR}/vendor")
  if(HOMM3_CXX17)
    set(bink "${HOMM3_SDK}/bink")
  else()
    set(bink "${vendor}/bink-0.5a/include")
  endif()
  target_include_directories(${target} PRIVATE
    "${PROJECT_SOURCE_DIR}/include/Game"
    "${PROJECT_SOURCE_DIR}/include/ResourceManager"
    "${PROJECT_SOURCE_DIR}/include/Editor"
    "${PROJECT_SOURCE_DIR}/include"
    "${vendor}/victor-4.11"
    "${bink}"
    "${vendor}/miles-5.0e/include"
    "${vendor}/smacker-3.2h/include"
    "${vendor}/zlib-1.1.3")
  # Immersion's external SDK deliberately hides several overloads.
  target_include_directories(${target} SYSTEM PRIVATE "${vendor}/ifc-2.0.3/include")
  target_compile_definitions(${target} PRIVATE _WINDOWS)
  if(NOT HOMM3_ASSERTIONS)
    target_compile_definitions(${target} PRIVATE NDEBUG)
  endif()
  target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/MT>")
  if(NOT HOMM3_CXX17)
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/GX>")
  endif()
endfunction()

function(homm3_executable target output image)
  get_filename_component(name "${output}" NAME_WLE)
  get_filename_component(suffix "${output}" LAST_EXT)
  add_executable(${target})
  add_dependencies(${target} retail_${image})
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "${name}" SUFFIX "${suffix}")
  target_link_options(${target} PRIVATE
    /NOLOGO /SUBSYSTEM:WINDOWS /INCREMENTAL:NO /OPT:REF /NODEFAULTLIB:LIBC)
  if(HOMM3_CXX17)
    target_sources(${target} PRIVATE $<TARGET_OBJECTS:Win32Runtime> "${HOMM3_SDK}/lib/wincrt0.obj")
    target_link_libraries(${target} PRIVATE "${HOMM3_SDK}/lib/vcruntime140.lib")
  endif()
  if(HOMM3_LINK_MAP)
    target_link_options(${target} PRIVATE
      "/MAP:$<TARGET_FILE_DIR:${target}>/$<TARGET_FILE_BASE_NAME:${target}>.map")
  endif()
endfunction()

function(homm3_resources target image script)
  set(stamp "${HOMM3_RETAIL_DIR}/${image}.stamp")
  if(HOMM3_CXX17)
    set(res "${CMAKE_CURRENT_BINARY_DIR}/${target}.res")
    set(helper "${PROJECT_SOURCE_DIR}/tools/clang_rc.py")
    set(rc "${CMAKE_CURRENT_SOURCE_DIR}/${script}")
    add_custom_command(OUTPUT "${res}"
      COMMAND "${Python3_EXECUTABLE}" "${helper}" --rc "${HOMM3_LLVM_RC}"
              --sdk "${HOMM3_SDK}" --input "${rc}" --output "${res}"
      DEPENDS "${rc}" "${helper}" "${stamp}" VERBATIM)
    set_source_files_properties("${res}" PROPERTIES EXTERNAL_OBJECT TRUE)
    target_sources(${target} PRIVATE "${res}")
  else()
    target_sources(${target} PRIVATE "${script}")
    set_property(SOURCE "${script}" APPEND PROPERTY OBJECT_DEPENDS "${stamp}")
  endif()
endfunction()
