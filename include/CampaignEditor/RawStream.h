// The campaign editor's copy of the map editor's binary streams
// (Editor/RawStream.h). The streams borrow a buffer and throw on a short
// transfer with the number of bytes moved. The copy keeps the original's
// include guard, so a map editor header included after it adds nothing.
//
// Evidence: The copy differs in two ways the campaign editor's code shows.
// Each scalar read and write goes through a second member template: the
// campaign editor calls the per-type body (h3ccmped 0x416dd0 reads a byte,
// 0x40ffd0 a dword) where the outer operator is expanded, and the map
// header reader (0x422b70) calls every one. The map editor's operators hold
// the body themselves (Loki's __rs__H1ZSc_11TRawIStream). The bit set
// helpers index the set (bitset::reference) instead of calling bitset::set
// and test, as the crossover options (0x407ee0) and the map header reader
// expand them.
#ifndef HOMM3_EDITOR_RAWSTREAM_H
#define HOMM3_EDITOR_RAWSTREAM_H

#include <algorithm>
#include <bitset>
#include <streambuf>
#include <string>

#include "exceptions.h"

class TRawIStream {
public:
    // Evidence: h3ccmped 0x4011b0 constructs the default runtime error,
    // then stores the count read.
    class TReadFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        //
        // Evidence: SoD 0x5ce220 puts the count constructor in the private
        // jump interval.
        friend class TRawIStream;
        explicit TReadFailure(int nRead) : m_nRead(nRead) {}

    public:
        int m_nRead;
    };

    explicit TRawIStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    template <class T>
    TRawIStream& operator>>(T& value)
    {
        return _read(value);
    }

    // A run of count items.
    //
    // Evidence: A member template, like the scalar readers. Campaign.obj
    // emits the char instance among the closing batch's function template
    // instances, directly ahead of the string reader's std::copy<char*>
    // (0x40d6c0, 0x40d700); an ordinary inline member would follow its
    // first caller (0x4085a0). An ordinary member that throws would also
    // put TReadFailure's copy constructor where the class is read; Army.obj
    // has it behind the last template instance (0x401910).
    // docs/vc6/emission-order.md.
    template <class T>
    TRawIStream& read(T* pData, unsigned int count)
    {
        int nRead = m_pStreamBuf->sgetn(reinterpret_cast<char*>(pData), count * sizeof(T));
        if (nRead < count * sizeof(T))
            throw TReadFailure(nRead);
        return *this;
    }

private:
    template <class T>
    TRawIStream& _read(T& value)
    {
        int nRead = m_pStreamBuf->sgetn(reinterpret_cast<char*>(&value), sizeof(T));
        if (nRead < sizeof(T))
            throw TReadFailure(nRead);
        return *this;
    }

    std::streambuf* m_pStreamBuf;
};

#include "Editor/RawStreamValue.h"

// Evidence: Loki readToIter<char*> (0x08346820) retains this reader.
// TScenarioRecord::read 0x412522..0x412533 likewise caches the range end
// and advances the iterator before each scalar read.
template <class Iter>
TRawIStream& readToIter(TRawIStream& stream, Iter first, Iter last)
{
    while (first != last)
        stream >> *first++;
    return stream;
}

// A string occupies four length bytes followed by exactly that many
// characters. The reader copies at most 512 bytes per pass.
//
//     03 00 00 00  61 62 63  ...
//     |  length |  | a b c |  next field
//
// Evidence: Loki delegates to readToIter (0x08346820). Counted-template
// and byte-overload readers leave five calls in GameMapHeader where these
// loops are expanded. The map header and prologue readers evaluate the
// erase range in different orders, so both iterator calls stay in the
// expression.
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
    // Evidence: h3ccmped 0x401280 constructs the default runtime error,
    // then stores the count written.
    class TWriteFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        //
        // Evidence: SoD 0x5ce380 puts the count constructor in the private
        // jump interval.
        friend class TRawOStream;
        explicit TWriteFailure(int nWritten) : m_nWritten(nWritten) {}

    public:
        int m_nWritten;
    };

    explicit TRawOStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    template <class T>
    TRawOStream& operator<<(const T& value)
    {
        return _write(value);
    }

    // A run of count items.
    //
    // Evidence: A member template as read is. CampaignDoc.obj has the char
    // instance among its template instances (0x4167b0), and Army.obj
    // TWriteFailure's copy constructor last (0x401d20).
    template <class T>
    TRawOStream& write(const T* pData, unsigned int count)
    {
        int nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(pData), count * sizeof(T));
        if (nWritten < count * sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

private:
    template <class T>
    TRawOStream& _write(const T& value)
    {
        int nWritten = m_pStreamBuf->sputn(reinterpret_cast<const char*>(&value), sizeof(T));
        if (nWritten < sizeof(T))
            throw TWriteFailure(nWritten);
        return *this;
    }

    std::streambuf* m_pStreamBuf;
};

// Evidence: Loki writeFromIter<const char*> (0x0835fc90) retains this
// writer. TScenarioRecord::write 0x412aee..0x412b05 caches the range end
// and advances the iterator before each scalar write.
template <class Iter>
TRawOStream& writeFromIter(TRawOStream& stream, Iter first, Iter last)
{
    while (first != last)
        stream << *first++;
    return stream;
}

// Evidence: Loki writeContainer (0x0835c728) also writes a long length.
// The characters go out in one write, not the older per-character loop.
inline TRawOStream& operator<<(TRawOStream& stream, const std::string& value)
{
    long size = value.size();
    stream << size;
    stream.write(value.c_str(), value.length());
    return stream;
}

// A bit set as the map format packs it: (N + 7) / 8 bytes, low bits
// first. For a ten-bit set, the first byte holds bits 0..7 and only the
// bottom two bits of the second byte are used.
//
//     bit in byte     7 6 5 4 3 2 1 0
//     first byte      7 6 5 4 3 2 1 0
//     second byte     . . . . . . 9 8     . = written as zero
//
// Evidence: Loki 0x0837b920 retains readBitset<9> with a bitset output
// pointer. h3ccmped's expansions (0x4238b4, 0x409d17) build 1 << (i % 8),
// test the byte with it and setne the proxy's bool; Loki's shift/AND
// (0x0837b986) is g++'s folding of that test. The index is declared before
// the loop: the body then costs 86 tuples, not 89, and
// TScenarioCrossover::read (0x407ee0) makes every inline decision as the
// editor does only for 84..87.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the index is declared ahead of
// its loop for that cost; writeBitset below declares its index in the for.
template <size_t N>
inline void readBitset(TRawIStream& stream, std::bitset<N>* bits)
{
    unsigned char bytes[(N + 7) / 8];
    stream >> bytes;
    unsigned int i;
    for (i = 0; i < N; i++)
        (*bits)[i] = (bytes[i / 8] & (1 << (i % 8))) != 0;
}

// Evidence: Loki 0x0837b580 and h3ccmped 0x408250 clear the whole buffer
// before packing the bits.
template <size_t N>
inline void writeBitset(TRawOStream& stream, const std::bitset<N>& bits)
{
    unsigned char bytes[(N + 7) / 8];
    std::fill_n(bytes, sizeof(bytes), 0);
    for (unsigned int i = 0; i < N; i++) {
        if (bits[i])
            bytes[i / 8] |= 1 << (i % 8);
    }
    stream << bytes;
}

#endif  /* HOMM3_EDITOR_RAWSTREAM_H */
