// Reads what the file of a map or a campaign says about its texts
// and delivers UTF-8 fields to all three programs.
#include <algorithm>
#include <iterator>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "Platform/File.h"
#include "Platform/OpenFile.h"
#include "Platform/Report.h"
#include "Platform/Settings.h"
#include "Platform/Utf8.h"

#include "TextImport/MapFile.h"

#include "TextImport/Encoding.h"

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
void TMapFile::collect(const std::string& plain, std::vector<std::string>& fields,
                       std::vector<std::string>& samples)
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
        std::string field(text, end);
        if (utf8::valid(field.c_str()))
            continue;
        // Match the visible prefix even in a padded field. Only let
        // plausible text influence detection, not flags or other binary data.
        if (end > 3 && field.find("\xff\xff") == std::string::npos
                && std::all_of(text + end, text + length, [](char c) { return !c; }))
            samples.push_back(field);
        fields.push_back(std::move(field));
    }
}

static const char* const kChoicesKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic® III\\1.0\\MapCodePages";

void TMapFile::read(const std::string& from, const std::string& name)
{
    path = from;
    const std::string::size_type dot = name.rfind('.');
    besidePath = path.substr(0, path.size() - (dot == std::string::npos ? 0 : name.size() - dot)) + ".lang";
    stamp = stampOf(path) + stampOf(besidePath);
    std::string data;
    there = readWhole(path, data);
    readWhole(besidePath, beside);
    readData(data, name);
}

static i32 catalogPage(const std::string& line, std::string& language)
{
    const auto tab = line.find('\t', 4);
    if (tab == std::string::npos)
        return 0;
    language = line.substr(4, tab - 4);
    const i32 page = atoi(line.c_str() + tab);
    return codepage::isKnown(page) ? page : 0;
}

bool readMapLine(const std::string& line, std::string& language)
{
    return catalogPage(line, language) != 0;
}

static i32 pageNamedIn(const std::string& catalog)
{
    const auto at = catalog.find("\nmap\t") + 1;
    std::string language;
    return at ? catalogPage(catalog.substr(at, catalog.find('\n', at) - at), language) : 0;
}

void TMapFile::readData(const std::string& data, const std::string& name)
{
    std::vector<std::string> fields, samples;
    u32 at = 0;
    while (at < data.size()) {
        std::string plain;
        bool good = nextStream(data, at, plain);
        if (at >= data.size())
            readSection(name, plain);
        collect(plain, fields, samples);
        if (!good)
            break;
    }
    page = pageNamedIn(section);
    if (!page)
        page = pageNamedIn(beside);
    if (fields.empty())
        return;
    if (page) {
        source = Source::Named;
    } else {
        platform::Settings key;
        if (!name.empty() && platform::openSettingsToRead(kChoicesKey, &key)) {
            u32 size = sizeof(chosen);
            if (!platform::readSetting(key, lowerCase(name).c_str(), &chosen, &size)
                    || !codepage::isKnown(chosen))
                chosen = 0;
            platform::closeSettings(key);
        }
        std::string why;
        if (chosen) {
            page = chosen;
            source = Source::Chosen;
            why = "chosen by the player";
        } else if (samples.empty()) {
            page = codepage::systemDefault();
        } else {
            page = codepage::detect(samples, why);
            source = page ? Source::Detected : Source::Unknown;
            if (!page)
                page = codepage::systemDefault();
        }
        if (!name.empty() && source != Source::None) {
            const std::string message = name + ": code page " + std::to_string(page) + ": " + why;
            platform::noteOnce(message.c_str(), message.c_str());
        }
    }
    for (const auto& field : fields) {
        const auto text = codepage::decode(field, page);
        originals[markOf(field.data(), field.size())] = markOf(text.data(), text.size());
    }
}

static constexpr struct {
    i32 page;
    const char* label;
} choices[] = {
    {codepage::CENTRAL_EUROPE, "1250  Ąčę"},
    {codepage::CYRILLIC, "1251  Абв"},
    {codepage::WESTERN, "1252  Äéñ"},
    {codepage::SIMPLIFIED_CHINESE, "936  汉字"},
    {codepage::TRADITIONAL_CHINESE, "950  漢字"},
    {0, ""}
};

std::string TMapFile::importLabel() const
{
    if (source == Source::None || source == Source::Named)
        return {};
    for (const auto& choice : choices)
        if (choice.page == page)
            return std::string(choice.label) + (source == Source::Unknown ? " ?" : "");
    return {};
}

void TMapFile::selectNext(const std::string& name) const
{
    u32 next = 0;
    while (choices[next].page && choices[next].page != chosen)
        ++next;
    do
        next = (next + 1) % std::size(choices);
    while (choices[next].page == page);
    const i32 selected = choices[next].page;
    platform::Settings key;
    if (platform::createSettings(kChoicesKey, &key)) {
        platform::writeNumber(key, lowerCase(name).c_str(), &selected);
        platform::closeSettings(key);
    }
}

}
}

namespace textimport {

Map Map::fromData(const std::string& data)
{
    language::maptext::TMapFile file;
    file.readData(data, {});
    Map text;
    text.m_source = file.page;
    return text;
}

std::string Map::decode(std::string bytes) const
{
    const auto nul = bytes.find('\0');
    if (nul != std::string::npos)
        bytes.resize(nul);
    if (utf8::valid(bytes.c_str()))
        return bytes;
    if (!m_source && !m_path.empty()) {
        language::maptext::TMapFile file;
        file.read(m_path, m_path.substr(m_path.find_last_of("/\\") + 1));
        m_source = file.page;
    }
    if (!m_source) {
        std::string why;
        m_source = codepage::detect({bytes}, why);
        if (!m_source)
            m_source = codepage::systemDefault();
    }
    return codepage::decode(bytes, m_source);
}

}
