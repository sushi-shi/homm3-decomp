#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "era.h"
#include "era_randomizer.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"

#include <string.h>

namespace Era {

void startingSkills(hero* who)
{
    if (who->id < 0 || who->id >= kNumHeroes || gbInCampaign ||
        gpGame->heroExtraPool[who->id].bCustomSecondarySkills ||
        gpGame->heroAllocInfo[who->id]==hero::HERO_AVAILABILITY_PRISON)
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
    StartSkillsResult r = { -1, -1 };
    if (!emit(e, r) || unsigned(r.first)>=kNumSecSkills || unsigned(r.second)>=kNumSecSkills)
        return;
    if (gpGame->m_ssDisabled[r.first])
        r.first=r.second;
    if (gpGame->m_ssDisabled[r.first])
        return;
    if (gpGame->m_ssDisabled[r.second])
        r.second=r.first;
    who->numSSs = 0;
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    // Only the same skill twice becomes Advanced. Two machine skills, which option 193 joins,
    // stay at Basic.
    const int level = r.first == r.second ? 2 : 1;
    who->SetSS(r.first, level);
    who->SetSS(r.second, level);
    if (r.book && (r.first==eSecSkillMagicScholar || r.second==eSecSkillMagicScholar) &&
            !who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(eArtifactSpellbook, false, false);
}

// ES_771_Initialization runs while the scripts load: before the heroes of the map
// rise to their levels and before the taverns show anybody.
void randomSkills()
{
    if (!handles(onStartSkills))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i)
            startingSkills(who);
    }
}
}
