// The readers of the editors' pictures (docs/editors.md) against small
// programs that this test makes itself, so it needs no game data: every kind
// of picture, names and numbers, damaged files and files of another kind.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include "../../src/EditorResources/Sha256.h"
#include "../../src/Platform/Host.h"
#include "EditorResources/EditorPictures.h"
#include "Platform/File.h"

using namespace editorresources;

namespace {

i32 g_failures = 0;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

using File = std::vector<u8>;

void put16(File& file, u32 value)
{
    file.push_back(static_cast<u8>(value));
    file.push_back(static_cast<u8>(value >> 8));
}

void put32(File& file, u32 value)
{
    put16(file, value);
    put16(file, value >> 16);
}

void set32(File& file, size_t at, u32 value)
{
    for (size_t i = 0; i < 4; ++i)
        file[at + i] = static_cast<u8>(value >> 8 * i);
}

void append(File& file, const File& more)
{
    file.insert(file.end(), more.begin(), more.end());
}

// --- A program ---------------------------------------------------------------
//
//     0      "MZ"
//     0x40   "PE", its headers and two sections
//     0x200  .text, 32 bytes that nobody reads, at the address 0x1000
//     0x220  .rsrc, at the address 0x3000

using Languages = std::map<ResourceName, File>;
using Names = std::map<ResourceName, Languages>;
using Types = std::map<ResourceName, Names>;

const size_t kResources = 0x220;
const u32 kResourceAddress = 0x3000;
const size_t kOptionalHeader = 0x40 + 24;

template <class Entries>
size_t putTable(File& section, const Entries& entries)
{
    const size_t table = section.size();
    u32 numbers = 0;
    for (const auto& entry : entries)
        numbers += std::holds_alternative<u16>(entry.first);
    section.insert(section.end(), 12, u8(0));
    put16(section, static_cast<u32>(entries.size()) - numbers);
    put16(section, numbers);
    section.insert(section.end(), 8 * entries.size(), u8(0));
    size_t at = table + 16;
    for (const auto& entry : entries) {
        if (const u16* number = std::get_if<u16>(&entry.first)) {
            set32(section, at, *number);
        } else {
            const std::u16string& name = std::get<std::u16string>(entry.first);
            set32(section, at, 0x80000000 | static_cast<u32>(section.size()));
            put16(section, static_cast<u32>(name.size()));
            for (char16_t letter : name)
                put16(section, letter);
        }
        at += 8;
    }
    return table;
}

File programOf(const Types& types)
{
    File section;
    std::vector<std::pair<size_t, const File*>> leaves;
    const size_t typeTable = putTable(section, types);
    size_t typeAt = typeTable + 20;
    for (const auto& type : types) {
        const size_t nameTable = putTable(section, type.second);
        set32(section, typeAt, 0x80000000 | static_cast<u32>(nameTable));
        typeAt += 8;
        size_t nameAt = nameTable + 20;
        for (const auto& name : type.second) {
            const size_t languageTable = putTable(section, name.second);
            set32(section, nameAt, 0x80000000 | static_cast<u32>(languageTable));
            nameAt += 8;
            size_t languageAt = languageTable + 20;
            for (const auto& language : name.second) {
                set32(section, languageAt, static_cast<u32>(section.size()));
                languageAt += 8;
                leaves.push_back({ section.size(), &language.second });
                section.insert(section.end(), 16, u8(0));
            }
        }
    }
    for (const auto& leaf : leaves) {
        set32(section, leaf.first, kResourceAddress + static_cast<u32>(section.size()));
        set32(section, leaf.first + 4, static_cast<u32>(leaf.second->size()));
        append(section, *leaf.second);
    }

    File file = { 'M', 'Z' };
    file.resize(0x3c);
    put32(file, 0x40);
    append(file, { 'P', 'E', 0, 0 });
    put16(file, 0x14c);
    put16(file, 2); // sections
    file.resize(0x40 + 20);
    put16(file, 224); // size of the optional header
    put16(file, 0x10f);
    put16(file, 0x10b);
    file.resize(kOptionalHeader + 92);
    put32(file, 16);
    file.resize(kOptionalHeader + 224);
    set32(file, kOptionalHeader + 96 + 2 * 8, kResourceAddress);
    set32(file, kOptionalHeader + 96 + 2 * 8 + 4, static_cast<u32>(section.size()));
    const u32 sections[2][3] = { { 0x1000, 0x20, 0x200 },
                                 { kResourceAddress, static_cast<u32>(section.size()), kResources } };
    for (const auto& each : sections) {
        file.insert(file.end(), 8, u8('.'));
        put32(file, each[1]);
        for (u32 value : each)
            put32(file, value);
        file.insert(file.end(), 16, u8(0));
    }
    file.resize(kResources, u8(0xcc));
    append(file, section);
    return file;
}

ResourceName number(i32 value)
{
    return static_cast<u16>(value);
}

Languages english(const File& data)
{
    return { { number(1033), data } };
}

// --- Pictures ----------------------------------------------------------------

struct Rgb {
    u8 red;
    u8 green;
    u8 blue;
};

u32 pixel(const Rgb& color)
{
    return 0xff000000 | static_cast<u32>(color.blue) << 16 | static_cast<u32>(color.green) << 8 | color.red;
}

// The colors of a 16-color toolbar as Windows orders them.
const std::vector<Rgb> kSixteen = {
    { 0, 0, 0 }, { 128, 0, 0 }, { 0, 128, 0 }, { 128, 128, 0 }, { 0, 0, 128 }, { 128, 0, 128 },
    { 0, 128, 128 }, { 128, 128, 128 }, { 192, 192, 192 }, { 255, 0, 0 }, { 0, 255, 0 }, { 255, 255, 0 },
    { 0, 0, 255 }, { 255, 0, 255 }, { 0, 255, 255 }, { 255, 255, 255 }
};
const std::vector<Rgb> kBlackWhite = { { 0, 0, 0 }, { 255, 255, 255 } };

// All colors that the bits can name are there if colorsGiven is 0.
File dib(i32 width, i32 height, i32 bits, const std::vector<Rgb>& colors, u32 colorsGiven, const File& rows)
{
    File file;
    put32(file, 40);
    put32(file, static_cast<u32>(width));
    put32(file, static_cast<u32>(height));
    put16(file, 1);
    put16(file, static_cast<u32>(bits));
    put32(file, 0);
    put32(file, static_cast<u32>(rows.size()));
    put32(file, 0);
    put32(file, 0);
    put32(file, colorsGiven);
    put32(file, 0);
    for (const Rgb& color : colors)
        append(file, { color.blue, color.green, color.red, 0 });
    append(file, rows);
    return file;
}

File groupOf(i32 type, const std::vector<i32>& sizes)
{
    File group;
    put16(group, 0);
    put16(group, static_cast<u32>(type));
    put16(group, static_cast<u32>(sizes.size()));
    for (i32 size : sizes) {
        group.insert(group.end(), 12, u8(0));
        put16(group, static_cast<u32>(size));
    }
    return group;
}

EditorProgram programWith(std::vector<PictureFile> bitmaps)
{
    return { "test.exe", 0, "", {}, std::move(bitmaps), {}, {}, {} };
}

// The pictures of a program that must have them.
EditorPictures readAll(const EditorProgram& wanted, const File& file, const std::string& what)
{
    Result<EditorPictures> result = readPictures(wanted, file);
    if (const Problem* problem = std::get_if<Problem>(&result)) {
        check(false, what + ": " + problem->text);
        return {};
    }
    return std::get<EditorPictures>(std::move(result));
}

std::string problemOf(const EditorProgram& wanted, const File& file)
{
    const Result<EditorPictures> result = readPictures(wanted, file);
    const Problem* problem = std::get_if<Problem>(&result);
    return problem ? problem->text : "no problem";
}

void checkProblem(const EditorProgram& wanted, const File& file, const std::string& expected)
{
    const std::string problem = problemOf(wanted, file);
    check(problem == expected, "expected \"" + expected + "\", got \"" + problem + "\"");
}

void checkBitmaps()
{
    // 3 by 2 pixels: the lower row comes first, and 4 bytes are a full row.
    const Types types = { { number(kBitmapType), {
        { number(1), english(dib(3, 2, 1, kBlackWhite, 0, { 0xa0, 0, 0, 0, 0x60, 0, 0, 0 })) },
        { number(4), english(dib(3, 2, 4, kSixteen, 0, { 0x12, 0x30, 0, 0, 0x45, 0xf0, 0, 0 })) },
        // The file gives three colors of 256, and a pixel names a fourth.
        { number(8), english(dib(3, 2, 8, { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } }, 3,
                                 { 0, 1, 2, 0, 2, 1, 200, 0 })) },
        { number(24), english(dib(3, 2, 24, {}, 0, { 3, 2, 1, 6, 5, 4, 9, 8, 7, 0, 0, 0,
                                                     13, 12, 11, 16, 15, 14, 19, 18, 17, 0, 0, 0 })) },
    } } };
    const EditorProgram wanted = programWith({ { 1, "1.bmp" }, { 4, "4.bmp" }, { 8, "8.bmp" }, { 24, "24.bmp" } });
    const EditorPictures pictures = readAll(wanted, programOf(types), "bitmaps");
    check(pictures.build == Build::Other, "a program that nobody knows is another build");
    const std::map<i32, std::vector<Rgb>> expected = {
        { 1, { { 0, 0, 0 }, { 255, 255, 255 }, { 255, 255, 255 },
               { 255, 255, 255 }, { 0, 0, 0 }, { 255, 255, 255 } } },
        { 4, { kSixteen[4], kSixteen[5], kSixteen[15], kSixteen[1], kSixteen[2], kSixteen[3] } },
        { 8, { { 7, 8, 9 }, { 4, 5, 6 }, { 0, 0, 0 }, { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } } },
        { 24, { { 11, 12, 13 }, { 14, 15, 16 }, { 17, 18, 19 }, { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } } },
    };
    for (const auto& each : expected) {
        std::vector<u32> pixels;
        for (const Rgb& color : each.second)
            pixels.push_back(pixel(color));
        const auto found = pictures.bitmaps.find(each.first);
        check(found != pictures.bitmaps.end() && found->second.width == 3 && found->second.height == 2
                  && found->second.pixels == pixels,
              "a bitmap of " + std::to_string(each.first) + " bits");
    }

