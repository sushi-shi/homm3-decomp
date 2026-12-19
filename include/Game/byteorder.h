#ifndef HOMM3_BYTEORDER_H
#define HOMM3_BYTEORDER_H

// Game data files store the low byte first. LITTLE_ENDIAN reads a value
// and DECODE updates it in place. On x86 the bytes are already in order.
#if defined(__POWERPC__)
#define LITTLE_ENDIAN_LONG(value) __lwbrx(&(value), 0)
#define LITTLE_ENDIAN_SHORT(value) __lhbrx(&(value), 0)
#define DECODE_LITTLE_ENDIAN_LONG(value) ((value) = __lwbrx(&(value), 0))
#define DECODE_LITTLE_ENDIAN_SHORT(value) ((value) = __lhbrx(&(value), 0))
#else
#define LITTLE_ENDIAN_LONG(value) (value)
#define LITTLE_ENDIAN_SHORT(value) (value)
#define DECODE_LITTLE_ENDIAN_LONG(value)
#define DECODE_LITTLE_ENDIAN_SHORT(value)
#endif

#endif
