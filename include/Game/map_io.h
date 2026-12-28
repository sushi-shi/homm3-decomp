#ifndef HOMM3_MAP_IO_H
#define HOMM3_MAP_IO_H

#include "fixed_ints.h"
#include "abstractfile.h"
#include <bitset>
#include <algorithm>
#include <string>

// Each field has a fixed width in the file. The readers ignore the byte
// count. Callers that check it use the stream directly. The writers
// report whether the whole field was written.
inline char read_char(TAbstractFile* infile)
{
    char value;
    infile->read(&value, sizeof(value));
    return value;
}

inline u8 read_uchar(TAbstractFile* infile)
{
    u8 value;
    infile->read(&value, sizeof(value));
    return value;
}

inline i16 read_short(TAbstractFile* infile)
{
    i16 value;
    infile->read(&value, sizeof(value));
    return value;
}

inline u16 read_ushort(TAbstractFile* infile)
{
    u16 value;
    infile->read(&value, sizeof(value));
    return value;
}

inline i32 read_long(TAbstractFile* infile)
{
    i32 value;
    infile->read(&value, sizeof(value));
    return value;
}

inline u32 read_ulong(TAbstractFile* infile)
{
    u32 value;
    infile->read(&value, sizeof(value));
    return value;
}

inline float read_float(TAbstractFile* infile)
{
    float value;
    infile->read(&value, sizeof(value));
    return value;
}

inline bool write_char(TAbstractFile* outfile, char value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_uchar(TAbstractFile* outfile, u8 value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_short(TAbstractFile* outfile, i16 value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_ushort(TAbstractFile* outfile, u16 value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_long(TAbstractFile* outfile, i32 value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_ulong(TAbstractFile* outfile, u32 value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

// Pack eight flags per byte, least significant bit first. For twelve
// flags the high four bits of the last byte are unused.
//
//     bit position      7  6  5  4  3  2  1  0
//     first byte        7  6  5  4  3  2  1  0
//     second byte       -  -  -  - 11 10  9  8
template <size_t N>
inline std::bitset<N> read_bitset(TAbstractFile* infile)
{
    std::bitset<N> result;
    u8 packed[(N + 7) / 8];
    infile->read(packed, sizeof(packed));
    for (u32 index = 0; index < N; ++index)
        result[index] = (packed[index >> 3] & (1 << (index % 8))) != 0;
    return result;
}

// Zero the buffer first so the final byte has no stray high bits.
// Return false if the stream accepts only part of the packed data.
template <size_t N>
inline bool write_bitset(TAbstractFile* outfile, const std::bitset<N>& bits)
{
    u8 packed[(N + 7) / 8];
    std::fill_n(packed, sizeof(packed), 0);
    for (u32 index = 0; index < N; ++index) {
        if (bits[index])
            packed[index >> 3] |= 1 << (index % 8);
    }
    return outfile->write(packed, sizeof(packed)) == sizeof(packed);
}

// Strings start with a four-byte length. Resize once and copy the
// bytes from the stream in chunks of at most 512, without a terminator.
inline std::string read_string32(TAbstractFile* infile)
{
    std::string::size_type remaining = read_ulong(infile);
    std::string text;
    text.resize(remaining);
    std::string::iterator dest = text.begin();
    while (remaining > 0) {
        enum { bufferSize = 512 };
        char chunk[bufferSize];
        std::string::size_type count = remaining < bufferSize ? remaining : bufferSize;
        infile->read(chunk, count);
        std::copy(chunk, chunk + count, dest);
        dest += count;
        remaining -= count;
    }
    return text;
}

// The return value covers the string contents only. A failed length
// write goes unnoticed if the contents are written in full.
inline bool write_string32(TAbstractFile* outfile, const std::string& text)
{
    write_ulong(outfile, text.size());
    return outfile->write(text.c_str(), text.size()) == text.size();
}

#endif
