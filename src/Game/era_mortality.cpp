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
#include "era_henchmen.h"
#include "era_commanders.h"
#include "era_night.h"
#include "era_achievements.h"
#include "army.h"
#include "cmbtmgr.h"
#include "sskilltraits.h"
#include "era_mortality.h"
#include "era_ranks.h"
#include "era_classes.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace Era {

static THeroSpecificAbility g_original[kNumHeroes];
static char g_title[kNumHeroes][80];
static char g_details[kNumHeroes][350];

// Four narrow fields fit in one saved word. Zero always means the
// unmodified specialty. The two optional creature IDs are stored plus one.
static int pack(const RebirthResult& r)
{
    return (r.ability+1) | (r.subject << 4) | ((r.second+1) << 12) | ((r.upgrade+1) << 20);
}

static bool valid(int kind, int subject, int second, int upgrade)
{
    switch (kind) {
    case eHeroAbilitySecondarySkill: return subject >= 0 && subject < kNumSecSkills;
    case eHeroAbilityCreature: return subject == eCreatureBallista || unitAvailable(subject);
    case eHeroAbilityResource: return subject >= 0 && subject < NUM_RESOURCES;
    case eHeroAbilitySpell: return subject >= 0 && subject < kNumSpells;
    case eHeroAbilityCreatureUpgrade: return unitAvailable(subject) && unitAvailable(second) && unitAvailable(upgrade);
    }
    return false;
}

static void reset(int id)
{
    if (g_heroSpecificAbilitiesImp[id].m_longText == g_details[id])
        g_heroSpecificAbilitiesImp[id] = g_original[id];
}

void restoreHeroes()
{
    for (int id = 0; id < kNumHeroes; ++id)
        reset(id);
}

void loadHero(int id)
{
    if (id < 0 || id >= kNumHeroes)
        return;
    reset(id);
    int flags = read(Reborn, id);
    if (!handles(onRebirth) || flags <= 0)
        return;
    int kind = (flags & 15)-1, subject = (flags >> 4) & 255;
    int second = ((flags >> 12) & 255)-1, upgrade = ((flags >> 20) & 255)-1;
    if (!valid(kind, subject, second, upgrade))
        return;
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    g_original[id] = a;
    a.m_type = kind;
    a.m_subject = subject;
    a.m_creatureAttackBonus = a.m_creatureDefenseBonus = a.m_creatureDamageBonus = 0;
    a.m_upgradeAlternateSubject = TCreatureType(second);
    a.m_upgradeResult = TCreatureType(upgrade);
    const char* title = NULL;
    const char* effect = "Specialty";
    static const char* resources[] = {"Wood", "Mercury", "Ore", "Sulfur", "Crystal", "Gems", "Gold"};
    static const char* curses[] = {"Half attack", "Half defense", "Minimum damage", "Half speed"};
    switch (kind) {
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUpgrade:
        title = GetArmyName(TCreatureType(subject));
        effect = kind == eHeroAbilityCreature ? "Creature specialist" : GetArmyName(TCreatureType(upgrade));
        break;
    case eHeroAbilityResource:
        title = resources[subject];
        effect = subject == GOLD ? "350 additional gold per day" : "One additional unit per day";
        break;
    case eHeroAbilitySecondarySkill:
        title = akSSkillTraits[subject].m_name;
        effect = "Secondary skill specialist";
        break;
    case eHeroAbilitySpell:
        title = subject < 4 ? "Aura of Curse" : akSpellTraits[subject].m_name;
        effect = subject < 4 ? curses[subject] : "5% additional spell damage per level";
        break;
    }
    sprintf(g_title[id], "%.75s", title ? title : "Specialty");
    sprintf(g_details[id], "{%s}\n\n%.180s\n\n{Reborn Hero}", g_title[id], effect ? effect : "");
    a.m_shortText = a.m_mediumText = g_title[id];
    a.m_longText = g_details[id];
}

void loadHeroes()
{
    if (handles(onRebirth))
        for (int id = 0; id < kNumHeroes; ++id)
            loadHero(id);
}

static void clearHistory(int id)
{
    static const Field single[] = {PrimaryCredit, ScholarPool, DisableNecromancy, TavernReturn,
        CoverExpiry, BannerSpeed, BannerExpiry, AssassinsHired};
    int i;
    for (i = 0; i < sizeof(single)/sizeof(single[0]); ++i)
        store(single[i], id, 0);
    for (i = 0; i < MeritCount; ++i)
        store(Achievements, id*16+i, 0);
    for (i = 0; i < 7; ++i) {
        clearRank(gpGame->heroPool[id].heroArmy, i);
        store(BannerOrdersSaved, id*7+i, 0);
    }
    for (i = 0; i < 3; ++i) {
        int n = id*3+i;
        store(BannedVisit, n, 0);
        store(BannedSubtype, n, 0);
        store(BannedUntil, n, 0);
    }
}

