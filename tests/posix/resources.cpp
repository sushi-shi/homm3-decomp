// Reads an installed game's archives with the game's own resource code
// and prints what it finds: each archive's directory, the CRC-32 of
// every expanded member, text and table resources, palettes, pictures,
// a font and a sprite. The output depends only on the data, so two runs
// over the same installation print the same bytes.
//
//     homm3_resources /path/to/Heroes3          (or its Data folder)
//
// Without a folder the test is skipped (exit status 77). Missing
// resources are reported on the standard error stream.
#include <stdio.h>
#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include <zlib.h>

#include "Platform/File.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "font.h"
#include "lodfile.h"
#include "palette.h"
#include "resourcemanager.h"
#include "textresource.h"

namespace {

// A resource the installation must have did not load.
bool g_missing = false;

// The archives of resourcemanager.cpp, in its order.
const char* const g_archiveNames[] = {
    "h3bitmap.lod", "h3sprite.lod", "h3ab_bmp.lod", "h3ab_spr.lod",
    "h3pbitma.lod", "h3psprit.lod", "h3abp_bm.lod", "h3abp_sp.lod"
};

u32 crc(u32 value, const void* data, size_t size)
{
    return crc32(value, static_cast<const Bytef*>(data), static_cast<uInt>(size));
}

// Print ASCII as it is and escape all other UTF-8 bytes as \xNN.
std::string quoted(const char* text, size_t limit)
{
    std::string result = "\"";
    size_t i = 0;
    for (; text[i] && i < limit; ++i) {
        const u8 value = static_cast<u8>(text[i]);
        if (value == '"' || value == '\\') {
            result += '\\';
            result += static_cast<char>(value);
        } else if (value >= 0x20 && value < 0x7f) {
            result += static_cast<char>(value);
        } else {
            char escaped[8];
            snprintf(escaped, sizeof(escaped), "\\x%02x", value);
            result += escaped;
        }
    }
    result += '"';
    if (text[i])
        result += "...";
    return result;
}

std::string pathIn(const std::string& directory, const char* name)
{
    return directory + "/" + name;
}

bool exists(const std::string& path)
{
    char resolved[4096];
    return platform::resolvePath(path.c_str(), resolved, sizeof(resolved));
}

// Lists one archive and expands every member through LODFile::read.
// Returns false when the archive is not there.
bool dumpArchive(const std::string& directory, const char* name)
{
    char path[4096];
    if (!platform::resolvePath(pathIn(directory, name).c_str(), path, sizeof(path))) {
        printf("archive %s: absent\n", name);
        return false;
    }

    std::unique_ptr<LODFile> archive(new LODFile);
    if (archive->open(utf8::View::parse(path), 1) != 0) {
        printf("archive %s: cannot open\n", name);
        return false;
    }
    const std::vector<LODEntry>& entries = archive->subindex;
    i32 packed = 0;
    u32 expandedBytes = 0;
    for (const LODEntry& entry : entries) {
        if (entry.csize)
            ++packed;
        expandedBytes += static_cast<u32>(entry.size);
    }
    printf("archive %s: %d entries, %d compressed, %u bytes expanded, directory crc %08x\n",
           name, archive->numEntries, packed, expandedBytes,
           crc(0, entries.data(), entries.size() * sizeof(LODEntry)));
    if (!entries.empty()) {
        printf("  first %s, last %s\n", entries.front().name.c_str(), entries.back().name.c_str());
    }

    u32 all = crc(0, nullptr, 0);
    std::vector<u8> data;
    for (const LODEntry& entry : entries) {
        if (!archive->pointAt(entry.name)) {
            printf("  %s: not found by name\n", entry.name.c_str());
            continue;
        }
        data.assign(static_cast<size_t>(entry.size), 0);
        if (!data.empty())
            archive->read(data.data(), entry.size);
        all = crc(all, data.data(), data.size());
    }
    printf("  all members expanded, crc %08x\n", all);
    return true;
}

void dumpMember(const std::string& directory, const char* archiveName, const char* memberName)
{
    char path[4096];
    if (!platform::resolvePath(pathIn(directory, archiveName).c_str(), path, sizeof(path)))
        return;
    std::unique_ptr<LODFile> archive(new LODFile);
    if (archive->open(utf8::View::parse(path), 1) != 0)
        return;
    LODEntry* entry = archive->getItemIndex(utf8::View::parse(memberName));
    if (!entry || !archive->pointAt(utf8::View::parse(memberName))) {
        printf("member %s/%s: absent\n", archiveName, memberName);
        return;
    }
    std::vector<u8> data(static_cast<size_t>(entry->size));
    if (!data.empty())
        archive->read(data.data(), entry->size);
    printf("member %s/%s: stored %d, expanded %d, type %d, crc %08x\n",
           archiveName, memberName, entry->csize ? entry->csize : entry->size,
           entry->size, entry->attrib, crc(0, data.data(), data.size()));
}

void dumpText(const char* name)
{
    TTextResource* text = ResourceManager::GetText(utf8::View::parse(name));
    if (!text) {
        printf("text %s: absent\n", name);
        g_missing = true;
        return;
    }
    u32 sum = crc(0, nullptr, 0);
    for (i32 i = 0; i < text->GetNumberOfStrings(); ++i)
        sum = crc(sum, text->GetText(i).c_str(), text->GetText(i).size() + 1);
    printf("text %s: %d strings, crc %08x\n", name, text->GetNumberOfStrings(), sum);
    for (i32 i = 0; i < text->GetNumberOfStrings() && i < 4; ++i)
        printf("  [%d] %s\n", i, quoted((*text)[i].c_str(), 60).c_str());
    text->Dispose();
}

void dumpSpreadsheet(const char* name)
{
    TSpreadsheetResource* table = ResourceManager::GetSpreadsheet(utf8::View::parse(name));
    if (!table) {
        printf("table %s: absent\n", name);
        g_missing = true;
        return;
    }
    u32 sum = crc(0, nullptr, 0);
    i32 cells = 0;
    for (i32 row = 0; row < table->GetNumberOfRows(); ++row) {
        for (i32 column = 0; column < table->GetNumberOfColumns(row); ++column) {
            const auto cell = table->GetSpreadsheet(row, column);
            sum = crc(sum, cell.c_str(), cell.size() + 1);
            ++cells;
        }
    }
    printf("table %s: %d rows, %d cells, crc %08x\n", name, table->GetNumberOfRows(), cells, sum);
    for (i32 row = 0; row < table->GetNumberOfRows() && row < 4; ++row) {
        printf("  row %d, %d cells:", row, table->GetNumberOfColumns(row));
        for (i32 column = 0; column < table->GetNumberOfColumns(row) && column < 4; ++column)
            printf(" %s", quoted(table->GetSpreadsheet(row, column).c_str(), 20).c_str());
        printf("\n");
    }
    table->Dispose();
}

void dumpPalettes(const char* name)
{
    std::unique_ptr<TPalette24> palette24(ResourceManager::GetPalette24(utf8::View::parse(name)));
    TPalette16* palette16 = ResourceManager::GetPalette(utf8::View::parse(name));
    if (!palette24 || !palette16) {
        printf("palette %s: absent\n", name);
        g_missing = true;
        ResourceManager::Dispose(palette16);
        return;
    }
    printf("palette %s: rgb crc %08x, rgb565 crc %08x\n", name,
           crc(0, palette24->Palette, sizeof(palette24->Palette)),
           crc(0, palette16->Palette, sizeof(palette16->Palette)));
    palette16->Dispose();
}

void dumpBitmap816(const char* name)
{
    Bitmap816* bitmap = ResourceManager::GetBitmap816(utf8::View::parse(name));
    if (!bitmap) {
        printf("bitmap8 %s: absent\n", name);
        g_missing = true;
        return;
    }
    u32 pixels = crc(0, nullptr, 0);
    for (i32 y = 0; y < bitmap->GetHeight(); ++y)
        pixels = crc(pixels, bitmap->GetMap(0, y), static_cast<size_t>(bitmap->GetWidth()));
    printf("bitmap8 %s: %dx%d, pixel crc %08x, rgb565 palette crc %08x\n", name,
           bitmap->GetWidth(), bitmap->GetHeight(), pixels,
           crc(0, bitmap->GetPalette().Palette, sizeof(bitmap->GetPalette().Palette)));
    bitmap->Dispose();
}

void dumpBitmap16(const char* name)
{
    Bitmap16Bit* bitmap = ResourceManager::GetBitmap16(utf8::View::parse(name));
    if (!bitmap) {
        printf("bitmap16 %s: absent\n", name);
        g_missing = true;
        return;
    }
    u32 pixels = crc(0, nullptr, 0);
    for (i32 y = 0; y < bitmap->GetHeight(); ++y)
        pixels = crc(pixels, bitmap->GetMap(0, y), static_cast<size_t>(bitmap->GetWidth()) * 2);
    printf("bitmap16 %s: %dx%d, rgb565 pixel crc %08x\n", name,
           bitmap->GetWidth(), bitmap->GetHeight(), pixels);
    bitmap->Dispose();
}

void dumpFont(const char* name)
{
    font* face = ResourceManager::GetFont(utf8::View::parse(name));
    if (!face) {
        printf("font %s: absent\n", name);
        g_missing = true;
        return;
    }
    u32 widths = crc(0, nullptr, 0);
    for (i32 glyph = 0; glyph < font::GLYPH_COUNT; ++glyph) {
        const i32 width = face->GetCharacterWidth(static_cast<u8>(glyph));
        widths = crc(widths, &width, sizeof(width));
    }
    printf("font %s: glyphs %d to %d, height %d, width crc %08x\n", name,
           face->fs.first, face->fs.last, face->fs.height, widths);
    face->Dispose();
}

void dumpSprite(const char* name)
{
    CSprite* sprite = ResourceManager::GetSprite(utf8::View::parse(name));
    if (!sprite) {
        printf("sprite %s: absent\n", name);
        g_missing = true;
        return;
    }
    i32 frames = 0;
    for (i32 sequence = 0; sequence < sprite->GetNumSeqs(); ++sequence)
        frames += sprite->GetNumFrames(sequence);
    printf("sprite %s: %dx%d, %d sequences, %d frames\n", name,
           sprite->GetWidth(), sprite->GetHeight(), sprite->GetNumSeqs(), frames);
    sprite->Dispose();
}

}

