# clang-cl supplies the C++17 language. The VC6 SDK supplies the original
# Win32, STL and MFC layouts that the game and its serialized data assume.
if(NOT DEFINED HOMM3_MSVC_DIR)
  set(HOMM3_MSVC_DIR "$ENV{HOMM3_MSVC_DIR}" CACHE PATH "VC98 SDK directory")
endif()
set(HOMM3_MSVC_OVERLAYS "$ENV{HOMM3_MSVC_OVERLAYS}" CACHE PATH "MFC 4.2 SP3 overlay")
if(NOT IS_DIRECTORY "${HOMM3_MSVC_DIR}")
  message(FATAL_ERROR "Pass -DHOMM3_MSVC_DIR=/path/to/VC98 for the Win32 SDK")
endif()
find_program(HOMM3_LLVM_RC llvm-rc REQUIRED)
find_program(HOMM3_LLVM_AR llvm-ar REQUIRED)
find_program(HOMM3_LLVM_DLLTOOL llvm-dlltool REQUIRED)
set(HOMM3_SDK "${CMAKE_BINARY_DIR}/clang-vc6")
set(mfc)
if(HOMM3_MSVC_OVERLAYS)
  set(mfc --mfc "${HOMM3_MSVC_OVERLAYS}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  tools/clang_vc6.py tools/retail_inputs.py cmake/vendor-imports.tsv)
execute_process(
  COMMAND "${Python3_EXECUTABLE}" -B "${PROJECT_SOURCE_DIR}/tools/clang_vc6.py"
          --vc6 "${HOMM3_MSVC_DIR}" --out "${HOMM3_SDK}" ${mfc}
          --llvm-ar "${HOMM3_LLVM_AR}" --llvm-dlltool "${HOMM3_LLVM_DLLTOOL}"
  COMMAND_ERROR_IS_FATAL ANY)

# The VC6 startup library contains more than one entry point. Select its
# WinMain object explicitly and supply the runtime entry points used by Clang.
set(CMAKE_CXX_LINK_EXECUTABLE
    "<CMAKE_LINKER> /nologo /machine:x86 /safeseh:no /out:<TARGET> <LINK_FLAGS> <OBJECTS> <LINK_LIBRARIES>")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(
  /W3 -fms-compatibility-version=12.00 "/imsvc${HOMM3_SDK}/mfc/include" "/imsvc${HOMM3_SDK}/include"
  "$<$<COMPILE_LANGUAGE:CXX>:/EHsc;/Zc:wchar_t-;/Zc:sizedDealloc-;/Zc:threadSafeInit->")
add_link_options("/LIBPATH:${HOMM3_SDK}/lib" "/LIBPATH:${HOMM3_SDK}/mfc/lib")
add_library(Win32Runtime OBJECT src/ResourceManager/clang_vc6.cpp)
target_compile_options(Win32Runtime PRIVATE /O2 /MT)
