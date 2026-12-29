#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "text.h"
#include "kb.h"
#include "recruit.h"
#include "era.h"
#include "era_wog_text.h"
#include "era_dwellings.h"
#include "era_options.h"
#include "era_rules.h"
#include "era_repairs.h"
#include "bridge.h"
#include "state.h"

namespace Era {
enum { FirstGod = 150, LastGod = 158, FirstHome = 80, GodKinds = 9 };

bool recruitFree(generator& home, int slot, armyGroup& group)
{
    if (unsigned(slot) >= GENERATOR_CREATURE_SLOTS || home.type[slot] == eCreatureNone ||
        home.population[slot] <= 0)
        return false;
    // Add merges into the first matching slot, even in a full army.
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (group.armies[i] == home.type[slot]) {
            if (group.numTroops[i] > INT_MAX-home.population[slot])
                return false;
            break;
        }
    if (!group.Add(home.type[slot], home.population[slot]))
        return false;
    // GEM suppresses the pickup message. Only the delivered species leaves.
    home.population[slot] = 0;
    return true;
}

// 0x760BDB. The growth sets both numbers anew.
void growDwelling(generator& home)
{
    // ERA disables DaylySG at 0x760D6D and removes the exception at
    // 0x760C56. Santa Gremlins follow ordinary weekly growth.
    short stock[GENERATOR_CREATURE_SLOTS];
    const armyGroup guards = home.guards;
    int i;
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i)
        stock[i] = home.population[i];
    home.Grow(false);
    if (!plugins())
        return;
    // GEM's "accumulate_8lv_creatures.bin" removes the exception of WoG for
    // creatures of level 8.
    if (setting(World::SettingGatherCreatures) &&
        (archRepairs() || home.type[0] < FirstGod || home.type[0] > LastGod))
        for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i)
            if (home.type[i]!=eCreatureNone && stock[i]>0)
                home.population[i] = short(min(SHRT_MAX,home.population[i]+stock[i]));
    // A changed guard template replaces the old slot, including its count.
    if (setting(World::SettingGatherGuards))
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            int& count = home.guards.numTroops[i];
            if (count > 0 && home.guards.armies[i] != eCreatureNone &&
                home.guards.armies[i] == guards.armies[i] && guards.numTroops[i] > 0)
                count += min(INT_MAX-count, guards.numTroops[i]);
        }
}

// What WoG's table (0x836EC8) keeps of each of these dwellings: the owner it
// knows, the day of the capture, and the creature that waits in a town.
enum { HomeOwner, HomeDay, HomeStock, HOME_FIELDS };
enum { OwnerBase = 2 }; // 0 is a dwelling without an entry, 1 one without an owner

static int known(int id, int what) { return read(GodsHome,id*HOME_FIELDS+what); }
static void keep(int id, int what, int value) { store(GodsHome,id*HOME_FIELDS+what,value); }

// AddDwellInfo (0x70D6C7) fills the first free row. Initially owned
// dwellings enter in map order, the others on their first visit, even
// when the visitor declines the fight. Keep the existing saved keys for
// owner, day and stock. The upper half of the keys holds the row numbers.
// Week of the last town allocation or capture, keyed separately from order.
// A transfer between two Monday turns cannot create a second recruit.
enum { HomeLimit = 1000, HomeCount = 0x800000, HomeOrder = HomeCount + 1, HomeWeek = 0x900000 };

static int stockWeek()
{
    return 1 + (gpGame->get_current_turn()-1)/7;
}

static bool recordHome(int id, int owner)
{
    if (!known(id,HomeOwner)) {
        int count = read(GodsHome,HomeCount);
        if (!count) {
            // Older saves used map order and have no row numbers.
            for (int i = 0; i < gpGame->generatorPool.size() && count < HomeLimit; ++i)
                if (known(i,HomeOwner))
                    store(GodsHome,HomeOrder+i,++count);
        }
        if (count >= HomeLimit)
            return false;
        store(GodsHome,HomeCount,count+1);
        store(GodsHome,HomeOrder+id,count+1);
    }
    keep(id,HomeOwner,owner+OwnerBase);
    return true;
}

static bool special() { return plugins() && !setting(World::SettingPlainDwellings); }

static int kindOf(const generator& home)
{
    const int kind = home.genType-FirstHome;
    return home.genClass == CREATURE_GENERATOR_1 && unsigned(kind) < GodKinds ? kind : -1;
}

// A gift transfers the unspent town offer. Neutralizing the home removes
// that offer. Only a capture by visiting a dwelling allows on-site hiring.
static bool refreshHome(int id, int owner)
{
    const int old = known(id,HomeOwner);
    if (!old)
        return recordHome(id,owner);
    if (!read(GodsHome,HomeWeek+id)) {
        // Older saves have a capture day and a stock but no week stamp.
        // Stock already on offer or a capture this week counts as supplied.
        const int day = known(id,HomeDay);
        if (known(id,HomeStock) || (day > 0 && 1+(day-1)/7 == stockWeek()))
            store(GodsHome,HomeWeek+id,stockWeek());
    }
    if (old != owner+OwnerBase) {
        keep(id,HomeOwner,owner+OwnerBase);
        keep(id,HomeDay,0);
        if (owner < 0 || old < OwnerBase)
            keep(id,HomeStock,0);
    }
    return true;
}

