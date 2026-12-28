#include "dialogs_heroes.h"

#include "Editor/Hero.h"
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
