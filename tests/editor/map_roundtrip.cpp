// Every installed map loaded and saved again. The bytes before gzip must be
// the file's own, but for the exceptions below, which the original editor
// has too.
#include "map_test.h"
#include "utf8_fields.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <sstream>

#include "gzinflatebuf.h"
#include "Editor/MapFile.h"

namespace {

using map_test::check;
using map_test::fail;

u32 byteAt(const std::string& map, std::size_t at)
{
    return static_cast<u8>(map[at]);
}

u32 longAt(const std::string& map, std::size_t at)
{
    return byteAt(map, at) | byteAt(map, at + 1) << 8 | byteAt(map, at + 2) << 16 | byteAt(map, at + 3) << 24;
}

void setLong(std::string& map, std::size_t at, u32 value)
{
    for (i32 i = 0; i < 4; ++i)
        map[at + i] = static_cast<char>(value >> (8 * i));
}

// The unpacked map as the model reads it, with the places of the placed
// objects: the reader takes the head of each in five reads.
//
//     +---+---+-------+----------+----------+------------------+
//     | x | y | level | template | reserved | the object's own |
//     +---+---+-------+----------+----------+------------------+
//       1   1     1        4          5
class TracingBuf : public std::stringbuf {
public:
    explicit TracingBuf(const std::string& map) : std::stringbuf(map, std::ios_base::in) {}

    const std::vector<std::size_t>& objects() const { return m_objects; }

protected:
    std::streamsize xsgetn(char* data, std::streamsize size) override
    {
        const std::streamsize got = std::stringbuf::xsgetn(data, size);
        m_at += static_cast<std::size_t>(got);
        std::rotate(m_sizes.begin(), m_sizes.begin() + 1, m_sizes.end());
        m_sizes.back() = size;
        if (m_sizes == std::array<std::streamsize, 5> { 1, 1, 1, 4, 5 })
            m_objects.push_back(m_at - kObjectHead);
        return got;
    }

private:
    static const std::size_t kObjectHead = 12;

