#ifndef HOMM3_MAP_IO_H
#define HOMM3_MAP_IO_H

#include "va.h"
#include "abstractfile.h"
#include "mapformat.h"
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

// H3M object anchors, starting towns and save-game positions all occupy
// three bytes. The level takes one bit. Use six of its spare bits for the
// high parts of X and Y, leaving ordinary positions byte-for-byte intact.
//
//     byte 0       byte 1       byte 2
//    xxxxxxxx     yyyyyyyy     0YYYXXXz
inline bool write_map_position(TAbstractFile* file, int x, int y, int z)
{
    unsigned char bytes[3];
    bytes[0] = static_cast<unsigned char>(x);
    bytes[1] = static_cast<unsigned char>(y);
    bytes[2] = static_cast<unsigned char>(z | ((x & 0x700) >> 7) | ((y & 0x700) >> 4));
    return file->write(bytes, sizeof(bytes)) == sizeof(bytes);
}

inline bool read_map_position(TAbstractFile* file, unsigned short& x,
                              unsigned short& y, unsigned char& z)
{
    unsigned char bytes[3];
    if (file->read(bytes, sizeof(bytes)) != sizeof(bytes))
        return false;
    // Unused entries used all ones for the entire position.
    if (bytes[2] == 0xff && bytes[0] == 0xff && bytes[1] == 0xff) {
        x = y = 0xffff;
        z = 0xff;
        return true;
    }
    if (bytes[2] & 0x80)
        return false;
    x = bytes[0] | ((bytes[2] & 0x0e) << 7);
    y = bytes[1] | ((bytes[2] & 0x70) << 4);
    z = bytes[2] & 1;
    return true;
}

// A dock or patrol has no level byte to share. Its missing coordinate
// is all ones at either width, so 255 is a real tile on extended maps.
inline bool read_map_pair(TAbstractFile* file, unsigned short& x,
                          unsigned short& y, bool extended)
{
    if (extended)
        return file->read(&x, sizeof(x)) == sizeof(x)
            && file->read(&y, sizeof(y)) == sizeof(y);
    unsigned char bytes[2];
    if (file->read(bytes, sizeof(bytes)) != sizeof(bytes))
        return false;
    x = bytes[0] == 0xff ? 0xffff : bytes[0];
    y = bytes[1] == 0xff ? 0xffff : bytes[1];
    return true;
}

inline bool write_map_pair(TAbstractFile* file, unsigned short x,
                           unsigned short y, bool extended)
{
    if (extended)
        return write_ushort(file, x) && write_ushort(file, y);
    return write_uchar(file, static_cast<unsigned char>(x))
        && write_uchar(file, static_cast<unsigned char>(y));
}

// Save version 43 uses 32-bit counts for collections that grow with
// the number of tiles. The earlier format used either a byte or a short.
enum ELegacyMapCount { MAP_COUNT_BYTE, MAP_COUNT_SHORT };

inline bool read_map_count(TAbstractFile* file, int& count,
                           ELegacyMapCount legacy, bool extended)
{
    if (extended)
        return file->read(&count, sizeof(count)) == sizeof(count)
            && count >= 0 && count <= 2 * MAP_DIMENSION_MAX * MAP_DIMENSION_MAX;
    if (legacy == MAP_COUNT_BYTE) {
        unsigned char value;
        if (file->read(&value, sizeof(value)) != sizeof(value))
            return false;
        count = value;
    } else {
        short value;
        if (file->read(&value, sizeof(value)) != sizeof(value))
            return false;
        count = value;
    }
    return count >= 0;
}

inline bool write_map_count(TAbstractFile* file, int count,
                            ELegacyMapCount legacy, bool extended)
{
    if (count < 0 || count > 2 * MAP_DIMENSION_MAX * MAP_DIMENSION_MAX)
        return false;
    if (extended)
        return write_long(file, count);
    if (legacy == MAP_COUNT_BYTE)
        return count <= 255 && write_uchar(file, static_cast<unsigned char>(count));
    return count <= 32767 && write_short(file, static_cast<short>(count));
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
    unsigned char packed[(N + 7) / 8];
    infile->read(packed, sizeof(packed));
    for (unsigned int index = 0; index < N; ++index)
        result[index] = (packed[index >> 3] & (1 << (index % 8))) != 0;
    return result;
}

// Zero the buffer first so the final byte has no stray high bits.
// Return false if the stream accepts only part of the packed data.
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
