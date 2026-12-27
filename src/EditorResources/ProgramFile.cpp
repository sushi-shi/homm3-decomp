// The headers of a program file:
//
//     +0     "MZ"
//     +0x3c  u32 where the next header is --+
//            ...                            |
//     +0     "PE\0\0"  <--------------------+
//     +6     u16 number of sections
//     +20    u16 size of the optional header
//     +24    the optional header:
//            +0   u16 0x10b, a program of 32 bits
//            +64  u32 checksum
//            +92  u32 number of the entries that follow
//            +96  entries of u32 address and u32 size: the third is for the
//                 resources, the fifth for the signature, whose address is
//                 its offset in the file
//     then   the sections, 40 bytes each:
//            +12  u32 address in memory
//            +16  u32 size in the file
//            +20  u32 offset in the file
//
// The resources are a tree of three levels. Its offsets count from its root:
//
//     types              names or numbers       languages
//     +-----------+      +-----------+          +-----------+
//     | 2 bitmap  |----->| 128       |--------->| 1033      |---> leaf
//     | 1 cursor  |--+   | 137       |--+       +-----------+
//     +-----------+  |   +-----------+  |
//                    +-> ...            +-> ...
//
//     a table  +12 u16 entries with a name, +14 u16 entries with a number,
//              +16 the entries, 8 bytes each:
//                  u32 the number, or with the highest bit the offset of
//                      the name: u16 length and as many UTF-16 characters
//                  u32 offset of the leaf, or with the highest bit of the
//                      table of the next level
//     a leaf   u32 address in memory, u32 size, u32 code page, u32 0
#include "EditorResources/ProgramFile.h"

#include "Reader.h"

#include <algorithm>
#include <utility>

namespace editorresources {
namespace {

const u32 kHighestBit = 0x80000000;

struct Section {
    u32 address;
    u32 size;
    u32 offset;
};

struct Headers {
    u32 resourceAddress = 0;
    std::vector<Section> sections;
    std::optional<ProgramFile::Signature> signature;

    // Where size bytes of an address in memory are in the file.
    u32 offsetOf(u32 address, u32 size) const
    {
        for (const Section& section : sections) {
            const u32 into = address - section.address;
            if (address >= section.address && into <= section.size && size <= section.size - into)
                return section.offset + into;
        }
        throw Damaged("has a resource outside of its sections");
    }
};

Headers readHeaders(const Reader& file)
{
    if (file.size() < 0x40 || file.u16At(0) != 0x5a4d)
        throw Damaged("is not a Windows program");
    const u64 header = file.u32At(0x3c);
    if (header + 24 > file.size() || file.u32At(header) != 0x4550)
        throw Damaged("is not a Windows program");
    const u64 optional = header + 24;
    if (file.u16At(optional) != 0x10b)
        throw Damaged("is not a 32-bit Windows program");

    Headers headers;
    const u32 entries = file.u32At(optional + 92);
    const u64 firstEntry = optional + 96;
    headers.resourceAddress = entries > 2 ? file.u32At(firstEntry + 2 * 8) : 0;
    if (!headers.resourceAddress)
        throw Damaged("has no resources");

    const u64 sections = optional + file.u16At(header + 20);
    const u32 count = file.u16At(header + 6);
    for (u32 i = 0; i < count; ++i) {
        const u64 section = sections + 40 * i;
        headers.sections.push_back(
            { file.u32At(section + 12), file.u32At(section + 16), file.u32At(section + 20) });
    }

    const u64 signatureEntry = firstEntry + 4 * 8;
    const u32 signature = entries > 4 ? file.u32At(signatureEntry) : 0;
    if (signature) {
        if (signature < sections + 40 * count || signature > file.size())
            throw Damaged("has a signature in a wrong place");
        headers.signature = { static_cast<size_t>(optional + 64), static_cast<size_t>(signatureEntry),
                              signature };
    }
    return headers;
}

class ResourceTree {
public:
    ResourceTree(const Reader& file, const Headers& headers)
        : m_file(file), m_headers(headers), m_root(headers.offsetOf(headers.resourceAddress, 16))
    {
    }

    std::vector<Resource> read()
    {
        std::vector<Resource> resources;
        eachEntry(m_root, [&](const ResourceName& type, u32 names) {
            eachEntry(tableAt(names), [&](const ResourceName& name, u32 languages) {
                eachEntry(tableAt(languages), [&](const ResourceName& language, u32 leaf) {
                    resources.push_back(resourceAt(leaf, type, name, language));
                });
            });
        });
        return resources;
    }

private:
    u64 tableAt(u32 where) const
    {
        if (!(where & kHighestBit))
            throw Damaged("has a resource directory of another shape");
        return m_root + (where & ~kHighestBit);
    }

    template <class Visit>
    void eachEntry(u64 table, const Visit& visit)
    {
        const u32 count = u32(m_file.u16At(table + 12)) + m_file.u16At(table + 14);
        for (u32 i = 0; i < count; ++i) {
            // A tree has more entries than the file has room for only if a
            // table hangs from several places, which no linker writes.
            if (++m_entries > m_file.size() / 8)
                throw Damaged("has a resource directory that repeats itself");
            const u64 entry = table + 16 + 8 * i;
            visit(nameAt(m_file.u32At(entry)), m_file.u32At(entry + 4));
        }
    }

    ResourceName nameAt(u32 where) const
    {
        if (!(where & kHighestBit))
            return static_cast<u16>(where);
        const u64 at = m_root + (where & ~kHighestBit);
        const u32 length = m_file.u16At(at);
        std::u16string name;
        for (u32 i = 0; i < length; ++i)
            name += static_cast<char16_t>(m_file.u16At(at + 2 + 2 * i));
        return name;
    }

    Resource resourceAt(u32 leaf, const ResourceName& type, const ResourceName& name,
                        const ResourceName& language) const
    {
        if (leaf & kHighestBit)
            throw Damaged("has a resource directory of another shape");
        const u64 at = m_root + leaf;
        const u32 size = m_file.u32At(at + 4);
        const u32 offset = m_headers.offsetOf(m_file.u32At(at), size);
        m_file.range(offset, size);
        return { type, name, language, offset, size };
    }

    const Reader& m_file;
    const Headers& m_headers;
    u64 m_root;
    size_t m_entries = 0;
};

}

Result<ProgramFile> ProgramFile::read(std::vector<u8> file)
{
    ProgramFile program;
    program.m_file = std::move(file);
    try {
        const Reader reader({ program.m_file.data(), program.m_file.size() });
        const Headers headers = readHeaders(reader);
        program.m_resources = ResourceTree(reader, headers).read();
        program.m_signature = headers.signature;
    } catch (const Damaged& damaged) {
        return Problem{ damaged.what() };
    }
    return program;
}

const Resource* ProgramFile::find(ResourceType type, i32 id) const
{
    const ResourceName wantedType = static_cast<u16>(type);
    const ResourceName wantedName = static_cast<u16>(id);
    const auto found = std::find_if(m_resources.begin(), m_resources.end(), [&](const Resource& resource) {
        return resource.type == wantedType && resource.name == wantedName;
    });
    return found == m_resources.end() ? nullptr : &*found;
}

}
