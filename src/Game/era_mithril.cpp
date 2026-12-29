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
#include "advmgr.h"
#include "era.h"
#include "era_actor.h"
#include "era_dwelling_types.h"
#include "era_charter.h"
#include "era_choice.h"
#include "era_cells.h"
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_frame.h"
#include "era_window.h"
#include "era_calendar.h"
#include "era_hooks.h"
#include "era_mithril.h"
#include "era_buttons.h"
#include "era_options.h"
#include "era_sites.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {

enum MithrilSite { Pile, Fire, Garden, Mill, Wheel, IncomeMine };
enum MithrilWork { NoOffer, BoostMine, TrainDwelling, ShapeTerrain, ChangeSpell, ChangeSkill, OpenStudies, ImproveMill,
                   ShowExits, BuildLight, Refuse };

static void takeOver(NewmapCell* cell, int site)
{
    int id = cell->object_type_index;
    if (id < 0)
        return;
    MithrilFind e = {site};
    e.amount = site == Wheel ? cell->get_wheel_gold() : site == Mill ? cell->get_windmill_amount() : 0;
    e.bonus = read(EnhancedSite, id);
    MithrilFindResult r = {0};
    if (!emit(e, r))
        return;
    store(MithrilCache, id, r.bars);
    // Script 42 replaces the resource, including on an improved mill.
    // Mills and gardens use a regular resource in the packed reward.
    // The cache holds the actual award in place of last week's resource.
    if (r.bars && site == Mill)
        cell->set_windmill(CRYSTAL, short(r.bars));
    else if (r.bars && site == Garden)
        cell->mystic_garden_info.resource = CRYSTAL;
    else if (r.doubled && site == Wheel)
        cell->set_wheel_gold(short(2 * e.amount));
    else if (r.doubled && site == Mill)
        cell->set_windmill(cell->get_windmill_resource(), short(2 * e.amount));
}

// Every Monday, the first day of the game included: all gardens, then all wheels, then all windmills.
void mithrilWeek()
{
    if (!handles(onMithrilFind))
        return;
    static const int kinds[3] = {MYSTICAL_GARDEN, WATER_WHEEL, WINDMILL};
    static const int sites[3] = {Garden, Wheel, Mill};
    for (int i = 0; i < 3; ++i) {
        type_point at(-1, 0, 0);
        NewmapCell* cell;
        while ((cell = nextObject(kinds[i], -1, at)) != NULL) {
            Uncovered bare(cell);
            takeOver(cell, sites[i]);
        }
    }
}

// Never remove a map author's message or guards. A missing custom
// record cannot establish that the pile is safe to replace either.
static bool protectedPile(const NewmapCell& cell)
{
    return cell.IsCustomized() &&
           (unsigned(cell.get_custom_index()) >= gpGame->worldMap.CustomTreasureList.size() || !plainPickup(cell));
}

// Script 42 runs for each pile and fire in WoG's shared scan. Keep the
// two intervals independent while other objects can also be replaced.
void seedMithril(NewmapCell* cell, const type_point& point, int interval[2])
{
    int id = cell->object_type_index;
    if (!handles(onMithrilFind) || id < 0 || read(MithrilCache, id))
        return;
    MithrilFind e = {0};
    if (cell->type == CAMPFIRE) {
        e.site = Fire;
        e.amount = cell->GetCampfireSize();
    } else {
        e.guarded = protectedPile(*cell);
        e.resource = cell->objectIndex;
        e.amount = cell->custom_resource_info.qty;
    }
    e.interval = interval[e.site];
    MithrilFindResult r = {0};
    if (emit(e, r)) {
        if (r.bars && (e.site == Fire || (cell->type == RESOURCE && cell->objectIndex != 7 &&
            !protectedPile(*cell) && placeMithril(cell, point, r.bars)))) {
            // A fire containing bars has the same backing resource as a
            // windmill or garden, regardless of what the map placed here.
            if (e.site == Fire)
                cell->extraInfo = (r.bars << 4) | CRYSTAL;
            store(MithrilCache, cell->object_type_index, r.bars);
        }
        interval[e.site] = r.interval;
    }
}

