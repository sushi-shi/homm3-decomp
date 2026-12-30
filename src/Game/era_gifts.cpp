#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "misc.h"
#include "spelldefs.h"
#include "era.h"
#include "era_battle_hooks.h"
#include "era_gifts.h"
#include "era_mastery.h"

#include <map>
#include <string>
#include <vector>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {
namespace {

struct StackGifts {
    bool caster;
    GivenSpell cast;
    std::vector<Badge> badges;
    StackGifts() : caster(false)
    {
        cast.spell = -1;
        cast.rank = cast.power = cast.effect = 0;
    }
};

// By the number of the stack. No other stack of the battle gets it, so a
// slot that is used again starts without gifts.
typedef std::map<int, StackGifts> Gifts;
Gifts s_gifts;

const StackGifts* find(const army* stack)
{
    if (s_gifts.empty() || !stack)
        return NULL;
    const Gifts::const_iterator found = s_gifts.find(originalStack(stack));
    return found != s_gifts.end() ? &found->second : NULL;
}

}

void forgetGifts() { s_gifts.clear(); }

bool castsGiven(const army& stack, GivenSpell& cast)
{
    const StackGifts* gifts = find(&stack);
    if (!gifts || !gifts->caster)
        return false;
    cast = gifts->cast;
    return true;
}

void giveSpell(army& stack, const GivenSpell& cast)
{
    const int id = stackHandle(&stack);
    if (id < 0)
        return;
    StackGifts& gifts = s_gifts[id];
    gifts.caster = cast.spell >= 0;
    gifts.cast = cast;
    // The cursor and the line below the field speak of the spell in the same
    // field of a stack as for a Faerie Dragon.
    if (gifts.caster)
        stack.m_faerieDragonSpell = cast.spell;
}

int givenSpell(const army& stack)
{
    GivenSpell cast;
    return castsGiven(stack, cast) && stack.sMonInfo.m_numSpells > 0 ? cast.spell : -1;
}

bool canCastGiven(const army& stack, int hex)
{
    const int spell = givenSpell(stack);
    const int side = stack.get_controlling_side();
    combatManager& battle = *gpCombatManager;
    if (spell < 0 || !battle.can_cast_spells(ECombatSide(side), false) || !combatManager::ValidHex(hex))
        return false;
    // As for a Faerie Dragon (0x44756E): the spell has to work on the troops
    // that stand there. It raises no troops that are all dead, and elementals
    // need somebody to point at.
    const army* target = battle.cell[hex].get_army();
    return target && battle.ValidSpellTargetArmy(SpellID(spell), side, target, true, combatManager::eCasterCreature);
}

// army::cast_spell has already debited the charge.
void castGiven(army& stack, int hex)
{
    GivenSpell cast;
    if (!castsGiven(stack, cast) || unsigned(cast.spell) >= kNumSpells)
        return;
    combatManager& battle = *gpCombatManager;
    const int side = stack.get_controlling_side();
    const bool summons = cast.spell >= eSpellSummonFireElemental;
    const TCreatureType before = battle.SummonedElemental[side];
    // 11842 the spell table changes for as long as the stack casts.
    TSpellTraits& table = g_spellTraitsImp[cast.spell];
    const TSpellTraits saved = table;
    if (cast.effect) {
        for (int rank = 1; rank < 4; ++rank)
            table.m_mastery_bonus[rank] = cast.effect;
        table.m_power_factor = 0;
    }
    if (!marked(&stack, TraitUnique) || !officerCall(stack, cast.spell))
        battle.CastSpell(SpellID(cast.spell), summons ? 0 : hex, combatManager::eCasterCreature, -1,
                         TSkillMastery(cast.rank), cast.power);
    table = saved;
    // Only a hero's own elementals keep other kinds from the field.
    if (summons)
        battle.SummonedElemental[side] = before;
}

void giveBadge(army& stack, const Badge& badge)
{
    const int id = stackHandle(&stack);
    if (id >= 0)
        s_gifts[id].badges.push_back(badge);
}

const std::vector<Badge>* badgesOf(const army* stack)
{
    const StackGifts* gifts = find(stack);
    return gifts ? &gifts->badges : NULL;
}
}
