#include "map_test.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <sstream>

#include "../../src/Platform/Host.h"
#include "Platform/Folder.h"
#include "gzinflatebuf.h"
#include "lodfile.h"
#include "text_compare.h"
#include "Editor/EditorData.h"
#include "Editor/MapFile.h"
#include "Editor/ObjectSpecializations.h"

namespace map_test {

namespace {

i32 g_failures = 0;

// A map outside a document tells nobody what it removes.
class Client : public TGameMap::TClient {
public:
    void onMapObjectRemoved(bool, TMapLayerObjectID) override {}
};

Client g_client;

}

const std::vector<std::string>& installedMaps()
{
    static const std::vector<std::string> maps = [] {
        std::vector<std::string> names;
        constexpr utf8::View patterns[] = { "Maps\\*.h3m", "Maps\\*.tut" };
        for (const auto pattern : patterns) {
            platform::FoundFile found;
            const intptr_t search = platform::findFirst(pattern, &found);
            if (search == -1)
                continue;
            do
                names.push_back(found.name.bytes());
            while (platform::findNext(search, &found));
            platform::closeFind(search);
        }
        return names;
    }();
    return maps;
}

utf8::Text mapPath(const std::string& name)
{
    return utf8::Text::fromBytes("Maps\\" + name);
}

std::string packedBytes(const std::string& name)
{
    return readFile(mapPath(name));
}

std::string unpack(const std::string& packed)
{
    std::stringbuf source(packed, std::ios_base::in);
    TGzInflateBuf inflated(&source);
    std::ostringstream result;
    result << &inflated;
    return result.str();
}

std::string unpackedBytes(const std::string& name)
{
    return unpack(packedBytes(name));
}

std::string unpackedBytes(const TGameMap& map)
{
    std::stringbuf bytes(std::ios_base::out);
    writeMap(map, &bytes);
    return bytes.str();
}

std::auto_ptr<TGameMap> load(const std::string& name)
{
    return loadMap(&g_client, mapPath(name));
}

void fail(const char* format, ...)
{
    std::va_list arguments;
    va_start(arguments, format);
    std::printf("FAILED: ");
    std::vprintf(format, arguments);
    std::printf("\n");
    va_end(arguments);
    ++g_failures;
}

void check(bool condition, const std::string& text)
{
    if (!condition)
        fail("%s", text.c_str());
}

void checkSame(const std::string& expected, const std::string& actual, const std::string& text)
{
    if (expected == actual)
        return;
    std::size_t at = 0;
    while (at < expected.size() && at < actual.size() && expected[at] == actual[at])
        ++at;
    fail("%s: %zu bytes expected, %zu made, the first difference at %zu", text.c_str(), expected.size(),
         actual.size(), at);
}

std::vector<CampaignMap> campaignMaps()
{
    // A campaign is a row of gzip streams, its header and then its maps:
    //
    //     1F 8B 08 ... 0B header | 1F 8B 08 ... 0B map | 1F 8B 08 ... 0B map
    static const std::string kStream("\x1f\x8b\x08\0\0\0\0\0\0\x0b", 10);
    std::vector<CampaignMap> maps;
    for (const char* archiveName : { "Data\\H3bitmap.lod", "Data\\H3ab_bmp.lod" }) {
        LODFile archive;
        check(archive.open(utf8::View::parse(archiveName), 1) == 0, archiveName);
        for (const LODEntry& entry : archive.subindex) {
            const std::string name = entry.name.c_str();
            if (name.size() < 4 || compareIgnoringCase(name.c_str() + name.size() - 4, ".h3c") != 0)
                continue;
            std::string data(entry.size, '\0');
            archive.pointAt(entry.name);
            archive.read(&data[0], entry.size);
            i32 number = 0;
            for (size_t at = data.find(kStream, 1); at != std::string::npos; at = data.find(kStream, at + 1))
                maps.push_back({ name + ", map " + std::to_string(++number), data.substr(at) });
        }
    }
    return maps;
}

std::auto_ptr<TGameMap> load(const CampaignMap& map)
{
    return unpackMap(&g_client, map.data);
}

void startEditor()
{
    openEditorData(".\\");
    loadEditorTables();
    // Every run hands out the same link ids.
    TLinkableObject::s_nextLinkID = 1;
    check(!installedMaps().empty(), "the game has maps");
}

i32 runTest(const std::function<void()>& test)
{
    const char* data = std::getenv("HOMM3_DATA");
    if (!data || !*data) {
        std::printf("skipped: no installed game (HOMM3_DATA)\n");
        return 77;
    }
    if (!platform::host::startup(platform::host::Program::Editor))
        return 2;
    try {
        test();
    } catch (const std::exception& error) {
        fail("%s", error.what());
    }
    std::printf("%d failures\n", g_failures);
    platform::host::shutdown();
    return g_failures ? 1 : 0;
}

}