static void reveal(const generator& home)
{
    for (int player = 0; player < kNumPlayers; ++player)
        gpGame->SetVisibility(home.mapX,home.mapY,home.mapZ,player,1,false);
}

static void tell(Wog::Message message, int kind)
{
    NormalDialog(wogText(message),NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,FirstGod+kind);
}

// ResetDwellings (0x70F30F): the dwellings that have an owner when the map starts.
void godsStart()
{
    if (!special())
        return;
    for (int i = 0; i < gpGame->generatorPool.size(); ++i) {
        const generator& home = gpGame->generatorPool[i];
        if (home.get_owner() < 0 || home.type[0] < FirstGod || home.type[0] > LastGod)
            continue;
        if (!recordHome(i,home.get_owner()))
            return;
        keep(i,HomeDay,0);
        keep(i,HomeStock,1);
        store(GodsHome,HomeWeek+i,stockWeek());
        reveal(home);
    }
}

// DaylyCastle, in the turn of each player.
void godsMorning(int player)
{
    if (!special() || unsigned(player) >= kNumPlayers || gpGame->get_current_turn()%7 != 1)
        return;
    const int week = stockWeek();
    for (int i = 0; i < gpGame->generatorPool.size(); ++i) {
        const generator& home = gpGame->generatorPool[i];
        if (kindOf(home) < 0)
            continue;
        const int owner = home.get_owner();
        if (owner != player && !known(i,HomeOwner))
            continue;
        if (refreshHome(i,owner) && owner == player && read(GodsHome,HomeWeek+i) != week) {
            keep(i,HomeStock,1);
            store(GodsHome,HomeWeek+i,week);
        }
    }
}

// Enter2Dwelling (0x70D811).
bool godsHome(const hero* who, int id, bool human)
{
    generator& home = gpGame->generatorPool[id];
    const int kind = kindOf(home);
    if (!special() || kind < 0 || !refreshHome(id,home.get_owner()))
        return false;
    if (home.get_owner() == who->playerOwner) {
        // Computers hire here as everywhere.
        const bool captured = known(id,HomeDay) == gpGame->get_current_turn();
        if (!human || (captured && home.population[0]))
            return false;
        tell(captured ? Wog::DwellingClaimedToday :
             known(id,HomeStock) ? Wog::DwellingStocked : Wog::DwellingEmpty,kind);
        return true;
    }
    // An ally shares the existing dwelling under ordinary recruitment rules.
    if (gpGame->OnSameTeam(home.get_owner(),who->playerOwner))
        return false;
    // zdwell8.txt: three creatures of the own kind stand at 2, 4 and 6.
    home.guards.Initialize();
    for (int i = 1; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i += 2) {
        home.guards.armies[i] = TCreatureType(FirstGod+kind);
        home.guards.numTroops[i] = 1;
    }
    home.population[0] = 1;
    return false;
}

// EnterOutOfDwelling (0x70DA5C): after a capture.
void godsVisited(int id, bool human)
{
    const generator& home = gpGame->generatorPool[id];
    const int kind = kindOf(home);
    if (!special() || kind < 0 || !known(id,HomeOwner) || known(id,HomeOwner) == home.get_owner()+OwnerBase)
        return;
    keep(id,HomeOwner,home.get_owner()+OwnerBase);
    keep(id,HomeDay,gpGame->get_current_turn());
    keep(id,HomeStock,0);
    store(GodsHome,HomeWeek+id,stockWeek());
    if (home.population[0] && human)
        tell(Wog::DwellingCaptured,kind);
    // "game bug fixes extended.dll" (0x70DB3C) no longer shows the place to everybody.
}

// ProcessC2H (0x70DB80). Only the first dwelling with a creature counts, so each
// opening of the window offers one.
GodsOffer::GodsOffer(const town& city, recruitUnit& window)
    : m_id(-1), m_stock(0)
{
    static const short upgraded[GodKinds] = {13,27,41,55,69,83,97,111,131};
    if (!special() || unsigned(city.playerOwner) >= kNumPlayers || window.MonType2 == eCreatureNone)
        return;
    int kind = 0;
    while (kind < GodKinds && upgraded[kind] != window.MonType1)
        ++kind;
    if (kind == GodKinds)
        return;
    int first = HomeLimit+1;
    for (int i = 0; i < gpGame->generatorPool.size(); ++i) {
        const generator& home = gpGame->generatorPool[i];
        if (kindOf(home) != kind || !known(i,HomeOwner))
            continue;
        refreshHome(i,home.get_owner());
        if (home.get_owner() != city.playerOwner || !known(i,HomeStock))
            continue;
        const int row = read(GodsHome,HomeOrder+i);
        if (row < first) {
            first = row;
            m_id = i;
        }
    }
    if (m_id < 0)
        return;
    m_stock = short(known(m_id,HomeStock));
    window.MonType3 = TCreatureType(FirstGod+kind);
    window.available[2] = &m_stock;
    window.MonType4 = eCreatureNone;
    window.available[3] = NULL;
}

GodsOffer::~GodsOffer()
{
    if (m_id >= 0)
        keep(m_id,HomeStock,m_stock);
}
}
