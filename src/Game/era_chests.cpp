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
#include "era_skills.h"
#include "era_ranks.h"
#include "era_sites.h"
#include "era_night.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

void seedChest(NewmapCell* cell, const type_point& point)
{
    int key = tile(point);
    Coffers e = {cell->objectIndex ? cell->objectIndex : read(Coffer,key)};
    CoffersResult r = {0};
    if (!emit(e,r) || !((e.subtype == 1 && r.traps) || (e.subtype == 5 && r.scrolls)))
        return;
    store(Coffer,key,e.subtype);
    for (int i = 0; i < 5; ++i) {
        unsigned a = roll16();
        unsigned b = roll16();
        store(CofferSeed,key*8+i,(int)(a | (b << 16)));
    }
    if (e.subtype == 1 && !(point.x%4) && !(point.y%4)) {
        store(CofferSeed,key*8+5,1+randomArtifact(ArtifactClassMinor,false));
        store(CofferSeed,key*8+6,1+randomArtifact(ArtifactClassMajor,false));
    }
}

// Scan in the map's object order, wrapping once. A lighthouse is in the
// mine pool, but a deed always grants a producing mine.
static int findMine(int owner, int roll)
{
    int total = 0, unowned = 0;
    std::vector<int> mines;
    int i;
    for (i = 0; i < gpGame->minePool.size(); ++i) {
        mine& m = gpGame->minePool[i];
        if (m.type < 0 || m.type >= NUM_RESOURCES)
            continue;
        mines.push_back(i);
        ++total;
        if (m.playerOwner != owner)
            ++unowned;
    }
    if (unowned < 2)
        return -1;
    for (i = 0; i < total; ++i) {
        int id = mines[(i + roll)%total];
        mine& m = gpGame->minePool[id];
        if (m.playerOwner == -1 && !m.m_guards.HasCreatures())
            return id;
    }
    return -1;
}

static int scrollAt(int level, int roll)
{
    int pool[kNumSpells], count = 0;
    for (int i = 0; i < kNumSpells; ++i)
        if (!gpGame->m_spellDisabledInfo[i] && akSpellTraits[i].m_level == level)
            pool[count++] = i;
    return count ? pool[roll%count] : eSpellMagicBolt;
}

static bool grant(hero* who, const Chest& e, const ChestResult& r, int selection)
{
    const ChestReward& item = r.rewards[selection];
    int id = item.id, amount = item.amount;
    long* resources = gpGame->player[who->playerOwner].resources;
    int gold = r.gold;
    switch (item.kind) {
    case 1:
        gold += amount;
        break;
    case 2:
        if (unsigned(id) >= 7 || e.upgrades[id] != amount || !unitAvailable(amount))
            return false;
        syncRanks(who->heroArmy);
        who->heroArmy.armies[id] = TCreatureType(amount);
        syncRanks(who->heroArmy);
        break;
    case 3:
        if (unsigned(id) >= GOLD)
            return false;
        if (resources[id] <= INT_MAX-amount)
            resources[id] += amount;
        break;
    case 4:
        if (unsigned(id) >= 4 || amount > 2)
            return false;
        if (who->GetPrimarySkill(id) <= 99-amount)
            who->AdjustPrimarySkill(id,amount);
        break;
    case 5: {
        if (e.items[0] < 0 || e.items[1] < 0 || who->get_number_in_backpack(true) > HERO_BACKPACK_CAPACITY-2)
            return false;
        for (int i = 0; i < 2; ++i)
            who->GiveArtifact(TArtifact(e.items[i]),false,false);
        break;
    }
    case 6:
        if (unsigned(id) >= kNumSecSkills || amount > 3 || amount != e.mastery[id]+1 || !e.mastery[id])
            return false;
        who->SetSS(id,amount);
        break;
    case 7:
        if (e.mine < 0 || id != e.mine)
            return false;
        gpGame->ClaimMine(id,who->playerOwner,const_normal_action);
        break;
    case 8:
        if (unsigned(id) >= kNumSpells ||
            !who->GiveArtifact(type_artifact(SpellID(id)),false,false))
            return false;
        break;
    case 9:
        who->mana = short(who->mana > SHRT_MAX-amount ? SHRT_MAX : who->mana+amount);
        break;
    case 10:
        who->GiveExperience(amount,true,e.human != 0);
        break;
    default:
        return false;
    }
    if (resources[GOLD] <= INT_MAX-gold)
        resources[GOLD] += gold;
    if (r.curses)
        store(ChestHex,who->id,read(ChestHex,who->id) | r.curses);
    return true;
}

bool openChest(hero* who, NewmapCell* cell, const type_point& point, bool human)
{
    if (!who || unsigned(who->playerOwner) >= kNumPlayers)
        return false;
    int key = tile(point);
    int kind = read(Coffer,key);
    int stone = kind ? kind : cell->objectIndex;
    if (stone >= 7 && stone <= 10) {
        store(Coffer,key,0);
        return commanderVisit(who,PowerStone,NULL,stone,human);
    }
    if (!handles(onChest))
        return false;
    if (!kind && (cell->objectIndex == 1 || cell->objectIndex == 5)) {
        seedChest(cell,point);
        kind = read(Coffer,key);
    }
    if (kind != 1 && kind != 5)
        return false;
    Chest e = {kind, point.x, point.y, human, who->Level, read(HermitWealth,who->id) >= 3};
    e.warfare = warfareIcon(who);
    int i;
    for (i = 0; i < kNumSecSkills; ++i)
        e.mastery[i] = who->SSLevel[i];
    for (i = 0; i < 5; ++i) {
        unsigned bits = read(CofferSeed,key*8+i);
        e.roll[i*2] = bits & 65535;
        e.roll[i*2+1] = bits >> 16;
    }
    for (i = 0; i < 7; ++i) {
        readCompany(e.troops[i],who,i);
        int next = e.upgrades[i] = hillFort(e.troops[i].unit);
        if (unitAvailable(next))
            e.prices[i] = akCreatureTypeTraits[next].cost[GOLD];
    }
    for (i = 0; i < 2; ++i) {
        int artifact = read(CofferSeed,key*8+5+i)-1;
        e.items[i] = unsigned(artifact) < kNumArtifacts ? artifact : -1;
    }
    e.mine = -1;
    if (kind == 5) {
        for (i = 0; i < 5; ++i)
            e.spells[i] = scrollAt(i+1,e.roll[i+3]);
        e.mine = findMine(who->playerOwner,e.roll[8]);
    }
    ChestResult r = {{{0}}};
    if (!emit(e,r) || !r.rewards[0].kind)
        return false;
    int selection = r.defaultChoice;
    if (human && r.rewards[1].kind) {
        const char* labels[] = {r.rewards[0].label,r.rewards[1].label};
        selection = choose(r.prompt,labels,2);
        if (selection < 0)
            selection = 0;
    }
    bool given = grant(who,e,r,selection);
    if (!given && r.rewards[1].kind)
        given = grant(who,e,r,1-selection);
    if (given && human && !r.rewards[1].kind)
        NormalDialog(r.prompt,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    store(Coffer,key,0);
    for (i = 0; i < 7; ++i)
        store(CofferSeed,key*8+i,0);
    return given;
}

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
                if (team.numTroops > 0 && unitAvailable(team.armyType))
                    team.SetSpellInfluence(spell,r.duration,TSkillMastery(1),NULL);
            }
        }
    }
}
}
