// The pictures and the texts of the editors (docs/editors.md) in an installed
// game: everything that the original's resource scripts and sources name is
// there and can be read.
//
//     homm3_editor_resources_installed /path/to/Heroes3 [folder for PNG files]
//
// Without a folder of the game the test is skipped (exit status 77).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include <zlib.h>

#include "../../src/Platform/Host.h"
#include "EditorResources/EditorPictures.h"
#include "EditorResources/EditorTexts.h"
#include "Platform/File.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"

using namespace editorresources;

namespace {

i32 g_failures = 0;
std::string g_pictureFolder;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        printf("FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

// --- PNG ---------------------------------------------------------------------

void putBig(std::string& out, u32 value)
{
    for (i32 shift = 24; shift >= 0; shift -= 8)
        out += static_cast<char>(value >> shift);
}

void putChunk(std::string& out, const std::string& typeAndData)
{
    putBig(out, static_cast<u32>(typeAndData.size() - 4));
    out += typeAndData;
    putBig(out, static_cast<u32>(crc32(0, reinterpret_cast<const Bytef*>(typeAndData.data()),
                                      static_cast<uInt>(typeAndData.size()))));
}

void save(const Picture& picture, const std::string& name)
{
    if (g_pictureFolder.empty())
        return;
    std::string rows;
    for (i32 y = 0; y < picture.height; ++y) {
        rows += '\0'; // no filter
        for (i32 x = 0; x < picture.width; ++x) {
            const u32 pixel = picture.pixels[static_cast<size_t>(y) * picture.width + x];
            for (i32 shift = 0; shift < 32; shift += 8)
                rows += static_cast<char>(pixel >> shift);
        }
    }
    std::string packed(rows.size() + rows.size() / 100 + 100, '\0');
    uLongf size = static_cast<uLongf>(packed.size());
    compress(reinterpret_cast<Bytef*>(&packed[0]), &size, reinterpret_cast<const Bytef*>(rows.data()),
             static_cast<uLong>(rows.size()));
    std::string header = "IHDR";
    putBig(header, static_cast<u32>(picture.width));
    putBig(header, static_cast<u32>(picture.height));
    header += std::string("\x08\x06\0\0\0", 5); // 8 bits each of red, green, blue and opacity
    std::string file = "\x89PNG\r\n\x1a\n";
    putChunk(file, header);
    putChunk(file, "IDAT" + packed.substr(0, size));
    putChunk(file, "IEND");
    FILE* out = fopen((g_pictureFolder + "/" + name + ".png").c_str(), "wb");
    check(out && fwrite(file.data(), 1, file.size(), out) == file.size(), "writing " + name);
    if (out)
        fclose(out);
}

// --- Pictures ----------------------------------------------------------------

std::vector<u8> fileOf(const char* name)
{
    std::vector<u8> bytes;
    if (FILE* file = platform::openFile(name, "rb")) {
        u8 block[4096];
        while (const size_t count = fread(block, 1, sizeof(block), file))
            bytes.insert(bytes.end(), block, block + count);
        fclose(file);
    }
    return bytes;
}

// The colors, without the transparent pixels.
std::map<u32, i32> colorsOf(const Picture& picture)
{
    std::map<u32, i32> colors;
    for (u32 pixel : picture.pixels) {
        check(pixel == 0 || pixel >> 24 == 0xff, "a pixel is neither opaque nor transparent");
        if (pixel)
            ++colors[pixel];
    }
    return colors;
}

// How many commands the program itself gives a toolbar. After the version and
// the size of a picture come the commands, 0 for a gap.
i32 buttonsOf(const ProgramFile& program, i32 id)
{
    const Resource* resource = program.find(kToolbarType, id);
    if (!resource)
        return 0;
    const Bytes data = program.data(*resource);
    const auto number = [&data](size_t at) { return data.first[at] | data.first[at + 1] << 8; };
    check(number(2) == kButtonWidth && number(4) == kButtonHeight, "a toolbar with other sizes");
    i32 buttons = 0;
    for (i32 i = 0; i < number(6); ++i)
        buttons += number(8 + 2 * static_cast<size_t>(i)) != 0;
    return buttons;
}

void checkPictures(const EditorProgram& wanted)
{
    const std::string name = wanted.file;
    const Result<EditorPictures> result = installedPictures(wanted);
    if (const Problem* problem = std::get_if<Problem>(&result)) {
        check(false, problem->text);
        return;
    }
    const EditorPictures& pictures = std::get<EditorPictures>(result);
    const char* const builds[] = { "GOG's Complete 4.0", "GOG's Complete 4.0 with a signature", "another build" };
    printf("%s: %s\n", name.c_str(), builds[static_cast<i32>(pictures.build)]);

    const Result<ProgramFile> read = ProgramFile::read(fileOf(wanted.file));
    const ProgramFile& program = std::get<ProgramFile>(read);

    const std::string prefix = std::filesystem::path(name).stem().string() + "-";
    for (const ToolbarFile& file : wanted.toolbars) {
        const Picture& toolbar = pictures.toolbars.at(file.id);
        const std::map<u32, i32> colors = colorsOf(toolbar);
        check(buttonsOf(program, file.id) == file.buttons, name + ": the buttons of " + file.file);
        check(colors.size() > 1 && !colors.count(0xffc0c0c0), name + ": the colors of " + file.file);
        printf("  toolbar %d %s: %d buttons, %d colors\n", file.id, file.file, file.buttons,
               static_cast<i32>(colors.size()));
        save(toolbar, prefix + "toolbar-" + std::to_string(file.id));
    }
    for (const auto* files : { &wanted.bitmaps, &wanted.cutOuts }) {
        for (const PictureFile& file : *files) {
            const Picture& bitmap = pictures.bitmaps.at(file.id);
            check((bitmap.pixels.front() == 0) == (files == &wanted.cutOuts), name + ": the corner of " + file.file);
            printf("  bitmap %d %s: %d by %d, %d colors\n", file.id, file.file, bitmap.width, bitmap.height,
                   static_cast<i32>(colorsOf(bitmap).size()));
            save(bitmap, prefix + "bitmap-" + std::to_string(file.id));
        }
    }
    for (const PictureFile& file : wanted.cursors) {
        const Cursor& cursor = pictures.cursors.at(file.id);
        const Picture& picture = cursor.picture;
        const std::map<u32, i32> colors = colorsOf(picture);
        check(picture.width == 32 && picture.height == 32 && cursor.hotspotX < 32 && cursor.hotspotY < 32,
              name + ": the size of " + file.file);
        check(colors.size() == 2 && colors.count(0xff000000) && colors.count(0xffffffff)
                  && picture.pixels.front() == 0,
              name + ": black and white on nothing in " + file.file);
        printf("  cursor %d %s: points with %d, %d\n", file.id, file.file, cursor.hotspotX, cursor.hotspotY);
        save(picture, prefix + "cursor-" + std::to_string(file.id));
    }
    for (const PictureFile& file : wanted.icons) {
        std::string sizes;
        for (const Picture& picture : pictures.icons.at(file.id)) {
            sizes += " " + std::to_string(picture.width);
            check(picture.width == picture.height && colorsOf(picture).size() > 10,
                  name + ": the picture of " + file.file);
            save(picture, prefix + "icon-" + std::to_string(file.id) + "-" + std::to_string(picture.width));
        }
        check(sizes == " 16 32 48 64", name + ": the sizes of " + file.file + ":" + sizes);
        printf("  icon %d %s:%s\n", file.id, file.file, sizes.c_str());
    }

    // What the program has besides: MFC's own.
    std::map<i32, std::set<i32>> named;
    for (const ToolbarFile& file : wanted.toolbars) {
        named[kBitmapType].insert(file.id);
        named[kToolbarType].insert(file.id);
    }
    for (const auto* files : { &wanted.bitmaps, &wanted.cutOuts }) {
        for (const PictureFile& file : *files)
            named[kBitmapType].insert(file.id);
    }
    for (const PictureFile& file : wanted.cursors)
        named[kCursorGroupType].insert(file.id);
    for (const PictureFile& file : wanted.icons)
        named[kIconGroupType].insert(file.id);
    for (const Resource& resource : program.resources()) {
        const u16* type = std::get_if<u16>(&resource.type);
        const u16* id = std::get_if<u16>(&resource.name);
        const bool picture = type
            && (*type == kBitmapType || *type == kCursorGroupType || *type == kIconGroupType || *type == kToolbarType);
        if (picture && id && !named[*type].count(*id)) {
            printf("  not of the editor: type %d, number %d\n", *type, *id);
            check(*id >= 0x6000, name + ": a picture of the editor that nothing reads");
        }
    }
}

// --- Texts -------------------------------------------------------------------

void checkTexts(const char* file, const std::vector<TextBlock>& blocks, std::string (*textOf)(i32))
{
    const TResourcePtr<TTextResource> text(ResourceManager::GetText(file));
    check(text.get(), std::string(file) + " is not in the archives");
    if (!text.get())
        return;
    const i32 lines = text->GetNumberOfStrings();
    printf("%s: %d lines, %d blocks\n", file, lines, static_cast<i32>(blocks.size()));
    i32 end = 1;
    for (const TextBlock& block : blocks) {
        end = block.first + block.count;
        if (end > lines) {
            check(false, std::string(file) + " ends before " + block.heading);
            return;
        }
        std::string heading = textOf(block.first - 1);
        heading.erase(heading.find_last_not_of('\t') + 1);
        check(heading == block.heading, std::string(file) + ": \"" + heading + "\" is above " + block.heading);
        for (i32 line = block.first; line < end; ++line)
            check(!textOf(line).empty(), std::string(file) + ": line " + std::to_string(line) + " is empty");
        printf("  %4d %4d  %s\n", block.first, end - 1, block.heading);
    }
    check(end == lines, std::string(file) + " has lines after the last block");
    for (i32 line : { -1, lines }) {
        bool refused = false;
        try {
            textOf(line);
        } catch (const std::out_of_range&) {
            refused = true;
        }
        check(refused, std::string(file) + ": the line " + std::to_string(line));
    }
}

}

i32 main(i32 argc, char** argv)
{
    if (argc < 2 || !argv[1][0]) {
        printf("skipped: name an installed game (HOMM3_DATA) to read the editors' pictures and texts\n");
        return 77;
    }
    if (argc > 2) {
        g_pictureFolder = argv[2];
        std::filesystem::create_directories(g_pictureFolder);
    }
    char player[] = "/tmp/homm3-editor-XXXXXX";
    check(mkdtemp(player) != nullptr, "a player's folder");
    setenv("HOMM3_DATA", argv[1], 1);
    setenv("HOMM3_USER_DATA", player, 1);
    setenv("HOMM3_INPUT_RECORD", "off", 1);
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (!platform::host::startup())
        return 1;

    checkPictures(mapEditorProgram());
    checkPictures(campaignEditorProgram());

    ResourceManager::SetPath(".\\DATA\\");
    ResourceManager::t_open_errors error = ResourceManager::openErrorGeneric;
    if (ResourceManager::Open(false, true, &error)) {
        checkTexts("editor.txt", mapEditorTextBlocks(), mapEditorText);
        checkTexts("CmpEditr.txt", campaignEditorTextBlocks(), campaignEditorText);
        ResourceManager::Close();
    } else
        check(false, "the archives of the game");
    platform::host::shutdown();
    std::filesystem::remove_all(player);
    printf("%d failures\n", g_failures);
    return g_failures ? 1 : 0;
}
