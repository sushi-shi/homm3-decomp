// RawStream.h - the editors' unformatted streams over a streambuf. Loki's
// h3maped exports TRawIStream(streambuf*) and TRawOStream(streambuf*)
// (19 bytes each, one member), the member templates operator>> <T> and
// operator<< <T> for the scalars and char arrays of the map format, and the
// nested failures TRawIStream::TReadFailure and TRawOStream::TWriteFailure
// (RTTI .?AVTReadFailure@TRawIStream@@, .?AVTWriteFailure@TRawOStream@@ in
// both Windows editors).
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
    // h3ccmped 0x4011b0: the default runtime error, then the count read.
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

// A string: its length, then its characters through a 512-byte buffer
// (h3maped 0x4190cb, cdecl; h3ccmped expands it in the campaign readers).
// As in the campaign reader, retain the scalar-return helper and save the
// remaining count before resize. Its returned-value lifetime reproduces the
// map editor's initial register-held count and all 183 retail bytes.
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
    // h3ccmped 0x401280: the default runtime error, then the count written.
    class TWriteFailure : public TRuntimeError {
        // SoD 0x5ce380 puts the count constructor in the private
        // jump interval. Only the stream constructs the exception.
        friend class TRawOStream;
        explicit TWriteFailure(int nWritten) : m_nWritten(nWritten) {}

    public:
        int m_nWritten;
    };

    explicit TRawOStream(std::streambuf* pStreamBuf) : m_pStreamBuf(pStreamBuf) {}

    // The long writer (Loki's counts and the map's dwords). /OPT:ICF folds
    // the int writer (_writeHeroSettings's experience) onto this body, so
    // retail calls one address for both.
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

// A string: its length, then its characters (h3maped 0x428afc, cdecl).
// The length goes through a long local, as in the campaign editor's copy
// of this header and Loki's writeContainer (a long count); retail's call
// target is the int/long writer that ICF folds into one body.
inline TRawOStream& operator<<(TRawOStream& stream, const std::string& value)
{
    long size = value.size();
    stream << size;
    stream.write(value.c_str(), value.length());
    return stream;
}

// A bit set as the map format packs it: (N + 7) / 8 bytes, bit 0 of byte 0
// first (the map's artifact and hero masks, a hero's spells: h3maped
// 0x433db5, 0x434288). Loki's RoE bodies (RawStream.h, readBitset<9> at
// 0x0837b920) assign through the subscript proxy and test the const
// subscript, as the campaign editor's copy does, but Complete's map editor
// calls the members: its inlined copies in operator>>(TRawIStream&,
// TObjectType&) (0x490a11) and TTown's stream constructor (0x4c1dc5) are
// exact with set()/test() and fall to 85.79% and 99.25% with the subscript
// bodies (as with Loki's bitset pointer formal), although the subscript form
// raises the map's stream constructor (94.79 -> 95.46).
// SoD 3.1 (replaced in Complete): the game's copies (/Od 0x5cef10,
// 0x5cefb0) still assign through the subscript proxy with one counter,
//     bits[i] = (aByte[i / 8] & (1 << (i % 8))) != 0;
// which leaves the Complete game exact but drops the Complete map editor's
// object-type reader to 85.79% (2026-12-14).
template <size_t N>
void readBitset(TRawIStream& stream, std::bitset<N>& bits)
{
    unsigned char aByte[(N + 7) / 8];
    stream >> aByte;
    for (size_t i = 0; i < N; i++)
        bits.set(i, (aByte[i / 8] & (1 << (i % 8))) != 0);
}

// The writer tests the const subscript, as Loki's body and the SoD 3.1 /Od
// game's copies (0x5cec70, 0x5ced30) do; byte-equal at /Od /ZI, and the
// editor's inlined copies are unchanged.
template <size_t N>
void writeBitset(TRawOStream& stream, const std::bitset<N>& bits)
{
    unsigned char aByte[(N + 7) / 8];
    std::fill_n(aByte, sizeof(aByte), 0);
    for (size_t i = 0; i < N; i++)
        if (bits[i])
            aByte[i / 8] |= 1 << (i % 8);
    stream << aByte;
}

// Read each item completely before appending it. The back inserter
// expands to the push_back retained by the rumor reader (0x433f90).
// Writing push_back directly gives the same reader but changes all
// three inline decisions noted in the map-file constructor.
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

// Each item of a range (Loki writeFromIter). The rumors' writer, h3maped
// 0x434342, caches the range end and advances before each item's write.
template <class InputIterator>
inline TRawOStream& writeFromIter(TRawOStream& stream, InputIterator first, InputIterator last)
{
    while (first != last)
        stream << *first++;
    return stream;
}

// Loki RawStream.h writes the cast vector size, then the half-open range.
// The count is held in a local first: retail computes size() whole into EAX
// and stores the cast copy once after loading the stream (0x43434a..0x434360);
// casting size() in the statement, or a long local written directly, stores
// from each arm of size() (96.12%). The campaign editor's option writers
// hold their counts the same way (h3ccmped 0x411cc1).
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
