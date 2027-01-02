// Header previews, play and translations share one scan of a source
// file. Campaign scenarios share the campaign's import decision.
#include "map_input.h"
#include <map>
#include <optional>
#include "Game/GameSettings.h"
#include "MapText/MapFile.h"
#include "resourcemanager.h"

namespace language::maptext {

struct Source {
    std::shared_ptr<TMapFile> file = std::make_shared<TMapFile>();
    std::optional<textimport::Map> importer;

    explicit Source(const TMapOfText& map)
    {
        file->read(map.folder + "\\" + map.file, map.file);
        if (!file->there) {
            // Built-in campaigns live in the bitmap archives.
            if (LODFile* archive = ResourceManager::PointToBitmapResource(map.file)) {
                std::string bytes(ResourceManager::GetBitmapResourceSize(map.file), '\0');
                ResourceManager::ReadFromResource(archive, bytes.data(), bytes.size());
                file->readData(bytes, map.file);
                file->there = true;
            }
        }
    }
};

static std::map<utf8::Text, Source> sources;

static utf8::Text key(const TMapOfText& map)
{
    return utf8::Text::lowerAscii(map.folder + "\\" + map.file);
}

static Source& source(const TMapOfText& map)
{
    return sources.try_emplace(key(map), map).first->second;
}

std::shared_ptr<const TMapFile> catalogFile(const TMapOfText& map)
{
    return source(map).file;
}

}

textimport::Map mapImporter(const TMapOfText& map)
{
    auto& source = language::maptext::source(map);
    if (!source.importer) {
        const auto settings = gameSettings();
        source.importer.emplace(*source.file, map.file, &settings);
    }
    return *source.importer;
}

namespace language {

utf8::Text ImportLabel(const TMapOfText& map)
{
    return map.file.empty() ? utf8::Text() : mapImporter(map).label();
}

void SelectNextImport(const TMapOfText& map)
{
    auto settings = gameSettings();
    mapImporter(map).selectNext(map.file, settings);
    maptext::sources.erase(maptext::key(map));
    maptext::forget(map.file);
}

void MapsMayHaveChanged()
{
    using namespace maptext;
    for (auto it = sources.begin(); it != sources.end();) {
        const auto& file = *it->second.file;
        if (file.stamp == stampOf(file.path) + stampOf(file.besidePath)) {
            ++it;
        } else {
            forget(file.path.substr(file.path.findLastOf("/\\") + 1));
            it = sources.erase(it);
        }
    }
}

}