// The ERA resource cheat includes Mithril even without script 42.
// A full balance should not prevent the other grants.
void cheatResources(int player)
{
    if (!plugins() || cheatsDisabled() || unsigned(player) >= kNumPlayers)
        return;
    for (int i = 0; i <= NUM_RESOURCES; ++i) {
        const int bonus = i == GOLD ? CHEAT_GOLD_BONUS : CHEAT_RESOURCE_BONUS;
        const int stock = i == NUM_RESOURCES ? read(Mithril, player) : gpGame->player[player].resources[i];
        const int total = stock > INT_MAX - bonus ? INT_MAX : stock + bonus;
        if (i == NUM_RESOURCES)
            store(Mithril, player, total);
        else
            gpGame->player[player].resources[i] = total;
    }
}

int mineYield(int id, int resource, int amount)
{
    int normal = yieldOf(gpGame->minePool[id],resource,amount);
    if (!handles(onMithrilFind))
        return normal;
    MithrilFind e = {IncomeMine,resource,amount,0,read(MineBoost,id)};
    e.locked=changingMines();
    MithrilFindResult r = {0};
    if (e.bonus && emit(e,r) && r.doubled)
        return normal > INT_MAX/2 ? INT_MAX : normal*2;
    return normal;
}

void ageMines()
{
    if (!handles(onMithrilFind))
        return;
    if (!changingMines())
        for (int i=0; i<gpGame->minePool.size(); ++i) {
            int days = read(MineBoost,i);
            if (days > 0)
                store(MineBoost,i,days-1);
        }
    // Computers spend their own bars on a mine each Monday, preferring
    // gold. The same offer sets the price and duration for both players.
    if (gpGame->day != 1 || !handles(onEnhance))
        return;
    bool bought[kNumPlayers] = {false};
    for (int gold=1; gold>=0; --gold)
        for (int id=0; id<gpGame->minePool.size(); ++id) {
            const mine& site = gpGame->minePool[id];
            const int player = site.playerOwner;
            if (unsigned(player) >= kNumPlayers || gpGame->IsHuman(player) || gpGame->playerDead[player] ||
                bought[player] || unsigned(site.type) >= NUM_RESOURCES || (site.type == GOLD) != gold ||
                !read(Mithril,player) || read(MineBoost,id))
                continue;
            const type_point p(site.mapX,site.mapY,site.mapZ);
            if (!p.is_valid())
                continue;
            NewmapCell* gate = gpGame->get_cell(p);
            if (canUncover(gate) && gate->get_map_object() == MINE && gate->get_map_extraInfo() == id)
                bought[player] = enhance(gate,p,player,false);
        }
}

// The picture of the bars comes after the others.
bool showMithril(const char* text, int bars, std::vector<type_dialog_resource> pictures, bool ask)
{
    addPicture(pictures,ABANDONED,bars);
    return showPictures(text,pictures,ask);
}

bool mithrilInfo(int player)
{
    if (unsigned(player) >= kNumPlayers || !handles(onMithrilInfo))
        return false;
    MithrilInfo e = {read(Mithril,player)};
    MithrilInfoResult r = {{0}};
    if (!emit(e,r) || !r.notice[0])
        return false;
    const std::vector<type_dialog_resource> none;
    if (showMithril(r.notice,e.balance,none,r.prices[0] != 0) && r.prices[0])
        showMithril(r.prices,0,none,false);
    return true;
}

// The map still points to the underlying trigger at this step. A mine's
// boost is timed, while other enhancements are attached to a site.
void enhancedHint(const NewmapCell* cell, bool popup)
{
    if (!cell || !cell->is_trigger || !handles(onAdventureLook))
        return;
    const bool improved = cell->type == MINE ? read(MineBoost,cell->extraInfo) > 0 :
                          cell->object_type_index >= 0 && read(EnhancedSite,cell->object_type_index);
    if (!improved)
        return;
    AdventureLook e = {0};
    e.phase = LookPrefix;
    e.object = cell->type;
    e.subtype = cell->objectIndex;
    e.hero = e.city = -1;
    e.player = gpGame->GetLocalPlayerGamePos();
    e.improved = improved;
    e.locked = changingMines();
    e.popup = popup;
    e.visible = true;
    decorateMapHint(e, gText, sizeof(gText));
}

