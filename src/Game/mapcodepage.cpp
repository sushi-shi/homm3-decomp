// Reads what the file of a map or a campaign says about its texts
// (mapcodepage.h). It needs no language, so the editors have it too.
#include "platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "Platform/File.h"
#include "Platform/OpenFile.h"
#include "Platform/Report.h"
#include "Platform/Settings.h"

#include "mapcodepage.h"

#include "codepage.h"
#include "resourcemanager.h"

namespace language {
namespace maptext {

TMark markOf(const char* text, u32 length)
{
    TMark mark = static_cast<TMark>(0xcbf29ce4U) << 32 | 0x84222325U;
    const TMark prime = static_cast<TMark>(0x100U) << 32 | 0x1b3U;
    for (u32 i = 0; i < length; ++i)
        mark = (mark ^ static_cast<u8>(text[i])) * prime;
    return mark;
}

std::string lowerCase(const std::string& text)
{
    std::string result = text;
    for (u32 i = 0; i < result.size(); ++i)
        if (result[i] >= 'A' && result[i] <= 'Z')
            result[i] += 'a' - 'A';
    return result;
}

bool startsWith(const std::string& text, const char* beginning)
{
    return strncmp(text.c_str(), beginning, strlen(beginning)) == 0;
}

// --- a map's file ----------------------------------------------------------

u32 numberAt(const std::string& data, u32 at)
{
    u32 number = 0;
    for (i32 i = 3; i >= 0; --i)
        number = number << 8 | static_cast<u8>(data[at + i]);
    return number;
}

bool readWhole(const std::string& path, std::string& data)
{
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (!file)
        return false;
    char buffer[4096];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
        data.append(buffer, count);
    fclose(file);
    return true;
}

// The next gzip stream of a file, or all the rest of one that is not
// compressed. at moves past it.
bool nextStream(const std::string& data, u32& at, std::string& plain)
{
    plain.erase();
    if (at + 18 > data.size() || data[at] != '\x1f' || data[at + 1] != '\x8b') {
        plain = data.substr(at);
        at = data.size();
        return true;
    }
    i32 flags = static_cast<u8>(data[at + 3]);
    u32 start = at + 10;
    if (flags & 4)              // an extra field with its length in two bytes
        start += 2 + static_cast<u8>(data[start])
            + 256 * static_cast<u8>(data[start + 1]);
    for (i32 text = 8; text <= 16; text += 8)   // a name, a comment
        if (flags & text)
            while (start < data.size() && data[start++])
                ;
    if (flags & 2)              // a checksum of the header
        start += 2;
    if (start >= data.size())
        return false;

    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        return false;
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data() + start));
    stream.avail_in = data.size() - start;
    char buffer[8192];
    i32 result;
    do {
        stream.next_out = reinterpret_cast<Bytef*>(buffer);
        stream.avail_out = sizeof(buffer);
        result = inflate(&stream, Z_SYNC_FLUSH);
        plain.append(buffer, sizeof(buffer) - stream.avail_out);
    } while (result == Z_OK && (stream.avail_in || !stream.avail_out));
    at = data.size() - stream.avail_in + 8;     // a checksum and a length follow
    inflateEnd(&stream);
    if (at > data.size())
        at = data.size();
    return result == Z_STREAM_END;
}

bool isTextByte(u8 c)
{
    return c >= ' ' || c == '\n' || c == '\r' || c == '\t';
}

std::string stampOf(const std::string& path)
{
    std::string stamp;
    platform::FileHandle file = platform::openForReading(path.c_str());
    if (file != platform::noFile) {
        platform::FileTime time;
        platform::getFileTime(file, &time);
        stamp.assign(reinterpret_cast<const char*>(&time), sizeof(time));
        platform::closeFile(file);
    }
    return stamp;
}

// The section ends the last stream of a file: a map's only one, or one of its
// own behind a campaign's maps.
//
//     | map or nothing | .lang text | length  crc32  version  H3MTEXTS |
void TMapFile::readSection(const std::string& name, std::string& plain)
{
    const u32 footer = 20;
    if (plain.size() < footer || plain.compare(plain.size() - 8, 8, "H3MTEXTS") != 0)
        return;
    u32 at = plain.size() - footer;
    u32 length = numberAt(plain, at);
    const char* problem = NULL;
    if (numberAt(plain, at + 8) != 1)
        problem = ": its texts have a format that this version of the game does not read";
    else if (length > at || crc32(0, reinterpret_cast<const Bytef*>(plain.data() + at - length),
                                  length) != numberAt(plain, at + 4))
        problem = ": its texts are damaged and are not used";
    if (problem) {
        platform::reportProblem(name.c_str(), (name + problem).c_str());
        return;
    }
    section = plain.substr(at - length, length);
    plain.resize(at - length);
}

