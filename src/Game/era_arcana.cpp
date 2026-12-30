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
#include <memory>
#include <string.h>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {

// The scripts write the bonuses of a caster into the table of the spells.
// This is the table without them.
struct PlainSpell {
    int cost[4], effect[4], changed;
};
static PlainSpell s_plain[kNumSpells];
// The descriptions of the game, and those the scripts have put in their place.
static const char* s_original[kNumSpells][4];
static std::string s_texts[kNumSpells][4];
enum { kFirstCombatSpell=10 };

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
// What the last hostile spell of each side had against it, -1 before one.
static int s_resistance[2];

static void describe(int spell,int rank,const char* text)
{
    s_texts[spell][rank]=text;
    g_spellTraitsImp[spell].m_description[rank]=s_texts[spell][rank].c_str();
}

void keepSpells()
{
    for (int i=0; i<kNumSpells; ++i) {
        TSpellTraits& t=g_spellTraitsImp[i];
        s_plain[i].changed=0;
        for (int n=0; n<4; ++n) {
            if (s_original[i][n] && t.m_description[n]==s_texts[i][n].c_str())
                t.m_description[n]=s_original[i][n];
            s_original[i][n]=t.m_description[n];
            s_plain[i].cost[n]=t.m_manaCost[n];
            s_plain[i].effect[n]=t.m_mastery_bonus[n];
        }
    }
}

// Only restore descriptions that this sheet still owns.
static void restoreSheet()
{
    restoreCast();
    int i,n;
    for (i=0; i<kNumSpells; ++i) {
        TSpellTraits& t=g_spellTraitsImp[i];
        for (n=0; n<4; ++n) {
            t.m_manaCost[n]=s_plain[i].cost[n];
            if (s_original[i][n] && t.m_description[n]==s_texts[i][n].c_str())
                t.m_description[n]=s_original[i][n];
        }
        if (s_plain[i].changed) {
            const int rank=s_plain[i].changed-1;
            t.m_mastery_bonus[rank]=s_plain[i].effect[rank];
            s_plain[i].changed=0;
        }
    }
}

static bool caster(const hero* who)
{
    return who && unsigned(who->id)<kNumHeroes && unsigned(who->hero_class)<kNumHeroClasses;
}

static void lessons(const hero* who,int* upgrade)
{
    for (int i=0; i<kNumSpells; ++i)
        upgrade[i]=min(1000,max(0,careerValue(who->id,SpellUpgrade+i)));
}

enum BookView {
    HeroBook = SpellBookViewHero, GuildBook = SpellBookViewGuild, CommanderSpells = SpellBookViewCommander,
    AdventurePrice = SpellBookViewPrice, CastSummary = SpellBookViewSummary, TargetHint = SpellBookViewTarget
};

// The descriptions of seventy spells occupy more space than the stack
// of a combat callback. A nested query must not overwrite an open book.
struct BookCall {
    SpellBook input;
    SpellBookResult result, next;

    explicit BookCall(BookView view,const hero* who=NULL)
    {
        memset(this,0,sizeof(*this));
        input.view=view;
        if (!who)
            return;
        adventurer(who,input.leader);
        if (view==AdventurePrice)
            return;
        if (view==HeroBook) {
            lessons(who,input.upgrade);
            for (int i=0; i<kNumSpells; ++i)
                input.progress[i]=max(0,careerValue(who->id,SpellProgress+i));
        }
        input.week=Era::read(CurrentMagicWeek,0);
        input.area=MAP_WIDTH;
        strncpy(input.name,who->name,sizeof(input.name)-1);
    }

    bool valid() const
    {
        const bool full=input.view==HeroBook;
        const bool entries=full || input.view==GuildBook || input.view==CommanderSpells;
        if (!full && input.view!=AdventurePrice && next.cost)
            return false;
        if (next.page[0] && input.view!=CastSummary && input.view!=TargetHint)
            return false;
        for (int i=0; i<kNumSpells; ++i) {
            if ((!full || i<kFirstCombatSpell) && (next.effect[i] || next.rank[i]))
                return false;
            if ((!entries || i<kFirstCombatSpell) && (next.places[i] || next.text[i][0]))
                return false;
            if (full) {
                const __int64 value=__int64(input.effect[4*i+next.rank[i]])+next.effect[i];
                if (value<INT_MIN || value>INT_MAX)
                    return false;
                for (int n=0; n<4; ++n)
                    if (s_plain[i].cost[n]>INT_MAX-next.cost)
                        return false;
            }
        }
        return true;
    }

    bool read()
    {
        Listener who;
        bool accepted=false;
        for (bool more=firstListener(onSpellBook,who); more; more=nextListener(who)) {
            next=result;
            if (!emitOne(who,input,next))
                continue;
            if (!valid()) {
                rejectRequest(who,"invalid spellbook adjustment");
                continue;
            }
            result=next;
            accepted=true;
        }
        return accepted;
    }

    void describeSpells() const
    {
        for (int i=kFirstCombatSpell; i<kNumSpells; ++i)
            for (int n=0; n<4; ++n)
                if (result.places[i]&1<<n)
                    describe(i,n,result.text[i]);
    }
};

void plainSpells(bool town)
{
    if (!handles(onSpellBook))
        return;
    std::auto_ptr<BookCall> book(new BookCall(town ? GuildBook : CommanderSpells));
    if (book->read())
        book->describeSpells();
}