    const auto with = [](const File& bitmap) {
        return programOf({ { number(kBitmapType), { { number(1), english(bitmap) } } } });
    };
    const EditorProgram one = programWith({ { 1, "one.bmp" } });
    checkProblem(one, with(dib(3, 2, 16, {}, 0, File(16))), "test.exe has a one.bmp that has 16 bits a pixel.");
    checkProblem(one, with(dib(3, -2, 24, {}, 0, File(24))), "test.exe has a one.bmp that has a size of 3 by -2.");
    checkProblem(one, with(dib(3, 2, 24, {}, 0, File(23))), "test.exe has a one.bmp that is cut short.");
    checkProblem(one, with(dib(3, 2, 8, {}, 257, File(2000))), "test.exe has a one.bmp that has 257 colors.");
    File packed = dib(3, 2, 8, {}, 0, File(2000));
    packed[16] = 1;
    checkProblem(one, with(packed), "test.exe has a one.bmp that is packed.");
    checkProblem(one, with({ 0x89, 'P', 'N', 'G', 13, 10, 26, 10 }),
                 "test.exe has a one.bmp that has a picture header of another kind.");
}

void checkToolbars()
{
    // Two buttons of 16 by 15 pixels in the light gray 8, with the white 15 in
    // the top left corner of the second.
    File rows(16 * 15, 0x88);
    rows[16 * 14 + 8] = 0xf8;
    const Types types = { { number(kBitmapType), { { number(128), english(dib(32, 15, 4, kSixteen, 0, rows)) } } } };
    EditorProgram wanted = { "test.exe", 0, "", { { 128, "bar.bmp", 2 } }, {}, {}, {}, {} };
    const EditorPictures pictures = readAll(wanted, programOf(types), "a toolbar");
    std::vector<u32> expected(32 * 15, 0);
    expected[16] = 0xffffffff;
    const auto toolbar = pictures.toolbars.find(128);
    check(toolbar != pictures.toolbars.end() && toolbar->second.pixels == expected,
          "a toolbar's light gray is transparent");

    wanted.toolbars[0].buttons = 3;
    checkProblem(wanted, programOf(types), "test.exe has a bar.bmp that is not for 3 buttons.");

    // The same picture as a cut-out and as it is.
    wanted = { "test.exe", 0, "", {}, {}, { { 128, "bar.bmp" } }, {}, {} };
    check(readAll(wanted, programOf(types), "a cut-out").bitmaps[128].pixels == expected,
          "a cut-out is without the color of its corner");
    wanted = programWith({ { 128, "bar.bmp" } });
    check(readAll(wanted, programOf(types), "a bitmap").bitmaps[128].pixels[0] == 0xffc0c0c0,
          "another bitmap keeps its light gray");
}

