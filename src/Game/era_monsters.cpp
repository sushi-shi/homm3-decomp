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
#include "era_skills.h"
#include "era_sites.h"
#include "era_shop.h"
#include "hillfortwindow.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
int UpgradeVisit::target(const hero* who, int creature, bool human, int& percent) const
{
    if (!handles(onExternalUpgrade) || !unitAvailable(creature))
        return eCreatureNone;
    ExternalUpgrade e = { creature, gpGame->get_upgraded_creature_type(TCreatureType(creature)) };
    if (e.upgrade < 0)
        return eCreatureNone;
    for (int i = 0; i < 4; ++i)
        e.offers[i] = creatures[i];
    e.difficulty = gpGame->sSetup.difficulty;
    e.human = human;
    e.discount = discount(who);
    ExternalUpgradeResult r = { -1, 100 };
    if (!emit(e, r) || !unitAvailable(r.upgrade) || r.upgrade == creature)
        return eCreatureNone;
    percent = r.percent;
    return r.upgrade;
}

bool UpgradeVisit::offer(hero* who, bool human) const
{
    if (!handles(onExternalUpgrade))
        return false;
    bool upgraded = false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        int percent;
        int next = target(who, who->heroArmy.armies[i], human, percent);
        if (next < 0)
            continue;
        if (human) {
            THillFortWindow window(this);
            window.CenterWindow(-1, -1);
            window.DoModal();
            return true;
        }
        if (!percent) {
            who->heroArmy.armies[i] = TCreatureType(next);
            upgraded = true;
        }
    }
    return upgraded;
}

float hillRate(const hero* who, int level)
{
    int reduction = discount(who);
    float rate = hill_fort_discount[level >= 0 && level < kNumCreatureLevels ? level : kNumCreatureLevels];
    return reduction ? rate * ((100 - reduction) / 100.0f) : rate;
}


// Filter the requested class before drawing. An exhausted or entirely
// banned class must not fall through to a different tier.
int randomArtifact(int category, bool monster)
{
    int pool[kNumArtifacts];
    int count = 0;
    for (int id = 0; id < kNumArtifacts; ++id) {
        const TArtifactTraits& art = akArtifactTraits[id];
        if (!art.m_disabled && art.m_cost > 0 && (art.m_class & category)
            && !gpGame->reservedArtifactInfo[id] && art.m_comboType < 0)
            pool[count++] = id;
    }
    while (count > 0) {
        int i = Random(0, count - 1);
        DropCandidate e = { pool[i], landMap() };
        DropCandidateResult r = { 1 };
        if (!monster || !handles(onDropCandidate) || (emit(e, r) && r.accept))
            return pool[i];
        pool[i] = pool[--count];
    }
    return -1;
}

void seedMonster(NewmapCell* cell, const type_point& point)
{
    int id = cell->objectIndex;
    if (!unitAvailable(id) || !cell->monster_info.qty)
        return;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[id];
    bool artifact = cell->IsCustomized() &&
        gpGame->worldMap.CustomMonsterList[cell->monster_info.index].Artifact != eArtifactNone;
    MonsterSeed e = { id, cell->monster_info.qty, t.level, t.cost[GOLD],
        cell->monster_info.disposition, cell->monster_info.dont_grow, cell->IsCustomized(),
        artifact, Random(0, 99), Random(0, 11), Random(0, 99) };
    MonsterSeedResult r = { -1 };
    if (!emit(e, r))
        return;
    if (r.quality && !artifact) {
        int drop = randomArtifact(1 << r.quality, true);
        if (drop >= 0)
            store(MonsterLoot, tile(point), drop + 1);
    }
    if (r.replace != id && unitAvailable(r.replace) && !cell->IsCustomized() &&
        cell->object_type_index >= 0 && cell->object_type_index < gpGame->worldMap.Objects.size() &&
        hasTemplate(MONSTER, r.replace)) {
        MonsterCount change = { id, e.count, t.baseFightValue,
                                 r.replace, akCreatureTypeTraits[r.replace].baseFightValue };
        MonsterCountResult result = { e.count };
        if (emit(change, result) && result.count) {
            cell->monster_info.qty = result.count;
            cell->objectIndex = short(r.replace);
            gpGame->ConvertObject(cell);
        }
    }
}

static int treasureAt(const type_point& point)
{
    int item = read(MonsterLoot, tile(point)) - 1;
    return item >= 0 && item < kNumArtifacts && akArtifactTraits[item].m_name ? item : -1;
}

void announceMonster(NewmapCell* cell, const type_point& point)
{
    if (!handles(onMonsterNotice))
        return;
    int id = treasureAt(point);
    if (id < 0 || !unitAvailable(cell->objectIndex))
        return;
    MonsterNotice e = { cell->monster_info.qty };
    strncpy(e.monster, GetArmyName(TCreatureType(cell->objectIndex), e.count), sizeof(e.monster) - 1);
    strncpy(e.artifact, akArtifactTraits[id].m_name, sizeof(e.artifact) - 1);
    MonsterNoticeResult r = {0};
    if (emit(e, r) && r.text[0])
        NormalDialog(r.text, NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
                     cell->objectIndex, RES_ARTIFACT, id, -1, 0, -1, 0);
}

bool lootReminder(int owner)
{
    if (!handles(onLootReminder) || owner < 0 || owner >= kNumPlayers || !read(LootChoice, owner))
        return false;
    LootReminder e = {owner};
    LootReminderResult r = {0};
    if (!emit(e, r) || !r.prompt[0])
        return false;
    NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        store(LootChoice, owner, 0);
    return true;
}

