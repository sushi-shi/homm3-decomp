// Victor TIFF PackBits codec.
//
// Evidence: The DOS library's PACK.C names all three routines. Complete
// drops them and Chinese SoD 3.1 keeps both entry points.
#include "va.h"

#include <string.h>

#include "victor.h"

static void calc_freq(unsigned char* source, unsigned char* runs, int count);

// Encode up to 127 bytes at a time with TIFF PackBits (compression 32773). A
// pair between two single bytes can join a literal packet. Longer runs get
// their own repeat packet. Return the number of bytes written.
//
//     literal   [length - 1] [byte 1] ... [byte N]
//     repeat    [1 - length] [byte to repeat]
//
// Evidence: repfiles98 0x4062f8.
OD_ADDRESS(0x00741e00, 0x1eb)
int __cdecl packbits_(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = destination;
    // The last run can start at index 126. calc_freq stores it and the
    // terminating zero bytes together as one int.
    unsigned char runs[130];
    int i, run, literal;
    int chunk;
    while (count) {
        chunk = count < 127 ? count : 127;
        calc_freq(source, runs, chunk);
        literal = 0;
        i = 0;
        while ((run = runs[i]) != 0) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                } else if (runs[i + 1] == 2 && runs[i + 2] == 1) {
                    literal += 2;
                    i += 2;
                } else {
                    *destination++ = (unsigned char)(literal - 1);
                    memcpy(destination, source, literal);
                    destination += literal;
                    source += literal;
                    literal = 0;
                    ++i;
                }
            } else {
                if (literal) {
                    *destination++ = (unsigned char)(literal - 1);
                    memcpy(destination, source, literal);
                    destination += literal;
                    source += literal;
                    literal = 0;
                }
                *destination++ = (unsigned char)(1 - run);
                *destination++ = *source;
                source += run;
                ++i;
            }
        }
        if (literal) {
            *destination++ = (unsigned char)(literal - 1);
            memcpy(destination, source, literal);
            destination += literal;
            source += literal;
        }
        count -= chunk;
    }
    return destination - start;
}

// The lengths of the runs of equal bytes, ended by a zero.
//
// Evidence: repfiles98 0x406430 (assembly).
static void calc_freq(unsigned char* source, unsigned char* runs, int count)
{
    int run = 1;
    unsigned char value = *source++;
    while (--count) {
        unsigned char next = *source++;
        if (next == value) {
            ++run;
        } else {
            *runs++ = (unsigned char)run;
            value = next;
            run = 1;
        }
    }
    *(int*)runs = run;
}

// Return the number of input bytes consumed. Every code with the
// high bit set starts a repeat, even 0x80 (129 bytes before clipping).
//
// Evidence: repfiles98 0x406478 and Chinese SoD 3.1 0x742013..0x742033.
OD_ADDRESS(0x00741ff0, 0xa3)
int __cdecl unpackbits_(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count > 0) {
        int code = *source++;
        int repeat = code & 0x80;
        int length = repeat ? 0x101 - code : code + 1;
        count -= length;
        if (count < 0)
            length += count;
        if (repeat) {
            memset(destination, *source++, length);
        } else {
            memcpy(destination, source, length);
            source += length;
        }
        destination += length;
    }
    return source - start;
}