    std::size_t m_at = 0;
    std::array<std::streamsize, 5> m_sizes = {};
    std::vector<std::size_t> m_objects;
};

struct Client : TGameMap::TClient {
    void onMapObjectRemoved(bool, TMapLayerObjectID) override {}
};

struct Object {
    std::size_t at;
    std::size_t size;
    u32 templateIndex;
    std::string head;
};

// Where things are in an unpacked map.
struct Layout {
    std::size_t templates;
    std::vector<std::string> templateBytes;
    std::vector<Object> objects;
};

const std::size_t kTemplateFields = 42;

// The count of templates and the templates end where the count of objects
// stands, right before the first object.
bool readTemplates(const std::string& map, std::size_t at, std::size_t end, std::vector<std::string>& templates)
{
    const u32 count = longAt(map, at);
    at += 4;
    templates.clear();
    while (at + 4 <= end && templates.size() < count) {
        const std::size_t size = 4 + longAt(map, at) + kTemplateFields;
        if (size > end - at)
            return false;
        templates.push_back(map.substr(at, size));
        at += size;
    }
    return count > 0 && templates.size() == count && at == end;
}

Layout layoutOf(const std::string& map)
{
    TracingBuf traced(map);
    Client client;
    readMap(&client, &traced, textimport::Map::fromData(map));
    Layout layout;
    const std::vector<std::size_t>& places = traced.objects();
    const std::size_t end = places.at(0) - 4;
    check(longAt(map, end) == places.size(), "the reader met every object");
    layout.templates = 0;
    while (!readTemplates(map, layout.templates, end, layout.templateBytes))
        ++layout.templates;
    for (std::size_t i = 0; i < places.size(); ++i) {
        const std::size_t next = i + 1 < places.size() ? places[i + 1] : places[i] + 12;
        Object object;
        object.at = places[i];
        object.size = next - places[i];
        object.templateIndex = longAt(map, places[i] + 3);
        const std::string& bytes = layout.templateBytes.at(object.templateIndex);
        object.head = bytes.substr(4, longAt(bytes, 0)) + " at " + std::to_string(byteAt(map, places[i])) + ","
            + std::to_string(byteAt(map, places[i] + 1)) + "," + std::to_string(byteAt(map, places[i] + 2));
        layout.objects.push_back(object);
    }
    return layout;
}

// --- Exception 1: the flags of the players who are not there -------------
//
// The header has a record for each of the eight players. For one whom
// neither a person nor the computer may play, the original saves two flags
// as whatever its memory held: that a random town is allowed and, in Shadow
// of Death maps, that the town types are the map maker's own. This editor
// saves 0. Nobody reads them.

const u32 kArmageddonsBlade = 21;
const u32 kShadowOfDeath = 28;

// Sets the flags to 0 and says whether that changed anything.
bool clearAbsentPlayers(std::string& map)
{
    bool changed = false;
    const u32 version = longAt(map, 0);
    std::size_t at = 10;
    const auto skipText = [&] { at += 4 + longAt(map, at); };
    const auto clear = [&](std::size_t place) {
        changed = changed || map[place] != 0;
        map[place] = 0;
    };
    skipText();                                        // the map's name
    skipText();                                        // and description
    at += version >= kArmageddonsBlade ? 2 : 1;        // difficulty, level limit
    for (i32 player = 0; player < 8; ++player) {
        const bool present = map[at] || map[at + 1];
        at += 3;                                       // human, computer, behaviour
        if (version >= kShadowOfDeath) {
            if (!present)
                clear(at);
            at += 1;                                   // own town types
        }
        at += version >= kArmageddonsBlade ? 2 : 1;    // town types
        if (!present)
            clear(at);
        at += 1;                                       // random town
        const bool mainTown = map[at] != 0;
        at += 1;
        if (mainTown)
            at += version >= kArmageddonsBlade ? 5 : 3;
        at += 1;                                       // random hero
        const bool hero = byteAt(map, at) != 0xff;
        at += 1;
        if (hero) {
            at += 1;                                   // portrait
            skipText();
        }
        if (version >= kArmageddonsBlade) {
            const u32 heroes = longAt(map, at + 1);
            at += 5;
            for (u32 i = 0; i < heroes; ++i) {
                at += 1;
                skipText();
            }
        }
    }
    return changed;
}

// --- Exception 2: objects beyond the edge --------------------------------
//
// An object is kept only if one of its cells lies on the map
// (TGameMap::_TImpl::_isOnMap); the reader drops the others, and the saved
// file is without them. An object's place is its bottom right cell:
//
//     map    | outside
//     . . . .|  # # #
//     . . . .|  # # @      dropped: no # on the map
//     . . . # #|           kept
//
// All of them are obstacles without a record of their own.
const std::multimap<std::string, std::string> kBeyondTheEdge = {
    { "Elbow Room.h3m", "AVLmtgn5.def at 38,15,0" },
    { "Free for All.h3m", "AVLdead3.def at 110,51,0" },
    { "Irrational Hostility.h3m", "avlmtdr7.def at 40,23,0" },
    { "Manifest Destiny.h3m", "AVLSPTR6.def at 38,20,0" },
    { "Overthrow Thy Neighbors.h3m", "AVLdead6.def at 74,52,0" },
    { "Realm of Chaos.h3m", "avlmtdr4.def at 74,18,0" },
    { "Realm of Chaos.h3m", "avlmtdr3.def at 74,37,1" },
    { "Realm of ChaosA.h3m", "avlmtdr4.def at 74,18,0" },
    { "Realm of ChaosA.h3m", "avlmtdr3.def at 74,37,1" },
    { "Rebellion.h3m", "AVLswmp2.def at 74,21,0" },
    { "Titans Winter.h3m", "AVLmtsb5.def at 110,48,0" },
    { "Tutorial.tut", "AVLmtgr1.def at 40,10,0" },
    { "Warmongers.h3m", "AVLsptr8.def at 146,36,0" },
    { "When Dragons Clash.h3m", "AVLmtgr1.def at 76,47,0" },
};

// The file without the named objects. The templates are saved in the order
// in which the objects first use them, so a dropped one can move its
// template back: the templates must be the same ones, and are taken in the
// saved order.
std::string withoutObjects(const std::string& map, std::vector<std::string> dropped, const Layout& saved)
{
    const Layout layout = layoutOf(map);
    std::map<std::string, u32> savedIndex;
    for (std::size_t i = 0; i < saved.templateBytes.size(); ++i)
        savedIndex[saved.templateBytes[i]] = static_cast<u32>(i);
    check(savedIndex.size() == saved.templateBytes.size() && layout.templateBytes.size() == saved.templateBytes.size(),
          "as many different templates");
    std::string result = map.substr(0, layout.templates + 4);
    for (const std::string& bytes : saved.templateBytes)
        result += bytes;
    result += std::string(4, '\0');
    setLong(result, result.size() - 4, static_cast<u32>(layout.objects.size() - dropped.size()));
    std::size_t end = 0;
    for (const Object& object : layout.objects) {
        end = object.at + object.size;
        const auto found = std::find(dropped.begin(), dropped.end(), object.head);
        if (found != dropped.end()) {
            dropped.erase(found);
            continue;
        }
        const std::size_t at = result.size();
        result += map.substr(object.at, object.size);
        const auto index = savedIndex.find(layout.templateBytes[object.templateIndex]);
        check(index != savedIndex.end(), "the template of " + object.head);
        setLong(result, at + 3, index->second);
    }
    for (const std::string& name : dropped)
        fail("the file has no %s", name.c_str());
    return result + map.substr(end);
}

// --- Exception 3: the order of a backpack --------------------------------
//
// The artifacts in a hero's backpack are kept in the order of their numbers
// (THeroPrototype::TArtifactContainer has a multiset) and saved in that
// order. One hero of these two files has artifact 89 before artifact 86.
const char* const kUnsortedBackpack[] = { "Thousand Islands.h3m", "Thousand Islands (allies).h3m" };

// The count of two, then the two artifacts in 16 bits each.
std::string withSortedBackpack(const std::string& map)
{
    const std::string file("\x02\0\x59\0\x56\0", 6);
    const std::string sorted("\x02\0\x56\0\x59\0", 6);
    std::string result = map;
    const std::size_t at = result.find(file);
    check(at != std::string::npos && result.find(file, at + 1) == std::string::npos, "one backpack with 89 and 86");
    return at == std::string::npos ? result : result.replace(at, file.size(), sorted);
}

// The objects of the file that the saved one lacks.
std::vector<std::string> droppedObjects(const Layout& file, const Layout& saved)
{
    std::multimap<std::string, i32> left;
    for (const Object& object : saved.objects)
        left.emplace(object.head, 0);
    std::vector<std::string> dropped;
    for (const Object& object : file.objects) {
        const auto found = left.find(object.head);
        if (found == left.end())
            dropped.push_back(object.head);
        else
            left.erase(found);
    }
    return dropped;
}

// Bytes through the editor's gzip writer.
std::string pack(const std::string& map)
{
    std::stringbuf packed(std::ios_base::out);
    {
        TGzDeflateBuf deflated(&packed);
        deflated.sputn(map.data(), static_cast<std::streamsize>(map.size()));
    }
    return packed.str();
}

}

