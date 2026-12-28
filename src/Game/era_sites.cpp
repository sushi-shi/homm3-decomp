#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "advmgr.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "era.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "creature_bank_types.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static const hero* g_intruder;

void startSiege(hero* attacker, const town* site)
{
    g_intruder = veil() && site && site->townType == eTownNecropolis &&
        site->HasBuilding(SPECIAL_BUILDING_ID, false) ? attacker : NULL;
}

void endSiege(hero* attacker, hero* defender)
{
    g_intruder = NULL;
    if (veil()) {
        if (attacker)
            store(CoverExpiry, attacker->id, 0);
        if (defender)
            store(CoverExpiry, defender->id, 0);
    }
}

int siegePenalty(const hero* who)
{
    return who && who == g_intruder ? veilMorale() : 0;
}

bool covered(const hero* who)
{
    return veil() && who && read(CoverExpiry, who->id) > gpGame->get_current_turn();
}

static bool cover(int id, int player, int days, bool popup, CoverResult& r)
{
    int week = (gpGame->get_current_turn() - 1) / 7 + 1;
    Cover e = { read(CoverWeek, id) == week, (read(CoverVisitors, id) >> player) & 1,
                read(CoverKnown, player) != 0, days, popup };
    return emit(e, r);
}

bool visitCover(hero* who, const NewmapCell* cell, bool visible)
{
    if (!veil() || !who || who->playerOwner < 0 || !cell || cell->object_type_index < 0)
        return false;
    int id = cell->object_type_index;
    int owner = who->playerOwner;
    int day = gpGame->get_current_turn();
    int days = covered(who) ? read(CoverExpiry, who->id) - day : 0;
    CoverResult r = {0};
    if (!cover(id, owner, days, false, r))
        return false;
    store(CoverVisitors, id, read(CoverVisitors, id) | (1 << owner));
    store(CoverKnown, owner, 1);
    if (r.days) {
        store(CoverWeek, id, (day - 1) / 7 + 1);
        store(CoverExpiry, who->id, day + r.days);
    }
    if (visible && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}


static const CObjectType* templateFor(int kind, int subtype)
{
    if (kind < 0 || kind >= ADVENTURE_OBJECT_TRAIT_COUNT)
        return NULL;
    const std::vector<CObjectType>& choices = gpGame->worldMap.m_objectTypeTemplates[kind];
    for (int i = choices.size(); i-- > 0;)
        if (choices[i].Extra == subtype)
            return &choices[i];
    return NULL;
}

bool hasTemplate(int kind, int subtype)
{
    return templateFor(kind, subtype) != NULL;
}

static void clearFootprint(NewfullMap& map, int id)
{
    const CObject& object = map.Objects[id];
    const CObjectType& old = map.ObjectTypes[object.TypeID];
    for (int y = 0; y < old.Height && y <= object.y; ++y) {
        for (int col = 0; col < old.Width && col <= object.x; ++col) {
            NewmapCell* part = map.cell(object.x - col, object.y - y, object.z);
            for (NewmapCell::TObjectCellList::iterator it = part->ObjectCellList.begin();
                 it != part->ObjectCellList.end(); ++it) {
                if (it->ObjectIndex == id) {
                    part->ObjectCellList.erase(it);
                    break;
                }
            }
            map.CalculateCellExtra(*part, false);
        }
    }
}

void moveMonster(int id, int data, const type_point& point)
{
    NewfullMap& map = gpGame->worldMap;
    CObject& object = map.Objects[id];
    if (object.TypeID >= map.ObjectTypes.size())
        return;
    clearFootprint(map,id);
    object.x = (unsigned char)point.x;
    object.y = (unsigned char)point.y;
    object.extraInfo = data;
    map.PlaceObject(id,true);
}

// Replace an object in place using the requested trigger even when the new
// template has a different lower right corner. The old object ID remains
// stable for quests, saved site data and other overlapping objects.
bool replaceSite(NewmapCell* cell, const type_point& point, int kind, int subtype, int extra)
{
    NewfullMap& map = gpGame->worldMap;
    int id = cell->object_type_index;
    const CObjectType* shape = templateFor(kind, subtype);
    if (!shape || !cell->is_trigger || id < 0 || id >= map.Objects.size())
        return false;
    int atX = -1, atY = -1;
    for (int y = 0; y < shape->Height && atX < 0; ++y)
        for (int x = 0; x < shape->Width; ++x)
            if (shape->TriggerMask[CObjectType::_getBitPos(x, y)]) {
                atX = point.x + x;
                atY = point.y + y;
                break;
            }
    if (atX < 0 || atY < 0 || atX >= MAP_WIDTH || atY >= MAP_HEIGHT)
        return false;
    CObject& object = map.Objects[id];
    if (object.TypeID >= map.ObjectTypes.size())
        return false;
    clearFootprint(map, id);
    object.x = (unsigned char)atX;
    object.y = (unsigned char)atY;
    object.extraInfo = extra;
    map.setObjectType(&object, kind, subtype, -1);
    map.PlaceObject(id, true);
    return true;
}

bool editingWorld()
{
    return handles(onEditDialog);
}

bool dragonTowns()
{
    return handles(onDragonTown);
}

// T is the new entrance, D the Utopia trigger. There must be a way in
// from the south. Never overlap another interactive object or hero.
//
//   .####
//   .####
//   ##TD#
//   .+++.
static bool castleSpace(const type_point& point, int original, int faction,
                        std::vector<int>& obstacles)
{
    NewfullMap& map = gpGame->worldMap;
    const CObjectType* shape = templateFor(TOWN, faction);
    if (!shape || !shape->TriggerMask[CObjectType::_getBitPos(2, 0)] ||
        point.x < 3 || point.x + 1 >= MAP_WIDTH || point.y + 1 >= MAP_HEIGHT)
        return false;
    bool entry = false;
    for (int dy = -2; dy <= 1; ++dy) {
        if (point.y + dy < 0)
            continue;
        for (int dx = -3; dx <= 1; ++dx) {
            if (dy == 1) {
                if (dx == 1 || dx == -3 || entry)
                    continue;
            } else if (shape->PassableMask[CObjectType::_getBitPos(1 - dx, -dy)])
                continue;
            const NewmapCell* tile = map.cell(point.x + dx, point.y + dy, point.z);
            if (tile->GroundSet >= eTerrainWater || (tile->is_trigger && tile->object_type_index != original)
                || tile->type == HERO || tile->type == BOAT || tile->type == EVENT) {
                if (dy == 1)
                    continue;
                return false;
            }
            int previous = obstacles.size();
            bool blocked = false;
            for (int i = 0; i < tile->ObjectCellList.size(); ++i) {
                const NewmapCell::TObjectCell& part = tile->ObjectCellList[i];
                int id = part.ObjectIndex;
                if (id == original)
                    continue;
                if (id >= map.Objects.size() || map.Objects[id].TypeID >= map.ObjectTypes.size())
                    return false;
                const CObjectType& other = map.ObjectTypes[map.Objects[id].TypeID];
                if (other.PassableMask[CObjectType::_getBitPos(part.CellX, part.CellY)])
                    continue;
                if (other.TriggerMask.any()) {
                    blocked = true;
                    break;
                }
                int j = 0;
                while (j < obstacles.size() && obstacles[j] != id)
                    ++j;
                if (j == obstacles.size())
                    obstacles.push_back(id);
            }
            if (blocked || (!tile->Passable && tile->object_type_index != original &&
                            tile->ObjectCellList.empty())) {
                if (dy != 1)
                    return false;
                obstacles.resize(previous);
            } else if (dy == 1)
                entry = true;
        }
    }
    return entry;
}

void addTown(const type_point& gate,int faction,int owner,const char* name,int guild,int fort)
{
    int id=gpGame->townPool.size();
    TownExtra setup;
    setup.m_mapIdentifier = -1;
    setup.playerOwner = owner;
    setup.bCustomBuildings = setup.bCustomArmies = setup.bCustomName = 1;
    setup.cName = name;
    setup.townType = TTownType(faction);
    setup.BuildingDisabledMask = 0;
    // TownExtra is indexed by the editor's slot, not the in-game ID.
    setup.BuildingBuiltMask = 0;
    for (int i = 0; i < TOWN_EVENT_BUILDING_SLOTS; ++i) {
        int building = g_eventBuildingIds[faction][i];
        if (building == TAVERN_ID ||
            (building >= MAGE_GUILD_ID && building < MAGE_GUILD_ID + guild) ||
            (building >= CASTLE_FORT_ID && building < CASTLE_FORT_ID + fort))
            setup.BuildingBuiltMask |= bitNumber[i];
    }
    setup.HasFort = fort != 0;
    setup.bIsGrouped = 0;
    setup.townArmy.Initialize();

    gpGame->townPool.resize(id + 1);
    town& city = gpGame->townPool[id];
    city.mapX = gate.x;
    city.mapY = gate.y;
    city.mapZ = gate.z;
    city.id = (signed char)id;
    city.threatening_heroes = 0;
    city.summoningPopulation = 0;
    city.cName = setup.cName;
    city.initialize(&setup);
}

bool buildTown(hero* who, NewmapCell* cell, const type_point& point, bool ask)
{
    if (!dragonTowns() || !who || who->playerOwner < 0 || !who->belongs_to_human() ||
        cell->type != DRAGON_CITY || !cell->creature_bank_info.empty || !cell->is_trigger ||
        cell->object_type_index < 0 || cell->object_type_index >= gpGame->worldMap.Objects.size())
        return false;
    int id = gpGame->townPool.size();
    int faction = who->hero_class / 2;
    if (faction < 0 || faction >= kNumTownTypes || id > 72)
        return false;
    std::vector<int> obstacles;
    DragonTown e = { faction, id, castleSpace(point, cell->object_type_index, faction, obstacles) };
    playerData& p = gpGame->player[who->playerOwner];
    int i;
    for (i = 0; i < NUM_RESOURCES; ++i)
        e.stock[i] = p.resources[i];
    e.used = read(DragonNames, 0) & 65535;
    e.roll = Random(0, 32767);
    DragonTownResult r = {0};
    if (!emit(e, r))
        return false;
    if (ask && r.message[0]) {
        NormalDialog(r.message, r.build ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    if (!r.build || !e.clear || id >= 48 || p.numTowns >= sizeof(p.towns) ||
        !r.name[0] || (ask && !r.message[0]))
        return false;
    for (i = 0; i < NUM_RESOURCES; ++i)
        if (p.resources[i] < r.price[i])
            return false;

    type_point gate(point.x - 1, point.y, point.z);
    if (!replaceSite(cell, gate, TOWN, faction, id))
        return false;
    for (i = 0; i < obstacles.size(); ++i)
        clearFootprint(gpGame->worldMap, obstacles[i]);
    addTown(gate,faction,who->playerOwner,r.name,r.guild,r.fort);
    for (i = 0; i < NUM_RESOURCES; ++i)
        p.resources[i] -= r.price[i];
    store(DragonNames, 0, r.names);
    return true;
}

bool freeJoin(const hero* who, int temperament, const type_point& point)
{
    if (!who || !handles(onJoinOffer))
        return true;
    JoinOffer e = { temperament, read(NeutralOwner, tile(point)) - 1, who->playerOwner };
    JoinOfferResult r = { true };
    return !emit(e, r) || r.free != 0;
}

bool dwellingStock(NewmapCell* cell, hero* selected, int player,
                   DwellingStock& stock, DwellingHintResult& r)
{
    if (!handles(onDwellingHint) || !cell || unsigned(player) >= kNumPlayers)
        return false;
    NewmapCell* trigger = cell->get_trigger_cell();
    if (!trigger)
        trigger = cell;
    if ((trigger->type != CREATURE_GENERATOR_1 && trigger->type != CREATURE_GENERATOR_4)
        || unsigned(trigger->extraInfo) >= gpGame->generatorPool.size())
        return false;
    const generator& site = gpGame->generatorPool[trigger->extraInfo];
    int owner = site.get_owner();
    if (unsigned(owner) >= kNumPlayers || site.genType < 0 ||
        site.genType >= (site.genClass == CREATURE_GENERATOR_1 ? 101 : 2))
        return false;
    DwellingHint e = {{0}};
    e.owner = owner;
    e.ally = gpGame->OnSameTeam(player, owner);
    e.heroOnSite = selected && selected->mapX == site.mapX &&
        selected->mapY == site.mapY && selected->mapZ == site.mapZ;
    const char* name = site.genClass == CREATURE_GENERATOR_1 ?
        gCreatureGenerator1Names[site.genType] : gCreatureGenerator4Names[site.genType];
    if (!name || !gOwnedByColor[owner] || !e.ally)
        return false;
    strncpy(e.site, name, sizeof(e.site)-1);
    strncpy(e.ownerName, gOwnedByColor[owner], sizeof(e.ownerName)-1);
    int used = 0;
    for (int i = 0; i < 4; ++i) {
        stock.types[i] = -1;
        stock.details[i] = 0;
        e.creatures[i] = site.type[i];
        e.stock[i] = site.population[i];
        if (unitAvailable(site.type[i]) && site.population[i] >= 0) {
            stock.types[used] = RES_MONSTER;
            stock.details[used++] = (site.population[i] << 16) | site.type[i];
        }
    }
    return used && emit(e, r) && r.show;
}

bool dwellingHint(NewmapCell* cell, hero* selected, int player)
{
    DwellingStock stock;
    DwellingHintResult r = {0};
    if (!dwellingStock(cell, selected, player, stock, r))
        return false;
    const int* types = stock.types;
    const int* details = stock.details;
    NormalDialog(r.notice, NORMAL_DIALOG_POPUP, -1, -1, types[0], details[0],
                 types[1], details[1], types[2], details[2], types[3], details[3]);
    return true;
}

bool seedSites()
{
    return handles(onCorpse) || handles(onObelisk) || handles(onMapSite) || handles(onCreatureBank);
}

void seedSite(NewmapCell* cell, const type_point& point)
{
    if (handles(onMapSite)) {
        MapSite e = { cell->type, cell->objectIndex, point.x, point.y, point.z,
            cell->GroundSet, MAP_WIDTH, gpGame->GetNumMapLevels() };
        MapSiteResult r = {0};
        if (emit(e, r) && r.replacement == 1 && cell->type == CARTOGRAPHER &&
            replaceSite(cell, point, COVER_OF_DARKNESS, 0, 0))
            return;
    }
    if (cell->type == DEAD_GUY && handles(onCorpse)) {
        Corpse e = { Random(0, 99) };
        CorpseResult r = {0};
        if (emit(e, r) && r.quality) {
            int id = randomArtifact(1 << r.quality, false);
            if (id >= 0)
                cell->SetSkeleton(cell->GetItemId(), true, TArtifact(id));
        }
    }
    if (cell->type == OBELISK && handles(onObelisk)) {
        Obelisk e = { landMap(), Random(0, 31) };
        ObeliskResult r = { -1 };
        if (!emit(e, r) || r.lesson < 0)
            return;
        ExtraInfoUnion info;
        info.extraInfo = 0;
        bool primary = r.lesson < 4;
        info.SetScholar(primary ? const_scholar_primary_skill : const_scholar_secondary_skill,
                        TPrimarySkill(primary ? r.lesson : 0),
                        TSecondarySkill(primary ? 0 : r.lesson - 4), eSpellNone);
        replaceSite(cell, point, SCHOLAR, 0, info.extraInfo);
    }
}

// The guardian's description and bonuses live for a single visit, including
// quick combat. The stack copy owns the mutable hit points and charges.
static const GuardianResult* g_guard;
static std::string g_guardDescription;

bool skeleton(hero* who, NewmapCell* cell, const type_point& point)
{
    if (!handles(onGuardian) || !cell->SkeletonHasTreasure())
        return true;
    int item = cell->GetSkeletonArtifact();
    if (item < 0 || item >= kNumArtifacts)
        return true;
    int kind = akArtifactTraits[item].m_class;
    int quality = kind == ArtifactClassMajor ? 3 : kind == ArtifactClassMinor ? 2 : 1;
    Guardian e = { quality, gpGame->sSetup.difficulty, gpGame->get_current_turn() };
    GuardianResult r = { -1 };
    if (!emit(e, r) || !unitAvailable(r.monster) || !r.hp || r.minimum > r.maximum)
        return true;
    NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                 r.monster, RES_ARTIFACT, item, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return false;
    int number = 1;
    g_guard = &r;
    int winner = gpAdvManager->CombatMonsterEvent(who, TCreatureType(r.monster), &number,
        cell, point, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    g_guard = NULL;
    return winner == COMBAT_WINNER_LEFT;
}

static void abilities(army& stack)
{
    if (g_guard->free)
        stack.sMonInfo.attributes |= creatureFreeAttack;
    if (g_guard->twice)
        stack.sMonInfo.attributes |= creatureTwoAttacks;
    if (g_guard->around)
        stack.sMonInfo.attributes |= creatureMultiHeaded;
    stack.sMonInfo.special_ability = g_guardDescription.c_str();
}

static bool s_quietBank;

void seedBank(NewmapCell* cell, const type_point& point)
{
    if (!handles(onCreatureBank) || cell->creature_bank_info.empty ||
        cell->creature_bank_info.index >= gpGame->creature_banks.size())
        return;
    type_creature_bank& bank = cell->get_creature_bank();
    CreatureBank e = { cell->type, cell->objectIndex, unitAvailable(eCreatureDracolich) };
    CreatureBankResult r = {{0}};
    int i;
    for (i = 0; i < 7; ++i) {
        r.units[i] = bank.guards.armies[i];
        r.counts[i] = bank.guards.numTroops[i];
        r.loot[i] = bank.resources[i];
    }
    if (!emit(e, r))
        return;
    int total = 0;
    for (i = 0; i < 7; ++i) {
        if (r.units[i] < 0 ? r.counts[i] != 0 : (!unitAvailable(r.units[i]) || !r.counts[i]))
            return;
        total += r.counts[i];
    }
    if (!total)
        return;
    for (i = 0; i < 7; ++i) {
        bank.guards.armies[i] = TCreatureType(r.units[i]);
        bank.guards.numTroops[i] = r.counts[i];
        bank.resources[i] = r.loot[i];
    }
    store(BankNoMorale, tile(point), r.noMorale);
}

void enterBank(const type_point& point)
{
    s_quietBank = handles(onCreatureBank) && read(BankNoMorale, tile(point));
}

void leaveBank()
{
    s_quietBank = false;
}

void guard(army& stack)
{
    if (s_quietBank && stack.group == 1) {
        stack.sMonInfo.attributes |= creatureNoMorale;
    }
    if (!g_guard || stack.group != 1 || stack.index != 0 || stack.armyType != g_guard->monster)
        return;
    g_guardDescription = stack.sMonInfo.special_ability ? stack.sMonInfo.special_ability : "";
    g_guardDescription += g_guard->description;
    stack.sMonInfo.attackSkill = g_guard->attack;
    stack.sMonInfo.defenseSkill = g_guard->defense;
    stack.sMonInfo.speed = g_guard->speed;
    stack.sMonInfo.hitPoints = g_guard->hp;
    stack.sMonInfo.damageLowBound = g_guard->minimum;
    stack.sMonInfo.damageHighBound = g_guard->maximum;
    stack.sMonInfo.m_numSpells = g_guard->spells;
    stack.retaliationCount = g_guard->counters;
    abilities(stack);
}

void reinforce(army* who)
{
    if (!g_guard || !who || who->group != 1 || who->index ||
        who->armyType != g_guard->monster || who->numTroops <= 0 ||
        who->sMonInfo.m_numSpells <= 0 || who->IsIncapacitated())
        return;
    Reinforce e = { who->sMonInfo.hitPoints - who->residualDamage, who->sMonInfo.m_numSpells };
    ReinforceResult r = { -1 };
    if (!emit(e, r) || !r.count || !unitAvailable(r.creature))
        return;
    combatManager& battle = *gpCombatManager;
    for (int distance = 1; distance <= 2; ++distance)
        for (int dir = 0; dir < COMBAT_DIRECTION_COUNT; ++dir) {
            int hex = who->gridIndex;
            for (int n = 0; n < distance && combatManager::ValidHex(hex); ++n)
                hex = GetAdjacentCellIndexNoArmy(hex, ECombatDirection(dir));
            if (!combatManager::ValidHex(hex) || combatManager::InInvisibleColumn(hex) ||
                !who->CanFit(hex, 0, NULL))
                continue;
            army* added = battle.AddArmy(COMBAT_DEFENDER, TCreatureType(r.creature), r.count, hex, creatureSummoned, 1);
            if (added) {
                abilities(*added);
                if (!battle.IsQuickCombat() && battle.mainWindow)
                    battle.mainWindow->combat_message(r.notice, true, false);
                --who->sMonInfo.m_numSpells;
                return;
            }
        }
    --who->sMonInfo.m_numSpells;
}

static int siteKind(const NewmapCell* cell)
{
    switch (cell->type) {
    case MYSTICAL_GARDEN: return 0;
    case WATER_WHEEL: return 1;
    case WINDMILL: return 2;
    default: return -1;
    }
}

bool harvest(NewmapCell* cell, int visitor, bool visible)
{
    if (!cell || !cell->is_trigger || cell->object_type_index < 0)
        return false;
    int id = cell->object_type_index;
    int bars = read(MithrilCache,id);
    if (!handles(onHarvest) && (!bars || visitor < 0))
        return false;
    int owner = read(SiteOwner, id) - 1;
    if (owner < -1 || owner >= kNumPlayers || visitor < -1 || visitor >= kNumPlayers)
        return false;
    Harvest e = { siteKind(cell), visitor, owner, owner >= 0 && gpGame->playerDead[owner],
        owner >= 0 && visitor >= 0 && gpGame->OnSameTeam(owner, visitor) };
    switch (e.site) {
    case 0:
        e.resource = cell->GetGardenResource();
        e.amount = cell->GardenIsFull() ? (e.resource == GOLD ? 500 : 5) : 0;
        break;
    case 1:
        e.resource = GOLD;
        e.amount = cell->get_wheel_gold();
        break;
    case 2:
        e.resource = cell->get_windmill_resource();
        e.amount = cell->get_windmill_amount();
        break;
    default: return false;
    }
    HarvestResult r = { owner };
    if (bars) {
        e.resource = 7;
        e.amount = bars;
    }
    if (!handles(onHarvest)) {
        r.owner = visitor;
        r.deliver = true;
    } else if (!emit(e, r) || (r.owner >= 0 && r.owner != owner && r.owner != visitor))
        return false;
    if (handles(onHarvest))
        store(SiteOwner, id, r.owner + 1);
    if (visitor >= 0) {
        if (e.site == 0)
            gpGame->player[visitor].MysticalGardenFlags |= 1UL << cell->GetItemId();
        else
            cell->SetCellVisited(visitor);
    }
    bool paid = false;
    if (bars > 0 && r.deliver && r.owner >= 0) {
        int now = read(Mithril,r.owner);
        store(Mithril,r.owner,now > INT_MAX-bars ? INT_MAX : now+bars);
        store(MithrilCache,id,0);
        if (e.site == 0)
            cell->SetGardenEmpty();
        else
            cell->set_windmill(cell->get_windmill_resource(),0);
        sprintf(r.notice, "The weekly delivery adds %d Mithril. Your balance is %d.",
                bars, read(Mithril,r.owner));
    } else if (r.deliver && r.owner >= 0 && e.resource >= 0 && e.resource < NUM_RESOURCES && e.amount) {
        i32& stock = gpGame->player[r.owner].resources[e.resource];
        if (stock <= INT_MAX - e.amount) {
            stock += e.amount;
            paid = true;
            if (e.site == 0)
                cell->SetGardenEmpty();
            else if (e.site == 1)
                cell->set_wheel_gold(0);
            else
                cell->set_windmill(EGameResource(e.resource), 0);
        }
    }
    if (visible && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, paid ? e.resource : -1,
                     paid ? e.amount : 0, -1, 0, -1, 0, -1, 0);
    return true;
}

static bool subject(const NewmapCell* cell, Scholar& e)
{
    e.kind = cell->GetScholarAward();
    const char* name = NULL;
    if (e.kind == const_scholar_primary_skill) {
        e.topic = cell->GetScholarPrimarySkill();
        if (e.topic < 0 || e.topic >= kNumPrimarySkills)
            return false;
        name = gStatNames[e.topic];
    } else if (e.kind == const_scholar_secondary_skill) {
        e.topic = cell->GetScholarSecondarySkill();
        if (e.topic < 0 || e.topic >= kNumSecSkills)
            return false;
        name = akSSkillTraits[e.topic].m_name;
    } else if (e.kind == const_scholar_spell) {
        e.topic = cell->GetScholarSpell();
        if (e.topic < 0 || e.topic >= kNumSpells)
            return false;
        name = akSpellTraits[e.topic].m_name;
        e.level = akSpellTraits[e.topic].m_level;
    } else {
        return false;
    }
    if (name)
        strncpy(e.name, name, sizeof(e.name) - 1);
    return true;
}

ScholarLesson scholar(hero* who, NewmapCell* cell, bool ask)
{
    if (!handles(onScholar) || who->playerOwner < 0 || !gpGame->IsHuman(who->playerOwner))
        return StandardLesson;
    Scholar e = {0};
    if (!subject(cell, e))
        return StandardLesson;
    i32& gold = gpGame->player[who->playerOwner].resources[GOLD];
    e.gold = gold;
    e.discount = discount(who);
    e.wisdom = who->SSLevel[eSecSkillWisdom];
    e.book = who->IsWieldingArtifact(eArtifactSpellbook);
    e.full = who->numSSs >= maxSkills();
    if (e.kind == const_scholar_secondary_skill)
        e.mastery = who->SSLevel[e.topic];
    if (e.kind == const_scholar_spell)
        e.known = who->is_in_spellbook(SpellID(e.topic));
    ScholarResult r = {0};
    if (!emit(e, r))
        return StandardLesson;
    int id = cell->object_type_index;
    if (id >= 0)
        store(ScholarSeen, id, read(ScholarSeen, id) | (1 << who->playerOwner));
    if (ask && r.prompt[0]) {
        NormalDialog(r.prompt, r.learn ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT, -1, -1,
                     GOLD, -r.price, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return Stay;
    }
    if (!r.learn || gold < r.price)
        return Stay;
    if (e.kind == const_scholar_primary_skill)
        who->AdjustPrimarySkill(e.topic, 1);
    else if (e.kind == const_scholar_secondary_skill) {
        if (!who->GiveSS(e.topic, 1))
            return Stay;
    } else {
        if (e.known || !e.book || e.wisdom + 2 < e.level)
            return Stay;
        who->AddSpell(SpellID(e.topic));
    }
    gold -= r.price;
    return Learned;
}

void siteHint(const NewmapCell* cell, int player, bool popup)
{
    if (!cell || !cell->is_trigger || cell->object_type_index < 0 || player < 0 || player >= kNumPlayers)
        return;
    int id = cell->object_type_index;
    if (veil() && cell->type == COVER_OF_DARKNESS) {
        CoverResult info = {0};
        if (cover(id, player, 0, popup, info) && info.hint[0])
            strcpy(gText, info.hint);
        return;
    }
    const char* suffix = NULL;
    ScholarResult r = {0};
    if (handles(onHarvest) && siteKind(cell) >= 0) {
        int owner = read(SiteOwner, id) - 1;
        if (owner >= 0 && owner < kNumPlayers && !gpGame->playerDead[owner])
            suffix = gColors[owner];
    } else if (popup && handles(onScholar) && cell->type == SCHOLAR &&
               (read(ScholarSeen, id) & (1 << player))) {
        Scholar e = {0};
        if (subject(cell, e) && emit(e, r))
            suffix = r.hint;
    }
    if (suffix && *suffix && strlen(gText) + strlen(suffix) + 4 < sizeof(gText)) {
        strcat(gText, popup ? "\n" : " - ");
        strcat(gText, suffix);
    }
}
}
