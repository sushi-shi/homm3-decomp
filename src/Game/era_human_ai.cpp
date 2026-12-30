#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "spelldefs.h"
#include "era_difficulty.h"
#include "era_human_ai.h"
#include "bridge.h"

namespace Era {

void describeRival(const hero& h,HeroLevel& e)
{
    if (!e.started || e.human || !e.owned || gpGame->playerDead[e.owner])
        return;
    LevelRival& rival=e.rival;
    rival.active=true;
    challenge(rival.options);
    if (e.phase!=HeroLevelPhaseLearned)
        return;
    const THeroSpecificAbility& a=akHeroSpecificAbilities[h.id];
    rival.ability=a.m_type;
    rival.subject=a.m_subject;
    if (a.m_type==eHeroAbilitySpell && unsigned(a.m_subject)<kNumSpells)
        rival.schools=akSpellTraits[a.m_subject].m_school;
}

} // namespace Era
