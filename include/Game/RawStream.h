// Binary map fields use their Windows widths. The stream borrows its buffer.
// On a short transfer the exception records the number of bytes processed.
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
        friend class TRawIStream;
        explicit TReadFailure(int bytesRead) : m_bytesRead(bytesRead) {}

    public:
        int m_bytesRead;
    };

    explicit TRawIStream(std::streambuf* streamBuf) : m_streamBuf(streamBuf) {}

    template <class T>
    TRawIStream& operator>>(T& value)
    {
        int bytesRead = m_streamBuf->sgetn(reinterpret_cast<char*>(&value), sizeof(T));
        if (bytesRead < sizeof(T))
            throw TReadFailure(bytesRead);
        return *this;
    }

    template <class T>
    TRawIStream& read(T* data, unsigned int count)
    {
        int bytesRead = m_streamBuf->sgetn(reinterpret_cast<char*>(data), count * sizeof(T));
        if (bytesRead < count * sizeof(T))
            throw TReadFailure(bytesRead);
        return *this;
    }

private:
    std::streambuf* m_streamBuf;
};

// The map stores a long. The game converts between that width and
// the string's size type. The stream operators handle errors.
//
// Both conversion templates return a null pointer to the file type.
template <class FileType, class T>
inline FileType* readFrom(TRawIStream* stream, T& size)
{
    FileType value;
    *stream >> value;
    size = value;
    return NULL;
}

// A string occupies four length bytes followed by exactly that many
// characters. The reader copies at most 512 bytes per pass.
//
//     03 00 00 00  61 62 63  ...
//     |  length |  | a b c |  next field
inline TRawIStream& operator>>(TRawIStream& stream, std::string& value)
{
    value.erase(value.begin(), value.end());
    std::string::size_type remaining;
    readFrom<long>(&stream, remaining);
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
        friend class TRawOStream;
        explicit TWriteFailure(int bytesWritten) : m_bytesWritten(bytesWritten) {}

    public:
        int m_bytesWritten;
    };

    explicit TRawOStream(std::streambuf* streamBuf) : m_streamBuf(streamBuf) {}

    template <class T>
    TRawOStream& operator<<(const T& value)
    {
        int bytesWritten = m_streamBuf->sputn(reinterpret_cast<const char*>(&value), sizeof(T));
        if (bytesWritten < sizeof(T))
            throw TWriteFailure(bytesWritten);
        return *this;
    }

    template <class T>
    TRawOStream& write(const T* data, unsigned int count)
    {
        int bytesWritten = m_streamBuf->sputn(reinterpret_cast<const char*>(data), count * sizeof(T));
        if (bytesWritten < count * sizeof(T))
            throw TWriteFailure(bytesWritten);
        return *this;
    }

private:
    std::streambuf* m_streamBuf;
};

template <class FileType, class T>
inline FileType* writeTo(TRawOStream* stream, const T& size)
{
    FileType value = size;
    *stream << value;
    return NULL;
}

inline TRawOStream& operator<<(TRawOStream& stream, const std::string& value)
{
    std::string::size_type size = value.size();
    writeTo<long>(&stream, size);
    stream.write(value.c_str(), value.size());
    return stream;
}

// Masks run from low to high bits within each byte. For a ten-bit mask,
// the first byte holds bits 0..7 and only the bottom two bits of the
// second byte are used.
//
//     bit in byte     7 6 5 4 3 2 1 0
//     first byte      7 6 5 4 3 2 1 0
//     second byte     . . . . . . 9 8     . = written as zero
template <size_t N>
void readBitset(TRawIStream* stream, std::bitset<N>& bits)
{
    unsigned char packed[(N + 7) / 8];
    *stream >> packed;
    for (size_t i = 0; i < N; i++)
        bits[i] = (packed[i / 8] & (1 << (i % 8))) != 0;
}

// The const subscript reads the source bit.
template <size_t N>
void writeBitset(TRawOStream* stream, const std::bitset<N>& bits)
{
    unsigned char packed[(N + 7) / 8];
    std::fill_n(packed, sizeof(packed), 0);
    for (size_t i = 0; i < N; i++)
        if (bits[i])
            packed[i / 8] |= 1 << (i % 8);
    *stream << packed;
}

#endif
