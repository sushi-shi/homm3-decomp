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
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_landmarks.h"
#include "era_cave.h"
#include "era_visits.h"
#include "era_skills.h"
#include "era_ranks.h"
#include "era_sites.h"
#include "era_cells.h"
#include "era_night.h"
#include "era_options.h"
#include "advmgr.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "era_changes.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Both kinds use nine saved values per square. A trapped chest keeps
// its exact artifact IDs. A deed stores a mine ID, never a search offset.
enum { ChestNumbers = 10, ChestRolls = 9, ChestItem = 6 };

static void seedChest(ChestFill& e, const type_point& point, const std::vector<int>& mines)
{
    ChestFillResult r = {{0}};
    if (!emit(e,r))
        return;
    if (r.artifacts) {
        r.rolls[ChestItem] = siteArtifact(ArtifactClassTreasure);
        r.rolls[ChestItem+1] = siteArtifact(ArtifactClassMinor);
    }
    if (e.subtype == 5 && r.rolls[7] > 0)
        r.rolls[7] = unsigned(r.rolls[7]) <= mines.size() ? mines[r.rolls[7]-1]+1 : 0;
    for (int i = 0; i < ChestRolls; ++i)
        store(CofferSeed,tile(point)*ChestNumbers+i,r.rolls[i]);
}

static void listMines(std::vector<int>& mines)
{
    type_point at(-1, 0, 0);
    for (int id = nextMine(at); id >= 0; id = nextMine(at))
        mines.push_back(id);
}

static bool enabled(int subtype)
{
    Coffers e = {subtype};
    CoffersResult r = {0};
    return handles(onCoffers) && emit(e,r) && (subtype == 1 ? r.traps : subtype == 5 && r.scrolls);
}

// Give every New Chest on the map its contents, the last one first.
void seedChests()
{
    if (!handles(onChestFill))
        return;
    std::vector<int> mines;
    std::vector<int> candidates;
    listMines(candidates);
    for (unsigned i=0; i<candidates.size(); ++i) {
        const mine& site = gpGame->minePool[candidates[i]];
        if (site.playerOwner == -1 && unsigned(site.type) < NUM_RESOURCES && !site.m_guards.HasCreatures())
            mines.push_back(candidates[i]);
    }
    ChestFill e = {0, int(mines.size())};
    for (int id = 0; id < kNumSpells; ++id)
        if (!gpGame->m_spellDisabledInfo[id] && !optionBan(id))
            e.level[id] = akSpellTraits[id].m_level;
    for (e.subtype = 1; e.subtype <= 5; e.subtype += 4) {
        if (!enabled(e.subtype))
            continue;
        for (int z = gpGame->GetNumMapLevels(); z-- > 0;)
            for (int y = MAP_HEIGHT; y-- > 0;)
                for (int x = MAP_WIDTH; x-- > 0;) {
                    const NewmapCell* c = gpGame->worldMap.cell(x, y, z);
                    if (c->objectIndex == e.subtype && canUncover(c) &&
                        c->get_map_object() == TREASURE_CHEST && c->cell_is_trigger())
                        seedChest(e, type_point(x, y, z), mines);
                }
    }
}

// A deed can claim only its original mine. If that mine has changed
// hands or would complete the flag-all-mines objective, use the fallback.
static int findMine(int owner, int token)
{
    if (token <= 0 || unsigned(token-1) >= gpGame->minePool.size())
        return -1;
    const int id = token-1;
    const mine& subject = gpGame->minePool[id];
    if (subject.playerOwner != -1 || unsigned(subject.type) >= NUM_RESOURCES ||
        subject.m_guards.HasCreatures())
        return -1;
    std::vector<int> mines;
    listMines(mines);
    int others = 0;
    bool found = false;
    for (unsigned i=0; i<mines.size(); ++i) {
        if (mines[i] == id)
            found = true;
        if (gpGame->minePool[mines[i]].playerOwner != owner)
            ++others;
    }
    return found && others >= 2 ? id : -1;
}

static bool scrollAvailable(int spell)
{
    return unsigned(spell) < kNumSpells && spell != eSpellTitansLightningBolt &&
           !gpGame->m_spellDisabledInfo[spell] && !optionBan(spell);
}

void describeCache(AdventureCache& e, const hero& who, const NewmapCell& cell, const type_point& point)
{
    journalLessons(who.id,e.lessons);
    e.available = HERO_BACKPACK_CAPACITY - who.get_number_in_backpack(true);
    e.warfare = warfareIcon(&who);
    const int key = tile(point)*ChestNumbers;
    int i;
    for (i = 0; i < ChestRolls; ++i)
        e.rolls[i] = read(CofferSeed,key+i);
    for (i = 0; i < kNumSecSkills; ++i) {
        e.mastery[i] = who.SSLevel[i];
        strncpy(e.skillNames[i],akSSkillTraits[i].m_name,sizeof(e.skillNames[i])-1);
    }
    for (i = 0; i < 7; ++i) {
        e.upgrades[i] = -1;
        const TCreatureType unit = who.heroArmy.armies[i];
        if (!unitAvailable(unit) || who.heroArmy.numTroops[i] <= 0)
            continue;
        const int next = gpGame->get_upgraded_creature_type(unit);
        if (unitAvailable(next)) {
            e.upgrades[i] = next;
            e.prices[i] = akCreatureTypeTraits[next].cost[GOLD] - akCreatureTypeTraits[unit].cost[GOLD];
        }
    }
    e.mine = -1;
    if (cell.objectIndex != 5)
        return;
    for (i = 0; i < 5; ++i)
        if (scrollAvailable(e.rolls[2+i]))
            strncpy(e.spellNames[i],akSpellTraits[e.rolls[2+i]].m_name,sizeof(e.spellNames[i])-1);
    if (e.rolls[0] == 1)
        e.mine = findMine(who.playerOwner,e.rolls[7]);
    if (e.mine >= 0) {
        const mine& site = gpGame->minePool[e.mine];
        e.mineKind = site.type;
        e.mineIncome = unsigned(site.type) < NUM_RESOURCES ? gMineCharacteristics[site.type] : 0;
        strncpy(e.mineName,gMineDescriptions[site.type],sizeof(e.mineName)-1);
    }
}