static void addSkill(std::vector<type_dialog_resource>& pictures, int skill, int mastery)
{
    addPicture(pictures,RES_SECONDARY_SKILL,(skill+1)*kNumMasteries+mastery-1);
}

void advancedStudy(NewmapCell* cell, hero* student, bool human)
{
    if (!handles(onUniversity) || !student || cell->object_type_index < 0 ||
        read(EnhancedSite,cell->object_type_index) != 2 || unsigned(student->playerOwner) >= kNumPlayers)
        return;
    type_university* school = cell->get_university();
    if (!school)
        return;
    const MemoryActor actor = MemoryActor::forHero(student->id,student->playerOwner);
    const int instance = cell->object_type_index;
    if (!actor.current())
        return;
    University e = {{0}};
    e.human = human;
    i32& gold = gpGame->player[student->playerOwner].resources[GOLD];
    e.gold = gold;
    int i;
    for (i=0; i<4; ++i)
        e.offered[i] = school->skills[i];
    for (i=0; i<28; ++i)
        e.skill[i] = student->SSLevel[i];
    UniversityResult r = {-1,-1};
    if (!emit(e,r) || r.first < 0 || e.skill[r.first] != 1 || (r.second >= 0 && e.skill[r.second] != 1))
        return;
    if (!human) {
        if (gold >= r.price) {
            gold -= r.price;
            student->SetSS(r.first,2);
        }
        return;
    }
    std::vector<type_dialog_resource> fee, lessons, learned;
    addPicture(fee,GOLD,r.price);
    if (!showPictures(r.prompt,fee,gold >= r.price) || !actor.current() || gold < r.price)
        return;
    int row = 0;
    if (r.second >= 0) {
        addSkill(lessons,r.first,2);
        addSkill(lessons,r.second,2);
        showPictures(r.choice,lessons,int(NORMAL_DIALOG_CHOOSE));
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_CHOICE_1 &&
            gpWindowManager->dialogReturn != DIALOG_RETURN_CHOICE_2)
            return;
        row = gpWindowManager->dialogReturn == DIALOG_RETURN_CHOICE_2;
    }
    const int skill = row ? r.second : r.first;
    if (!actor.current() || cell->object_type_index != instance || read(EnhancedSite,instance) != 2 ||
        student->playerOwner != giCurPlayer || student->SSLevel[skill] != 1 || gold < r.price)
        return;
    gold -= r.price;
    student->SetSS(skill,2);
    addSkill(learned,skill,2);
    showPictures(r.lesson[row],learned,false);
}

static hero* neighbour(const type_point& point, int player)
{
    for (int i=0; i<kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->playerOwner == player && who->id == i && who->mapZ == point.z &&
            abs(who->mapX-point.x) <= 1 && abs(who->mapY-point.y) <= 1)
            return who;
    }
    return NULL;
}

static bool revealExits(const type_point& p, int kind, int subtype, int player, bool visible)
{
    const int exitType = kind == LITH_TWOWAY ? LITH_TWOWAY : LITH_ONEWAY_EXIT;
    bool found = false;
    type_point at(-1,0,0);
    while (nextObject(exitType,subtype,at)) {
        if (kind == LITH_TWOWAY && at.x == p.x && at.y == p.y && at.z == p.z)
            continue;
        gpGame->SetVisibility(at.x,at.y,at.z,player,2,false);
        found = true;
        if (visible)
            gpAdvManager->showPlace(at,1500);
    }
    if (visible && found)
        gpAdvManager->showPlace(p,10);
    return found;
}

// The original asks for nothing but that the square left of the shipyard's entrance is no entrance.
//
//     L L S S
//     L L * S      *: the entrance, L: the lighthouse, S: the shipyard
static bool canBuild(const type_point& point)
{
    return point.x > 0 && hasTemplate(LIGHTHOUSE,0) &&
           !gpGame->worldMap.cell(point.x-1,point.y,point.z)->cell_is_trigger();
}

