#ifndef HOMM3_MAP_IO_H
#define HOMM3_MAP_IO_H

#include "va.h"
#include "abstractfile.h"
#include <bitset>
#include <algorithm>
#include <string>

// Each field has a fixed width in the file. The readers ignore the byte
// count. Callers that check it use the stream directly. The writers
// report whether the whole field was written.
//
// Evidence: All thirteen scalar helpers follow their first callers
// in Chinese SoD. Their debug names fit the jump table, including
// long and unsigned long for the four-byte fields.
inline char read_char(TAbstractFile* infile)
{
    char value;
    infile->read(&value, sizeof(value));
    return value;
}

inline unsigned char read_uchar(TAbstractFile* infile)
{
    unsigned char value;
    infile->read(&value, sizeof(value));
    return value;
}

inline short read_short(TAbstractFile* infile)
{
    short value;
    infile->read(&value, sizeof(value));
    return value;
}

inline unsigned short read_ushort(TAbstractFile* infile)
{
    unsigned short value;
    infile->read(&value, sizeof(value));
    return value;
}

inline long read_long(TAbstractFile* infile)
{
    long value;
    infile->read(&value, sizeof(value));
    return value;
}

inline unsigned long read_ulong(TAbstractFile* infile)
{
    unsigned long value;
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

inline bool write_uchar(TAbstractFile* outfile, unsigned char value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_short(TAbstractFile* outfile, short value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_ushort(TAbstractFile* outfile, unsigned short value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_long(TAbstractFile* outfile, long value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

inline bool write_ulong(TAbstractFile* outfile, unsigned long value)
{
    return outfile->write(&value, sizeof(value)) == sizeof(value);
}

// Pack eight flags per byte, least significant bit first. For twelve
// flags the high four bits of the last byte are unused.
//
//     bit position      7  6  5  4  3  2  1  0
//     first byte        7  6  5  4  3  2  1  0
//     second byte       -  -  -  - 11 10  9  8
//
// Evidence: All ten reader specializations fit Chinese SoD's jump
// table. Mac hero::load expands the loop directly. A separate decoder
// leaves an extra call, and explicit set() changes several VC6 callers.
template <size_t N>
inline std::bitset<N> read_bitset(TAbstractFile* infile)
{
    std::bitset<N> result;
    unsigned char packed[(N + 7) / 8];
    infile->read(packed, sizeof(packed));
    for (unsigned int index = 0; index < N; ++index)
        result[index] = (packed[index >> 3] & (1 << (index % 8))) != 0;
    return result;
}

// Zero the buffer first so the final byte has no stray high bits.
// Return false if the stream accepts only part of the packed data.
//
// Evidence: All nine writer specializations fit Chinese SoD's jump
// table. The Mac player and hero saves expand the entire packing loop
// and stream write. The Windows editor retains six writer bodies.
template <size_t N>
inline bool write_bitset(TAbstractFile* outfile, const std::bitset<N>& bits)
{
    unsigned char packed[(N + 7) / 8];
    std::fill_n(packed, sizeof(packed), 0);
    for (unsigned int index = 0; index < N; ++index) {
        if (bits[index])
            packed[index >> 3] |= 1 << (index % 8);
    }
    return outfile->write(packed, sizeof(packed)) == sizeof(packed);
}

// Strings start with a four-byte length. Resize once and copy the
// bytes from the stream in chunks of at most 512, without a terminator.
//
// Evidence: The first Chinese SoD caller is t_campaign_movie::read.
// The reader at 0x4ef6b0 uses one decreasing count and no local store
// for the 512-byte limit. The enum is inferred. A header inline
// preserves the caller inlining decisions even when the call remains.
VA(0x00485d90, 0x1BB)
MAC_ADDRESS(0x093f48, 0xe8)  // anchor-caller(t_scenario::Read +0x2b), retail-only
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
//
// Evidence: Chinese SoD 0x4f6b00 serves campaigns, heroes, quests and
// the map header. The write_string32 debug name fits bucket 3658.
inline bool write_string32(TAbstractFile* outfile, const std::string& text)
{
    write_ulong(outfile, text.size());
    return outfile->write(text.c_str(), text.size()) == text.size();
}

#endif
