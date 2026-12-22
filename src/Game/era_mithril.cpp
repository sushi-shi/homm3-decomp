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
#include "era.h"
#include "era_charter.h"
#include "era_creatures.h"
#include "era_calendar.h"
#include "era_mithril.h"
#include "era_sites.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum MithrilSite { Pile, Fire, Garden, Mill, Wheel, IncomeMine, IncomeAI };

void refreshMill(NewmapCell* cell)
{
    if (!handles(onMithrilFind) || cell->object_type_index < 0)
        return;
    MithrilFind e = {0};
    switch (cell->type) {
    case WATER_WHEEL:
        e.site = Wheel;
        e.amount = cell->get_wheel_gold();
        break;
    case MYSTICAL_GARDEN:
        e.site = Garden;
        break;
    case WINDMILL:
        e.site = Mill;
        e.amount = cell->get_windmill_amount();
        break;
    default: return;
    }
    int id = cell->object_type_index;
    e.bonus = read(EnhancedSite,id);
    e.roll = Random(0,11);
    MithrilFindResult r = {0};
    if (!emit(e,r))
        return;
    store(MithrilCache,id,r.bars);
    if (r.doubled) {
        if (e.site == Wheel)
            cell->set_wheel_gold(short(2*e.amount));
        else if (e.site == Mill)
            cell->set_windmill(cell->get_windmill_resource(),short(2*e.amount));
    }
}

void seedMithril()
{
    if (!handles(onMithrilFind))
        return;
    int interval[2] = {0};
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                type_point p(x,y,z);
                NewmapCell* cell = gpGame->get_cell(p);
                int id = cell->object_type_index;
                if (!cell->is_trigger || id<0)
                    continue;
                if (cell->type != CAMPFIRE && cell->type != RESOURCE) {
                    refreshMill(cell);
                    continue;
                }
                if (read(MithrilCache,id))
                    continue;
                MithrilFind e = {0};
                if (cell->type == CAMPFIRE) {
                    e.site = Fire;
                    e.amount = cell->GetCampfireSize();
                } else {
                    if (cell->IsCustomized())
                        continue;
                    e.resource = cell->objectIndex;
                    e.amount = cell->extraInfo;
                }
                e.interval = interval[e.site];
                if (!e.interval)
                    e.roll = Random(0,35);
                MithrilFindResult r = {0};
                if (emit(e,r)) {
                    if (r.bars && (e.site == Fire || replaceSite(cell,p,RESOURCE,CRYSTAL,r.bars)))
                        store(MithrilCache,id,r.bars);
                    interval[e.site] = r.interval;
                }
            }
}

void mithrilMorning(int player)
{
    if (!handles(onMithrilFind) || gpGame->IsHuman(player))
        return;
    MithrilFind e = {IncomeAI,0,read(Mithril,player)};
    MithrilFindResult r = {0};
    if (e.amount && emit(e,r)) {
        long& stock = gpGame->player[player].resources[GOLD];
        stock = stock > INT_MAX-r.gold ? INT_MAX : stock+r.gold;
    }
}

int mineYield(int id, int resource, int amount)
{
    int normal = production(resource,amount);
    if (!handles(onMithrilFind))
        return normal;
    MithrilFind e = {IncomeMine,resource,amount,0,0,read(MineBoost,id)};
    e.locked=changingMines();
    MithrilFindResult r = {0};
    if (e.bonus && emit(e,r) && r.doubled)
        return normal*2;
    return normal;
}

void ageMines()
{
    if (handles(onMithrilFind) && !changingMines())
        for (int i=0; i<gpGame->minePool.size(); ++i) {
            int days = read(MineBoost,i);
            if (days > 0)
                store(MineBoost,i,days-1);
        }
}