static bool lighthouse(const type_point& point, int player)
{
    mine light;
    light.type = mine::MINE_TYPE_LIGHTHOUSE;
    light.mapX = (unsigned char)(point.x-1);
    light.mapY = (unsigned char)point.y;
    light.mapZ = (unsigned char)point.z;
    int index = gpGame->minePool.size();
    gpGame->minePool.push_back(light);
    const int before = gpGame->worldMap.Objects.size();
    gpGame->InsertObject(light.mapX,light.mapY,light.mapZ,LIGHTHOUSE,0,index);
    if (gpGame->worldMap.Objects.size() == before) {
        gpGame->minePool.pop_back();
        return false;
    }
    gpGame->ClaimMine(index,player,const_normal_action);
    return true;
}

// Two patches of ground with their lower right corners in front of the town. They cover its entrance T,
// so sieges take place on this ground, and so do battles around the town.
//
//        . . T . .              . . T . .
//        . . . . .              . . . . 1 2     Magic Plains and Cursed Ground, which are larger
//        . . 1 2 .              . . . . . .
static bool shapeTerrain(const type_point& p, int kind)
{
    const bool large = kind == MAGIC_PLAINS || kind == CURSED_GROUND;
    const int before = gpGame->worldMap.Objects.size();
    for (int i = 0; i < 2; ++i)
        gpGame->InsertObject(p.x+(large ? 2 : 0)+i,p.y+(large ? 1 : 2),p.z,TAdventureObjectType(kind),0,0);
    return gpGame->worldMap.Objects.size() > before;
}

static bool surveyDwelling(const generator& home, Enhance& e)
{
    e.current = home.type[0];
    e.subtype = home.genType;
    if (!unitAvailable(e.current))
        return false;
    e.target = UpgradedCreatureType(home.type[0]);
    if (!unitAvailable(e.target) || e.target == e.current)
        return false;
    const TCreatureTypeTraits& next = akCreatureTypeTraits[e.target];
    if (next.level != akCreatureTypeTraits[e.current].level ||
        (unitAvailable(eCreatureBloodDragon) && next.baseFightValue >= akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue))
        return false;
    int i;
    for (i=1; i<4; ++i) {
        if (home.type[i] == e.target)
            return false;
        // A four-bar Conflux offer covers all four dwellings.
        if (e.object == CREATURE_GENERATOR_4 &&
            (!unitAvailable(home.type[i]) || !unitAvailable(UpgradedCreatureType(home.type[i])) ||
             UpgradedCreatureType(home.type[i]) == home.type[i]))
            return false;
    }
    e.level = next.level;
    for (i=0; i<197; ++i)
        if (unitAvailable(i) && UpgradedCreatureType(TCreatureType(i)) == e.current)
            e.evolved = true;
    e.options = 1;
    return true;
}

static void label(Enhance& e, const char* name)
{
    if (name)
        strncpy(e.name,name,sizeof(e.name)-1);
}

