// The editors' binary streams over a streambuf: scalars and char arrays of
// the map format, strings, bit sets and containers. The streams borrow
// their buffer and throw on a short transfer with the number of bytes
// moved.
//
// Evidence: Loki's h3maped exports TRawIStream(streambuf*) and
// TRawOStream(streambuf*) (19 bytes each, one member), the member templates
// operator>> <T> and operator<< <T>, and the nested failures
// TRawIStream::TReadFailure and TRawOStream::TWriteFailure (RTTI
// .?AVTReadFailure@TRawIStream@@, .?AVTWriteFailure@TRawOStream@@ in both
// Windows editors).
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
    // Evidence: h3ccmped 0x4011b0 constructs the default runtime error, then
    // stores the count read.
    class TReadFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        //
        // Evidence: SoD 0x5ce220 puts the count constructor in the private jump
        // interval.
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
//
// Evidence: h3maped 0x4190cb, cdecl; h3ccmped expands it in the campaign
// readers. As in the campaign reader, the scalar-return helper and the
// remaining count saved before resize give the map editor's register-held
// count and all 183 bytes.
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
    // Evidence: h3ccmped 0x401280 constructs the default runtime error, then
    // stores the count written.
    class TWriteFailure : public TRuntimeError {
        // Only the stream constructs the exception.
        //
        // Evidence: SoD 0x5ce380 puts the count constructor in the private jump
        // interval.
        friend class TRawOStream;
        explicit TWriteFailure(int nWritten) : m_nWritten(nWritten) {}

    public:
        int m_nWritten;
    };

    explicit TRawOStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    // The scalar writer; the long instance writes the counts and the map's
    // dwords.
    //
    // Evidence: /OPT:ICF folds the int writer (_writeHeroSettings's
    // experience) onto the long instance, so both calls reach one address.
    template <class T>
    // VA instance: TRawOStream::operator<< <long>
    VA(0x0040771d, 0x38)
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
//
// Evidence: h3maped 0x428afc, cdecl. The length goes through a long local,
// as in the campaign editor's copy of this header and Loki's
// writeContainer; the call target is the int/long writer that ICF folds
// into one body.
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
//
// Evidence: h3maped 0x433db5, 0x434288. Loki's RoE bodies (readBitset<9>
// at 0x0837b920) assign through the subscript proxy, as the campaign
// editor's copy does, but the Complete map editor calls the members: its
// expanded copies in operator>>(TRawIStream&, TObjectType&) (0x490a11) and
// TTown's stream constructor (0x4c1dc5) are exact with set() and test() and
// fall to 85.79% and 99.25% with the subscript bodies. The games use their
// own stream header (Game/RawStream.h); SoD 0x5cef10 and 0x5cefb0 assign
// through the subscript proxy.
template <size_t N>
void readBitset(TRawIStream* pStream, std::bitset<N>& bits)
{
    unsigned char aByte[(N + 7) / 8];
    *pStream >> aByte;
    for (size_t i = 0; i < N; i++)
        bits.set(i, (aByte[i / 8] & (1 << (i % 8))) != 0);
}

// Evidence: The writer tests the const subscript, as Loki's body and the
// SoD 3.1 /Od game's copies (0x5cec70, 0x5ced30) do; byte-equal at /Od /ZI,
// and the editor's expanded copies are unchanged.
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
//
// Evidence: The back inserter expands to the push_back the rumor reader
// keeps (0x433f90). Writing push_back directly gives the same reader but
// changes all three inline decisions noted in the map-file constructor.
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
//
// Evidence: Loki writeFromIter. The rumors' writer, h3maped 0x434342,
// caches the range end and advances before each item's write.
template <class InputIterator>
inline TRawOStream& writeFromIter(TRawOStream& stream, InputIterator first, InputIterator last)
{
    while (first != last)
        stream << *first++;
    return stream;
}

// A container: its size as a long, then its items.
//
// Evidence: Loki RawStream.h writes the cast vector size, then the
// half-open range. The count is held in a local first: size() is computed
// whole into EAX and the cast copy stored once after the stream is loaded
// (0x43434a..0x434360); casting size() in the statement stores from each
// arm of size() (96.12%). The campaign editor's option writers hold their
// counts the same way (h3ccmped 0x411cc1).
//
// FLAGGED FOR CLEANUP (accepted for 100%): the count is copied into the
// unsigned local numItems before its cast. Loki writes the cast size; the
// unsigned local is fitted to the editor's store.
template <class T>
// VA instance: writeContainer<TRumor>
VA(0x00434342, 0x4a)
void writeContainer(TRawOStream& stream, const std::vector<T>& aItem)
{
    unsigned int numItems = aItem.size();
    stream << static_cast<long>(numItems);
    writeFromIter(stream, aItem.begin(), aItem.end());
}

#endif  /* HOMM3_EDITOR_RAWSTREAM_H */