void checkCursors()
{
    // 8 by 2 pixels. The upper rows of picture and mask:
    //
    //     picture   0 1 1 0 0 0 0 0     black and white where the mask is 0
    //     mask      0 0 1 1 1 1 1 1     transparent where it is 1
    File cursor;
    put16(cursor, 5);
    put16(cursor, 1);
    append(cursor, dib(8, 4, 1, kBlackWhite, 0, { 0x80, 0, 0, 0, 0x60, 0, 0, 0, 0x7f, 0, 0, 0, 0x3f, 0, 0, 0 }));
    Types types = { { number(kCursorType), { { number(3), english(cursor) } } },
                    { number(kCursorGroupType), { { number(219), english(groupOf(2, { 3 })) } } } };
    const EditorProgram wanted = { "test.exe", 0, "", {}, {}, {}, { { 219, "hand.cur" } }, {} };
    const EditorPictures pictures = readAll(wanted, programOf(types), "a cursor");
    const auto found = pictures.cursors.find(219);
    const u32 black = 0xff000000;
    const u32 white = 0xffffffff;
    check(found != pictures.cursors.end() && found->second.hotspotX == 5 && found->second.hotspotY == 1
              && found->second.picture.width == 8 && found->second.picture.height == 2
              && found->second.picture.pixels
                     == std::vector<u32>{ black, white, 0, 0, 0, 0, 0, 0, white, 0, 0, 0, 0, 0, 0, 0 },
          "a cursor, its mask and the pixel that points");

    types[number(kCursorGroupType)][number(219)] = english(groupOf(2, { 4 }));
    checkProblem(wanted, programOf(types), "test.exe has a hand.cur that lacks one of its sizes.");
    types[number(kCursorGroupType)][number(219)] = english(groupOf(2, {}));
    checkProblem(wanted, programOf(types), "test.exe has a hand.cur that has no picture.");
}