bool mithrilInfo(int player)
{
    if (!handles(onEnhance) || unsigned(player) >= kNumPlayers)
        return false;
    sprintf(gText,"{Mithril}\n\nYou have %d bars. Right-click a building's entrance to see available improvements.",
            read(Mithril,player));
    NormalDialog(gText,NORMAL_DIALOG_POPUP,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return true;
}

void enhancedHint(const NewmapCell* cell)
{
    if (!handles(onEnhance) || !cell || !cell->is_trigger || strlen(gText)+50 >= sizeof(gText))
        return;
    if (cell->type == MINE) {
        int days = read(MineBoost,cell->extraInfo);
        if (days > 0)
            sprintf(gText+strlen(gText), " (Mithril, %d days)", days);
    } else if (cell->object_type_index >= 0 && read(EnhancedSite,cell->object_type_index))
        strcat(gText, " (Enhanced)");
}

int siegeTerrain(int town, int original)
{
    int value = handles(onEnhance) ? read(TownTerrain,town) : 0;
    return value ? value : original;
}

void advancedStudy(NewmapCell* cell, hero* student, bool human)
{
    if (!handles(onUniversity) || !student || cell->object_type_index < 0 ||
        !read(EnhancedSite,cell->object_type_index) || unsigned(student->playerOwner) >= kNumPlayers)
        return;
    type_university* school = cell->get_university();
    if (!school)
        return;
    University e = {{0}};
    e.human = human;
    long& gold = gpGame->player[student->playerOwner].resources[GOLD];
    e.gold = gold;
    int i;
    for (i=0; i<4; ++i)
        e.offered[i] = school->skills[i];
    for (i=0; i<28; ++i)
        e.skill[i] = student->SSLevel[i];
    UniversityResult r = {-1,-1};
    if (!emit(e,r) || r.first < 0 || e.skill[r.first] != 1 || (r.second >= 0 && e.skill[r.second] != 1))
        return;
    int skill = r.first;
    if (human) {
        if (gold < r.price) {
            NormalDialog(r.prompt,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
            return;
        }
        const char* names[2] = {akSSkillTraits[r.first].m_name, NULL};
        if (r.second >= 0)
            names[1] = akSSkillTraits[r.second].m_name;
        int choice = choose(r.prompt,names,r.second < 0 ? 1 : 2);
        if (choice < 0)
            return;
        if (choice)
            skill = r.second;
        gold -= r.price;
    } else if (r.second >= 0)
        student->SetSS(r.second,2);
    student->SetSS(skill,2);
}

static bool adjacent(const type_point& point, int player)
{
    for (int i=0; i<kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner == player && who->id == i && who->mapZ == point.z &&
            abs(who->mapX-point.x) <= 1 && abs(who->mapY-point.y) <= 1)
            return true;
    }
    return false;
}

static void revealExits(const type_point& p, int kind, int subtype, int player)
{
    int exitType = kind == LITH_TWOWAY ? LITH_TWOWAY : LITH_ONEWAY_EXIT;
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                NewmapCell* other = gpGame->worldMap.cell(x,y,z);
                if (other->get_map_object() == exitType && other->objectIndex == subtype &&
                    other->cell_is_trigger() && (x!=p.x || y!=p.y || z!=p.z))
                    gpGame->SetVisibility(x,y,z,player,2,false);
            }
}

static bool canBuild(const type_point& point)
{
    if (!point.x || gpGame->minePool.size() >= 255 || !hasTemplate(LIGHTHOUSE,0))
        return false;
    NewmapCell* other = gpGame->worldMap.cell(point.x-1,point.y,point.z);
    return !other->is_trigger && (other->type == SHIPYARD ||
           (other->type == NOTHING && other->Passable && !other->IsBlocked));
}

static bool lighthouse(const type_point& point, int player)
{
    if (!canBuild(point))
        return false;
    mine light;
    light.type = mine::MINE_TYPE_LIGHTHOUSE;
    light.mapX = (unsigned char)(point.x-1);
    light.mapY = (unsigned char)point.y;
    light.mapZ = (unsigned char)point.z;
    int index = gpGame->minePool.size();
    gpGame->minePool.push_back(light);
    gpGame->InsertObject(light.mapX,light.mapY,light.mapZ,LIGHTHOUSE,0,index);
    gpGame->ClaimMine(index,player,const_normal_action);
    return true;
}

