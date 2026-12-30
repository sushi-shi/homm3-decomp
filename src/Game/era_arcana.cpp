#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "expansion.h"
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
#include "era_rounds.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "spells.h"
#include "era_career.h"
#include "era_landmarks.h"
#include "era_arcana.h"
#include "era_actor.h"
#include "era_magic.h"
#include "era_hooks.h"
#include "soundmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {

// While a hero casts, one rank of the spell's row holds what the rules make of
// it. The exact values come back, whatever has become of the hero.
struct CastPlan {
    int spell, rank, effect, power, flags;
};
static CastPlan s_cast = {-1};

static void restoreCast()
{
    if (s_cast.spell<0)
        return;
    TSpellTraits& t=g_spellTraitsImp[s_cast.spell];
    t.m_mastery_bonus[s_cast.rank]=s_cast.effect;
    t.m_power_factor=s_cast.power;
    t.m_flags=s_cast.flags;
    s_cast.spell=-1;
}

static bool s_battle;

static bool caster(const hero* who)
{
    return who && unsigned(who->id)<kNumHeroes && unsigned(who->hero_class)<kNumHeroClasses;
}

// Before the stacks of a battle are laid out, and once it is decided.
void castField()
{
    castOver();
    s_battle=true;
}

void castOver()
{
    restoreCast();
    s_battle=false;
}

static int asked(int what,const hero& who,int spell,int value,int rank,bool ordered=true)
{
    return spellExtent(what,&who,spell,value,value,who.GetPrimarySkill(ePriSkillPower),rank,ordered);
}

// The row of a spell that a hero casts already holds what the rules say.
int spellEffect(int spell,int rank)
{
    const int usual=akSpellTraits[spell].m_mastery_bonus[rank];
    const combatManager* b=gpCombatManager;
    if (!s_battle || !b || b->InPlacementPhase || s_cast.spell==spell || unsigned(b->currArmyGroup)>1)
        return usual;
    const hero* h=b->Heroes[b->currArmyGroup];
    return caster(h) ? asked(SpellNumberEffect,*h,spell,usual,rank,false) : usual;
}

void castBegin(combatManager& b,int spell)
{
    restoreCast();
    const int side=b.currControl;
    if (!s_battle || unsigned(spell)>=kNumSpells || unsigned(side)>1)
        return;
    const hero* h=b.Heroes[side];
    if (!caster(h) || !spellPermitted(h,spell))
        return;
    TSpellTraits& t=g_spellTraitsImp[spell];
    const int rank=min(3,max(0,int(h->get_spell_level(SpellID(spell),b.m_magicTerrain))));
    const CastPlan row={spell,rank,t.m_mastery_bonus[rank],t.m_power_factor,t.m_flags};
    const bool single=(t.m_flags&SPELL_TARGET_ALWAYS_SINGLE)!=0;
    const int effect=asked(SpellNumberEffect,*h,spell,row.effect,rank);
    const int force=asked(SpellNumberForce,*h,spell,row.power,rank);
    const int mass=asked(SpellNumberMass,*h,spell,!single,rank);
    s_cast=row;
    t.m_mastery_bonus[rank]=effect;
    t.m_power_factor=force;
    if (single && mass)
        t.m_flags=(t.m_flags&~SPELL_TARGET_ALWAYS_SINGLE)|SPELL_TARGET_MASS_AT_EXPERT;
    // A rule can show another picture while the spell flies.
    b.LoadSpellEffect(eSpellEffectNone);
}

void castEnd()
{
    if (s_cast.spell>=0 && gpCombatManager)
        gpCombatManager->LoadSpellEffect(eSpellEffectNone);
    restoreCast();
}

bool spellPermitted(const hero* who,int spell)
{
    if (!s_battle || !who || unsigned(spell)>=kNumSpells)
        return true;
    return asked(SpellNumberOpen,*who,spell,1,0)!=0;
}
}