bool checkCache(const AdventureCache& e, const Adventure& site, const AdventureChange& change,
                const hero& who, int& rows)
{
    int lessons[4];
    journalLessons(who.id,lessons);
    if (site.object != TREASURE_CHEST || (site.subtype != 1 && site.subtype != 5) || e.rolls[0] <= 0 ||
        memcmp(e.lessons,lessons,sizeof lessons))
        return false;
    const int key = tile(type_point(site.x,site.y,site.z))*ChestNumbers;
    for (int i = 0; i < ChestRolls; ++i) {
        if (e.rolls[i] != read(CofferSeed,key+i))
            return false;
        if (e.rolls[i])
            --rows;
    }
    if (change.curses && !read(ChestHex,who.id))
        ++rows;
    const int id = change.prizeId;
    const int freeSlots = HERO_BACKPACK_CAPACITY - who.get_number_in_backpack(true);
    switch (change.prize) {
    case CacheNone:
        return true;
    case CacheUpgrade:
        return unsigned(id) < 7 && change.army[id].kind == VisitUnitUnchanged && site.army[id].count > 0 &&
            who.heroArmy.armies[id] == site.army[id].unit && who.heroArmy.numTroops[id] == site.army[id].count &&
            unitAvailable(e.upgrades[id]) && gpGame->get_upgraded_creature_type(who.heroArmy.armies[id]) == e.upgrades[id];
    case CacheArtifacts:
        return site.subtype == 1 && freeSlots >= 2 && e.available >= 2 &&
            unsigned(e.rolls[ChestItem]) < kNumArtifactTypes && unsigned(e.rolls[ChestItem+1]) < kNumArtifactTypes;
    case CacheSkill:
        return unsigned(id) < kNumSecSkills && e.mastery[id] > 0 && e.mastery[id] < eMasteryExpert &&
               who.SSLevel[id] == e.mastery[id];
    case CacheMine:
        return id >= 0 && id == e.mine && id == findMine(who.playerOwner,e.rolls[7]);
    case CacheScroll:
        if (site.subtype == 5 && scrollAvailable(id) && freeSlots > 0 && e.available > 0)
            for (int spell = 2; spell <= 6; ++spell)
                if (e.rolls[spell] == id)
                    return true;
        break;
    }
    return false;
}

void consumeCache(const type_point& p, int id, int curses)
{
    const int key = tile(p)*ChestNumbers;
    for (int i = 0; i < ChestRolls; ++i)
        store(CofferSeed,key+i,0);
    if (curses)
        store(ChestHex,id,read(ChestHex,id) | curses);
}

void givePrize(hero& who, const AdventureCache& e, const AdventureChange& change)
{
    const int id = change.prizeId;
    switch (change.prize) {
    case CacheUpgrade:
        Troops::settle(who.heroArmy);
        who.heroArmy.armies[id] = TCreatureType(e.upgrades[id]);
        Troops::settle(who.heroArmy);
        break;
    case CacheArtifacts: {
        for (int i = 0; i < 2; ++i)
            who.GiveArtifact(TArtifact(e.rolls[ChestItem+i]),false,false);
        break;
    }
    case CacheSkill:
        who.SetSS(id,e.mastery[id] + 1);
        break;
    case CacheMine:
        gpGame->ClaimMine(id,who.playerOwner,const_normal_action);
        break;
    case CacheScroll:
        who.GiveArtifact(type_artifact(SpellID(id)),false,false);
        break;
    }
}

// Setup runs once per attempt. BattlePreparation releases both heroes' masks
// only after the players accept a battle result.
void applyChestCurses(combatManager& battle)
{
    if (!handles(onChestCurse))
        return;
    for (int side = 0; side < 2; ++side) {
        hero* who = battle.Heroes[side];
        if (!who || battle.iPlayer[side] < 0)
            continue;
        ChestCurse e = {read(ChestHex,who->id)};
        ChestCurseResult r = {{0}};
        if (!e.mask || !emit(e,r) || !r.duration)
            continue;
        for (int i = 0; i < 4; ++i) {
            int spell = r.spells[i];
            if (spell < eSpellFirstCombatSpell || spell >= kNumSpellsAndCreatureEffects)
                continue;
            for (int slot = 0; slot < battle.numArmies[side]; ++slot) {
                army& team = battle.Armies[side][slot];
                // Machines and towers do not breathe.
                if (team.numTroops > 0 && unitAvailable(team.armyType) &&
                    (team.armyType < 145 || team.armyType > 149))
                    team.SetSpellInfluence(spell,r.duration,TSkillMastery(1),NULL);
            }
        }
    }
}
}