// Fills the event for a place whose visitor was taken off.
static bool survey(const NewmapCell* cell, const type_point& p, int player, Enhance& e, int offers[kNumSpells])
{
    if (!cell->is_trigger || cell->object_type_index < 0)
        return false;
    const int index = cell->object_type_index;
    const int id = cell->extraInfo;
    int owner = -1;
    e.object = cell->type;
    e.subtype = cell->objectIndex;
    e.existing = read(EnhancedSite,index) > 0;
    const hero* guest = neighbour(p,player);
    const bool beside = guest != NULL;
    int i;
    switch (e.object) {
    case MINE:
        if (id < 0 || id >= gpGame->minePool.size())
            return false;
        e.current = gpGame->minePool[id].type;
        owner = gpGame->minePool[id].playerOwner;
        e.existing = read(MineBoost,id) > 0;
        if (e.current >= 0 && e.current < NUM_RESOURCES)
            label(e,gMineDescriptions[e.current]);
        break;
    case TOWN:
        if (id < 0 || id >= gpGame->townPool.size())
            return false;
        owner = gpGame->GetTown(id)->playerOwner;
        label(e,gpGame->GetTown(id)->cName.c_str());
        break;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
        if (id < 0 || id >= gpGame->generatorPool.size() || !surveyDwelling(gpGame->generatorPool[id],e))
            return false;
        owner = gpGame->generatorPool[id].get_owner();
        if (e.object == CREATURE_GENERATOR_1)
            label(e,dwellingName(CREATURE_GENERATOR_1, e.subtype));
        break;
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
            e.allowed[i] = akSpellTraits[i].m_level == e.level &&
                           !gpGame->m_spellDisabledInfo[i] && !optionBan(i);
        break;
    case LITH_ONEWAY_ENTRANCE: case LITH_TWOWAY:
        // The name of the active hero, who need not be the one beside the monolith.
        if (gpGame->GetCurrHeroId() >= 0)
            guest = gpGame->GetCurrHero();
        if (guest) {
            label(e,guest->name);
            e.female = !guest->IsMale();
        }
        break;
    case UNIVERSITY: case WINDMILL: case WATER_WHEEL:
        break;
    default: return false;
    }
    e.owned = owner == player;
    e.allied = unsigned(owner) < kNumPlayers && (e.owned || gpGame->OnSameTeam(owner,player));
    e.nearHero = beside;
    // Keep an offer stable across previews. Only this object's completed
    // purchases change its next skill or spell.
    if (e.visited)
        e.roll = int(scriptSeed() + unsigned(index)*0x9E3779B9U + read(ChangedOffer,index));
    return true;
}

static int terrainRow(const EnhanceResult& r)
{
    const char* labels[10];
    int rows = 0;
    while (rows < 10 && r.choices[rows][0]) {
        labels[rows] = r.choices[rows];
        ++rows;
    }
    // The last row, which changes nothing, is marked at first.
    return askRadio(r.title,labels,rows,rows-1);
}

static bool improve(NewmapCell* cell, const type_point& p, int player, const Enhance& e, const EnhanceResult& r,
                  const int* offers, bool visible)
{
    const int index = cell->object_type_index;
    const int id = cell->extraInfo;
    switch (r.action) {
    case BoostMine:
        if (e.object != MINE || r.value != 7)
            return false;
        store(MineBoost,id,r.value);
        return true;
    case TrainDwelling: {
        if (e.object != CREATURE_GENERATOR_1 && e.object != CREATURE_GENERATOR_4)
            return false;
        generator& home = gpGame->generatorPool[id];
        home.remove_bonus();
        for (int i=0; i<(e.object == CREATURE_GENERATOR_4 ? 4 : 1); ++i) {
            if (!unitAvailable(home.type[i]))
                continue;
            TCreatureType next = UpgradedCreatureType(home.type[i]);
            if (unitAvailable(next))
                home.type[i] = next;
        }
        home.update_bonus();
        return true;
    }
    case ShapeTerrain:
        if (e.object != TOWN || !hasTemplate(TAdventureObjectType(r.value),0))
            return false;
        return shapeTerrain(p,r.value);
    case ChangeSpell: case ChangeSkill:
        if (r.action == ChangeSpell) {
            if (e.object < SHRINE1 || e.object > SHRINE3 || unsigned(r.value) >= kNumSpells ||
                !e.allowed[r.value] || r.value == e.current || r.value == eSpellTitansLightningBolt)
                return false;
            cell->shrine_info.spell = SpellID(r.value);
        } else {
            if (e.object != WITCH_HUT || r.value < 0 || r.value >= e.options)
                return false;
            cell->witch_hut_info.skill = TSecondarySkill(offers[r.value]);
        }
        store(ChangedOffer,index,(read(ChangedOffer,index)+1U) & INT_MAX);
        return true;
    case OpenStudies: case ImproveMill:
        if ((r.action == OpenStudies) != (e.object == UNIVERSITY))
            return false;
        store(EnhancedSite,index,2);
        return true;
    case ShowExits:
        if (e.object != LITH_TWOWAY && e.object != LITH_ONEWAY_ENTRANCE)
            return false;
        return revealExits(p,e.object,e.subtype,player,visible);
    case BuildLight:
        if (e.object != SHIPYARD || !canBuild(p))
            return false;
        return lighthouse(p,player);
    default: return false;
    }
}

