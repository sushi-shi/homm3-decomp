// Integers with a fixed size. `long` has 32 bits on Windows and 64 bits on
// 64-bit Linux and Android, so the sources use these names instead.
// tools/fixed_ints.py converts code that still has the original types.

// The Bink and Smacker headers define macros with these names, and their u32
// is `unsigned long`. A header that includes them includes this one after them.
#undef u8
#undef u16
#undef u32
#undef u64

#ifndef HOMM3_FIXED_INTS_H
#define HOMM3_FIXED_INTS_H

#include <stddef.h>

// Use intptr_t for an integer that can also hold a pointer, and size_t for a
// size in memory. Files and network messages need the fixed sizes below.
#if defined(_MSC_VER) && _MSC_VER < 1600 && !defined(__clang__)
// Visual C++ 6.0 has no <stdint.h>.
typedef signed char i8;
typedef unsigned char u8;
typedef short i16;
typedef unsigned short u16;
typedef int i32;
typedef unsigned int u32;
typedef __int64 i64;
typedef unsigned __int64 u64;
typedef int intptr_t;
typedef unsigned int uintptr_t;
#else
#include <stdint.h>
typedef int8_t i8;
typedef uint8_t u8;
typedef int16_t i16;
typedef uint16_t u16;
typedef int32_t i32;
typedef uint32_t u32;
typedef int64_t i64;
typedef uint64_t u64;
#endif

#endif