void map_test::roundTrip()
{
    i32 identical = 0;
    i32 flags = 0;
    i32 beyond = 0;
    i32 backpacks = 0;
    i32 packing = 0;
    for (const std::string& name : installedMaps()) {
        const std::string packed = packedBytes(name);
        const std::string file = unpack(packed);
        const std::string saved = unpackedBytes(*load(name));
        std::string expected = file;
        const bool flagsChanged = clearAbsentPlayers(expected);
        const auto named = kBeyondTheEdge.equal_range(name);
        std::vector<std::string> dropped;
        for (auto object = named.first; object != named.second; ++object)
            dropped.push_back(object->second);
        if (!dropped.empty())
            expected = withoutObjects(expected, dropped, layoutOf(saved));
        const bool backpack = std::find(std::begin(kUnsortedBackpack), std::end(kUnsortedBackpack), name)
            != std::end(kUnsortedBackpack);
        if (backpack)
            expected = withSortedBackpack(expected);
        expectUtf8Fields(expected, saved);
        if (expected != saved) {
            for (const std::string& object : droppedObjects(layoutOf(file), layoutOf(saved)))
                std::printf("%s: lost %s\n", name.c_str(), object.c_str());
        }
        checkSame(expected, saved, name);
        identical += file == saved;
        flags += flagsChanged;
        beyond += !dropped.empty();
        backpacks += backpack;
        packing += packed == pack(file);

        // The saved map loads as the same one, from a file of the player's.
        const auto copy = mapPath("copy.map");
        saveMap(*load(name), copy);
        checkSame(pack(saved), readFile(copy), name + " in a file");
        checkSame(saved, unpackedBytes(*load("copy.map")), name + " loaded again");
    }
    std::printf("%zu maps: %d identical; %d with flags of absent players, %d with objects beyond the edge, "
                "%d with an unsorted backpack\n",
                installedMaps().size(), identical, flags, beyond, backpacks);
    std::printf("%d of the files are the very bytes that the editor's gzip writer makes of their maps\n", packing);
}