bool enhance(NewmapCell* cell, const type_point& point, int player, bool ask, int choice)
{
    if (!handles(onEnhance) || !cell || cell->type == BOAT || unsigned(player) >= kNumPlayers)
        return false;
    const MemoryActor actor = MemoryActor::forPlayer(player);
    if (!actor.current() || !canUncover(cell))
        return false;
    const int day = gpGame->get_current_turn(), instance = cell->object_type_index;
    int offers[kNumSpells] = {0};
    Enhance e = {0};
    e.changing=changingMines();
    e.noTerrain=magicPlains();
    e.choice = ask ? -1 : choice;
    e.balance = read(Mithril,player);
    if (e.balance < 1)
        return false;
    {
        Uncovered bare(cell);
        if (!survey(cell,point,player,e,offers))
            return false;
    }
    EnhanceResult r = {0};
    if (!emit(e,r) || !r.action)
        return false;
    std::vector<type_dialog_resource> pictures;
    if (r.action == Refuse) {
        if (ask)
            showPictures(r.prompt,pictures,false);
        return true;
    }
    if (ask) {
        if (r.action == ChangeSpell && e.current >= 0)
            addPicture(pictures,RES_SPELL,e.current);
        else if (r.action == ChangeSkill)
            addSkill(pictures,e.current,1);
        // Lines 597 and 598: the question of a town has a picture only when it offers
        // nothing but the ground for one bar. That of a monolith has none.
        const int bars = r.action == ShapeTerrain ? e.balance < 3 : r.action == ShowExits ? 0 : r.price;
        if (bars)
            addPicture(pictures,ABANDONED,bars);
        const bool accepted = showPictures(r.prompt,pictures,true);
        if (!accepted)
            return true;
        if (r.action == ShapeTerrain) {
            e.choice = terrainRow(r);
            if (e.choice < 0 || !emit(e,r) || !r.action)
                return true;
        }
    }
    if (r.price <= 0 || r.price > e.balance || !actor.current() || gpGame->get_current_turn() != day ||
        (ask && player != giCurPlayer) || read(Mithril,player) != e.balance)
        return false;
    cell = gpGame->get_cell(point);
    if (!canUncover(cell) || cell->object_type_index != instance)
        return false;
    bool done;
    {
        Uncovered bare(cell);
        if (ask) {
            Enhance live = {0};
            live.choice = e.choice;
            live.balance = e.balance;
            live.changing = changingMines();
            live.noTerrain = magicPlains();
            int current[kNumSpells] = {0};
            if (!survey(cell,point,player,live,current) || memcmp(&live,&e,sizeof(e)) ||
                memcmp(current,offers,sizeof(offers)))
                return false;
        }
        store(Mithril,player,e.balance-r.price);
        done = improve(cell,point,player,e,r,offers,ask);
    }
    if (!done)
        store(Mithril,player,e.balance);
    else if (ask && (r.action == ShapeTerrain || r.action == BuildLight)) {
        gpAdvManager->CompleteDraw(true);
        gpAdvManager->UpdateScreen(0,1);
    }
    return done;
}

// A right-click must hit the entrance itself and does not look under a hero. Ctrl and a left click work on
// every square of a place and through any hero who stands there.
bool offerImprovement(NewmapCell* cell, type_point point, int player, bool right, bool control)
{
    if (!handles(onEnhance) || !cell || (!right && !control))
        return false;
    if (right) {
        // Ctrl and a right click on a two-way monolith belong to the monolith locator.
        if (!cell->is_trigger || cell->type == HERO || (control && cell->type == LITH_TWOWAY))
            return false;
    } else if (!cell->is_trigger) {
        const int index = cell->object_type_index;
        if (cell->type == NOTHING || index < 0 || index >= gpGame->worldMap.Objects.size())
            return false;
        point = gpGame->worldMap.Objects[index].get_trigger();
        if (!point.is_valid())
            return false;
        cell = gpGame->get_cell(point);
    }
    // Script 42, line 258, refreshes the resource bar after a purchase.
    int before = read(Mithril,player);
    bool handled = enhance(cell,point,player,true);
    if (before != read(Mithril,player))
        refreshMapResources();
    return handled;
}
}
