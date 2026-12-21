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
#include "era_randomizer.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

void startingSkills(hero* who)
{
    if (!handles(onStartSkills) || who->id < 0 || who->id >= kNumHeroes)
        return;
    const THeroSpecificAbility& specialty = akHeroSpecificAbilities[who->id];
    int type = specialty.m_type;
    int subject = specialty.m_subject;
    int creature = type == eHeroAbilityCreatureUpgrade ? specialty.m_upgradeResult : subject;
    StartSkills e = { who->id, who->hero_class / 2, type, subject, creature };
    if (type == eHeroAbilitySpell && subject >= 0 && subject < kNumSpells)
        e.schools = akSpellTraits[subject].m_school;
    if (creature >= 0 && creature < kNumCreatureAndSiegeWeaponTypes) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[creature];
        e.attack = t.attackSkill;
        e.defense = t.defenseSkill;
        e.ranged = (t.attributes & creatureShootingArmy) != 0;
    }
    e.first = Random(0, 8);
    e.second = Random(0, 8);
    e.branch = Random(0, 2);
    e.auxiliary = Random(0, 1);
    StartSkillsResult r = { -1, -1 };
    if (!emit(e, r) || r.first < 0 || r.second < 0)
        return;
    who->numSSs = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    who->GiveSS(r.first, 1);
    who->GiveSS(r.second, 1);
    if (r.book && !who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(eArtifactSpellbook, false, false);
}

