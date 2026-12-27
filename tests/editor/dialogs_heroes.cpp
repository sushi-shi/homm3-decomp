#include "dialogs_heroes.h"

#include "lodfile.h"
#include "text_compare.h"
#include "Editor/Hero.h"
#include "Editor/MapFile.h"
#include "Editor/Town.h"
#include "map_test.h"

namespace heroes_test {

std::vector<Place> objectsOf(const TGameMap& map)
{
    std::vector<Place> places;
    for (i32 level = 0; level < (map.isTwoLayer() ? 2 : 1); ++level) {
        const TGameMap::TLayer& layer = map.getLayer(level == 1);
        for (auto id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id)
            places.push_back({ level == 1, *id });
    }
    return places;
}

const THero* heroAt(const TGameMap& map, const Place& place)
{
    const TGameObject* object = map.getPObject(place.secondLayer, place.id);
    if (const TTown* town = dynamic_cast<const TTown*>(object))
        return town->getPVisitingHero();
    return dynamic_cast<const THero*>(object);
}

std::vector<THeroID> customizedHeroes(const TGameMap& map)
{
    std::vector<THeroID> heroes;
    for (i32 hero = 0; hero < kNumHeroes; ++hero)
        if (!(map.getHeroPrototype(THeroID(hero)) == THero::s_akTraits[hero].m_prototype))
            heroes.push_back(THeroID(hero));
    return heroes;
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
        map_test::check(archive.open(archiveName, 1) == 0, archiveName);
        for (const LODEntry& entry : archive.subindex) {
            const std::string name = entry.name;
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
    static struct : TGameMap::TClient {
        void onMapObjectRemoved(bool, TMapLayerObjectID) override {}
    } client;
    return unpackMap(&client, map.data);
}

}

i32 main(i32 argc, char** argv)
{
    const std::string test = argc > 1 ? argv[1] : "";
    return map_test::runTest([&] {
        map_test::startEditor();
        if (test == "maps")
            heroes_test::maps();
        else if (test == "edits")
            heroes_test::edits();
        else if (test == "captions")
            heroes_test::captions();
        else if (test == "pictures" && argc > 2)
            heroes_test::pictures(argv[2]);
        else
            map_test::fail("no test %s", test.c_str());
    });
}
