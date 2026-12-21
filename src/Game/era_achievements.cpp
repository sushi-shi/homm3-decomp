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
#include "era_sorcery.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_classes.h"
#include "era_achievements.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool eligible(const hero* who)
{
    return handles(onAchievement) && who && who->id >= 0 && who->id < kNumHeroes &&
           who->playerOwner >= 0 && who->playerOwner < kNumPlayers;
}

static int key(const hero* who, Merit kind)
{
    return who->id * 16 + kind;
}

static bool evaluate(const hero* who, Merit kind, AchievementResult& r, int gain, int roll, bool detail)
{
    if (!eligible(who) || kind < 0 || kind >= MeritCount)
        return false;
    Achievement e = {kind};
    strncpy(e.hero, who->name, sizeof(e.hero)-1);
    e.progress = read(Achievements, key(who, kind));
    e.gain = gain;
    e.human = gpGame->IsHuman(who->playerOwner);
    e.difficulty = gpGame->sSetup.difficulty;
    e.roll = roll;
    e.detail = detail;
    return emit(e, r);
}

int merit(const hero* who, Merit kind)
{
    if (!eligible(who) || !read(Achievements, key(who, kind)))
        return 0;
    AchievementResult r = {0};
    return evaluate(who, kind, r, 0, 0, false) ? r.effect : 0;
}

void achieve(hero* who, Merit kind, bool announce, int gain)
{
    AchievementResult r = {0};
    if (!evaluate(who, kind, r, gain, 0, false))
        return;
    store(Achievements, key(who, kind), r.progress);
    if (r.increase && kind == WisdomSeeker)
        who->AdjustPrimarySkill(ePriSkillKnowledge, 1);
    if (announce && r.message[0] && gpGame->IsHuman(who->playerOwner))
        NormalDialog(r.message, NORMAL_DIALOG_DEFAULT, -1, -1, RES_HERO, who->portrait,
                     -1, 0, -1, 0, -1, 0);
    if (kind == MapScholar && r.effect && Random(0, 99) < r.effect) {
        int stat = Random(0, 3);
        who->AdjustPrimarySkill(stat, 1);
        if (announce && gpGame->IsHuman(who->playerOwner))
            NormalDialog("{Scholar}\n\nAn additional skill point!", NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_ATTACK + stat, 1, -1, 0, -1, 0, -1, 0);
    }
}

bool achievements(hero* who)
{
    if (!eligible(who))
        return false;
    int page = 0;
    for (;;) {
        AchievementResult cards[6] = {{0}};
        const char* labels[8];
        const char* details[8];
        int n = 0;
        for (int i = page * 6; i < MeritCount && n < 6; ++i) {
            if (!evaluate(who, Merit(i), cards[n], 0, 0, true))
                return false;
            labels[n] = cards[n].title;
            details[n] = cards[n].message;
            ++n;
        }
        labels[n] = page == 2 ? "First page" : "Next page";
        details[n] = "Show the next group of achievements.";
        labels[n+1] = "Biography";
        details[n+1] = who->get_biography();
        sprintf(gText, "{%s}\n\nAchievements (%d/3)", who->name, page+1);
        int picked = chooseDetails(gText, labels, n+2, details);
        if (picked < 0)
            return true;
        if (picked == n)
            page = (page+1) % 3;
        else
            NormalDialog(details[picked], NORMAL_DIALOG_DEFAULT, -1, -1, RES_HERO,
                         who->portrait, -1, 0, -1, 0, -1, 0);
    }
}

int treasure(const hero* who, int gold)
{
    gold=enrich(who,-1,gold);
    if (who && handles(onCavePowers) && read(HermitWealth,who->id)>=3)
        gold = gold>3750 ? 7500 : gold*2;
    int extra = merit(who, TreasureHunter);
    if (!extra)
        return gold;
    int amount = gold + extra;
    return amount > 7500 ? 7500 : amount;
}

int extraResources(const hero* who, int type)
{
    if (!eligible(who) || !read(Achievements, key(who, Collector)))
        return 0;
    AchievementResult r = {0};
    return evaluate(who, Collector, r, 0, Random(0, 99), false) ? r.extra * (type == GOLD ? 100 : 1) : 0;
}

void inspectMine(hero* who, int type, bool announce)
{
    if (!eligible(who) || type < 0 || type >= NUM_RESOURCES)
        return;
    int gain = merit(who, Inspector) * (type == WOOD || type == ORE ? 2 : type == GOLD ? 1000 : 1);
    if (gain) {
        who->GiveResource(EGameResource(type), gain);
        if (announce && gpGame->IsHuman(who->playerOwner))
            NormalDialog("{Inspector}\n\nIdle mine production", NORMAL_DIALOG_DEFAULT, -1, -1,
                         type, gain, -1, 0, -1, 0, -1, 0);
    }
    achieve(who, Inspector, announce);
}

