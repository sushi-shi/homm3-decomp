#include "map_test.h"

#include <cstdarg>
#include <cstdio>
#include <sstream>

#include "Platform/Folder.h"
#include "gzinflatebuf.h"
#include "Editor/MapFile.h"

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

i32 failures()
{
    return g_failures;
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

}
