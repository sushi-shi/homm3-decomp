#include "era_world_impl.h"
#include "era_buildings.h"
#include "adventureobjecttype.h"
#include "era_sites.h"
#include "castle.h"
#include "cmbtmgr.h"
#include "era_cells.h"
#include "era_creatures.h"
#include "era_factions.h"
#include "era_dialog.h"
#include "era_options.h"
#include "era_town_menu.h"
#include "era_town_looks.h"
#include "advmgr.h"
#include "townmgr.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ------------------------------------------------------------------ Town

int townId(town& self, Call& c) { return number(c, self.id); }
int townName(town& self, Call& c) { return words(c, self.cName.c_str()); }
int townFaction(town& self, Call& c) { return number(c, self.townType); }
int townOwner(town& self, Call& c) { return number(c, owner(self.playerOwner)); }

// The hero whom the player moves is lifted off the map and so out of the gate.
// The hero whom the player moves is lifted off the map, and the town does not
// know of a guest until he stops.
static bool selectedGuest(const town& site)
{
    const hero* moved = gpAdvManager && gpAdvManager->bCurHeroMobile ? gpGame->GetCurrHero() : NULL;
    return moved && moved->id != site.garrisonHero && moved->get_location() == site.get_location();
}

int townVisitor(town& self, Call& c)
{
    if (findHero(self.occupyingHero))
        return number(c, self.occupyingHero);
    return number(c, selectedGuest(self) ? int(gpGame->GetCurrHeroId()) : eHeroNone);
}

int townGarrison(town& self, Call& c) { return number(c, findHero(self.garrisonHero) ? self.garrisonHero : eHeroNone); }

int townHall(town& self, Call& c)
{
    return number(c, self.HasBuilding(HALL_CAPITOL_ID, false) ? CatalogHallCapitol
                     : self.HasBuilding(HALL_CITY_ID, false) ? CatalogHallCity
                     : self.HasBuilding(HALL_TOWN_ID, false) ? CatalogHallTown : !lacksHall(self));
}

int townFort(town& self, Call& c)
{
    return number(c, self.HasBuilding(CASTLE_CASTLE_ID, false) ? eFortificationCastle
                     : self.HasBuilding(CASTLE_CITADEL_ID, false) ? eFortificationCitadel
                     : self.HasBuilding(CASTLE_FORT_ID, false) ? eFortificationFort : eFortificationNone);
}

int townX(town& self, Call& c) { return number(c, self.mapX); }
int townY(town& self, Call& c) { return number(c, self.mapY); }
int townZ(town& self, Call& c) { return number(c, self.mapZ); }
int townSquare(town& self, Call& c) { return handle(c, squareOf(self.mapX, self.mapY, self.mapZ)); }
int townArmy(town& self, Call& c) { return number(c, armyOf(HeldByTown, self.id)); }

// The conditions that name a town leave its place empty to mean any town.
int townGoal(town& self, Call& c)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    switch (win.Type) {
    case eVCAccumulateCreature:
        return number(c, true);
    case eVCUpgradeTown:
    case eVCBuildHolyGrailStruct:
    case eVCCaptureTown:
    case eVCTransportArtifact:
        return number(c, win.TownX < 0 ||
            (win.TownX == self.mapX && win.TownY == self.mapY && win.TownZ == self.mapZ));
    default:
        return number(c, false);
    }
}

int townNamed(town& self, Call& c)
{
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    const LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
    const bool wins = win.Type == eVCCaptureTown || win.Type == eVCUpgradeTown || win.Type == eVCBuildHolyGrailStruct ||
        win.Type == eVCTransportArtifact;
    return number(c, (wins && self.id == gpGame->GetTownId(win.TownX, win.TownY, win.TownZ)) ||
                     (loss.Type == eLCLoseTown && self.id == gpGame->GetTownId(loss.TownX, loss.TownY, loss.TownZ)));
}

