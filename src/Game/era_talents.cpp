#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "global.h"
#include "game.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "misc.h"
#include "message.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "expansion.h"
#include "soundmgr.h"
#include "spelldefs.h"
#include "era.h"
#include "era_repairs.h"
#include "era_creatures.h"
#include "era_battle_hooks.h"
#include "era_talents.h"

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>

namespace Era {

// A blow that is held off wakes the stack with Damage(0) and replaces the
// usual report of the damage.
static const army* s_blocked;

// ApplyDamage (Monsters.cpp 8732) stands in for army::Damage at 0x43F95B and twelve
// other calls: blows, shots, stares, acid, thunder, a Fire Shield, arrow towers, the
// moat and Death Ripple can be blocked, all other spells cannot. The scripts change
// the damage first, then the stacks block.
bool landed(army* target, int& damage)
{
    bool lands = true;
    if (target && gpCombatManager && !landing(*target, damage)) {
        lands = false;
        s_blocked = target;
        target->bShowAttackFrames = true;
        target->iShowAttackFrameType = cs_defend;
        target->Damage(0);
    }
    if (!lands)
        damage = 0;
    return lands;
}

// A blow without any damage still wakes its victim up and breaks a clone.
int strike(army& target, int& damage)
{
    return landed(&target, damage) ? target.Damage(damage) : 0;
}

// "game bug fixes extended.dll" (0x71C6CF, 0x469670) leaves out the line about
// the damage of a blow that was blocked.
bool blockedReport(const army* target)
{
    if (!target || target != s_blocked)
        return false;
    s_blocked = NULL;
    return true;
}

int creatureArmor(const army* attacker, const army* target, int defense)
{
    if (!attacker || !target || !defense)
        return defense;
    const int left = stackNumber(*target, NumberArmor, defense, attacker);
    // A moat can lower defense below zero. A bypass still yields zero.
    return defense > 0 ? max(0, min(defense, left)) : min(0, max(defense, left));
}

// How many troops of a side frighten the other one.
int fearsome(const combatManager& battle, int side)
{
    int count = 0;
    for (int i = 0; i < battle.numArmies[side]; ++i) {
        const army& stack = battle.Armies[side][i];
        if (stack.numTroops > 0 && (stack.armyType == eCreatureAzureDragon || marked(&stack, TraitFearsome)))
            count += stack.numTroops;
    }
    return count;
}

int deathBlow(const army* who)
{
    return max(0, min(100, stackNumber(*who, NumberDoubleBlow, who->armyType == eCreatureBlackLord ? 20 : 0)));
}

int healing(const army* who)
{
    const int type = who->armyType;
    const hero* leader = gpCombatManager->Heroes[who->group];
    const bool elixir = leader && leader->IsWieldingArtifact(eArtifactElixirOfLife);
    const bool heals = type == eCreatureWight || type == eCreatureWraith || type == eCreatureTroll ||
        (elixir && (akCreatureTypeTraits[type].attributes & creatureAlive));
    return regenerated(*who, heals ? 50 : 0);
}

int resistance(const army* who, int spell, int percent, bool friendly)
{
    return who && unsigned(spell) < kNumSpellsAndCreatureEffects
        ? stackNumber(*who, NumberResistance, percent, NULL, false, spell, friendly) : percent;
}

bool keepsSpells(const army* who, int spell, int side)
{
    return who && stackNumber(*who, NumberKeepsSpells, false, NULL, false, spell, side == who->get_controlling_side()) > 0;
}

int spellShield(const army* who, int spell, int original, int damage)
{
    return stackNumber(*who, NumberSpellDamage, damage, original, spell);
}

}
