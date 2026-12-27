// Reads the numbers of a file, whose lowest byte comes first.
#ifndef HOMM3_EDITORRESOURCES_READER_H
#define HOMM3_EDITORRESOURCES_READER_H

#include "EditorResources/ProgramFile.h"

#include <stdexcept>

namespace editorresources {

// The bytes are not what they should be. The text goes on from the name of the
// file or of the resource, as in "is cut short". The library's own functions
// give a Problem in its place.
struct Damaged : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Reader {
public:
    explicit Reader(Bytes bytes) : m_bytes(bytes) {}

    // Offsets have 64 bits, so that the sum of two numbers of a file is one too.
    Bytes range(u64 at, u64 size) const
    {
        if (at > m_bytes.size || size > m_bytes.size - at)
            throw Damaged("is cut short");
        return { m_bytes.first + at, static_cast<size_t>(size) };
    }
    u16 u16At(u64 at) const
    {
        const u8* bytes = range(at, 2).first;
        return static_cast<u16>(bytes[0] | bytes[1] << 8);
    }
    u32 u32At(u64 at) const { return u16At(at) | static_cast<u32>(u16At(at + 2)) << 16; }
    i32 i32At(u64 at) const { return static_cast<i32>(u32At(at)); }
    size_t size() const { return m_bytes.size; }

private:
    Bytes m_bytes;
};

}

#endif