void checkIcons()
{
    // The size 8 by 1 in 2 and in 16 colors, and 16 by 1 in 256.
    const Types types = {
        { number(kIconType), {
            { number(1), english(dib(16, 2, 8, { { 9, 9, 9 } }, 1, File(20))) },
            { number(2), english(dib(8, 2, 4, kSixteen, 0, { 0x99, 0x99, 0x99, 0x99, 0x0f, 0, 0, 0 })) },
            { number(3), english(dib(8, 2, 1, kBlackWhite, 0, File(8))) },
        } },
        { number(kIconGroupType), { { number(128), english(groupOf(1, { 1, 2, 3 })) } } },
    };
    const EditorProgram wanted = { "test.exe", 0, "", {}, {}, {}, {}, { { 128, "program.ico" } } };
    const EditorPictures pictures = readAll(wanted, programOf(types), "an icon");
    const auto found = pictures.icons.find(128);
    const u32 red = 0xff0000ff;
    check(found != pictures.icons.end() && found->second.size() == 2 && found->second[0].width == 8
              && found->second[0].pixels == std::vector<u32>{ red, red, red, red, 0, 0, 0, 0 }
              && found->second[1].width == 16 && found->second[1].pixels == std::vector<u32>(16, 0xff090909),
          "an icon has each size once, in the most colors");
}

