add_library(zlib STATIC)
set_target_properties(zlib PROPERTIES OUTPUT_NAME "zlib" PREFIX "")
target_include_directories(zlib PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
# This C89 release uses K&R definitions throughout.
target_compile_options(zlib PRIVATE -std=gnu89 -Wno-deprecated-non-prototype)
# The system byte of a gzip header, as the original game for Windows wrote
# it, on every system: saved games then have the same bytes everywhere.
target_compile_definitions(zlib PRIVATE OS_CODE=0x0b)
set_source_files_properties(gzio.c PROPERTIES COMPILE_OPTIONS
  "-include;${PROJECT_SOURCE_DIR}/src/Platform/Posix/zlib_errno.h")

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
