// The editors' binary streams over a streambuf: scalars and char arrays of
// the map format, strings, bit sets and containers. The streams borrow
// their buffer and throw on a short transfer with the number of bytes
// moved.
#ifndef HOMM3_EDITOR_RAWSTREAM_H
#define HOMM3_EDITOR_RAWSTREAM_H

#include <algorithm>
#include <bitset>
#include <iterator>
#include <streambuf>
#include <string>
#include <vector>

#include "exceptions.h"
#include "va.h"

class TRawIStream {
public:
    class TReadFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        friend class TRawIStream;
        explicit TReadFailure(int nRead) : m_nRead(nRead) {}

    public:
        int m_nRead;
    };

    explicit TRawIStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    template <class T>
    TRawIStream& operator>>(T& value)
    {
        int nRead = m_pStreamBuf->sgetn(reinterpret_cast<char*>(&value), sizeof(T));
        if (nRead < sizeof(T))
            throw TReadFailure(nRead);
        return *this;
    }

    TRawIStream& read(char* pData, unsigned int count)
    {
        int nRead = m_pStreamBuf->sgetn(pData, count);
        if (nRead < count)
            throw TReadFailure(nRead);
        return *this;
    }

private:
    std::streambuf* m_pStreamBuf;
};

#include "Editor/RawStreamValue.h"

// A string occupies four length bytes followed by exactly that many
// characters. The reader copies at most 512 bytes per pass.
//
//     03 00 00 00  61 62 63  ...
//     |  length |  | a b c |  next field
inline TRawIStream& operator>>(TRawIStream& stream, std::string& value)
{
    value.erase(value.begin(), value.end());
    long size = readValue<long>(stream);
    std::string::size_type remaining = size;
    value.resize(size);
    for (std::string::iterator dest = value.begin(); remaining > 0;) {
        char buffer[512];
        std::string::size_type count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
        stream.read(buffer, count);
        std::copy(buffer, buffer + count, dest);
        dest += count;
        remaining -= count;
    }
    return stream;
}

class TRawOStream {
public:
    class TWriteFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        friend class TRawOStream;
        explicit TWriteFailure(int nWritten) : m_nWritten(nWritten) {}

    public:
        int m_nWritten;
    };

    explicit TRawOStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    // The scalar writer; the long instance writes the counts and the map's
    // dwords.
    template <class T>
    TRawOStream& operator<<(const T& value)
    {
        int nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(&value), sizeof(T));
        if (nWritten < sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

    TRawOStream& write(const char* pData, unsigned int count)
    {
        int nWritten = m_pStreamBuf->sputn(pData, count);
        if (nWritten < count)
            throw TWriteFailure(nWritten);
        return *this;
    }

private:
    std::streambuf* m_pStreamBuf;
};

// A string: its length as a long, then its characters.
inline TRawOStream& operator<<(TRawOStream& stream, const std::string& value)
{
    long size = value.size();
    stream << size;
    stream.write(value.c_str(), value.length());
    return stream;
}

// A bit set as the map format packs it: (N + 7) / 8 bytes, low bits
// first, as the map's artifact and hero masks and a hero's spells use it.
// For a ten-bit set, the first byte holds bits 0..7 and only the bottom two
// bits of the second byte are used.
//
//     bit in byte     7 6 5 4 3 2 1 0
//     first byte      7 6 5 4 3 2 1 0
//     second byte     . . . . . . 9 8     . = written as zero
template <size_t N>
void readBitset(TRawIStream* pStream, std::bitset<N>& bits)
{
    unsigned char aByte[(N + 7) / 8];
    *pStream >> aByte;
    for (size_t i = 0; i < N; i++)
        bits.set(i, (aByte[i / 8] & (1 << (i % 8))) != 0);
}

template <size_t N>
void writeBitset(TRawOStream* pStream, const std::bitset<N>& bits)
{
    unsigned char aByte[(N + 7) / 8];
    std::fill_n(aByte, sizeof(aByte), 0);
    for (size_t i = 0; i < N; i++)
        if (bits[i])
            aByte[i / 8] |= 1 << (i % 8);
    *pStream << aByte;
}

// A count, then that many items, each read completely before it is
// appended.
template <class T>
void readContainer(TRawIStream& stream, std::vector<T>& aItem)
{
    aItem.erase(aItem.begin(), aItem.end());
    long numItems;
    stream >> numItems;
    unsigned int count = numItems;
    std::back_insert_iterator<std::vector<T> > dest(aItem);
    while (count-- > 0) {
        T item;
        stream >> item;
        *dest++ = item;
    }
}

// Each item of a range.
template <class InputIterator>
inline TRawOStream& writeFromIter(TRawOStream& stream, InputIterator first, InputIterator last)
{
    while (first != last)
        stream << *first++;
    return stream;
}

// A container: its size as a long, then its items.
template <class T>
void writeContainer(TRawOStream& stream, const std::vector<T>& aItem)
{
    unsigned int numItems = aItem.size();
    stream << static_cast<long>(numItems);
    writeFromIter(stream, aItem.begin(), aItem.end());
}

#endif
