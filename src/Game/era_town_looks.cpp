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

#include <string>

// What rules can do to a town on the map: give it the look of a ruin and
// shut its gate.
namespace Era {
namespace {
const char lookColumn[] = "town.look", closedColumn[] = "town.closed";
enum { Looks = 4 };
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
