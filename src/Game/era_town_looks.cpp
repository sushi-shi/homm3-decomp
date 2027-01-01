#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "town.h"
#include "mapcell.h"
#include "resourcemanager.h"
#include "era.h"
#include "era_choices.h"
#include "era_cells.h"
#include "era_store.h"
#include "era_town_looks.h"
#include "era_rule_host.h"
#include "lodfile.h"
#include "bridge.h"

#include <string>

// What rules can do to a town on the map: give it the look of a ruin and
// shut its gate.
namespace Era {
namespace {
const char lookColumn[] = "town.look", closedColumn[] = "town.closed";
enum { Looks = 4 };
}

const TownPanorama* townScreen(int faction)
{
    const Rules::Api* api = Rules::active();
    return api ? api->game->townScreen(api->session, faction) : NULL;
}

namespace {
// The game draws each layer and its hit mask using the sprite's dimensions.
// Check the canvas and both bitmaps before the screen can be opened.
bool dimensions(const char* name, bool sprite, unsigned& width, unsigned& height, bool background = false)
{
    LODFile* file = sprite ? ResourceManager::PointToSpriteResource(name) : ResourceManager::PointToBitmapResource(name);
    const LODEntry* entry = file ? file->getItemIndex(name) : NULL;
    u32 header[3];
    if (!entry || entry->size < int(sizeof(header)) || file->read(header, sizeof(header)))
        return false;
    width = header[1];
    height = header[2];
    if (!width || !height || width > 800 || height > 374)
        return false;
    if (sprite)
        return header[0] == 71 && entry->size >= 800;
    const unsigned size = width * height * (background ? 3 : 1);
    return header[0] == size && unsigned(entry->size) >= sizeof(header) + size + (background ? 0 : 768);
}

bool badLayer(const char* name)
{
    report(("Missing or incompatible town artwork " + std::string(name)).c_str());
    return false;
}
}

typedef char CheckTownLayers[sizeof(((TownPanorama*)0)->layers) / sizeof(TownLayer) == MAX_BUILDING_TYPE ? 1 : -1];

bool checkTownScreens()
{
    for (int faction = 0; faction < kNumTownTypes; ++faction) {
        const TownPanorama* screen = townScreen(faction);
        if (!screen)
            continue;
        unsigned w, h;
        if (!dimensions(screen->background, false, w, h, true) || w != 800 || h != 374)
            return badLayer(screen->background);
        for (int index = 0; index < screen->count; ++index) {
            const TownLayer& layer = screen->layers[index];
            if (!dimensions(layer.sprite, true, w, h) || w + layer.x > 800 || h + layer.y > 374)
                return badLayer(layer.sprite);
            for (int i = 0; i < 2; ++i) {
                const char* mask = i ? layer.hotspot : layer.outline;
                unsigned mw, mh;
                if (*mask && (!dimensions(mask, false, mw, mh) || mw != w || mh != h))
                    return badLayer(mask);
            }
        }
    }
    return true;
}

int townLook(const town& city)
{
    return plugins() ? Store::get(lookColumn, Store::ScopeTown, city.id) : CatalogTownLookWhole;
}
bool townClosed(const town& city) { return plugins() && Store::get(closedColumn, Store::ScopeTown, city.id) != 0; }

void redrawTown(town& city)
{
    NewmapCell* gate = gpGame->get_cell(city.get_location());
    if (!gate || !canUncover(gate))
        return;
    const Uncovered bare(gate);
    if (gate->is_trigger && gate->type == TOWN)
        gpGame->ConvertObject(gate);
}

bool setTownLook(town& city, int look)
{
    if (look == townLook(city))
        return true;
    if (unsigned(look) > Looks || !Store::set(lookColumn, Store::ScopeTown, city.id, look))
        return false;
    redrawTown(city);
    return true;
}

bool closeTown(town& city, bool closed)
{
    if (!Store::set(closedColumn, Store::ScopeTown, city.id, closed))
        return false;
    gpGame->get_cell(city.get_location())->IsBlocked = closed;
    return true;
}

bool gateClosed(const NewmapCell& cell)
{
    return plugins() && cell.type == TOWN && cell.is_trigger && cell.extraInfo < gpGame->townPool.size() &&
           townClosed(gpGame->townPool[cell.extraInfo]);
}

const char* damagedTown(const town& city)
{
    static const char* const names[Looks][kNumTownTypes] = {
        {"AVCcast1.def", "AVCramp1.def", "AVCtowr1.def", "AVCinfr1.def", "AVCnecr1.def", "AVCdung1.def",
         "AVCstrn1.def", "AVCfort1.def", "AVCconf1.def"},
        {"AVCcast2.def", "AVCramp2.def", "AVCtowr2.def", "AVCinfr2.def", "AVCnecr2.def", "AVCdung2.def",
         "AVCstrn2.def", "AVCfort2.def", "AVCconf2.def"},
        {"AVCcast3.def", "AVCramp3.def", "AVCtowr3.def", "AVCinfr3.def", "AVCnecr3.def", "AVCdung3.def",
         "AVCstrn3.def", "AVCfort3.def", "AVCconf3.def"},
        {"AVCcast4.def", "AVCramp4.def", "AVCtowr4.def", "AVCinfr4.def", "AVCnecr4.def", "AVCdung4.def",
         "AVCstrn4.def", "AVCfort4.def", "AVCconf4.def"}};
    const int look = townLook(city);
    if (!look || unsigned(city.townType) >= kNumTownTypes)
        return NULL;
    const char* name = names[look - 1][city.townType];
    if (ResourceManager::PointToSpriteResource(name))
        return name;
    report((std::string("A damaged town: the picture ") + name + " is missing").c_str());
    return NULL;
}

bool showTown(town& city)
{
    if (!townLook(city))
        return false;
    redrawTown(city);
    return true;
}

bool lacksHall(const town& city)
{
    if (!plugins())
        return false;
    for (int hall = HALL_VILLAGE_ID; hall <= HALL_CAPITOL_ID; ++hall)
        if (city.HasBuilding(hall, false))
            return false;
    return true;
}
}
