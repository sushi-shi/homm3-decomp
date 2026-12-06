#ifndef HOMM3_PLATFORM_H
#define HOMM3_PLATFORM_H

#include <windows.h>

// Game data files are little endian. The in-place forms decode a just-read
// buffer; on x86 they are no statement.
#define LITTLE_ENDIAN_LONG(value) (value)
#define LITTLE_ENDIAN_SHORT(value) (value)
#define DECODE_LITTLE_ENDIAN_LONG(value)
#define DECODE_LITTLE_ENDIAN_SHORT(value)

#endif