i32 main(i32 argc, char** argv)
{
    if (argc < 2 || !argv[1][0]) {
        printf("skipped: name an installed game (HOMM3_DATA) to read its archives\n");
        return 77;
    }

    // The installation folder holds Data; accept that folder itself too.
    std::string directory = argv[1];
    char resolved[4096];
    if (platform::resolvePath(pathIn(directory, "Data").c_str(), resolved, sizeof(resolved)))
        directory = resolved;
    if (!exists(pathIn(directory, "h3bitmap.lod"))) {
        fprintf(stderr, "%s: no h3bitmap.lod here or in its Data folder\n", argv[1]);
        return 1;
    }

    bool present[sizeof(g_archiveNames) / sizeof(g_archiveNames[0])];
    for (size_t i = 0; i < sizeof(g_archiveNames) / sizeof(g_archiveNames[0]); ++i)
        present[i] = dumpArchive(directory, g_archiveNames[i]);

    dumpMember(directory, "h3bitmap.lod", "GENRLTXT.TXT");
    dumpMember(directory, "h3bitmap.lod", "game.pal");
    dumpMember(directory, "h3bitmap.lod", "GamSelBk.pcx");

    // The Complete installation's archive lists: sprites from h3sprite.lod
    // and h3ab_spr.lod, pictures and text from h3bitmap.lod and h3ab_bmp.lod.
    const bool sprites = present[1] && present[3];
    ResourceManager::SetPath(utf8::Text::fromBytes(directory + "/"));
    ResourceManager::SetPixelFormat(0xf800, 0x07e0, 0x001f);
    ResourceManager::t_open_errors error = ResourceManager::openErrorGeneric;
    if (!ResourceManager::Open(sprites, true, &error)) {
        printf("ResourceManager::Open failed, %s\n",
               error == ResourceManager::openErrorRequiredArchive ? "required archive" : "generic");
        return 1;
    }
    printf("resource manager: %s\n", sprites ? "sprites and pictures" : "pictures only, no sprite archives");

    dumpText("GENRLTXT.TXT");
    dumpText("ARRAYTXT.TXT");
    dumpSpreadsheet("CRTRAITS.TXT");
    dumpSpreadsheet("ARTRAITS.TXT");
    dumpPalettes("game.pal");
    dumpBitmap816("ADOPBPNL.PCX");
    dumpBitmap16("GamSelBk.pcx");
    dumpFont("bigfont.fnt");
    if (sprites)
        dumpSprite("radar.def");

    ResourceManager::Close();
    return g_missing ? 1 : 0;
}
