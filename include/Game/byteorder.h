#ifndef HOMM3_BYTEORDER_H
#define HOMM3_BYTEORDER_H

// Game data files store the low byte first. LITTLE_ENDIAN reads a value
// and DECODE updates it in place. On x86 the bytes are already in order.
#define LITTLE_ENDIAN_LONG(value) (value)
#define LITTLE_ENDIAN_SHORT(value) (value)
#define DECODE_LITTLE_ENDIAN_LONG(value)
#define DECODE_LITTLE_ENDIAN_SHORT(value)

#endif
