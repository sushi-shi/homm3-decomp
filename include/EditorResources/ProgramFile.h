// The resources of a 32-bit Windows program, read from the bytes of its file.
// Nothing here calls Windows, so every system can read them.
#ifndef HOMM3_EDITORRESOURCES_PROGRAMFILE_H
#define HOMM3_EDITORRESOURCES_PROGRAMFILE_H

#include "fixed_ints.h"

#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace editorresources {

// Why something could not be read, in a sentence for the log or the player.
// Of a ProgramFile it goes on from the file's name, as in "is not a Windows
// program".
struct Problem {
    std::string text;
};

template <class T>
using Result = std::variant<T, Problem>;

// Bytes that somebody else holds.
struct Bytes {
    const u8* first = nullptr;
    size_t size = 0;
};

// A resource and its type have a number or a name in UTF-16.
using ResourceName = std::variant<u16, std::u16string>;

// The types that the editors' pictures have.
enum ResourceType : u16 {
    kCursorType = 1,
    kBitmapType = 2,
    kIconType = 3,
    kCursorGroupType = 12,
    kIconGroupType = 14,
    kToolbarType = 241 // MFC's: the commands of a toolbar
};

struct Resource {
    ResourceName type;
    ResourceName name;
    ResourceName language;
    u32 offset; // in the file
    u32 size;
};

// A program whose headers and resource directory have been read. Every
// resource lies within the file.
class ProgramFile {
public:
    // The only way to one.
    static Result<ProgramFile> read(std::vector<u8> file);

    const std::vector<u8>& file() const { return m_file; }
    const std::vector<Resource>& resources() const { return m_resources; }
    // The first of this number, whatever its language, or null.
    const Resource* find(ResourceType type, i32 id) const;
    // They last as long as the program file.
    Bytes data(const Resource& resource) const { return { m_file.data() + resource.offset, resource.size }; }

    // What a signature changes in a file: it stands at the end, and the
    // headers name its place and a checksum.
    //
    //     +---------+--------------------------------+-----------+
    //     | headers | sections                       | signature |
    //     +---------+--------------------------------+-----------+
    struct Signature {
        size_t checksum; // the place of the four bytes in the headers
        size_t entry;    // that of the eight bytes with the signature's place
        size_t start;
    };
    const std::optional<Signature>& signature() const { return m_signature; }

private:
    ProgramFile() = default;

    std::vector<u8> m_file;
    std::vector<Resource> m_resources;
    std::optional<Signature> m_signature;
};

}

#endif
