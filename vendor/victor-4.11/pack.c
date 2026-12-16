// Reconstructed Victor PackBits module (Catenary Systems): `packbits_` and
// `unpackbits_`, with the run counter `calc_freq`, the contents and names of
// the DOS library's PACK.C. The 4.11 DLL keeps them as an object of their
// own (0x4062d4..0x4064df, between `orimage` and `pixelcount` in its
// alphabetical module order), called from the TIFF module only. No retail
// body: the TIFF member, which the cleanup table pulls, names both, so LINK
// loads this member and /OPT:REF drops its functions (VC5's /O2 implies
// /Gy). The bodies are reconstructed from the 1997 Victor build
// `repfiles98.dll` (addresses below).
#include "va.h"

#include <string.h>

#include "victor.h"

static void calc_freq(unsigned char* source, unsigned char* runs, int count);

// repfiles98 0x4062f8: PackBits-codes `count` bytes (TIFF compression
// 32773) in chunks of up to 127, from their runs: single bytes and pairs
// between them collect into literal packets, longer runs become repeat
// packets. Returns the coded length.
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

// repfiles98 0x406430 (assembly): the lengths of the runs of equal bytes,
// ended by a zero.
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

// repfiles98 0x406478: unpacks PackBits packets into `count` bytes;
// returns the coded bytes read.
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
