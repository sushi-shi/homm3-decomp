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
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_specialist.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool specialist(const hero& h, SpecialistResult& result, int tier=-1, int hp=0)
{
    if (!handles(onSpecialist) || unsigned(h.id)>=kNumHeroes)
        return false;
    const THeroSpecificAbility& skill = akHeroSpecificAbilities[h.id];
    Specialist e = {skill.m_type,skill.m_subject,h.Level,tier,hp};
    if (e.ability==eHeroAbilitySpell && unsigned(e.subject)<kNumSpells) {
        const TSpellTraits& spell = akSpellTraits[e.subject];
        e.spellLevel = spell.m_level;
        e.damage = (spell.m_flags&SPELL_FLAG_DAMAGE)!=0;
        e.anyHex = (spell.m_flags&SPELL_TARGET_AREA)!=0;
    }
    memset(&result,0,sizeof(result));
    result.spell = result.opening = -1;
    return emit(e,result);
}

void troopSpecialist(const hero& h, TCreatureTypeTraits& t)
{
    SpecialistResult bonus;
    if (specialist(h,bonus,t.level,t.hitPoints)) {
        t.hitPoints += bonus.hp;
        t.damageLowBound += bonus.damage;
        t.damageHighBound += bonus.damage;
    }
}

int commandAbility(const hero& h)
{
    SpecialistResult bonus;
    return specialist(h,bonus) ? bonus.commander : 0;
}

struct BattleSpecialty {
    hero* caster;
    int start;
    int change;
    int interval;
    int remaining;
    int spell;
};
static BattleSpecialty s_side[2];

void startSpecialties(combatManager& b)
{
    memset(s_side,0,sizeof(s_side));
    if (!handles(onSpecialist))
        return;
    int delta[2] = {0,0};
    int side;
    for (side=0; side<2; ++side) {
        hero* h = b.Heroes[side];
        SpecialistResult r;
        if (!h || !specialist(*h,r))
            continue;
        BattleSpecialty& state = s_side[side];
        state.caster = h;
        state.start = h->mana;
        delta[side] += r.mana;
        delta[1-side] -= r.drain;
        if (r.flight)
            for (int i=0; i<b.numArmies[side]; ++i) {
                army& a = b.Armies[side][i];
                if (a.numTroops>0 && a.GetSpeed()>0 && unsigned(a.sMonInfo.level)<=1)
                    a.sMonInfo.attributes |= creatureFlyingArmy;
            }
        if (!b.can_cast_spells(ECombatSide(side),false))
            continue;
        if (r.opening>=eSpellFirstCombatSpell) {
            int target = r.hostile ? 1-side : side;
            for (int i=0; i<b.numArmies[target]; ++i) {
                army& a = b.Armies[target][i];
                if (a.numTroops>0 && b.ValidSpellTargetArmy(SpellID(r.opening),side,&a,true,combatManager::eCasterScroll))
                    a.SetSpellInfluence(r.opening,5,eMasteryExpert,h);
            }
        }
        if (r.spell>=eSpellFirstCombatSpell) {
            const TSpellTraits& t = akSpellTraits[r.spell];
            AutomaticSpell e = {akHeroSpecificAbilities[h->id].m_subject,r.spell,t.m_level,
                                (t.m_flags&SPELL_FLAG_DAMAGE)!=0};
            AutomaticSpellResult rate = {0};
            if (emit(e,rate)) {
                state.interval = state.remaining = rate.interval;
                state.spell = r.spell;
            }
        }
    }
    for (side=0; side<2; ++side) {
        BattleSpecialty& state = s_side[side];
        if (!state.caster || !delta[side])
            continue;
        int n = state.start+delta[side];
        state.caster->mana = short(n<0 ? 0 : n>SHRT_MAX ? SHRT_MAX : n);
        state.change = state.caster->mana-state.start;
    }
}

void endSpecialties()
{
    for (int side=0; side<2; ++side) {
        BattleSpecialty& state = s_side[side];
        if (!state.caster || !state.change)
            continue;
        int now = state.caster->mana;
        if (state.change>0 && now<=state.start)
            continue;
        now -= state.change;
        if (state.change>0 && now<state.start)
            now = state.start;
        state.caster->mana = short(now<0 ? 0 : now>SHRT_MAX ? SHRT_MAX : now);
    }
    memset(s_side,0,sizeof(s_side));
}

int castInterval(const hero* h)
{
    for (int side=0; side<2; ++side)
        if (s_side[side].caster==h)
            return s_side[side].remaining;
    return 0;
}

void automaticSpell(combatManager& b, int side)
{
    BattleSpecialty& state = s_side[side];
    if (state.remaining<=0 || !state.caster || state.caster!=b.Heroes[side] ||
        b.InPlacementPhase || !b.can_cast_spells(ECombatSide(side),false))
        return;
    if (SRandom(1,state.remaining)!=state.remaining) {
        --state.remaining;
        return;
    }
    state.remaining = state.interval;
    SpellID spell = SpellID(state.spell);
    const TSpellTraits& t = akSpellTraits[spell];
    TSkillMastery school = state.caster->get_spell_level(spell,b.m_magicTerrain);
    int targetSide = t.m_karma>0 ? side : 1-side;
    int targets[combatManager::MAX_COMBAT_ARMIES], count=0;
    for (int i=0; i<b.numArmies[targetSide]; ++i) {
        army& a = b.Armies[targetSide][i];
        if (a.numTroops>0 && b.ValidHex(a.gridIndex) &&
            b.ValidSpellTarget(spell,school,a.gridIndex,side,true,combatManager::eCasterScroll))
            targets[count++] = a.gridIndex;
    }
    if (count) {
        const ECombatSide control = b.currControl;
        b.currControl = ECombatSide(side);
        int cast = b.bSpellsCast[side];
        b.CastSpell(spell,targets[SRandom(0,count-1)],combatManager::eCasterScroll,-1,school,b.iSideSpellPower[side]);
        b.bSpellsCast[side] = cast;
        b.currControl = control;
    }
}
}