bool revive(hero* who)
{
    if (!handles(onRebirth) || !who || who->id < 0 || who->id >= kNumHeroes ||
        who->playerOwner >= 0 || !akHeroTraits[who->id].m_name)
        return false;
    int id = who->id;
    int profession = akHeroTraits[id].m_class;
    if (profession < 0 || profession >= kNumHeroClasses)
        return false;
    Rebirth e = { profession, landMap(), unitAvailable(eCreatureDracolich) };
    int i;
    for (i = 0; i < 7; ++i) {
        int unit = gDwellingType[profession/2][i];
        e.units[i] = unit;
        if (unitAvailable(unit))
            e.flags[i] = akCreatureTypeTraits[unit].attributes & 7;
    }
    for (i = 0; i < 28; ++i)
        e.banned[i] = gpGame->m_ssDisabled[i];
    for (i = 0; i < 27; ++i) {
        e.unavailable[i] = gpGame->m_spellDisabledInfo[i];
        e.schools[i] = akSpellTraits[i].m_school;
    }

    // Reject a prohibited skill or spell before touching the hero. An
    // impossible configuration must never recurse through hero creation.
    RebirthResult r;
    int attempt;
    for (attempt = 0; attempt < 64; ++attempt) {
        e.wanderer = SRandom(0, 2) == 2;
        for (i = 0; i < 4; ++i)
            e.primary[i] = SRandom(0, 1);
        e.alternate = SRandom(0, 1);
        e.special = SRandom(0, 1);
        e.draw = SRandom(0, 615);
        e.extra = SRandom(0, 209);
        memset(&r, 0, sizeof(r));
        r.second = r.upgrade = r.spell = -1;
        if (!emit(e, r))
            return false;
        if (!r.retry && valid(r.ability, r.subject, r.second, r.upgrade))
            break;
    }
    if (attempt == 64)
        return false;

    clearHistory(id);
    store(GearDisabled,id,0);
    resetCommander(id);
    resetHench(id);
    who->initialize(THeroID(id));
    who->experience = 0;
    gpGame->SetRandomHeroArmies(THeroID(id), false, false);
    who->remove_artifact(eArtifactBallista);
    who->remove_artifact(eArtifactFirstAidTent);
    who->clear_spellbook();
    if (r.book && !who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(type_artifact(eArtifactSpellbook), false, false);
    if (r.spell >= 0)
        who->AddSpell(r.spell);
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    who->numSSs = 0;
    for (i = 0; i < 4; ++i)
        who->SetPrimarySkill(i, r.primary[i]);
    for (i = 0; i < kNumSecSkills; ++i)
        if (r.mastery[i])
            who->GiveSS(i, r.mastery[i]);
    if (r.ability == eHeroAbilitySecondarySkill && r.subject == eSecSkillFirstAid)
        who->GiveArtifact(type_artifact(eArtifactFirstAidTent), false, false);
    if (r.ability == eHeroAbilityCreature && r.subject == eCreatureBallista)
        who->GiveArtifact(type_artifact(eArtifactBallista), false, false);
    store(Reborn, id, pack(r));
    loadHero(id);
    who->maxMobility = who->currMobility = who->GetMobility();
    return true;
}

void fallen(hero* who, bool escaped)
{
    if (!escaped)
        revive(who);
}

static int subjectOf(const hero* who)
{
    if (!who || who->id < 0 || who->id >= kNumHeroes || !read(Reborn, who->id))
        return -1;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return a.m_type == eHeroAbilitySpell ? a.m_subject : -1;
}

int rebornLevel(const hero* caster, int spell)
{
    return spell >= 4 && subjectOf(caster) == spell ? caster->Level : 0;
}

void battleAuras(combatManager& battle)
{
    if (!handles(onBattleTraits))
        return;
    for (int source = 0; source < 2; ++source) {
        int aura = subjectOf(battle.Heroes[source]);
        if (aura < 0 || aura >= 4)
            continue;
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < battle.numArmies[side]; ++i) {
                army& stack = battle.Armies[side][i];
                if (stack.numTroops < 1 || stack.armyType < 0)
                    continue;
                TCreatureTypeTraits& t = stack.sMonInfo;
                BattleTraits e = {stack.armyType, aura};
                BattleTraitsResult r = {t.attackSkill, t.defenseSkill, t.speed, t.damageLowBound, t.damageHighBound};
                if (emit(e, r) && r.speed >= 0 && r.low <= r.high) {
                    t.attackSkill = r.attack;
                    t.defenseSkill = r.defense;
                    t.speed = r.speed;
                    t.damageLowBound = r.low;
                    t.damageHighBound = r.high;
                }
            }
    }
}

} // namespace Era