void checkDirectory()
{
    const Types types = {
        { std::u16string(u"PNG"), { { number(7), english({ 1 }) } } },
        { number(kBitmapType), {
            { std::u16string(u"SPLASH"), english({ 2 }) },
            { number(7), { { number(1031), { 3, 3 } }, { number(1033), { 4, 4, 4 } } } },
        } },
    };
    const Result<ProgramFile> read = ProgramFile::read(programOf(types));
    const ProgramFile* program = std::get_if<ProgramFile>(&read);
    check(program && program->resources().size() == 4, "a directory with names and numbers");
    if (!program)
        return;
    const Resource* seven = program->find(kBitmapType, 7);
    check(seven && program->data(*seven).size == 2 && program->data(*seven).first[0] == 3
              && seven->language == number(1031),
          "the first language of a number");
    check(!program->find(kBitmapType, 8) && !program->find(kIconType, 7), "a number that is not there");
    size_t named = 0;
    for (const Resource& resource : program->resources()) {
        if (resource.name == ResourceName(std::u16string(u"SPLASH")) || resource.type == ResourceName(std::u16string(u"PNG")))
            ++named;
    }
    check(named == 2, "the names of a resource and of a type");
    checkProblem(programWith({ { 7, "7.bmp" }, { 8, "8.bmp" }, { 9, "9.bmp" } }),
                 programOf({ { number(kBitmapType),
                               { { number(7), english(dib(1, 1, 24, {}, 0, File(4))) } } } }),
                 "test.exe is of another edition, without 8.bmp, 9.bmp.");
}

void checkOtherFiles()
{
    const EditorProgram wanted = programWith({ { 1, "1.bmp" } });
    const Types types = { { number(kBitmapType), { { number(1), english(dib(3, 2, 24, {}, 0, File(24))) } } } };
    const File good = programOf(types);
    readAll(wanted, good, "a whole program");

    const std::string text(100, 'M');
    checkProblem(wanted, {}, "test.exe is not a Windows program.");
    checkProblem(wanted, File(text.begin(), text.end()), "test.exe is not a Windows program.");
    File other = good;
    other[0x40] = 'N'; // a program of Windows 3.1
    checkProblem(wanted, other, "test.exe is not a Windows program.");
    other = good;
    other[kOptionalHeader + 1] = 2;
    checkProblem(wanted, other, "test.exe is not a 32-bit Windows program.");
    other = good;
    set32(other, kOptionalHeader + 96 + 2 * 8, 0);
    checkProblem(wanted, other, "test.exe has no resources.");
    other = good;
    set32(other, kOptionalHeader + 96 + 2 * 8, 0x9000);
    checkProblem(wanted, other, "test.exe has a resource outside of its sections.");
    other = good;
    other[kResources + 16 + 7] = 0; // the first type names a leaf
    checkProblem(wanted, other, "test.exe has a resource directory of another shape.");

    // A program with a picture of every kind, without its end.
    File cursor(4);
    append(cursor, dib(8, 2, 1, kBlackWhite, 0, File(8)));
    const EditorProgram every = { "test.exe", 0, "", { { 1, "1.bmp", 1 } }, { { 2, "2.bmp" } }, { { 3, "3.bmp" } },
                                  { { 1, "1.cur" } }, { { 1, "1.ico" } } };
    const File whole = programOf({
        { number(kBitmapType), {
            { number(1), english(dib(16, 15, 4, kSixteen, 0, File(8 * 15))) },
            { number(2), english(dib(3, 2, 24, {}, 0, File(24))) },
            { number(3), english(dib(3, 2, 8, kBlackWhite, 2, File(8))) },
        } },
        { number(kCursorType), { { number(1), english(cursor) } } },
        { number(kCursorGroupType), { { number(1), english(groupOf(2, { 1 })) } } },
        { number(kIconType), { { number(1), english(dib(8, 2, 4, kSixteen, 0, File(8))) } } },
        { number(kIconGroupType), { { number(1), english(groupOf(1, { 1 })) } } },
    });
    readAll(every, whole, "a program with every kind of picture");
    checkProblem(every, File(whole.begin(), whole.end() - 1), "test.exe is cut short.");
    for (size_t size = 0; size < whole.size(); ++size)
        check(problemOf(every, File(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size))) != "no problem",
              "a file of only " + std::to_string(size) + " bytes");

    // Whatever a byte becomes, there is an answer.
    u32 state = 1;
    const auto next = [&state](size_t below) {
        state = state * 1103515245 + 12345;
        return (state >> 8) % below;
    };
    size_t problems = 0;
    for (i32 round = 0; round < 20000; ++round) {
        File damaged = whole;
        const size_t changes = 1 + next(4);
        for (size_t i = 0; i < changes; ++i)
            damaged[next(damaged.size())] = static_cast<u8>(next(256));
        problems += problemOf(every, damaged) != "no problem";
    }
    check(problems > 1000, "changed bytes are noticed");
}

