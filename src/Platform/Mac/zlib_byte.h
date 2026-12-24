/* zlib 1.1.3 takes every Mac for Mac OS 9 and leaves this name to Apple's
   MacTypes.h, which defines it the same way. Every source that uses zlib
   includes this file first (vendor/zlib-1.1.3/CMakeLists.txt). */
#ifndef HOMM3_PLATFORM_MAC_ZLIB_BYTE_H
#define HOMM3_PLATFORM_MAC_ZLIB_BYTE_H

typedef unsigned char Byte;

#endif