int townDecisive(town& self, Call& c)
{
    const LossConditionStruct& loss = gpGame->sMapHeader.m_lossCondition;
    const VictoryConditionStruct& win = gpGame->sMapHeader.m_victoryCondition;
    return number(c, (loss.Type == eLCLoseTown && self.id == gpGame->GetTownId(loss.TownX, loss.TownY, loss.TownZ)) ||
                     (win.Type == eVCCaptureTown && self.id == gpGame->GetTownId(win.TownX, win.TownY, win.TownZ)));
}

int townCapture(town& self, Call& c)
{
    if (!findPlayer(c.args[0]) || gpGame->playerDead[c.args[0]])
        return refuse(c, "the player is out of the game");
    return self.playerOwner != c.args[0] && captureTown(self, c.args[0]) ? Done : refuse(c, "the town is theirs already");
}

int townStation(town& self, Call& c)
{
    hero* who = findHero(c.args[0]);
    return who && stationHero(self, *who) ? Done : refuse(c, "the hero is not free or finds no place");
}

int townTransfer(town& self, Call& c)
{
    const int player = c.args[0] < 0 ? NO_PLAYER : c.args[0];
    if (player >= 0 && gpGame->playerDead[player])
        return refuse(c, "the player is out of the game");
    const bool lifted = selectedGuest(self);
    if (lifted)
        gpAdvManager->DemobilizeCurrHero(false, false);
    const bool handed = self.playerOwner != player && handTown(self, player);
    if (lifted) {
        // He is gone with the town, so another one takes his place.
        if (handed)
            gpCurPlayer->currHero = eHeroNone;
        gpAdvManager->MobilizeCurrHero(BETWEEN_HERO_MOVES, false, true);
    }
    return handed ? Done : refuse(c, "the player has no room for the town");
}

int townThreatened(town& self, Call& c) { return number(c, self.threatening_heroes != 0); }

int townHireHero(town& self, Call& c)
{
    hero* who = findHero(c.args[0]);
    if (!who || c.args[1] < 0)
        return fault(c, "expected a hero and an amount of gold");
    return hireHero(self, *who, c.args[1]) ? Done : refuse(c, "the hero cannot come here");
}

int townBusy(town& self, Call& c) { return number(c, self.builtThisTurn != 0); }

int townBusySet(town& self, Call& c)
{
    self.builtThisTurn = c.args[0] != 0;
    return Done;
}

int townRoom(town& self, Call& c)
{
    if (!findCreature(c.args[0]))
        return fault(c, "this game lacks the creature");
    return number(c, recruitRoom(self, c.args[0]));
}

int townQuarters(town& self, Call& c) { return number(c, recruitPlaces(self) >= c.args[0]); }

int townHire(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= TOWN_DWELLING_SLOTS || c.args[1] < 1)
        return fault(c, "hiring needs a dwelling 0 to 13 and a positive count");
    return recruitAt(self, c.args[0], c.args[1]) ? Done : refuse(c, "too few recruits, resources or places");
}

int townAllowed(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    return number(c, self.is_legal_building(type_building_id(c.args[0])));
}

int townPossible(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    return number(c, unsigned(self.playerOwner) < kNumPlayers && self.can_ever_build(type_building_id(c.args[0])));
}

static bool readyFor(const town& city, int building)
{
    const __int64 needed = gHierarchyMask[city.townType][building];
    return unsigned(city.playerOwner) < kNumPlayers && !lacksHall(city) && !city.HasBuilding(building, true) &&
        city.can_build(short(building)) && (city.get_building_mask() & needed) == needed;
}

int townReady(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    return number(c, readyFor(self, c.args[0]));
}

int townPrice(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE || unsigned(c.args[1]) > NUM_RESOURCES)
        return fault(c, "unknown building or resource");
    return number(c, c.args[1] == NUM_RESOURCES ? 0 : self.get_build_cost_array(type_building_id(c.args[0]))[c.args[1]]);
}

