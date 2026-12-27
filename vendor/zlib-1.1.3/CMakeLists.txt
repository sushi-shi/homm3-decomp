add_library(zlib STATIC)
set_target_properties(zlib PROPERTIES OUTPUT_NAME "zlib" PREFIX "")
target_include_directories(zlib PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
if(NOT HOMM3_EDITORS)
  # This unmodified C89 release uses K&R definitions throughout.
  target_compile_options(zlib PRIVATE -std=gnu89 -Wno-deprecated-non-prototype)
  # The system byte of a gzip header, as the original game for Windows wrote
  # it, on every system: saved games then have the same bytes everywhere.
  target_compile_definitions(zlib PRIVATE OS_CODE=0x0b)
  set_source_files_properties(gzio.c PROPERTIES COMPILE_OPTIONS
    "-include;${PROJECT_SOURCE_DIR}/src/Platform/Posix/zlib_errno.h")
else()
  target_compile_definitions(zlib PRIVATE _WINDOWS)
  target_compile_options(zlib PRIVATE /O2 /Gr)
  if(HOMM3_CXX17)
    # gzio.c uses the single-threaded errno declaration of the original CRT.
    # This unmodified C89 release uses K&R definitions throughout. Limit
    # the exception to the vendor target so new C code still gets a warning.
    target_compile_options(zlib PRIVATE /MT /U_MT /clang:-std=gnu89
      /clang:-Wno-deprecated-non-prototype)
  else()
    target_compile_options(zlib PRIVATE /ML)
  endif()
endif()

target_sources(zlib PRIVATE
  adler32.c
  compress.c
  crc32.c
  deflate.c
  gzio.c
  infblock.c
  infcodes.c
  inffast.c
  inflate.c
  inftrees.c
  infutil.c
  trees.c
  uncompr.c
  zutil.c)
