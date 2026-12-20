#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static void replace(std::string& line, const char* key, const char* value)
{
    size_t index = line.find(key);
    if (index != std::string::npos)
        line.replace(index, strlen(key), value);
}

static void number(std::string& line, const char* key, int amount)
{
    char value[20];
    sprintf(value, "%d", amount);
    replace(line, key, value);
}

static int hall(const town& site)
{
    if (site.HasBuilding(HALL_CAPITOL_ID, false)) return 4;
    if (site.HasBuilding(HALL_CITY_ID, false)) return 3;
    return site.HasBuilding(HALL_TOWN_ID, false) ? 2 : 1;
}

static int workersIncome(const town& site)
{
    return *workerButton() ? read(Peons, site.id) : 0;
}

static bool specializes(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return a.m_type == eHeroAbilitySecondarySkill && a.m_skill == eSecSkillEstates;
}

static int rank(int id)
{
    if (id < 0)
        return 0;
    const hero* who = gpGame->GetHero(id);
    return who->SSLevel[eSecSkillEstates] + specializes(who);
}

static int estates(int player)
{
    if (player < 0 || !townEstates())
        return 0;
    const playerData& p = gpGame->player[player];
    int total = 0;
    for (int i = 0; i < p.numHeroes; ++i)
        total += rank(p.heroes[i]);
    for (i = 0; i < p.numTowns; ++i)
        total += rank(gpGame->GetTown(p.towns[i])->garrisonHero);
    return total;
}

int townIncome(const town& site, int base)
{
    if (!handles(onTownIncome))
        return base;
    TownIncome e = { hall(site), site.HasBuilding(HOLY_GRAIL_ID, true),
        workersIncome(site), estates(site.playerOwner), base };
    TownIncomeResult r = { 0, 100 };
    if (!emit(e, r))
        return base;
    return int((__int64(base) + r.extra) * r.percent / 100);
}

void economyHint(const hero* who, int skill)
{
    if (skill != eSecSkillEstates || who->playerOwner < 0 || !handles(onEconomyHint))
        return;
    const playerData& p = gpGame->player[who->playerOwner];
    EconomyHint e = { who->SSLevel[skill], specializes(who) };
    for (int i = 0; i < p.numTowns; ++i) {
        const town& site = *gpGame->GetTown(p.towns[i]);
        e.income += (500 << (hall(site) - 1)) + workersIncome(site);
        if (site.HasBuilding(HOLY_GRAIL_ID, true))
            e.income += 5000;
    }
    EconomyHintResult r = {0};
    if (emit(e, r) && strlen(gText) + strlen(r.details) < sizeof(gText))
        strcat(gText, r.details);
}

static armyGroup& workforce(town& site)
{
    if (!site.get_army().HasCreatures() && site.occupyingHero >= 0)
        return gpGame->GetHero(site.occupyingHero)->heroArmy;
    return site.get_army();
}