void varyTown(town& site)
{
    if (!handles(onTownBan) || site.townType < 0 || site.townType >= kNumTownTypes)
        return;
    __int64 disabled = 0;
    int i;
    for (i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (!site.is_legal_building(type_building_id(i)))
            disabled |= bitNumber[i];
    for (i = 0; i < 3; ++i) {
        TownBan e = { site.playerOwner >= 0 && gpGame->IsHuman(site.playerOwner),
                      gpGame->sSetup.difficulty, site.townType, Random(0, 999), Random(0, 8) };
        TownBanResult r = { -1 };
        if (emit(e, r) && r.building >= 0 && r.building < MAX_BUILDING_TYPE)
            disabled |= bitNumber[r.building];
    }
    site.set_legal_buildings(disabled);
}

static void defend(mine& site)
{
    if (site.type < 0 || site.type >= NUM_RESOURCES || site.is_abandoned)
        return;
    MineGuard e = { site.type, Random(0, 999), MAP_WIDTH, gpGame->GetNumMapLevels(), Random(0, 1) };
    MineGuardResult r = { { -1, -1, -1 } };
    int i;
    for (i = 0; i < 3; ++i)
        e.draws[i] = Random(0, 32767);
    if (!emit(e, r))
        return;
    for (i = 0; i < 3; ++i)
        if (r.counts[i] && !unitAvailable(r.units[i]))
            return;
    for (i = 0; i < 3; ++i)
        if (r.counts[i]) {
            site.m_guards.armies[i] = TCreatureType(r.units[i]);
            site.m_guards.numTroops[i] = r.counts[i];
        }
}

// An equipment curse reserves one position in its class just as a
// combination does. These reservations expire separately from the gear.
int reservedSlots(const hero* who, int group)
{
    int locked = singleSlot() ? 0 : who->getLockedSlotCount(group);
    if (handles(onHindrance)) {
        for (int i = 0; i < 3; ++i) {
            int id = who->id * 3 + i;
            if (read(SealedSlot, id) == group + 1 &&
                read(BannedUntil, id) >= gpGame->get_current_turn())
                ++locked;
        }
    }
    return locked;
}

static void seal(hero* who, int key)
{
    int choices[9], count = 0;
    int i;
    for (i = 0; i < 9; ++i)
        if (reservedSlots(who, i) < aArtifactSlotMasks[i].count())
            choices[count++] = i;
    if (!count)
        return;
    int group = choices[Random(0, count - 1)];
    int free = 0, occupied = -1;
    for (i = 0; i < kNumArtifactSlots; ++i)
        if (aArtifactSlotMasks[group][i]) {
            if (who->get_artifact(TArtifactSlot(i)).type == eArtifactNone)
                ++free;
            else if (occupied < 0)
                occupied = i;
        }
    if (free <= reservedSlots(who, group)) {
        if (occupied < 0 || !who->add_to_backpack(who->get_artifact(TArtifactSlot(occupied)), -1))
            return;
        who->remove_artifact(TArtifactSlot(occupied));
    }
    store(SealedSlot, key, group + 1);
}

static void restrictHero(hero* who)
{
    for (int n = 0; n < 3; ++n) {
        Hindrance e = { who->playerOwner >= 0 && who->belongs_to_human(),
                        gpGame->sSetup.difficulty, Random(0, 999), Random(22, 60) };
        HindranceResult r = {0};
        int i;
        for (i = 0; i < 5; ++i)
            r.unavailable[i] = -1;
        r.subtype = -1;
        if (!emit(e, r) || !r.duration)
            continue;
        int key = 3 * who->id + n;
        store(BannedUntil, key, gpGame->get_current_turn() + r.duration);
        for (i = 0; i < 5; ++i)
            store(BannedVisit, key * 5 + i, r.unavailable[i] + 1);
        store(BannedSubtype, key, r.subtype + 1);
        store(DrainMana, key, r.mana);
        store(DrainGold, key, r.gold);
        store(DrainMovement, key, r.movement);
        if (r.lock)
            seal(who, key);
    }
}

bool barred(const hero* who, const NewmapCell* cell, bool visible)
{
    if (!handles(onHindrance) || !who)
        return false;
    for (int i = 0; i < 3; ++i) {
        int key = 3 * who->id + i;
        if (read(BannedUntil, key) < gpGame->get_current_turn())
            continue;
        int subtype = read(BannedSubtype, key) - 1;
        if (subtype >= 0 && subtype != cell->objectIndex)
            continue;
        for (int j = 0; j < 5; ++j) {
            int site = read(BannedVisit, key * 5 + j);
            if (!site)
                break;
            if (site - 1 == cell->type) {
                if (visible)
                    NormalDialog("A curse prevents this hero from visiting this site.",
                                 NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                return true;
            }
        }
    }
    return false;
}

void morning(hero* who)
{
    if (!handles(onHindrance) || who->playerOwner < 0 || gpGame->get_current_turn() <= 1)
        return;
    long& gold = gpGame->player[who->playerOwner].resources[GOLD];
    for (int i = 0; i < 3; ++i) {
        int key = 3 * who->id + i;
        if (read(BannedUntil, key) < gpGame->get_current_turn())
            continue;
        int mana = read(DrainMana, key);
        int cost = read(DrainGold, key);
        int move = read(DrainMovement, key);
        if (mana > 0) who->mana = short(who->mana > mana ? who->mana - mana : 0);
        if (cost > 0) gold = gold > cost ? gold - cost : 0;
        if (move > 0) who->currMobility = who->currMobility > move ? who->currMobility - move : 0;
    }
}

void restoreGrowth()
{
    if (!handles(onVaryGrowth))
        return;
    for (int id = 0; id < kNumCreatureAndSiegeWeaponTypes; ++id) {
        int value = read(Variation, id);
        if (value >= 1 && value <= 1001 && unitAvailable(id))
            creatureTable[id].growthRate = value - 1;
    }
}

static void varyGrowth()
{
    bool paired = false;
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!unitAvailable(i))
            continue;
        VaryGrowth e = { i, creatureTable[i].growthRate, Random(0, 32767) };
        VaryGrowthResult r = { e.growth };
        if (emit(e, r)) {
            store(Variation, i, r.growth + 1);
            if (r.paired)
                paired = true;
        }
    }
    if (paired)
        for (int faction = 0; faction < kNumTownTypes; ++faction)
            for (int tier = 0; tier < kNumCreatureTypesPerTown; ++tier) {
                int base = gDwellingType[faction][tier];
                int upgrade = gDwellingType[faction][tier + kNumCreatureTypesPerTown];
                if (unitAvailable(base) && unitAvailable(upgrade))
                    store(Variation, upgrade, read(Variation, base));
            }
    restoreGrowth();
}

void varyMap()
{
    if (handles(onVaryGrowth))
        varyGrowth();
    if (handles(onStartSkills) || handles(onHindrance))
        for (int i = 0; i < kNumHeroes; ++i) {
            hero* who = gpGame->GetHero(THeroID(i));
            if (who->id != i)
                continue;
            startingSkills(who);
            if (handles(onHindrance))
                restrictHero(who);
        }
    if (handles(onTownBan))
        for (int t = 0; t < gpGame->townPool.size(); ++t)
            varyTown(gpGame->townPool[t]);
    if (handles(onMineGuard))
        for (int m = 0; m < gpGame->minePool.size(); ++m)
            defend(gpGame->minePool[m]);
}
}
