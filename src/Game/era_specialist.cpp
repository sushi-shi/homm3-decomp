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
#include "era_hero_view.h"
#include "era_career.h"
#include "era_arcana.h"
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
    int target;
    bool skipDisabled;
};
static BattleSpecialty s_side[2];

// The scripts ask with the question for hero spells, so cursed ground does not count, and leave out the book.
static bool magicWorks(const combatManager& b)
{
    if (b.OnAntiMagicGarrison)
        return false;
    for (int side=0; side<2; ++side)
        if (b.Heroes[side] && b.Heroes[side]->IsWieldingArtifact(eArtifactOrbOfInhibition))
            return false;
    return true;
}

static AutomaticSpell spellFacts(const hero& h, int spell)
{
    const TSpellTraits& t = akSpellTraits[spell];
    AutomaticSpell e = {akHeroSpecificAbilities[h.id].m_subject,spell,t.m_level,(t.m_flags&SPELL_FLAG_DAMAGE)!=0,
        t.m_karma==-1,(t.m_flags&SPELL_FLAG_CALIPH_SPELL)!=0,(t.m_flags&SPELL_FLAG_AI_CAST_AT_ONCE)!=0,h.id};
    return e;
}

static int freeCast(const hero& h, int spell, int& target, bool* skipDisabled=NULL)
{
    const AutomaticSpell e = spellFacts(h,spell);
    AutomaticSpellResult rate = {0};
    rate.target = -1;
    if (!emit(e,rate))
        return 0;
    target = rate.side;
    if (skipDisabled)
        *skipDisabled = rate.skipDisabled != 0;
    return rate.interval;
}

static bool specialtyDetail(const hero& h, DetailNote& note)
{
    if (!handles(onHeroSheet) || unsigned(h.id)>=kNumHeroes)
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[h.id];
    HeroDetail e = {TopicSpecialty};
    adventurer(&h,e.leader);
    strncpy(e.name,h.name,sizeof(e.name)-1);
    e.female = !h.IsMale();
    e.ability = a.m_type;
    e.subject = a.m_subject;
    e.tier = e.upgrade = e.spell = -1;
    if ((a.m_type==eHeroAbilityCreature || a.m_type==eHeroAbilityCreatureUniversal) && unitAvailable(a.m_subject)) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[a.m_subject];
        e.tier = t.level;
        e.attack = t.attackSkill;
        e.defense = t.defenseSkill;
        e.upgrade = hillFort(a.m_subject);
    }
    SpecialistResult r;
    if (specialist(h,r) && r.spell>=eSpellFirstCombatSpell && r.spell<kNumSpells) {
        int target;
        e.spell = r.spell;
        e.frequency = freeCast(h,r.spell,target);
    }
    e.chance = castInterval(&h);
    const char* text = a.m_longText ? a.m_longText : "";
    if (strlen(text)>=sizeof(e.base)) {
        report("The description of a hero's specialty is too long and stays unchanged");
        return false;
    }
    strcpy(e.base,text);
    return heroDetail(h,e,note);
}

const char* specialtyNote(const hero* h)
{
    static char s_text[sizeof(((DetailNote*)0)->text)];
    if (!h || unsigned(h->id)>=kNumHeroes)
        return "";
    DetailNote note;
    if (!specialtyDetail(*h,note))
        return akHeroSpecificAbilities[h->id].m_longText;
    strcpy(s_text,note.text);
    return s_text;
}