bool hireWorkers(town& site, int slot, bool confirm)
{
    if (slot < 0 || slot >= armyGroup::ARMY_GROUP_SLOT_COUNT || !handles(onWorkers))
        return false;
    armyGroup& group = workforce(site);
    TCreatureType type = group.armies[slot];
    if (!unitAvailable(type) || group.numTroops[slot] <= 0)
        return false;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[type];
    Workers e = { type, t.baseFightValue, group.numTroops[slot], workersIncome(site) };
    WorkersResult r = {0};
    if (!emit(e, r) || !r.gold || r.gold > 1000000 - e.current)
        return false;
    if (confirm) {
        std::string prompt = r.prompt;
        number(prompt, "@current@", e.current);
        number(prompt, "@num@", e.count);
        number(prompt, "@gold@", r.gold);
        replace(prompt, "@mon@", e.count == 1 ? t.m_name : t.m_plural_name);
        NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                     type, GOLD, r.gold, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    group.Dismiss(slot);
    store(Peons, site.id, e.current + r.gold);
    return true;
}

bool workers(town& site, bool popup)
{
    if (!handles(onWorkers) || site.playerOwner != giCurPlayer)
        return false;
    armyGroup& group = workforce(site);
    if (popup || !group.HasCreatures()) {
        std::string text = workerEmpty();
        number(text, "@gold@", workersIncome(site));
        NormalDialog(text.c_str(), popup ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    // Process the original group only. Emptying the garrison must not start
    // disbanding the visiting hero's army in the same click.
    bool changed = false;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT && group.HasCreatures(); ++slot)
        if (hireWorkers(site, slot, true))
            changed = true;
    return changed;
}

void treasury(town& site, int newOwner, bool visible)
{
    int former = site.playerOwner;
    if (!handles(onTreasury) || former < 0 || newOwner < 0 ||
        gpGame->OnSameTeam(former, newOwner))
        return;
    playerData& source = gpGame->player[former];
    playerData& target = gpGame->player[newOwner];
    Treasury e = { hall(site), 0, gpGame->IsHuman(newOwner), gpGame->sSetup.difficulty };
    for (int i = 0; i < source.numTowns; ++i)
        e.total += hall(*gpGame->GetTown(source.towns[i]));
    if (e.total < e.shares)
        return;
    for (i = 0; i < NUM_RESOURCES; ++i)
        e.assets[i] = source.resources[i];
    e.assets[7] = read(Mithril, former);
    TreasuryResult r = {0};
    if (!emit(e, r))
        return;
    for (i = 0; i < 8; ++i) {
        int held = i < NUM_RESOURCES ? target.resources[i] : read(Mithril, newOwner);
        if (r.take[i] > e.assets[i] || held > INT_MAX - r.take[i])
            return;
    }
    std::string line = r.message;
    replace(line, "@town@", site.cName.c_str());
    bool any = false;
    for (i = 0; i < 8; ++i) {
        if (!r.take[i])
            continue;
        any = true;
        if (i < NUM_RESOURCES) {
            source.resources[i] -= r.take[i];
            target.resources[i] += r.take[i];
        } else {
            store(Mithril, former, e.assets[i] - r.take[i]);
            store(Mithril, newOwner, read(Mithril, newOwner) + r.take[i]);
        }
        if (visible && e.human) {
            char text[128];
            sprintf(text, "\n%.80s +%d", i < NUM_RESOURCES ? gResourceNames[i] : "Mithril", r.take[i]);
            line += text;
        }
    }
    if (visible && any && e.human)
        NormalDialog(line.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

int mineLife(int width, bool underground)
{
    MineReserve e = { width, underground };
    MineReserveResult r = {0};
    if (!emit(e, r) || !r.minimum || r.maximum < r.minimum)
        return 0;
    return Random(r.minimum, r.maximum);
}

void initMines()
{
    if (!handles(onMineReserve))
        return;
    for (int i = 0; i < gpGame->minePool.size(); ++i)
        if (gpGame->minePool[i].type != mine::MINE_TYPE_LIGHTHOUSE)
            store(MineDays, i, mineLife(MAP_WIDTH, gpGame->GetNumMapLevels() > 1));
}

bool depleted(int index)
{
    return handles(onMineReserve) && read(MineDays, index) < 0;
}

void drainMines()
{
    if (!handles(onMineReserve))
        return;
    for (int i = 0; i < gpGame->minePool.size(); ++i) {
        mine& source = gpGame->minePool[i];
        if (source.playerOwner < 0 || source.type == mine::MINE_TYPE_LIGHTHOUSE)
            continue;
        int left = read(MineDays, i);
        if (left > 1) {
            store(MineDays, i, left - 1);
        } else if (left == 1) {
            store(MineDays, i, -1);
            source.playerOwner = -1;
            source.m_guards.Initialize();
            NewmapCell* cell = gpGame->worldMap.cell(source.mapX, source.mapY, source.mapZ);
            if (cell && cell->type == MINE)
                cell->Passable = false;
        }
    }
}

void mineHint(int index)
{
    if (!handles(onMineInfo) || index < 0 || index >= gpGame->minePool.size())
        return;
    const mine& source = gpGame->minePool[index];
    MineInfo e = { source.type, read(MineDays, index) };
    if (!e.remaining || (source.playerOwner < 0 && e.remaining > 0) ||
        source.type < 0 || source.type >= NUM_RESOURCES)
        return;
    MineInfoResult r = {0};
    if (emit(e, r) && strlen(gText) + strlen(r.details) < sizeof(gText))
        strcat(gText, r.details);
}
}
