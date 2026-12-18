// RawStream.h - the game's binary map streams. ObjectType.cpp uses
// the project's own copy in each build. SoD emits both bulk transfers
// among the templates and both failure copies at the end of the unit.
// See docs/reference/od-structure.md for the map editor's variant.
#ifndef HOMM3_GAME_RAWSTREAM_H
#define HOMM3_GAME_RAWSTREAM_H

#include <algorithm>
#include <bitset>
#include <iterator>
#include <streambuf>
#include <string>

#include "exceptions.h"

class TRawIStream {
public:
    class TReadFailure : public TRuntimeError {
        // SoD 0x5ce220 puts the count constructor in the private
        // jump interval. Only the stream constructs the exception.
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

    template <class T>
    TRawIStream& read(T* pData, unsigned int count)
    {
        int nRead = m_pStreamBuf->sgetn(reinterpret_cast<char*>(pData), count * sizeof(T));
        if (nRead < count * sizeof(T))
            throw TReadFailure(nRead);
        return *this;
    }

private:
    std::streambuf* m_pStreamBuf;
};

// The map stores a long. The game converts between that width and
// the string's size type through two separate helpers (0x5ce180 and
// 0x5ce2e0). Both leave error handling to the stream operators.
template <class FileType, class T>
inline int readAs(TRawIStream& stream, T& size)
{
    FileType value;
    stream >> value;
    size = value;
    return 0;
}

// SoD 3.1 at 0x5cb480 uses the same count for resize and the copy loop.
inline TRawIStream& operator>>(TRawIStream& stream, std::string& value)
{
    value.erase(value.begin(), value.end());
    std::string::size_type remaining;
    readAs<long>(stream, remaining);
    value.resize(remaining);
    for (std::string::iterator dest = value.begin(); remaining > 0;) {
        const std::string::size_type bufferSize = 512;
        char buffer[bufferSize];
        std::string::size_type count = remaining < bufferSize ? remaining : bufferSize;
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
        // SoD 0x5ce380 puts the count constructor in the private
        // jump interval. Only the stream constructs the exception.
        friend class TRawOStream;
        explicit TWriteFailure(int nWritten) : m_nWritten(nWritten) {}

    public:
        int m_nWritten;
    };

    explicit TRawOStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    template <class T>
    TRawOStream& operator<<(const T& value)
    {
        int nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(&value), sizeof(T));
        if (nWritten < sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

    template <class T>
    TRawOStream& write(const T* pData, unsigned int count)
    {
        int nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(pData), count * sizeof(T));
        if (nWritten < count * sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

private:
    std::streambuf* m_pStreamBuf;
};

template <class FileType, class T>
inline int writeAs(TRawOStream& stream, const T& size)
{
    FileType value = size;
    stream << value;
    return 0;
}

// SoD 3.1 at 0x5cb900 calls size() again for the payload.
inline TRawOStream& operator<<(TRawOStream& stream, const std::string& value)
{
    std::string::size_type size = value.size();
    writeAs<long>(stream, size);
    stream.write(value.c_str(), value.size());
    return stream;
}

// All four SoD jump intervals fit a pointer to the stream and a
// reference to the mask (docs/reference/od-structure.md).
// SoD 0x5cef10 and 0x5cefb0 assign through the bitset proxy. The low
// bit of the first byte represents bit zero of the mask.
template <size_t N>
void readBitset(TRawIStream* pStream, std::bitset<N>& bits)
{
    unsigned char aByte[(N + 7) / 8];
    *pStream >> aByte;
    for (size_t i = 0; i < N; i++)
        bits[i] = (aByte[i / 8] & (1 << (i % 8))) != 0;
}

// The const subscript reads the source bit (0x5cec70 and 0x5ced30).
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

#endif  /* HOMM3_GAME_RAWSTREAM_H */