// A right click on a hero in battle.
bool showSpecialty(const combatManager& b, int side)
{
    DetailNote note;
    if (unsigned(side)>=2 || !b.Heroes[side] || !specialtyDetail(*b.Heroes[side],note))
        return false;
    NormalDialog(note.text,NORMAL_DIALOG_POPUP,-1,-1,note.picture,note.item);
    return true;
}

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
        if (r.flyingTiers)
            for (int i=0; i<b.numArmies[side]; ++i) {
                army& a = b.Armies[side][i];
                if (a.numTroops>0 && a.GetSpeed()>0 && unsigned(a.sMonInfo.level)<unsigned(r.flyingTiers))
                    a.sMonInfo.attributes |= creatureFlyingArmy;
            }
        if (!magicWorks(b))
            continue;
        if (r.openingPower>0 && r.opening>=eSpellFirstCombatSpell && r.opening<kNumSpells &&
            !gpGame->m_spellDisabledInfo[r.opening] && spellPermitted(h,r.opening)) {
            int target = r.hostile ? 1-side : side;
            for (int i=0; i<b.numArmies[target]; ++i) {
                army& a = b.Armies[target][i];
                if (a.numTroops>0 && b.ValidSpellTargetArmy(SpellID(r.opening),side,&a,true,combatManager::eCasterCreature))
                    a.SetSpellInfluence(r.opening,r.openingPower,TSkillMastery(r.openingRank),NULL);
            }
            b.UpdateArmyLuckAndMorale();
        }
        if (r.spell>=eSpellFirstCombatSpell && r.spell<kNumSpells && !gpGame->m_spellDisabledInfo[r.spell]) {
            state.interval = state.remaining = freeCast(*h,r.spell,state.target,&state.skipDisabled);
            state.spell = r.spell;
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

static int s_free = eSpellNone;

bool freeSpell(int spell) { return spell==s_free; }

// Only a live stack turn with a legal target advances the chance. Cast
// at the hero's mastery without spending mana or the round's spell.
void automaticSpell(combatManager& b, int side)
{
    BattleSpecialty& state = s_side[side];
    if (state.remaining<=0 || !state.target || !state.caster || state.caster!=b.Heroes[side] ||
        b.InPlacementPhase || b.currControl!=side || b.currArmyGroup!=side ||
        unsigned(b.currArmyIndex)>=unsigned(b.numArmies[side]) ||
        b.Armies[side][b.currArmyIndex].numTroops<=0 || !b.can_cast_spells(ECombatSide(side),true) ||
        !spellPermitted(state.caster,state.spell))
        return;
    SpellID spell = SpellID(state.spell);
    const bool hostile = state.target==2;
    const int targetSide = hostile ? 1-side : side;
    AutomaticSpell e = spellFacts(*state.caster,spell);
    e.step = 1;
    e.interval = state.interval;
    e.remaining = state.remaining;
    for (int i=0; i<b.numArmies[targetSide]; ++i) {
        army& a = b.Armies[targetSide][i];
        if (a.numTroops>0 && b.ValidHex(a.gridIndex) && !(state.skipDisabled && a.IsIncapacitated()) &&
            b.ValidSpellTargetArmy(spell,side,&a,true,combatManager::eCasterHero)) {
            AutomaticTarget& choice = e.targets[e.count++];
            choice.unit = a.armyType;
            choice.count = a.numTroops;
            choice.hex = a.gridIndex;
        }
    }
    if (!e.count)
        return;
    // Keep both draws on the synchronized battle stream.
    e.roll = e.remaining == 1 ? 1 : SRandom(1,e.remaining);
    AutomaticSpellResult r = {0};
    r.remaining = e.remaining;
    r.target = -1;
    if (!emit(e,r) || r.target>=e.count || r.remaining>state.interval)
        return;
    state.remaining = r.remaining;
    if (!r.cast)
        return;
    const ECombatSide control = b.currControl;
    const bool unlimited = b.DebugNoSpellLimit;
    const int cast = b.bSpellsCast[side];
    const int chosen = r.target>=0 ? r.target : e.count==1 ? 0 : SRandom(0,e.count-1);
    const int target = e.targets[chosen].hex;
    b.DebugNoSpellLimit = true;
    s_free = spell;
    b.CastSpell(spell,target,combatManager::eCasterHero,-1,eMasteryInvalid,3);
    s_free = eSpellNone;
    b.DebugNoSpellLimit = unlimited;
    b.bSpellsCast[side] = cast;
    b.currControl = control;
}
}