// Every string of the map, wherever it is: four bytes of length and that many
// bytes of text. Some other numbers look the same and do no harm.
void TMapFile::collect(const std::string& plain, std::vector<std::string>& foreign)
{
    for (u32 i = 0; i + 4 < plain.size(); ++i) {
        // The high bytes first: nearly all places end here.
        if (plain[i + 3] || plain[i + 2])
            continue;
        u32 length = numberAt(plain, i);
        if (!length || length > plain.size() - i - 4)
            continue;
        const char* text = plain.data() + i + 4;
        u32 end = 0;
        bool high = false;
        for (; end < length && isTextByte(static_cast<u8>(text[end])); ++end)
            high = high || static_cast<u8>(text[end]) >= 0x80;
        // The game keeps a string up to a NUL.
        if (!end || (end < length && text[end]))
            continue;
        originals.insert(markOf(text, end));
        // Bits that stand for creatures or cells are no letters.
        std::string whole(text, end);
        if (high && end == length && length > 3 && whole.find("\xff\xff") == std::string::npos)
            foreign.push_back(whole);
    }
}

extern const char* const kChoicesKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0\\MapCodePages";

void TMapFile::read(const std::string& from, const std::string& name)
{
    path = from;
    const std::string::size_type dot = name.rfind('.');
    besidePath = path.substr(0, path.size() - (dot == std::string::npos ? 0 : name.size() - dot)) + ".lang";
    stamp = stampOf(path) + stampOf(besidePath);
    std::string data;
    there = readWhole(path, data);
    if (!there) {
        // The game's own campaigns lie in its archives.
        LODFile* resource = ResourceManager::PointToBitmapResource(name.c_str());
        if (resource) {
            data.resize(ResourceManager::GetBitmapResourceSize(name.c_str()));
            if (!data.empty())
                ResourceManager::ReadFromResource(resource, &data[0], data.size());
            there = true;
        }
    }
    std::vector<std::string> foreign;
    u32 at = 0;
    while (at < data.size()) {
        std::string plain;
        bool good = nextStream(data, at, plain);
        if (at >= data.size())
            readSection(name, plain);
        collect(plain, foreign);
        if (!good)
            break;
    }
    readWhole(besidePath, beside);
    plainLetters = foreign.empty();
    detected = codepage::detect(foreign, why);

    platform::Settings key;
    if (platform::openSettingsToRead(kChoicesKey, &key)) {
        u32 size = sizeof(chosen);
        if (!platform::readSetting(key, lowerCase(name).c_str(), &chosen, &size)
                || !codepage::isKnown(chosen))
            chosen = 0;
        platform::closeSettings(key);
    }
}

bool readMapLine(const std::string& line, std::string& language, i32& codePage)
{
    const std::string::size_type tab = line.find('\t', 4);
    if (tab == std::string::npos)
        return false;
    language = line.substr(4, tab - 4);
    codePage = atoi(line.c_str() + tab);
    return codepage::isKnown(codePage);
}

i32 TMapFile::codePage(i32 named, i32 otherwise, EMapCodePage& source) const
{
    if (named) {
        source = MAP_CODE_PAGE_NAMED;
        return named;
    }
    if (plainLetters) {
        source = MAP_CODE_PAGE_NONE;
        return 0;
    }
    if (chosen) {
        source = MAP_CODE_PAGE_CHOSEN;
        return chosen;
    }
    source = detected ? MAP_CODE_PAGE_DETECTED : MAP_CODE_PAGE_UNKNOWN;
    return detected ? detected : otherwise;
}

// The page that a .lang text names, or 0.
static i32 pageNamedIn(const std::string& catalog)
{
    const std::string::size_type at = catalog.find("\nmap\t") + 1;
    std::string language;
    i32 codePage;
    return at && readMapLine(catalog.substr(at, catalog.find('\n', at) - at), language, codePage) ? codePage : 0;
}

}

i32 CodePageOfFile(const std::string& path, const std::string& name)
{
    maptext::TMapFile file;
    file.read(path, name);
    const i32 named = maptext::pageNamedIn(file.section);
    EMapCodePage source;
    return file.codePage(named ? named : maptext::pageNamedIn(file.beside), 0, source);
}

}