static bool collect(int owner, const EncounterResult& r)
{
    int decision = read(LootChoice, owner);
    if (decision)
        return decision == 1;
    const char* labels[4] = { r.once, r.skip, r.always, r.never };
    int id = choose(r.prompt, labels, 4);
    if (id == 2 || id == 3)
        store(LootChoice, owner, id == 2 ? 1 : -1);
    return id == 0 || id == 2;
}

void encounter(hero* who, NewmapCell* cell, const type_point& point,
               int count, MonsterOutcome outcome, bool human)
{
    if (!handles(onEncounter) || !unitAvailable(cell->objectIndex) || count <= 0 ||
        who->playerOwner < 0 || who->playerOwner >= kNumPlayers)
        return;
    Encounter e = { outcome, cell->objectIndex, count };
    const TCreatureTypeTraits& t = akCreatureTypeTraits[e.creature];
    e.hp = t.hitPoints;
    e.price = t.cost[GOLD];
    e.heroId = who->id;
    strncpy(e.hero, who->name, sizeof(who->name));
    strncpy(e.monster, GetArmyName(TCreatureType(e.creature), 1), sizeof(e.monster) - 1);
    e.movement = who->currMobility;
    e.artifact = treasureAt(point);
    e.difficulty = gpGame->sSetup.difficulty;
    e.human = human;
    e.level = who->Level;
    e.learning = who->SSLevel[eSecSkillLearning];
    const THeroSpecificAbility& skill = akHeroSpecificAbilities[who->id];
    e.specialist = skill.m_type == eHeroAbilitySecondarySkill && skill.m_skill == eSecSkillLearning;
    e.mithril = hasMithril();
    e.phrase = Random(0, 26);
    e.group = Random(0, 59);
    e.rare = Random(0, 19);
    e.favor = Random(1, 10);
    EncounterResult r = {0};
    store(MonsterLoot, tile(point), 0);
    if (!emit(e, r))
        return;
    if (r.experience > 0 && who->experience <= INT_MAX - r.experience) {
        if (human)
            NormalDialog(r.story, NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE,
                         r.experience, -1, 0, -1, 0, -1, 0);
        who->GiveExperience(r.experience, true, true);
    }
    if (r.award && e.artifact >= 0 && who->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        if (human)
            NormalDialog(r.leave, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                         e.artifact, -1, 0, -1, 0, -1, 0);
        who->GiveArtifact(type_artifact(TArtifact(e.artifact)), true, true);
    }
    if (!r.cost || !(human && r.prompt[0] ? collect(who->playerOwner, r) : r.collect))
        return;
    int owner = who->playerOwner;
    int i;
    for (i = 0; i < 8; ++i) {
        int current = i < NUM_RESOURCES ? gpGame->player[owner].resources[i] : read(Mithril, owner);
        if (current > INT_MAX - r.resources[i])
            return;
    }
    who->currMobility = who->currMobility > r.cost ? who->currMobility - r.cost : 0;
    std::string report = r.result;
    for (i = 0; i < 8; ++i) {
        if (!r.resources[i])
            continue;
        if (i < NUM_RESOURCES)
            gpGame->player[owner].resources[i] += r.resources[i];
        else
            store(Mithril, owner, read(Mithril, owner) + r.resources[i]);
        if (human) {
            char line[128];
            sprintf(line, "\n%.80s +%d", i < NUM_RESOURCES ? gResourceNames[i] : "Mithril", r.resources[i]);
            report += line;
        }
    }
    if (human)
        NormalDialog(report.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

bool exchange(hero* who, int subtype, bool human)
{
    if (!handles(onDwellingExchange))
        return false;
    DwellingExchange e = { subtype };
    strncpy(e.hero, who->name, sizeof(who->name));
    armyGroup& troops = who->heroArmy;
    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        e.creatures[i] = troops.armies[i];
        e.counts[i] = troops.numTroops[i];
    }
    DwellingExchangeResult r = {{0}};
    r.slot = r.creature = -1;
    if (!emit(e, r) || r.slot < 0 || !r.count || !unitAvailable(r.creature) ||
        !r.remove[r.slot] || e.creatures[r.slot] < 0)
        return false;
    if (human) {
        std::string prompt = r.prompt;
        size_t pos = prompt.find("@mon@");
        if (pos != std::string::npos)
            prompt.replace(pos, 5, GetArmyName(TCreatureType(r.creature), r.count));
        NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER, r.creature,
                     -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (r.remove[i]) {
            troops.armies[i] = eCreatureNone;
            troops.numTroops[i] = 0;
        }
    troops.armies[r.slot] = TCreatureType(r.creature);
    troops.numTroops[r.slot] = r.count;
    return true;
}

static BargainResult terms(const hero* who)
{
    BargainResult r = {0};
    if (who && handles(onBargain)) {
        Bargain e = { who->SSLevel[eSecSkillDiplomacy] };
        for (int i = eArtifactStatesmansMedal; i <= eArtifactAmbassadorsSash; ++i)
            if (who->IsWieldingArtifact(TArtifact(i)))
                ++e.artifacts;
        emit(e, r);
    }
    return r;
}

int discount(const hero* who) { return terms(who).discount; }

static int g_hiringDiscount;

Recruitment::Recruitment(const hero* who) : m_previous(g_hiringDiscount)
{
    g_hiringDiscount = discount(who);
}

Recruitment::~Recruitment() { g_hiringDiscount = m_previous; }

int Recruitment::gold(int price)
{
    return price > 0 ? int((__int64(price) * (100 - g_hiringDiscount)) / 100) : price;
}

int disposition(const hero* who, int original)
{
    return original > 0 && terms(who).hostile ? 10 : original;
}
}