static Merit faction(int unit)
{
    int town = unitAvailable(unit) ? akCreatureTypeTraits[unit].townType : -1;
    return town >= 0 && town < kNumTownTypes ? Merit(Punisher + town/3) : MeritCount;
}

void defeatedMonsters(hero* who, int unit, int count, bool announce)
{
    if (!eligible(who) || faction(unit) == MeritCount)
        return;
    int value = akCreatureTypeTraits[unit].baseFightValue;
    if (count > 0 && value > 0)
        achieve(who, faction(unit), announce, count > INT_MAX/value ? INT_MAX : count*value);
}

int primaryBeforeVisit(hero* who, int object)
{
    if (!eligible(who))
        return -1;
    switch (object) {
    case ARENA: case DEFENSE_TOWER: case GARDEN_OF_REVELATION: case LIBRARY:
    case MAGIC_SCHOOL: case MERC_CAMP: case POWER_SCHOOL: case WAR_SCHOOL:
        return who->GetPrimarySkill(0) + who->GetPrimarySkill(1) +
               who->GetPrimarySkill(2) + who->GetPrimarySkill(3);
    }
    return -1;
}

void siegeWon(hero* who, bool offense, bool announce)
{
    achieve(who, offense ? Invader : Defender, announce);
}

static bool g_catapultUsed;

void battleMerits(combatManager& battle, const type_point& pos)
{
    g_catapultUsed = false;
    if (!handles(onAchievement))
        return;
    NewmapCell* tile = pos.x >= 0 && pos.x < MAP_WIDTH && pos.y >= 0 && pos.y < MAP_HEIGHT &&
        pos.z >= 0 && pos.z < gpGame->GetNumMapLevels() ? gpGame->get_cell(pos) : NULL;
    int raid = tile && tile->type == CREATURE_BANK && (tile->objectIndex < 13 || tile->objectIndex > 16)
        ? merit(battle.Heroes[0], Raider) : 0;
    int fury = tile && tile->type == MONSTER && faction(tile->objectIndex) != MeritCount ?
        merit(battle.Heroes[0], faction(tile->objectIndex)) : 0;
    for (int side = 0; side < 2; ++side) {
        int penalty = merit(battle.Heroes[1-side], Dragonbane);
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            if (a.numTroops < 1 || a.armyType < 0)
                continue;
            TCreatureTypeTraits& t = a.sMonInfo;
            int dragon = a.Is(creatureDragon) && a.Is(creatureAlive) ? penalty : 0;
            int speed = t.speed - dragon + (side ? 0 : raid);
            if (dragon && speed < 1) speed = 1;
            a.origSpeed += speed - t.speed;
            t.speed = speed;
            t.attackSkill += side ? fury : 0;
            int loss = dragon + (side ? fury : 0);
            t.defenseSkill = t.defenseSkill > loss ? t.defenseSkill-loss : 0;
        }
    }
}

static bool trigger(const hero* who, Merit kind)
{
    if (!eligible(who) || !read(Achievements, key(who, kind)))
        return false;
    AchievementResult r = {0};
    return evaluate(who, kind, r, 0, SRandom(0, 99), false) && r.trigger;
}

void nextRound(combatManager& battle)
{
    g_catapultUsed = false;
    for (int side = 0; side < 2; ++side) {
        if (!trigger(battle.Heroes[1-side], Witcher))
            continue;
        int n = 0;
        army* available[combatManager::MAX_COMBAT_ARMIES+1];
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            if (a.armyType >= 0 && a.numTroops > 0)
                available[n++] = &a;
        }
        if (n)
            available[SRandom(0, n-1)]->SetSpellInfluence(eSpellDisease, 3, eMasteryExpert, NULL);
    }
}

bool catapultBonus()
{
    if (g_catapultUsed || !trigger(gpCombatManager->Heroes[0], Invader))
        return false;
    g_catapultUsed = true;
    return true;
}

void towerHit(army* target)
{
    if (target && target->numTroops > 0 && unitAvailable(target->armyType) &&
        trigger(gpCombatManager->Heroes[1], Defender))
        target->SetSpellInfluence(eSpellPoison, target->get_spell_time(eSpellPoison)+1, eMasteryNone, NULL);
}

bool fear(army* stack)
{
    if (commanderFear(stack))
        return true;
    return stack && gpCombatManager->Heroes[stack->group] && stack->Is(creatureAlive) &&
        !stack->Is(creatureDone) && stack->sMonInfo.baseFightValue < 12000 &&
        trigger(gpCombatManager->Heroes[1 - stack->group], Slayer);
}

} // namespace Era
