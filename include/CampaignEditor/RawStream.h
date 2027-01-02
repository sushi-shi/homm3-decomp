// The campaign editor's copy of the map editor's binary streams
// (Editor/RawStream.h). The streams borrow a buffer and throw on a short
// transfer with the number of bytes moved. The copy keeps the original's
// include guard, so a map editor header included after it adds nothing.
#ifndef HOMM3_EDITOR_RAWSTREAM_H
#define HOMM3_EDITOR_RAWSTREAM_H

#include <algorithm>
#include <bitset>
#include <streambuf>
#include <string>
#include <type_traits>

#include "fixed_ints.h"
#include "TextImport/Map.h"
#include "exceptions.h"

class TRawIStream {
public:
    class TReadFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        friend class TRawIStream;
        explicit TReadFailure(i32 nRead) : m_nRead(nRead) {}

    public:
        i32 m_nRead;
    };

    explicit TRawIStream(std::streambuf* pStreamBuf, const textimport::Map& input = {})
        : text(input), m_pStreamBuf(pStreamBuf) {}

    textimport::Map text;

    template <class T>
    TRawIStream& operator>>(T& value)
    {
        return _read(value);
    }

    // A run of count items.
    template <class T>
    TRawIStream& read(T* pData, u32 count)
    {
        i32 nRead = m_pStreamBuf->sgetn(reinterpret_cast<char*>(pData), count * sizeof(T));
        if (nRead < count * sizeof(T))
            throw TReadFailure(nRead);
        return *this;
    }

private:
    template <class T>
    TRawIStream& _read(T& value)
    {
        static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T> && !std::is_same_v<T, utf8::View>);
        i32 nRead = m_pStreamBuf->sgetn(reinterpret_cast<char*>(&value), sizeof(T));
        if (nRead < sizeof(T))
            throw TReadFailure(nRead);
        return *this;
    }

    std::streambuf* m_pStreamBuf;
};

#include "Editor/RawStreamValue.h"

template <class Iter>
TRawIStream& readToIter(TRawIStream& stream, Iter first, Iter last)
{
    while (first != last)
        stream >> *first++;
    return stream;
}

// A string occupies four length bytes followed by exactly that many
// bytes of text.
//
//     03 00 00 00  61 62 63  ...
//     |  length |  | a b c |  next field
inline TRawIStream& operator>>(TRawIStream& stream, utf8::Text& value)
{
    std::string bytes(readValue<u32>(stream), '\0');
    if (!bytes.empty())
        stream.read(bytes.data(), bytes.size());
    value = stream.text.decode(std::move(bytes));
    return stream;
}

class TRawOStream {
public:
    class TWriteFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        friend class TRawOStream;
        explicit TWriteFailure(i32 nWritten) : m_nWritten(nWritten) {}

    public:
        i32 m_nWritten;
    };

    explicit TRawOStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    template <class T>
    TRawOStream& operator<<(const T& value)
    {
        return _write(value);
    }

    // A run of count items.
    template <class T>
    TRawOStream& write(const T* pData, u32 count)
    {
        i32 nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(pData), count * sizeof(T));
        if (nWritten < count * sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

private:
    template <class T>
    TRawOStream& _write(const T& value)
    {
        static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T> && !std::is_same_v<T, utf8::View>);
        i32 nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(&value), sizeof(T));
        if (nWritten < sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

    std::streambuf* m_pStreamBuf;
};

template <class Iter>
TRawOStream& writeFromIter(TRawOStream& stream, Iter first, Iter last)
{
    while (first != last)
        stream << *first++;
    return stream;
}

inline TRawOStream& operator<<(TRawOStream& stream, const utf8::Text& value)
{
    i32 size = value.size();
    stream << size;
    stream.write(value.c_str(), size);
    return stream;
}

// A bit set as the map format packs it: (N + 7) / 8 bytes, low bits
// first. For a ten-bit set, the first byte holds bits 0..7 and only the
// bottom two bits of the second byte are used.
//
//     bit in byte     7 6 5 4 3 2 1 0
//     first byte      7 6 5 4 3 2 1 0
//     second byte     . . . . . . 9 8     . = written as zero
template <size_t N>
inline void readBitset(TRawIStream& stream, std::bitset<N>* bits)
{
    u8 bytes[(N + 7) / 8];
    stream >> bytes;
    u32 i;
    for (i = 0; i < N; i++)
        (*bits)[i] = (bytes[i / 8] & (1 << (i % 8))) != 0;
}

template <size_t N>
inline void writeBitset(TRawOStream& stream, const std::bitset<N>& bits)
{
    u8 bytes[(N + 7) / 8];
    std::fill_n(bytes, sizeof(bytes), 0);
    for (u32 i = 0; i < N; i++) {
        if (bits[i])
            bytes[i / 8] |= 1 << (i % 8);
    }
    stream << bytes;
}

#endif
