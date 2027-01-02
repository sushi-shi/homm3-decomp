// Icons and cursors are in two resources. The one with their number lists the
// sizes, and each size is a resource of its own:
//
//     +0  u16 0, u16 1 (an icon) or 2 (a cursor), u16 sizes
//     +6  14 bytes for each size, the last u16 of them the number of its
//         resource
#include "EditorResources/EditorPictures.h"

#include "Dib.h"
#include "Platform/File.h"
#include "Reader.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace editorresources {
namespace {

// MFC gives a toolbar's bitmap the colors of the player's Windows
// (AfxLoadSysColorBitmap): the light gray in it becomes the color of a
// button's face. A transparent pixel does the same on any background. The
// black, dark gray and white that MFC changes too keep their usual colors.
const u32 kButtonFace = kOpaque | 0xc0c0c0;

// The pictures of one program. What it has not is told all at once.
class Collector {
public:
    explicit Collector(const ProgramFile& program) : m_program(program) {}

    const utf8::Text& missing() const { return m_missing; }

    template <class File, class Read, class Pictures>
    void collect(ResourceType type, const std::vector<File>& files, const Read& read, Pictures& pictures)
    {
        for (const File& file : files) {
            const Resource* resource = m_program.find(type, file.id);
            if (!resource) {
                if (!m_missing.empty())
                    m_missing += ", ";
                m_missing += file.file;
                continue;
            }
            try {
                pictures.emplace(file.id, read(m_program.data(*resource), file));
            } catch (const Damaged& damaged) {
                throw Damaged(("has a " + file.file + " that " + utf8::View::parse(damaged.what())).bytes());
            }
        }
    }

    // The sizes that a group lists.
    std::vector<Bytes> sizesOf(Bytes group, ResourceType type) const
    {
        const Reader reader(group);
        std::vector<Bytes> sizes;
        const u32 count = reader.u16At(4);
        for (u32 i = 0; i < count; ++i) {
            const Resource* size = m_program.find(type, reader.u16At(6 + 14 * i + 12));
            if (!size)
                throw Damaged("lacks one of its sizes");
            sizes.push_back(m_program.data(*size));
        }
        if (sizes.empty())
            throw Damaged("has no picture");
        return sizes;
    }

private:
    const ProgramFile& m_program;
    utf8::Text m_missing;
};

Picture readToolbar(Bytes bytes, const ToolbarFile& file)
{
    Picture picture = readBitmap(bytes);
    // Another edition of the editor can have other commands under the number.
    if (picture.width != file.buttons * kButtonWidth || picture.height != kButtonHeight)
        throw Damaged("is not for " + std::to_string(file.buttons) + " buttons");
    makeTransparent(picture, kButtonFace);
    return picture;
}

Picture readCutOut(Bytes bytes)
{
    Picture picture = readBitmap(bytes);
    makeTransparent(picture, picture.pixels.front());
    return picture;
}

Icon iconOf(const std::vector<Bytes>& files)
{
    std::map<std::pair<i32, i32>, IconSize> sizes;
    for (const Bytes& file : files) {
        IconSize size = readIcon(file);
        IconSize& kept = sizes[{ size.picture.width, size.picture.height }];
        if (size.bitsPerPixel > kept.bitsPerPixel)
            kept = std::move(size);
    }
    Icon icon;
    for (auto& size : sizes)
        icon.push_back(std::move(size.second.picture));
    return icon;
}

}

Result<EditorPictures> readPictures(const EditorProgram& wanted, std::vector<u8> file)
{
    const utf8::Text name = wanted.file;
    const Result<ProgramFile> read = ProgramFile::read(std::move(file));
    if (const Problem* problem = std::get_if<Problem>(&read))
        return Problem{ name + " " + problem->text + "." };
    const ProgramFile& program = std::get<ProgramFile>(read);

    EditorPictures pictures;
    Collector collector(program);
    try {
        collector.collect(kBitmapType, wanted.toolbars, readToolbar, pictures.toolbars);
        collector.collect(kBitmapType, wanted.bitmaps,
                          [](Bytes bytes, const PictureFile&) { return readBitmap(bytes); }, pictures.bitmaps);
        collector.collect(kBitmapType, wanted.cutOuts,
                          [](Bytes bytes, const PictureFile&) { return readCutOut(bytes); }, pictures.bitmaps);
        // A cursor has one size.
        collector.collect(kCursorGroupType, wanted.cursors, [&](Bytes group, const PictureFile&) {
            return readCursor(collector.sizesOf(group, kCursorType).front());
        }, pictures.cursors);
        collector.collect(kIconGroupType, wanted.icons, [&](Bytes group, const PictureFile&) {
            return iconOf(collector.sizesOf(group, kIconType));
        }, pictures.icons);
    } catch (const Damaged& damaged) {
        return Problem{ name + " " + utf8::View::parse(damaged.what()) + "." };
    }
    if (!collector.missing().empty())
        return Problem{ name + " is of another edition, without " + collector.missing() + "." };
    return pictures;
}

Result<EditorPictures> installedPictures(const EditorProgram& program)
{
    const utf8::Text name = program.file;
    std::FILE* stream = platform::openFile(program.file.c_str(), "rb");
    if (!stream)
        return Problem{ name + " is not in the folder of the installed game." };
    std::vector<u8> file;
    u8 block[4096];
    while (const size_t count = std::fread(block, 1, sizeof(block), stream))
        file.insert(file.end(), block, block + count);
    const bool whole = !std::ferror(stream);
    std::fclose(stream);
    if (!whole)
        return Problem{ name + " cannot be read." };
    return readPictures(program, std::move(file));
}

}
