#include "map_test.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <sstream>

#include "../../src/Platform/Host.h"
#include "Platform/Folder.h"
#include "gzinflatebuf.h"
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
        for (const char* pattern : { "Maps\\*.h3m", "Maps\\*.tut" }) {
            platform::FoundFile found;
            const intptr_t search = platform::findFirst(pattern, &found);
            if (search == -1)
                continue;
            do
                names.push_back(found.name);
            while (platform::findNext(search, &found));
            platform::closeFind(search);
        }
        return names;
    }();
    return maps;
}

std::string mapPath(const std::string& name)
{
    return "Maps\\" + name;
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

namespace {

void run(const std::string& test, const std::string& expected)
{
    if (test == "basics") {
        basics();
        return;
    }
    openEditorData(".\\");
    loadEditorTables();
    // Every run hands out the same link ids.
    TLinkableObject::s_nextLinkID = 1;
    check(!installedMaps().empty(), "the game has maps");
    if (test == "roundtrip")
        roundTrip();
    else if (test == "validation")
        validation(expected);
    else if (test == "texts")
        texts();
    else if (test == "document")
        document();
    else if (test == "random")
        randomMaps();
    else if (test == "drawing")
        drawing();
    else
        fail("no test %s", test.c_str());
}

}

}

i32 main(i32 argc, char** argv)
{
    const char* data = std::getenv("HOMM3_DATA");
    if (!data || !*data) {
        std::printf("skipped: no installed game (HOMM3_DATA)\n");
        return 77;
    }
    if (argc < 2 || !platform::host::startup())
        return 2;
    try {
        map_test::run(argv[1], argc > 2 ? argv[2] : "");
    } catch (const std::exception& error) {
        map_test::fail("%s", error.what());
    }
    std::printf("%d failures\n", map_test::g_failures);
    platform::host::shutdown();
    return map_test::g_failures ? 1 : 0;
}
