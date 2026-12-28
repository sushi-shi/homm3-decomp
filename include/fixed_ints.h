// Integers with a fixed size. `long` has 32 bits on Windows and 64 bits on
// 64-bit Linux and Android, so the sources use these names instead.
// tools/fixed_ints.py converts code that still has the original types.

#ifndef HOMM3_FIXED_INTS_H
#define HOMM3_FIXED_INTS_H

#include <stddef.h>
#include <stdint.h>

// Use intptr_t for an integer that can also hold a pointer, and size_t for a
// size in memory. Files and network messages need the fixed sizes below.
typedef int8_t i8;
typedef uint8_t u8;
typedef int16_t i16;
typedef uint16_t u16;
typedef int32_t i32;
typedef uint32_t u32;
typedef int64_t i64;
typedef uint64_t u64;

#endif