void checkBuilds()
{
    check(sha256({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 of nothing");
    check(sha256({ 'a', 'b', 'c' }) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256 of abc");
    const std::string twoBlocks = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    check(sha256(File(twoBlocks.begin(), twoBlocks.end()))
              == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "SHA-256 of 56 bytes");

    const Types types = { { number(kBitmapType), { { number(1), english(dib(3, 2, 24, {}, 0, File(24))) } } } };
    const File good = programOf(types);
    const std::string hash = sha256(good);
    EditorProgram wanted = programWith({ { 1, "1.bmp" } });
    wanted.size = good.size();
    wanted.sha256 = hash.c_str();
    check(readAll(wanted, good, "the known build").build == Build::Gog, "the known build");

    File other = good;
    set32(other, kOptionalHeader + 64, 0x1234); // the checksum
    const size_t signatureEntry = kOptionalHeader + 96 + 4 * 8;
    set32(other, signatureEntry, static_cast<u32>(good.size()));
    set32(other, signatureEntry + 4, 100);
    append(other, File(100, u8(0x55)));
    check(readAll(wanted, other, "a signed build").build == Build::Signed, "the known build with a signature");
    ++other[0x210];
    check(readAll(wanted, other, "a changed build").build == Build::Other, "a changed build with a signature");
    set32(other, signatureEntry, 8);
    checkProblem(wanted, other, "test.exe has a signature in a wrong place.");
}

// The program is looked for where the game's files are.
void checkInstalled()
{
    char folder[] = "/tmp/homm3-editor-XXXXXX";
    check(mkdtemp(folder) != nullptr, "a folder of the game");
    setenv("HOMM3_DATA", folder, 1);
    setenv("HOMM3_USER_DATA", (std::string(folder) + "/player").c_str(), 1);
    setenv("HOMM3_INPUT_RECORD", "off", 1);
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    check(platform::host::startup(), "the host starts");

    const auto problem = [](const EditorProgram& program) {
        const Result<EditorPictures> result = installedPictures(program);
        const Problem* found = std::get_if<Problem>(&result);
        return found ? found->text : "no problem";
    };
    check(problem(mapEditorProgram()) == "h3maped.exe is not in the folder of the installed game.",
          "no map editor");
    check(problem(campaignEditorProgram()) == "h3ccmped.exe is not in the folder of the installed game.",
          "no campaign editor");
    if (FILE* file = fopen((std::string(folder) + "/H3CCmped.EXE").c_str(), "wb")) {
        fputs("a text", file);
        fclose(file);
    }
    check(problem(campaignEditorProgram()) == "h3ccmped.exe is not a Windows program.",
          "a program in other letter case");
    platform::host::shutdown();
    std::filesystem::remove_all(folder);
}

}

i32 main()
{
    checkBitmaps();
    checkToolbars();
    checkCursors();
    checkIcons();
    checkDirectory();
    checkOtherFiles();
    checkBuilds();
    checkInstalled();
    if (g_failures) {
        fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    printf("editor resource checks passed\n");
    return 0;
}