int townBuy(town& self, Call& c)
{
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    if (self.playerOwner != giCurPlayer || !readyFor(self, c.args[0]))
        return refuse(c, "the town cannot build this today");
    return self.buy_building(type_building_id(c.args[0])) ? Done : refuse(c, "the owner lacks the price");
}

// How high a faction builds its guild: Castle four floors, Stronghold and
// Fortress three, the others five.
static int guildFloors(int faction)
{
    int floors = MAGE_GUILD_LEVELS;
    while (floors > 1 && !(gTownEligibleBuildMask[faction] & bitNumber[Catalog::buildingGuildFor(floors)]))
        --floors;
    return floors;
}

int townBecome(town& self, Call& c)
{
    const int faction = c.args[0];
    if (unsigned(faction) >= kNumTownTypes)
        return fault(c, "a faction is 0 Castle to 8 Conflux");
    if (unsigned(self.townType) >= kNumTownTypes || faction == self.townType)
        return refuse(c, "the town belongs to this faction");
    if (gpGame->worldMap.ObjectTypes.size() >= TMapObjectIndex::absent)
        return refuse(c, "the map has no room for another picture");
    int i;
    const int floors = guildFloors(faction);
    // Retain map restrictions, including a disabled shipyard or Grail
    // objective. New faction buildings use that faction's legal mask.
    __int64 disabled = 0;
    for (i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (self.is_disabled(type_building_id(i)))
            disabled |= bitNumber[i];
    if (self.boatX == town::TOWN_DOCK_SITE_NONE)
        disabled |= bitNumber[DOCK_ID];
    TownExtra setup;
    if (unsigned(self.id) < gpGame->townExtraPool.size()) {
        const TownExtra& original = gpGame->townExtraPool[self.id];
        setup.m_fixedSpells = original.m_fixedSpells;
        if (original.bCustomBuildings)
            for (i = 0; i < TOWN_EVENT_BUILDING_SLOTS; ++i) {
                const int building = g_eventBuildingIds[faction][i];
                if (building < MAX_BUILDING_TYPE && (original.BuildingDisabledMask & bitNumber[i]))
                    disabled |= bitNumber[building];
            }
    }
    const int built = min(int(self.mageLevel),floors);
    self.townType = static_cast<signed char>(faction);
    self.set_legal_buildings(disabled);
    for (i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (!(gTownEligibleBuildMask[faction] & bitNumber[i]))
            self.demolish(type_building_id(i));
    for (i = floors; i < MAGE_GUILD_LEVELS; ++i) {
        const int floor = MAGE_GUILD_ID + i;
        self.demolish(type_building_id(floor));
        self.permit(~bitNumber[floor],0);
    }
    if (built > 0)
        self.mark(type_building_id(Catalog::buildingGuildFor(built)));
    self.update_full_building_mask();
    // The normal guild draw respects both spell ban masks, fixed map
    // spells, town weights and the Tower's extra slot. Empty pools end
    // in empty slots without drawing or retrying.
    self.initialize_spells(&setup);

    // The picture belongs to the gate, also while a hero stands on it.
    NewmapCell* gate = gpGame->get_cell(self.get_location());
    if (gate && canUncover(gate)) {
        const Uncovered bare(gate);
        if (gate->is_trigger && gate->type == TOWN)
            gate->objectIndex = short(faction);
    }
    redrawTown(self);
    return Done;
}

int townForbid(town& self, Call& c)
{
    const int building = c.args[0];
    if (unsigned(building) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    if (!self.is_legal_building(type_building_id(building)) || self.HasBuilding(building, true))
        return refuse(c, "the building stands or was forbidden before");
    __int64 disabled = 0;
    for (int i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (i == building || !self.is_legal_building(type_building_id(i)))
            disabled |= bitNumber[i];
    self.set_legal_buildings(disabled);
    return Done;
}

int townHas(town& self, Call& c)
{
    return unsigned(c.args[0]) < MAX_BUILDING_TYPE ? number(c, self.HasBuilding(c.args[0], true))
        : fault(c, "unknown building");
}

int townTitle(town& self, Call& c)
{
    return unsigned(c.args[0]) < MAX_BUILDING_TYPE ? words(c, GetBuildingName(self.GetTownType(), c.args[0]))
        : fault(c, "unknown building");
}

int townBuild(town& self, Call& c)
{
    const type_building_id building = type_building_id(c.args[0]);
    if (unsigned(c.args[0]) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    const bool owned = unsigned(self.playerOwner) < kNumPlayers;
    if (!(gTownEligibleBuildMask[self.townType] & bitNumber[building]) || self.HasBuilding(building, true) ||
        (building == DOCK_ID && !self.CanBuildDock()) ||
        (building == HALL_CAPITOL_ID && owned && gpGame->player[self.playerOwner].HasCapitol()))
        return refuse(c, "the town cannot have this building or has it");
    if (c.args[1] && watching() && gpTownManager && gpTownManager->currTown == &self && gpTownManager->townWindow)
        gpTownManager->BuildObj(building);
    else if (owned)
        self.BuildBuilding(building, false, true);
    else
        self.raise(building);
    return Done;
}

static bool magicalGround(int kind)
{
    return kind == MAGIC_PLAINS || kind == CURSED_GROUND || (kind >= CLOVER_FIELD_2 && kind <= ROCKLANDS);
}

// Two patches of ground with their lower right corners in front of the town. They cover its entrance T,
// so sieges take place on this ground, and so do battles around the town.
//
//        . . T . .              . . T . .
//        . . . . .              . . . . 1 2     Magic Plains and Cursed Ground, which are larger
//        . . 1 2 .              . . . . . .
int townLayGround(town& self, Call& c)
{
    const int kind = c.args[0];
    const bool large = kind == MAGIC_PLAINS || kind == CURSED_GROUND;
    if (!magicalGround(kind))
        return fault(c, "this is no magical ground");
    if (!hasTemplate(TAdventureObjectType(kind), 0))
        return refuse(c, "this game lacks the picture of the ground");
    const int before = gpGame->worldMap.Objects.size();
    for (int i = 0; i < 2; ++i)
        gpGame->InsertObject(self.mapX + (large ? 2 : 0) + i, self.mapY + (large ? 1 : 2), self.mapZ,
                             TAdventureObjectType(kind), 0, 0);
    if (gpGame->worldMap.Objects.size() == before)
        return refuse(c, "there is no room for the ground");
    changedMap();
    return Done;
}

int townDemolish(town& self, Call& c)
{
    const int building = c.args[0];
    if (unsigned(building) >= MAX_BUILDING_TYPE)
        return fault(c, "unknown building");
    if (!self.HasBuilding(building, false))
        return refuse(c, "the building does not stand");
    const __int64 below = town::included_buildings[self.townType][building];
    self.demolish(type_building_id(building));
    // A castle leaves the citadel, an upgraded dwelling the plain one.
    for (int id = MAX_BUILDING_TYPE; id--;)
        if (below & bitNumber[id]) {
            self.mark(type_building_id(id));
            break;
        }
    self.update_full_building_mask();
    if (housesCreatures(building))
        self.population[building - DWELLING_0_ID] = 0;
    if (guildFloor(building)) {
        self.mageLevel = static_cast<signed char>(building);
        for (int floor = building; floor < MAGE_GUILD_LEVELS; ++floor)
            self.maxTownSpellAvailable[floor] = 0;
    }
    // The map shows the walls and the hall.
    redrawTown(self);
    return Done;
}

int townLook(town& self, Call& c) { return number(c, Era::townLook(self)); }

int townLookSet(town& self, Call& c)
{
    if (unsigned(c.args[0]) > CatalogTownLookHaunted)
        return fault(c, "a look is 0 to 4");
    return setTownLook(self, c.args[0]) ? Done : refuse(c, "the saved game is full");
}

int townClosed(town& self, Call& c) { return number(c, Era::townClosed(self)); }

int townClosedSet(town& self, Call& c)
{
    return closeTown(self, c.args[0] != 0) ? Done : refuse(c, "the saved game is full");
}

int townExplain(town& self, Call& c)
{
    return unsigned(c.args[0]) < MAX_BUILDING_TYPE ? words(c, buildingInfo(self, c.args[0]))
        : fault(c, "unknown building");
}

int townAbandon(town& self, Call& c)
{
    const int player = self.playerOwner;
    if (unsigned(player) >= kNumPlayers || !gpAdvManager || !gpAdvManager->advWindow)
        return refuse(c, "nobody owns the town");
    if (self.garrisonHero >= 0) {
        if (self.occupyingHero >= 0 || gpGame->player[player].numHeroes >= maxHeroes() ||
            (!mayGiveAll() && !self.get_army().HasCreatures()))
            return refuse(c, "the hero inside cannot leave");
        self.remove_garrison_hero();
    }
    self.Deallocate();
    return Done;
}

int townIncome(town& self, Call& c) { return number(c, self.get_gold_income(true)); }

static bool dwelling(const Call& c)
{
    return unsigned(c.args[0]) < TOWN_DWELLING_SLOTS;
}

int townUnit(town& self, Call& c)
{
    if (!dwelling(c))
        return fault(c, "a town has dwellings 0 to 13");
    const int unit = gDwellingType[self.townType][c.args[0]];
    return number(c, unitAvailable(unit) ? unit : eCreatureNone);
}

int townRecruits(town& self, Call& c)
{
    return dwelling(c) ? number(c, self.population[c.args[0]]) : fault(c, "a town has dwellings 0 to 13");
}

int townSetRecruits(town& self, Call& c)
{
    if (!dwelling(c) || c.args[1] < 0)
        return fault(c, "a town has dwellings 0 to 13 and no negative stock");
    if (c.args[1] > SHRT_MAX)
        return refuse(c, "a dwelling holds up to 32767");
    self.population[c.args[0]] = short(c.args[1]);
    return Done;
}

int townGrowth(town& self, Call& c)
{
    return dwelling(c) ? number(c, self.get_growth_rate(c.args[0])) : fault(c, "a town has dwellings 0 to 13");
}

int townVortex(town& self, Call& c) { return number(c, self.ManaVortexFull && self.HasBuilding(const_mana_vortex, false)); }

int townVortexSet(town& self, Call& c)
{
    if (!self.HasBuilding(const_mana_vortex, false))
        return refuse(c, "the town has no Mana Vortex");
    self.ManaVortexFull = c.args[0] != 0;
    return Done;
}

int townTraining(town& self, Call& c)
{
    if (!unitAvailable(c.args[0]))
        return fault(c, "this game lacks the creature");
    const int next = upgradeTarget(&self, NULL, TCreatureType(c.args[0]));
    return number(c, unitAvailable(next) && next != c.args[0] ? next : eCreatureNone);
}

int townRename(town& self, Call& c)
{
    enum { Longest = 63 };
    if (!validName(c.text, Longest))
        return refuse(c, "a town's name has 1 to 63 characters without %");
    self.cName = c.text;
    refreshDialog();
    return Done;
}

int townRow(town& self, Call& c)
{
    return number(c, findPlayer(self.playerOwner) ? locatorRow(findPlayer(self.playerOwner), true, self.id) + 1 : 0);
}

int townRowSet(town& self, Call& c)
{
    return moveLocator(self.playerOwner, true, self.id, c.args[0]) ? Done : refuse(c, "the town is not in this list");
}

int townBuilt(town& self, Call& c)
{
    if (unsigned(c.args[0]) > DWELLING_6_UPG_ID)
        return fault(c, "unknown building");
    return number(c, self.HasBuilding(c.args[0], false));
}

}
}
