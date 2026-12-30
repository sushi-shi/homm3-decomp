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
#include "era_window.h"
#include "era_relics.h"
#include "era_gear.h"
#include "era_hooks.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "era_creature_bank.h"
#include "cmbtmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

int wornBonus(int item,int skill)
{
    return g_artifactPrimarySkillBonuses[item][skill] + artifactBonus(item,skill);
}

// Match equip_artifact without taking the hero's gear off. The combination
// grants each component's built-in stats and only the product's script bonuses.
int equippedBonus(const hero& who,int skill)
{
    int bonus=0;
    for (int slot=0; slot<kNumArtifactSlots; ++slot) {
        const int id=who.get_artifact(TArtifactSlot(slot)).type;
        if (unsigned(id)>=kNumArtifactTypes)
            continue;
        bonus+=wornBonus(id,skill);
        const int combo=akArtifactTraits[id].m_comboType;
        if (combo!=NO_ARTIFACT_COMBINATION) {
            const std::bitset<kNumArtifactTypes>& pieces=g_combinationArtifacts[combo].m_components;
            for (int part=0; part<kNumArtifactTypes; ++part)
                if (pieces[part])
                    bonus+=g_artifactPrimarySkillBonuses[part][skill];
        }
    }
    return bonus;
}

static const BattleEquipment* s_equipment;

BattleEquipment::BattleEquipment(const hero* left,const hero* right,const combatManager* battle)
    : m_previous(s_equipment), m_battle(battle)
{
    m_owners[COMBAT_ATTACKER]=left;
    m_owners[COMBAT_DEFENDER]=right;
    m_power[COMBAT_ATTACKER]=battlePower(left);
    m_power[COMBAT_DEFENDER]=battlePower(right);
    s_equipment=m_power[COMBAT_ATTACKER] || m_power[COMBAT_DEFENDER] ? this : NULL;
}

BattleEquipment::~BattleEquipment()
{
    s_equipment=m_previous;
}

int combatPower(const hero* who,int base)
{
    const BattleEquipment* fight=s_equipment;
    if (!fight || (fight->m_battle && fight->m_battle->bBattleOver))
        return base;
    for (int side=0; side<combatManager::NUM_SIDES; ++side)
        if (who==fight->m_owners[side])
            return min(primaryCap(),base+fight->m_power[side]);
    return base;
}

}
