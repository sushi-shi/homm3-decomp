// Map and campaign import. Catalogs remain UTF-8 in every source file.
#include "TextImport/Map.h"
#include "TextImport/Encoding.h"
#include "MapText/MapFile.h"
#include "Platform/Report.h"
#include "TextImport/MapSettings.h"

#include <iterator>

namespace textimport {

using language::maptext::TMapFile;
using language::maptext::markOf;

MapSettings::MapSettings(const char* fileName)
    : Settings(fileName),
      mapImports(numberTable("map_code_pages", "arrogance.h3m", codepage::CYRILLIC, [](i32 page) {
          return !page || (page != codepage::UTF8 && codepage::isKnown(page));
      }))
{
}

Map::Map(const utf8::Text& filename)
{
    const auto name = filename.substr(filename.findLastOf("/\\") + 1);
    TMapFile file;
    file.read(filename, name);
    // Editor imports read the shared choices without constructing a game profile.
    static const MapSettings settings("settings.toml");
    *this = Map(file, name, &settings);
}

Map Map::fromData(const std::string& data)
{
    TMapFile file;
    file.readData(data, {});
    return Map(file, {});
}

Map::Map(TMapFile& file, utf8::View name, const MapSettings* settings)
{
    const auto fields = std::move(file.fields);
    if (codepage::isKnown(file.declaredPage)) {
        page = file.declaredPage;
        source = Source::Named;
    } else {
        const i32 chosen = settings ? settings->mapImports.get(utf8::Text::lowerAscii(name)).value_or(0) : 0;
        std::string why;
        if (chosen) {
            page = chosen;
            source = Source::Chosen;
            why = "chosen by the player";
        } else {
            std::vector<std::string> samples;
            for (const auto& field : fields) {
                if (field.sample && !utf8::valid(field.bytes.c_str()))
                    samples.push_back(field.bytes);
            }
            if (!samples.empty()) {
                page = codepage::detect(samples, why);
                source = page ? Source::Detected : Source::Unknown;
            }
            if (!page)
                page = codepage::systemDefault();
        }
        if (!name.empty() && source != Source::None) {
            const std::string message = std::string(name.bytes()) + ": code page " + std::to_string(page) + ": " + why;
            platform::noteOnce(message.c_str(), message.c_str());
        }
    }

    // A catalog matches the field as stored on disk. In the engine the
    // same text is looked up by the fingerprint of its imported bytes.
    for (const auto& field : fields) {
        const auto text = decode(field.bytes);
        file.originals[markOf(field.bytes.data(), field.bytes.size())] =
            markOf(text);
    }
}

utf8::Text Map::decode(std::string bytes) const
{
    if (!page || page == codepage::UTF8)
        return utf8::Text::fromBytes(std::move(bytes));
    if (source != Source::Named && source != Source::Chosen) {
        if (auto text = utf8::View::parse(bytes.c_str()))
            return text;
    }
    const auto nul = bytes.find('\0');
    return codepage::decode(std::string_view(bytes).substr(0, nul), page);
}

static constexpr struct {
    i32 page;
    utf8::View label;
} choices[] = {
    {codepage::CENTRAL_EUROPE, "1250  Ąčę"},
    {codepage::CYRILLIC, "1251  Абв"},
    {codepage::WESTERN, "1252  Äéñ"},
    {codepage::SIMPLIFIED_CHINESE, "936  汉字"},
    {codepage::TRADITIONAL_CHINESE, "950  漢字"},
    {0, ""}
};

utf8::Text Map::label() const
{
    if (source == Source::None || source == Source::Named)
        return {};
    for (const auto& choice : choices)
        if (choice.page == page)
            return choice.label + (source == Source::Unknown ? utf8::View(" ?") : utf8::View(""));
    return {};
}

void Map::selectNext(utf8::View name, MapSettings& settings) const
{
    const i32 chosen = source == Source::Chosen ? page : 0;
    u32 next = 0;
    while (choices[next].page && choices[next].page != chosen)
        ++next;
    do
        next = (next + 1) % std::size(choices);
    while (choices[next].page == page);
    settings.mapImports.set(utf8::Text::lowerAscii(name), choices[next].page);
    settings.save();
}

}