static void writeSheet(const hero* who,TSpecialTerrainType terrain)
{
    restoreSheet();
    if (!caster(who) || !handles(onSpellBook))
        return;
    std::auto_ptr<BookCall> book(new BookCall(HeroBook,who));
    SpellBook& e=book->input;
    e.terrain=boostedSpellSchools(terrain)&15;
    e.revive[0]=g_spellTraitsImp[eSpellResurrection].m_power_factor;
    e.revive[1]=g_spellTraitsImp[eSpellAnimateDead].m_power_factor;
    int i,n;
    for (i=0; i<kNumSpells; ++i) {
        for (n=0; n<4; ++n)
            e.effect[i*4+n]=g_spellTraitsImp[i].m_mastery_bonus[n];
    }
    if (!book->read())
        return;
    const SpellBookResult& r=book->result;
    for (i=0; i<kNumSpells; ++i) {
        TSpellTraits& t=g_spellTraitsImp[i];
        for (n=0; n<4; ++n)
            t.m_manaCost[n]+=r.cost;
        if (r.effect[i]) {
            s_plain[i].changed=r.rank[i]+1;
            t.m_mastery_bonus[r.rank[i]]+=r.effect[i];
        }
    }
    book->describeSpells();
}

void castTurn(combatManager& b)
{
    if (!handles(onSpellBook) || !s_battle || b.InPlacementPhase)
        return;
    const int side=b.currArmyGroup;
    writeSheet(unsigned(side)<2 ? b.Heroes[side] : NULL,b.m_magicTerrain);
}

int summonPrice(const hero& who,int spell,int terrain)
{
    const int cost=who.GetManaCost(SpellID(spell),NULL,TSpecialTerrainType(terrain));
    // The map book already quoted the hero's Sorcery rank, with no
    // cumulative cost for previous combat casts.
    if (!cost || !handles(onSpellBook) || !caster(&who))
        return cost;
    std::auto_ptr<BookCall> book(new BookCall(AdventurePrice,&who));
    book->input.terrain=boostedSpellSchools(TSpecialTerrainType(terrain))&15;
    return book->read() ? cost+book->result.cost : cost;
}

void bookOpened(const hero& who,int terrain)
{
    if (!handles(onSpellBook))
        return;
    writeSheet(&who,TSpecialTerrainType(terrain));
}

void bookClosed()
{
    if (!handles(onSpellBook))
        return;
    // WoG 74 applies the adventure multiplier once, when quoting and
    // paying for the spell. Closing the book restores every combat price.
    restoreSheet();
}

// Before the stacks of a battle are laid out, and once it is decided.
void castField()
{
    castOver();
    s_battle=true;
    s_resistance[0]=s_resistance[1]=-1;
}

void castOver()
{
    restoreCast();
    if (s_battle && handles(onSpellBook))
        restoreSheet();
    s_battle=false;
}

static int asked(int what,const hero& who,int spell,int value,int rank)
{
    return spellExtent(what,&who,spell,value,value,who.GetPrimarySkill(ePriSkillPower),rank,true);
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

// 38661 and 38676
static bool castNote(combatManager& b,const char* hint,int resistance,char* text)
{
    const int side=b.currControl;
    std::auto_ptr<BookCall> book(new BookCall(hint ? TargetHint : CastSummary,b.Heroes[side]));
    SpellBook& e=book->input;
    if (hint)
        strncpy(e.hint,hint,sizeof(e.hint)-1);
    e.ward=resistance;
    e.spent=b.bSpellsCast[side]!=0;
    if (!book->read() || !book->result.page[0])
        return false;
    strcpy(text,book->result.page);
    return true;
}

static bool notes(const combatManager& b)
{
    return s_battle && handles(onSpellBook) && unsigned(b.currControl)<2;
}

bool castSummary(combatManager& b)
{
    if (!notes(b))
        return false;
    char text[700];
    if (!caster(b.Heroes[b.currControl]) || !castNote(b,NULL,s_resistance[b.currControl],text))
        return false;
    NormalDialog(text,NORMAL_DIALOG_DEFAULT);
    return true;
}

// Dead in the original (never called, line 38657): "Spells_Description.era" takes the place of
// the whole function 0x5A89A0, so the hook at its end (0x5A8BFE) is never reached.
void castHint(combatManager& b,int spell,const army* target,bool first,char* text)
{
    if (!notes(b) || !caster(b.Heroes[b.currControl]) || !target || unsigned(spell)>=kNumSpells)
        return;
    const bool creature=b.giNextAction==COMBAT_ACTION_ARMY_CAST_SPELL;
    const float chance=b.SpellCastWorkChance(SpellID(spell),b.currControl,target,false,first,
        creature ? combatManager::eCasterCreature : combatManager::eCasterHero);
    castNote(b,text,100-min(100,max(0,int(chance*100.0f))),text);
}

void noteSpellChance(const combatManager& b,int side,const army* target,int spell,int success)
{
    if (gpCombatManager!=&b || !s_battle || unsigned(side)>1 || !target ||
        target->get_controlling_side()!=1-side || unsigned(spell)>=kNumSpells ||
        akSpellTraits[spell].m_karma>=0)
        return;
    s_resistance[side]=100-min(100,max(0,success));
}
}
