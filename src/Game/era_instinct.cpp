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
#include "era_career.h"
#include "era_rounds.h"
#include "era_magic.h"
#include "era_creatures.h"
#include "era_instinct.h"
#include "era_actions.h"
#include "era_health_bars.h"
#include "era_hits.h"
#include "era_talents.h"
#include "era_strikes.h"
#include "battle_turns.h"
#include "era_ranks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static MonsterPerkResult s_perks[kNumCreatureAndSiegeWeaponTypes];

const MonsterPerkResult& perks(int unit)
{
    static const MonsterPerkResult none = {0};
    return unsigned(unit) < kNumCreatureAndSiegeWeaponTypes ? s_perks[unit] : none;
}

void resetPerks()
{
    memset(s_perks,0,sizeof(s_perks));
}

void configurePerks()
{
    resetPerks();
    if (!handles(onMonsterPerk))
        return;
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        MonsterPerk e = {i,handles(onBattleExperience)};
        MonsterPerkResult r = {0};
        if (unitAvailable(i) && emit(e,r))
            s_perks[i] = r;
    }
}
}
