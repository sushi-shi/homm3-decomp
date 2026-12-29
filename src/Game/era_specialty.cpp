#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "text.h"
#include "misc.h"
#include "era.h"
#include "era_henchmen.h"
#include "era_machines.h"
#include "era_commanders.h"
#include "era_achievements.h"
#include "sskilltraits.h"
#include "era_specialty.h"
#include "era_landmarks.h"
#include "era_rule_host.h"
#include "era_fate.h"
#include "era_hooks.h"
#include "era_ranks.h"
#include "era_creatures.h"
#include "bridge.h"
#include "resourcemanager.h"
#include "era_balance.h"
#include "csprite.h"
#include "era_store.h"
#include "state.h"

#include <limits.h>
#include <string.h>

extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace Era {
namespace {

THeroSpecificAbility s_original[kNumHeroes];
char s_details[kNumHeroes][420];
char s_titles[kNumHeroes][80];

// Four narrow numbers fit into one saved word. Zero is the game's own
// specialty, and so the kind and the two creatures are stored plus one.
//
//     28     20 19     12 11      4 3    0
//    +---------+---------+---------+------+
//    |  into   |  other  | subject | kind |
//    +---------+---------+---------+------+
const char* const Saved = "hero.specialty";

bool valid(int kind, int subject, int other, int into)
{
    switch (kind) {
    case eHeroAbilitySecondarySkill: return unsigned(subject) < kNumSecSkills;
    case eHeroAbilityCreature: return subject == eCreatureBallista || unitAvailable(subject);
    case eHeroAbilityResource: return unsigned(subject) < NUM_RESOURCES;
    case eHeroAbilitySpell: return unsigned(subject) < kNumSpells;
    case eHeroAbilityCreatureUpgrade: return unitAvailable(subject) && unitAvailable(other) && unitAvailable(into);
    }
    return false;
}

const char* subjectName(int kind, int subject)
{
    switch (kind) {
    case eHeroAbilitySecondarySkill: return akSSkillTraits[subject].m_name;
    case eHeroAbilityResource: return gResourceNames[subject];
    case eHeroAbilitySpell: return akSpellTraits[subject].m_name;
    default: return GetArmyName(TCreatureType(subject));
    }
}

void reset(int id)
{
    if (g_heroSpecificAbilitiesImp[id].m_longText == s_details[id])
        g_heroSpecificAbilitiesImp[id] = s_original[id];
}

}

bool respecialized(int id)
{
    return unsigned(id) < kNumHeroes && Store::get(Saved, Store::ScopeCareer, id) != 0;
}

void restoreSpecialties()
{
    for (int id = 0; id < kNumHeroes; ++id)
        reset(id);
}

void loadSpecialty(int id)
{
    if (unsigned(id) >= kNumHeroes)
        return;
    reset(id);
    const int saved = Store::get(Saved, Store::ScopeCareer, id);
    const int kind = (saved & 15) - 1, subject = (saved >> 4) & 255;
    const int other = ((saved >> 12) & 255) - 1, into = ((saved >> 20) & 255) - 1;
    if (saved <= 0 || !valid(kind, subject, other, into))
        return;
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    s_original[id] = a;
    a.m_type = kind;
    a.m_subject = subject;
    a.m_creatureAttackBonus = a.m_creatureDefenseBonus = a.m_creatureDamageBonus = 0;
    a.m_upgradeAlternateSubject = TCreatureType(other);
    a.m_upgradeResult = TCreatureType(into);
    // The rule reads the new specialty from the hero and puts it into words.
    s_titles[id][0] = s_details[id][0] = 0;
    strncat(s_titles[id], subjectName(kind, kind == eHeroAbilityCreatureUpgrade ? into : subject), sizeof(s_titles[id]) - 1);
    a.m_longText = s_details[id];
    a.m_shortText = a.m_mediumText = s_titles[id];
    specialtyText(*gpGame->GetHero(THeroID(id)), s_titles[id], sizeof(s_titles[id]), s_details[id], sizeof(s_details[id]));
}

void loadSpecialties()
{
    for (int id = 0; id < kNumHeroes; ++id)
        loadSpecialty(id);
}

bool specialize(int id, int kind, int subject, int other, int into)
{
    const bool pair = kind == eHeroAbilityCreatureUpgrade;
    if (unsigned(id) >= kNumHeroes || !valid(kind, subject, other, into) || (!pair && (other >= 0 || into >= 0)))
        return false;
    const int saved = (kind + 1) | (subject << 4) | ((other + 1) << 12) | ((into + 1) << 20);
    if (!Store::set(Saved, Store::ScopeCareer, id, saved))
        return false;
    loadSpecialty(id);
    return true;
}

// Both sizes of the WoG specialty sheet have 357 frames. Keep the hero's
// original picture if only the shorter sheet of the base game is installed.
int specialtyPicture(int id)
{
    static int s_pictures = -1;
    if (id < 0 || id >= kNumHeroes)
        return id;
    const int picture = championPicture(id);
    if (picture == id)
        return id;
    if (s_pictures < 0) {
        CSprite* list = ResourceManager::GetSprite("un44.def");
        s_pictures = list ? list->GetNumFrames() : 0;
        ResourceManager::Dispose(list);
    }
    return s_pictures > picture ? picture : id;
}

// Everything that rules keep for a hero. What they keep for the player and
// for places on the map stays.
static void clearHistory(int id)
{
    const Rules::Api* api = Rules::active();
    if (api) {
        api->expire(api->session, Rules::Hero, id);
        api->expire(api->session, Rules::Companion, id);
    }
    Store::expire(id);
    static const Field single[] = {RuleCredits, RulePractice, PrimaryCredit, AssassinsHired, KarmicBattles,
        TavernScore, TavernDate, GearDisabled, WarfareShown,
        ChestHex};
    int i;
    for (i = 0; i < sizeof(single)/sizeof(single[0]); ++i)
        store(single[i], id, 0);
    for (i = 0; i < MeritCount; ++i)
        store(Achievements, id*16+i, 0);
    clearLandmarkHistory(id);
    for (i = 0; i < kNumSecSkills; ++i)
        store(BorrowedSkill, id*kNumSecSkills+i, 0);
    store(CaveWeek, id*3, 0);
    for (i = 0; i < 2; ++i) {
        store(RoguePlans, id*2+i, 0);
        store(CaveWeek, id*3+i+1, 0);
    }
    for (i = 0; i < 8; ++i)
        store(CaveGoods, id*8+i, 0);
    for (i = 0; i < 7; ++i)
        store(BannerOrdersSaved, id*7+i, 0);
    resetMachineHistory(id);
    liftFates(gpGame->GetHero(THeroID(id)));
    resetCommander(id);
    resetHench(id);
}

bool renewHero(hero& who)
{
    const int id = who.id;
    if (unsigned(id) >= kNumHeroes || &who != gpGame->GetHero(THeroID(id)) || who.is_on_map() ||
        who.playerOwner >= 0 || !akHeroTraits[id].m_name)
        return false;
    for (int i = 0; i < 7; ++i)
        clearRank(who.heroArmy, i, true);
    who.initialize(THeroID(id));
    who.m_mapIdentifier = 0;
    who.lastWisdom = 0;
    who.last_magic_school_level = 0;
    who.iLevelSeed = static_cast<unsigned char>(Random(1, 255));
    who.patrolRadius = -1;
    who.experience = 0;
    gpGame->SetRandomHeroArmies(THeroID(id), false, false);
    who.clear_spellbook();
    who.remove_artifact(eArtifactBallista);
    who.remove_artifact(eArtifactFirstAidTent);
    memset(who.SSLevel, 0, sizeof(who.SSLevel));
    memset(who.SSOrder, 0, sizeof(who.SSOrder));
    who.numSSs = 0;
    clearHistory(id);
    loadSpecialty(id);
    return true;
}

} // namespace Era
