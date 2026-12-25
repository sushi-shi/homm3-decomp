# Compiler flags and the link step of cmake/switch.cmake, set after
# devkitPro's platform file has set its own.
set(HOMM3_SWITCH_FLAGS "-march=armv8-a+crc+crypto -mtune=cortex-a57 -femulated-tls -fPIE")
string(APPEND HOMM3_SWITCH_FLAGS " -ffunction-sections -fdata-sections -D__SWITCH__ -D_GNU_SOURCE")
set(HOMM3_SWITCH_C_INCLUDES "-isystem ${HOMM3_DEVKITA64}/aarch64-none-elf/include")
set(CMAKE_C_FLAGS_INIT "${HOMM3_SWITCH_FLAGS} ${HOMM3_SWITCH_C_INCLUDES}")
set(CMAKE_CXX_FLAGS_INIT "${HOMM3_SWITCH_FLAGS} -nostdinc++ -isystem ${HOMM3_LIBSTDCXX} -isystem ${HOMM3_LIBSTDCXX}/aarch64-none-elf -isystem ${HOMM3_LIBSTDCXX}/backward ${HOMM3_SWITCH_C_INCLUDES}")
foreach(language C CXX)
  set(CMAKE_${language}_LINK_EXECUTABLE
      "${HOMM3_DEVKITA64}/bin/aarch64-none-elf-g++ -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft <LINK_FLAGS> <OBJECTS> -o <TARGET> -Wl,--start-group <LINK_LIBRARIES> -Wl,--end-group -lnx -lm")
endforeach()
