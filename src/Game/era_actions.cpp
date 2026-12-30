#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "prefs.h"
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
#include "era_rule_battle.h"
#include "era_rounds.h"
#include "era_creatures.h"
#include "era_actions.h"
#include "era_magic.h"
#include "era_battle.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "module_memory.h"
#include "battle_turns.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
// A slot can be reused by a summon of the very same creature. Keep spawn
// identity separate from army so copying a stack for estimates cannot copy it.
void startStack(const army& stack)
{
    static int sequence;
    BattleOrigin* slot = battleOrigin(stack);
    if (!slot)
        return;
    sequence = sequence==INT_MAX ? 1 : sequence+1;
    const BattleOrigin fresh = {sequence,-1,-1,false};
    *slot = fresh;
    Rules::born(stack);
}

int stackGeneration(const army& stack)
{
    const BattleOrigin* slot = battleOrigin(stack);
    return slot ? slot->generation : 0;
}

// The text for a right click on a scroll, living or not.
const char* scrollHint(int spell)
{
    const char* note = scrollNote(spell);
    return *note ? note : NULL;
}

// A free scroll needs neither a spellbook nor permission for the active
// creature to cast. Battlefield restrictions still apply to every target,
// including empty cells used by walls and land mines.
bool scrollAllowed(const combatManager& battle, int spell)
{
    if (unsigned(spell) >= kNumSpells || battle.OnAntiMagicGarrison ||
        battle.m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return false;
    for (int side = 0; side < 2; ++side) {
        const hero* who = battle.Heroes[side];
        if (who && (who->IsWieldingArtifact(eArtifactOrbOfInhibition) ||
                    (akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK &&
                     who->IsWieldingArtifact(eArtifactRecantersCloak))))
            return false;
    }
    return true;
}

// A stack of side 0 keeps its hex D and needs the one in front of it, F.
//             side 0   D F ->   <- F D   side 1
bool formFits(const army& who, int id)
{
    if (!(akCreatureTypeTraits[id].attributes & creatureDoubleWide))
        return true;
    combatManager& battle = *gpCombatManager;
    const int anchor = who.Is(creatureDoubleWide) && who.facing != initial_combat_facing(who.group)
        ? who.get_second_grid_index() : who.gridIndex;
    const int front = anchor + (who.group ? -1 : 1);
    return !battle.IsInMoat(anchor,NULL) && combatManager::ValidHex(front) &&
        (who.Is(creatureDoubleWide) ? battle.cell[front].get_army() == &who && !battle.IsInMoat(front,NULL)
                                    : openHex(battle,front));
}

static BattleOrigin s_origins[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES+1];

void clearOrigins()
{
    memset(s_origins,0,sizeof(s_origins));
    for (int side=0; side<combatManager::NUM_SIDES; ++side)
        for (int i=0; i<=combatManager::MAX_COMBAT_ARMIES; ++i)
            s_origins[side][i].type=s_origins[side][i].slot=-1;
}

BattleOrigin* battleOrigin(const army& stack)
{
    if (!plugins() || !gpCombatManager || unsigned(stack.group)>=combatManager::NUM_SIDES ||
        unsigned(stack.index)>combatManager::MAX_COMBAT_ARMIES ||
        &gpCombatManager->Armies[stack.group][stack.index]!=&stack || stack.armyType==eCreatureNone)
        return NULL;
    return &s_origins[stack.group][stack.index];
}

// A changed shape keeps the ranks of the creature that came with the army.
int rankCreature(const army& who)
{
    const BattleOrigin* base = battleOrigin(who);
    return base && base->type>=0 && base->slot==who.origPos ? base->type : who.armyType;
}
}