static int terrainMenu(const EnhanceResult& r)
{
    const char* labels[8];
    int i;
    for (i=0; i<7; ++i)
        labels[i] = r.choices[i];
    labels[7] = "More...";
    int result = choose(r.prompt,labels,r.choices[7][0] ? 8 : 7);
    if (result != 7)
        return result;
    labels[0] = r.choices[7];
    labels[1] = r.choices[8];
    result = choose(r.prompt,labels,2);
    return result < 0 ? -1 : 7+result;
}

static bool improve(NewmapCell* cell, const type_point& p, int player, bool ask, int choice)
{
    if (!cell->is_trigger || cell->object_type_index < 0)
        return false;
    int index = cell->object_type_index;
    int id = cell->extraInfo;
    int owner = -1;
    int offers[kNumSpells];
    Enhance e = {cell->type,cell->objectIndex};
    e.changing=changingMines();
    e.noTerrain=magicPlains();
    e.choice = choice;
    e.balance = read(Mithril,player);
    if (e.balance < 1)
        return false;
    e.existing = read(EnhancedSite,index) > 0;
    int i;
    switch (e.object) {
    case MINE:
        if (id < 0 || id >= gpGame->minePool.size())
            return false;
        e.current = gpGame->minePool[id].type;
        owner = gpGame->minePool[id].playerOwner;
        e.existing = read(MineBoost,id) > 0;
        break;
    case TOWN:
        if (id < 0 || id >= gpGame->townPool.size())
            return false;
        owner = gpGame->GetTown(id)->playerOwner;
        break;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4: {
        if (id < 0 || id >= gpGame->generatorPool.size())
            return false;
        generator& home = gpGame->generatorPool[id];
        owner = home.get_owner();
        e.current = home.type[0];
        e.subtype = home.genType;
        if (!unitAvailable(e.current))
            return false;
        int target = UpgradedCreatureType(home.type[0]);
        if (!unitAvailable(target) || target == e.current)
            return false;
        const TCreatureTypeTraits& next = akCreatureTypeTraits[target];
        if (next.level != akCreatureTypeTraits[e.current].level ||
            (unitAvailable(eCreatureBloodDragon) && next.baseFightValue >= akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue))
            return false;
        for (i=1; i<4; ++i)
            if (home.type[i] == target)
                return false;
        e.level = next.level+1;
        e.evolved = gpGame->get_base_creature_type(home.type[0]) >= 0;
        e.options = 1;
        break;
    }
    case SHIPYARD:
        owner = cell->shipyard_info.owner;
        e.existing = !canBuild(p);
        break;
    case WITCH_HUT:
        e.current = cell->get_witch_skill();
        e.visited = cell->PlayerKnowsCell(player);
        for (i=0; i<kNumSecSkills; ++i)
            if (i != e.current && !gpGame->m_ssDisabled[i])
                offers[e.options++] = i;
        break;
    case SHRINE1: case SHRINE2: case SHRINE3:
        e.level = e.object-SHRINE1+1;
        if (e.object == SHRINE1)
            e.level += e.subtype;
        e.current = cell->GetShrineSpell();
        e.visited = cell->PlayerKnowsCell(player);
        for (i=0; i<kNumSpells; ++i)
            if (i != e.current && !gpGame->m_spellDisabledInfo[i] && akSpellTraits[i].m_level == e.level)
                offers[e.options++] = i;
        break;
    case LITH_ONEWAY_ENTRANCE: case LITH_TWOWAY: case UNIVERSITY: case WINDMILL: case WATER_WHEEL:
        break;
    default: return false;
    }
    e.owned = owner == player;
    e.allied = unsigned(owner) < kNumPlayers && (e.owned || gpGame->OnSameTeam(owner,player));
    e.nearHero = adjacent(p,player);
    if (e.visited) {
        if (!read(ScriptSeed,0))
            store(ScriptSeed,0,Random(11,55));
        unsigned seed = read(ScriptSeed,0);
        unsigned value = seed*255*(p.x ? p.x : 255)*255*(p.y ? p.y : 255) +
                         (p.z ? p.z : seed) + read(ChangedOffer,index);
        e.roll = int(value);
    }
    EnhanceResult r = {0};
    if (!emit(e,r) || !r.action)
        return false;
    if (ask && r.action == 3 && e.object == TOWN) {
        e.choice = terrainMenu(r);
        if (e.choice < 0 || !emit(e,r))
            return true;
    } else if (ask) {
        NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return true;
    }
    if (r.price <= 0 || r.price > e.balance)
        return false;
    if (r.action == 1 && e.object == MINE && e.allied && r.value == 7) {
        store(MineBoost,id,r.value);
    } else if (r.action == 2 && (e.object == CREATURE_GENERATOR_1 || e.object == CREATURE_GENERATOR_4) && e.allied) {
        generator& home = gpGame->generatorPool[id];
        home.remove_bonus();
        for (i=0; i<(e.object == CREATURE_GENERATOR_4 ? 4 : 1); ++i) {
            if (!unitAvailable(home.type[i]))
                continue;
            TCreatureType next = UpgradedCreatureType(home.type[i]);
            if (unitAvailable(next))
                home.type[i] = next;
        }
        home.update_bonus();
    } else if (r.action == 3 && e.object == TOWN && e.owned) {
        switch (r.value) {
        case MAGIC_PLAINS: case CURSED_GROUND: case HOLY_GROUND: case EVIL_FOG: case CLOVER_FIELD_2:
        case LUCID_POOLS: case FIERY_FIELDS: case ROCKLANDS: case MAGIC_CLOUDS:
            store(TownTerrain,id,r.value);
            break;
        default: return false;
        }
    } else if (r.action == 9 && e.object == SHIPYARD && e.owned) {
        if (!lighthouse(p,player))
            return false;
    } else if (!e.nearHero) {
        return false;
    } else if (r.value >= 0 && r.value < e.options && e.visited &&
               ((r.action == 4 && e.object >= SHRINE1 && e.object <= SHRINE3) ||
                (r.action == 5 && e.object == WITCH_HUT))) {
        if (r.action == 4)
            cell->shrine_info.spell = SpellID(offers[r.value]);
        else
            cell->witch_hut_info.skill = TSecondarySkill(offers[r.value]);
        store(ChangedOffer,index,(read(ChangedOffer,index)+1U) & INT_MAX);
    } else if ((r.action == 6 && e.object == UNIVERSITY) ||
               (r.action == 7 && (e.object == WINDMILL || e.object == WATER_WHEEL))) {
        store(EnhancedSite,index,2);
    } else if (r.action == 8 && (e.object == LITH_TWOWAY || e.object == LITH_ONEWAY_ENTRANCE)) {
        revealExits(p,e.object,e.subtype,player);
    } else {
        return false;
    }
    store(Mithril,player,e.balance-r.price);
    return true;
}

bool enhance(NewmapCell* cell, const type_point& point, int player, bool ask, int choice)
{
    if (!handles(onEnhance) || !cell || unsigned(player) >= kNumPlayers)
        return false;
    hero* covering = NULL;
    if (cell->type == HERO && unsigned(cell->extraInfo) < kNumHeroes) {
        covering = gpGame->GetHero(THeroID(cell->extraInfo));
        if (covering->playerOwner != player)
            return false;
        covering->restore_cell();
    }
    bool result = improve(cell,point,player,ask,choice);
    if (covering)
        covering->obscure_cell();
    return result;
}
}
