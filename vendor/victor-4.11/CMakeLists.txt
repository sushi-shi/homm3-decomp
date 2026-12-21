add_library(Victor STATIC)
set_target_properties(Victor PROPERTIES OUTPUT_NAME "victor" PREFIX "")
target_include_directories(Victor PRIVATE "${PROJECT_SOURCE_DIR}/include/Game" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(Victor PRIVATE _WINDOWS NO_STRICT)
target_compile_options(Victor PRIVATE /O2 /Gd /Oy-)
if(HOMM3_CXX17)
  target_compile_options(Victor PRIVATE /MT)
else()
  target_compile_options(Victor PRIVATE /ML)
endif()

target_sources(Victor PRIVATE
  colproc.c
  copy.c
  cover.c
  flip.c
  onebit.c
  pack.c
  prtimage.c
  resize.c
  rgbtopal.c
  savebmp.c
  savejpg.c
  savepcx.c
  savetga.c
  savetif.c
  tablemod.c
  twoimage.c
  usertab.c
  viccore.c
  victor_colorreduce.c
  victor_mediancut.c
  victor_palconv.c
  victor_palette.c
  wtavg.c)
