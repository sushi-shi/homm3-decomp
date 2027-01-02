// The map and campaign containers and their UTF-8 translation catalogs.
#include <algorithm>
#include <utility>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "Platform/File.h"
#include "Platform/OpenFile.h"
#include "Platform/Report.h"
#include "MapText/MapFile.h"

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

// --- a map's file ----------------------------------------------------------

u32 numberAt(const std::string& data, u32 at)
{
    u32 number = 0;
    for (i32 i = 3; i >= 0; --i)
        number = number << 8 | static_cast<u8>(data[at + i]);
    return number;
}

bool readWhole(utf8::View path, std::string& data)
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

bool readCatalog(utf8::View path, utf8::Text& data)
{
    std::string bytes;
    if (!readWhole(path, bytes))
        return false;
    data = utf8::Text::fromBytes(std::move(bytes));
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

std::string stampOf(utf8::View path)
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
void TMapFile::readSection(utf8::View name, std::string& plain)
{
    const u32 footer = 20;
    if (plain.size() < footer || plain.compare(plain.size() - 8, 8, "H3MTEXTS") != 0)
        return;
    u32 at = plain.size() - footer;
    u32 length = numberAt(plain, at);
    utf8::View problem;
    if (numberAt(plain, at + 8) != 1)
        problem = ": its texts have a format that this version of the game does not read";
    else if (length > at || crc32(0, reinterpret_cast<const Bytef*>(plain.data() + at - length),
                                  length) != numberAt(plain, at + 4))
        problem = ": its texts are damaged and are not used";
    if (problem) {
        platform::reportProblem(name.c_str(), (name + problem).c_str());
        return;
    }
    section = utf8::Text::fromBytes(plain.substr(at - length, length));
    plain.resize(at - length);
}

// Every string of the map, wherever it is: four bytes of length and that many
// bytes of text. Some other numbers look the same and do no harm.
void TMapFile::collect(const std::string& plain)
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
        const auto mark = markOf(text, end);
        originals.emplace(mark, mark);
        if (!high)
            continue;
        // A padded string still has a visible prefix. Count it as a
        // text sample only if the rest really is padding.
        std::string field(text, end);
        const bool sample = end > 3 && field.find("\xff\xff") == std::string::npos
            && std::all_of(text + end, text + length, [](char c) { return !c; });
        fields.push_back({std::move(field), sample});
    }
}

void TMapFile::read(utf8::View from, utf8::View name)
{
    path = from;
    const size_t dot = name.rfind('.');
    besidePath = path.substr(0, path.size() - (dot == utf8::Text::npos ? 0 : name.size() - dot)) + ".lang";
    stamp = stampOf(path) + stampOf(besidePath);
    std::string data;
    there = readWhole(path, data);
    readCatalog(besidePath, beside);
    readData(data, name);
}

static i32 catalogPage(const utf8::Text& line, utf8::Text& language)
{
    const auto tab = line.find('\t', 4);
    if (tab == utf8::Text::npos)
        return 0;
    language = line.substr(4, tab - 4);
    return utf8::integer(utf8::View(line).suffix(tab + 1));
}

bool readMapLine(const utf8::Text& line, utf8::Text& language)
{
    return catalogPage(line, language) != 0;
}

static i32 pageNamedIn(const utf8::Text& catalog)
{
    const auto at = catalog.find("\nmap\t") + 1;
    utf8::Text language;
    return at ? catalogPage(catalog.substr(at, catalog.find('\n', at) - at), language) : 0;
}

void TMapFile::readData(const std::string& data, utf8::View name)
{
    u32 at = 0;
    while (at < data.size()) {
        std::string plain;
        bool good = nextStream(data, at, plain);
        if (at >= data.size())
            readSection(name, plain);
        collect(plain);
        if (!good)
            break;
    }
    declaredPage = pageNamedIn(section);
    if (!declaredPage)
        declaredPage = pageNamedIn(beside);
}

}
}
