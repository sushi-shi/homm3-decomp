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
#include "era_field_training.h"
#include "era_hits.h"
#include "era_landmarks.h"
#include "era_arcana.h"
#include "era_actor.h"
#include "era_magic.h"
#include "era_window.h"
#include "era_mastery.h"
#include "era_officers.h"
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

struct CastPlan {
    int spell, side, hex, source, player, cost, hitSpell;
    BattleStack struck, arrow;
    int observer, owner, learned;
    char notice[sizeof(((BattleCastResult*)0)->notice)];
    char originalSprite[sizeof(((CastChange*)0)->originalSprite)];
    char sprite[sizeof(((CastChange*)0)->sprite)];
    bool boosted, lesson, elemental;
    int rank, effect, power, flags, rage;
    bool applied;
};
static CastPlan s_cast;

// A spell borrows one rank of one row until it resolves. Restore the exact
// values even if the hero has paid, changed side, or left the battle.
static void restoreCast()
{
    if (!s_cast.applied)
        return;
    TSpellTraits& t=g_spellTraitsImp[s_cast.spell];
    t.m_mastery_bonus[s_cast.rank]=s_cast.effect;
    t.m_power_factor=s_cast.power;
    t.m_flags=s_cast.flags;
    s_cast.applied=false;
}

static CastState s_state;
static bool s_battle;
// The right-click summary belongs to one side and one battle attempt.
// The old saved SpellWard could also come from an AI estimate.
static int s_resistance[2];
// A specialist may have to stay with some spells for the rest of the round.
static bool s_closed[2][kNumSpells];
static bool s_lent[2][kNumSpells];
// The opening spell number is positive only while that spell resolves.
enum { openingReady=0, openingSpent=-1 };
static int s_opening[2];
static int s_owner[2];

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
    AdventurePrice = SpellBookViewPrice, CastSummary = SpellBookViewSummary, TargetHint = SpellBookViewTarget,
    TrainingPages = SpellBookViewStudy
};

// The descriptions of seventy spells occupy more space than the stack
// of a combat callback. A nested query must not overwrite an open book.
struct BookCall {
    SpellBook input;
    SpellBookResult result, next;

    explicit BookCall(BookView view,const hero* who=NULL,int side=-1)
    {
        memset(this,0,sizeof(*this));
        input.view=view;
        if (!who)
            return;
        adventurer(who,input.leader);
        if (view==AdventurePrice)
            return;
        if (view==HeroBook || view==TrainingPages) {
            lessons(who,input.upgrade);
            for (int i=0; i<kNumSpells; ++i)
                input.progress[i]=max(0,careerValue(who->id,SpellProgress+i));
        }
        if (view==TrainingPages)
            return;
        spellPower(who,side,input.power);
        if (side>=0)
            officerState(side,input.officer);
        else
            officerOf(who,input.officer);
        input.week=Era::read(CurrentMagicWeek,0);
        input.area=MAP_WIDTH;
        strncpy(input.name,who->name,sizeof(input.name)-1);
    }

    bool valid() const
    {
        const bool full=input.view==HeroBook;
        const bool entries=full || input.view==GuildBook || input.view==CommanderSpells;
        const int pages=input.view==TrainingPages ? 6 : (input.view==CastSummary || input.view==TargetHint);
        if (!full && input.view!=AdventurePrice && next.cost)
            return false;
        for (int page=pages; page<6; ++page)
            if (next.pages[page][0])
                return false;
        if (input.view!=TrainingPages)
            for (int label=0; label<5; ++label)
                if (next.labels[label][0])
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

static void writeSheet(const hero* who,int side,TSpecialTerrainType terrain)
{
    restoreSheet();
    if (!caster(who) || !handles(onSpellBook))
        return;
    std::auto_ptr<BookCall> book(new BookCall(HeroBook,who,side));
    SpellBook& e=book->input;
    e.boosted=side==s_cast.side && s_cast.boosted;
    e.terrain=boostedSpellSchools(terrain)&15;
    e.casts=side<0 ? 0 : s_state.force[side].casts;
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
    writeSheet(unsigned(side)<2 ? b.Heroes[side] : NULL,side,b.m_magicTerrain);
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

void bookOpened(const hero& who,bool battle,int terrain)
{
    if (!handles(onSpellBook))
        return;
    if (battle && s_battle && gpCombatManager && unsigned(gpCombatManager->currControl)<2)
        writeSheet(&who,gpCombatManager->currControl,TSpecialTerrainType(terrain));
    else
        writeSheet(&who,-1,TSpecialTerrainType(terrain));
}

void bookClosed()
{
    if (!handles(onSpellBook))
        return;
    // WoG 74 applies the adventure multiplier once, when quoting and
    // paying for the spell. Closing the book restores every combat price.
    restoreSheet();
}

static void show(const char* text)
{
    combatManager& b=*gpCombatManager;
    if (text[0] && !b.IsQuickCombat() && b.mainWindow)
        b.mainWindow->combat_message(text,true,false);
}

void clearCasts()
{
    if (s_battle && gpCombatManager)
        castOver(*gpCombatManager);
    restoreCast();
    s_battle=false;
    memset(&s_cast,0,sizeof(s_cast));
    memset(&s_state,0,sizeof(s_state));
    memset(s_closed,0,sizeof(s_closed));
    s_opening[0]=s_opening[1]=openingReady;
    s_resistance[0]=s_resistance[1]=-1;
    memset(s_lent,0,sizeof(s_lent));
    clearMastery();
}

// Old saves may carry SpellDrift and CastPending values from earlier
// fights. Neither a hero's temporary bonuses nor pending rolls carry over.
void castField(combatManager& b)
{
    clearCasts();
    if (!handles(onBattleCast) && !handles(onSpellBook) && !handles(onBattleEffects))
        return;
    if (handles(onSpellBook))
        restoreSheet();
    s_battle=true;
    s_owner[0]=s_owner[1]=-1;
    if (!handles(onBattleCast))
        return;
    struct Enchantment {
        int spell, rounds, mastery, targets[21];
    };
    Enchantment opening[2]={{0}};
    int owner[2]={-1,-1};
    int side;
    for (side=0; side<2; ++side) {
        CastDelivery call(CastSetup,b);
        BattleCast& e=call.input;
        e.order.side=side;
        // BF&1000 includes a human garrison without a hero, even in quick combat.
        e.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
        e.order.week=read(CurrentMagicWeek,0);
        const hero* h=b.Heroes[side];
        if (caster(h)) {
            owner[side]=h->id;
            adventurer(h,e.leader);
            const int own=e.leader.spellSpecialty;
            e.known=unsigned(own)<kNumSpells && h->is_in_spellbook(SpellID(own));
        }
        e.cast.hero=owner[side];
        call.result.force=s_state.force[side];
        if (call.collect()) {
            s_state.force[side]=call.result.force;
            opening[side].spell=call.result.opening;
            opening[side].rounds=call.result.openingRounds;
            opening[side].mastery=call.result.openingMastery;
            memcpy(opening[side].targets,call.result.openingTargets,sizeof opening[side].targets);
        }
    }
    // Both sides choose their targets before any opening enchantment.
    for (side=0; side<2; ++side)
        if (opening[side].spell && b.Heroes[side] && b.Heroes[side]->id==owner[side])
            for (int i=0; i<b.numArmies[side] && i<21; ++i)
                if (opening[side].targets[i] && b.Armies[side][i].numTroops>0)
                    b.Armies[side][i].SetSpellInfluence(opening[side].spell,opening[side].rounds,
                                                        TSkillMastery(opening[side].mastery),NULL);
}

// 29844 runs after NextArmy in quick combat too. The calendar excludes
// school weeks but saved maps can still have one active.
void castVisible(combatManager& b)
{
    if (!s_battle || !handles(onBattleCast))
        return;
    CastDelivery call(CastVisible,b);
    call.input.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
    call.input.order.week=read(CurrentMagicWeek,0);
    if (!call.collect())
        return;
    const SpellGift& gift=call.result.gift;
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (!caster(h))
            continue;
        for (int id=0; id<kNumSpells; ++id) {
            if (gift.spells[id] && !h->SpellIsAvailable(id)) {
                s_lent[side][id]=true;
                h->SetSpellAccess(SpellID(id),false,true);
            }
        }
        if (gift.mana)
            h->mana=short(min(SHRT_MAX,h->mana+gift.mana));
    }
}

// A specialist's restricted spell list lasts one round. The hero's own
// book and the spells of equipped artifacts stay intact throughout.
void castRound(combatManager& b)
{
    if (!s_battle || b.InPlacementPhase || !handles(onBattleCast))
        return;
    memset(s_closed,0,sizeof(s_closed));
    for (int side=0; side<2; ++side) {
        CastForce& f=s_state.force[side];
        hero* h=b.Heroes[side];
        f.casts=0;
        if (!caster(h))
            continue;
        CastDelivery call(CastRound,b);
        call.input.cast.hero=h->id;
        call.input.order.side=side;
        call.input.order.week=read(CurrentMagicWeek,0);
        call.input.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
        adventurer(h,call.input.leader);
        call.result.force=f;
        if (call.collect())
            f=call.result.force;
    }
}

// After a battle. The scripts still close the spell that has won it.
void castOver(combatManager& b)
{
    if (!s_battle)
        return;
    castEnd(b);
    s_battle=false;
    masterOver();
    if (handles(onSpellBook))
        restoreSheet();
    // No second script call is needed, even if a week or owner changed.
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (h)
            for (int i=0; i<kNumSpells; ++i)
                if (s_lent[side][i] && !h->is_in_spellbook(SpellID(i)))
                    h->SetSpellAccess(SpellID(i),false,false);
    }
}

void snapshotCastingHero(const hero& h,int side,Adventurer& leader,CastOrder& order)
{
    adventurer(&h,leader);
    order.maximum=spellLimit(&h);
    order.week=read(CurrentMagicWeek,0);
    order.area=MAP_WIDTH;
    lessons(&h,order.upgrade);
    if (side<0)
        officerOf(&h,order.officer);
    else {
        order.side=side;
        officerState(side,order.officer);
    }
}

// The casting hero is fixed by the order. The current controller can
// change before resolution, including on the final spell of a battle.
static void snapshotOrder(CastDelivery& call, const combatManager& b, const CastPlan& c, const hero& h)
{
    BattleCast& e=call.input;
    const SpellID id=SpellID(c.spell);
    const int rank=min(3,max(0,int(h.get_spell_level(id,b.m_magicTerrain))));
    snapshotCast(e.cast,&h,id,h.GetPrimarySkill(ePriSkillPower),rank);
    e.cast.terrain=boostedSpellSchools(b.m_magicTerrain)&15;
    e.hex=c.hex;
    CastOrder& order=e.order;
    snapshotCastingHero(h,c.side,e.leader,order);
    order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
    order.automatic=b.autoCombatOn!=0;
    order.boosted=c.boosted;
    if (e.step==CastOffer) {
        const TSpellTraits& t=g_spellTraitsImp[id];
        for (int i=0; i<4; ++i)
            order.costs[i]=t.m_manaCost[i];
        return;
    }
    BattleCastResult& r=call.result;
    r.practice.state=s_state;
    memcpy(r.practice.upgrade,order.upgrade,sizeof r.practice.upgrade);
    for (int j=0; j<kNumSpells; ++j)
        r.practice.progress[j]=max(0,careerValue(h.id,SpellProgress+j));
    if (e.step==CastStart) {
        const army* at=combatManager::ValidHex(c.hex) ? b.cell[c.hex].get_army() : NULL;
        snapshotStack(e.subject,at);
        if (at) {
            const __int64 life=__int64(at->numTroops)*at->sMonInfo.hitPoints;
            e.health=life<0 ? 0 : life>INT_MAX ? INT_MAX : int(life);
        }
        strncpy(e.name,h.name,sizeof(e.name)-1);
        r.change.effect=e.cast.effect[rank];
        r.change.factor=e.cast.factor;
        r.change.mana=max(0,e.cast.mana-c.cost);
        return;
    }
    order.spent=b.bSpellsCast[c.side]!=0;
    order.lesson=c.lesson;
    order.elemental=c.elemental;
    const army* last=resolveStack(c.struck);
    if (last && c.hitSpell) {
        snapshotStack(e.subject,last);
        e.tier=last->sMonInfo.level;
        order.hitSpell=c.hitSpell;
        strncpy(e.name,akSpellTraits[c.hitSpell].m_name,sizeof(e.name)-1);
    }
    const army* arrow=resolveStack(c.arrow);
    order.arrow=arrow && arrow->numTroops<=0;
    order.arrows=min(1000,max(0,careerValue(h.id,ArrowWins)));
    for (int k=0; k<kNumSpells; ++k)
        r.finish.closed[k]=s_closed[c.side][k];
}

// Only the first offer goes to the caster. A decline keeps ordinary
// scaling. An invalidated dialog cannot charge the replacement hero.
static bool offerPower(combatManager& b, hero* h, CastPlan& c)
{
    if (!gpGame->IsLocalHuman(h->playerOwner))
        return true;
    CastDelivery call(CastOffer,b);
    snapshotOrder(call,b,c,*h);
    Listener listener;
    for (bool more=firstListener(onBattleCast,listener); more; more=nextListener(listener)) {
        if (!call.send(listener))
            continue;
        const BattleCastResult& r=call.result;
        if (!r.prompt[0] && !r.notice[0])
            continue;
        const bool question=r.prompt[0]!=0;
        NormalDialog(question ? r.prompt : r.notice,question ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                     -1,-1,RES_SPELL,c.spell);
        if (!activeListener(listener) || gpCombatManager!=&b || c.side!=call.input.order.side ||
            c.spell!=call.input.cast.spell || c.hex!=call.input.hex || b.currControl!=c.side || b.Heroes[c.side]!=h ||
            h->id!=call.input.cast.hero || h->id!=c.source || h->playerOwner!=c.player || h->mana!=call.input.cast.mana)
            return false;
        c.boosted=question && gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
        if (c.boosted)
            c.cost=r.charge;
        break;
    }
    return true;
}

// Listeners accumulate only validated changes. No game state is edited
// until the proposal for this stage is complete.
static bool collectOrder(CastDelivery& call, const hero* h)
{
    if (!call.collect())
        return false;
    const SpellPractice& practice=call.result.practice;
    s_state=practice.state;
    for (int i=0; i<kNumSpells; ++i) {
        if (practice.progress[i]!=max(0,careerValue(h->id,SpellProgress+i)))
            setCareerValue(h->id,SpellProgress+i,practice.progress[i]);
        if (practice.upgrade[i]!=min(1000,max(0,careerValue(h->id,SpellUpgrade+i))))
            setCareerValue(h->id,SpellUpgrade+i,practice.upgrade[i]);
    }
    return true;
}

// A cast can replace one mounted effect until its animation resolves.
const char* castSprite(const char* name)
{
    if (s_cast.sprite[0] && !stricmp(name,s_cast.originalSprite))
        return s_cast.sprite;
    return name;
}

static void stackOrder(const combatManager& b,bool afterMorale)
{
    if (!s_battle || unsigned(b.currControl)>=2 || !handles(onBattleCast))
        return;
    CastDelivery call(CastTurn,b);
    const int side=b.currControl;
    call.input.order.side=side;
    call.input.afterMorale=afterMorale;
    call.input.cast.hero=caster(b.Heroes[side]) ? b.Heroes[side]->id : -1;
    if (unsigned(b.currArmyGroup)<2 && unsigned(b.currArmyIndex)<=combatManager::MAX_COMBAT_ARMIES &&
        b.currArmyIndex<b.numArmies[b.currArmyGroup])
        snapshotStack(call.input.subject,b.get_current_army());
    call.result.force=s_state.force[side];
    if (call.collect())
        s_state.force[side]=call.result.force;
}

// 30264 and 33124 both draw before testing for a hero's spell.
void stackWeek(const combatManager& b)
{
    stackOrder(b,false);
}

// BA:Q at 33122 sees a switch to quick combat with Q on the very next order.
void stackLesson(const combatManager& b)
{
    stackOrder(b,true);
}

// A watched spell becomes available immediately. Its reward belongs to
// this hero and is shown after the cast, even when it ends combat.
static void observeCast(combatManager& b, CastPlan& cast)
{
    const int side=1-cast.side;
    hero* observer=b.Heroes[side];
    hero* source=b.Heroes[cast.side];
    Listener listener;
    if (!observer || unsigned(observer->id)>=kNumHeroes || !firstListener(onBattleCast,listener))
        return;
    do {
        CastDelivery call(CastObservation,b);
        BattleCast& e=call.input;
        const SpellID spell=SpellID(cast.spell);
        int rank=min(3,max(0,int(source->get_spell_level(spell,b.m_magicTerrain))));
        snapshotCast(e.cast,source,spell,source->GetPrimarySkill(ePriSkillPower),rank);
        e.cast.terrain=boostedSpellSchools(b.m_magicTerrain)&15;
        e.hex=cast.hex;
        e.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
        e.order.side=cast.side;
        adventurer(observer,e.leader);
        e.known=observer->is_in_spellbook(spell);
        strncpy(e.name,observer->name,sizeof(e.name)-1);
        if (!call.send(listener))
            continue;
        const BattleCastResult& r=call.result;
        if ((r.learn && (e.known || !e.leader.worn[eArtifactSpellbook] || cast.spell<kFirstCombatSpell)) ||
            (r.lessonPower && (!r.learn || !e.leader.human)) || bool(r.lessonPower)!=bool(r.notice[0])) {
            rejectRequest(listener,"invalid spell observation");
            continue;
        }
        if (!r.learn)
            continue;
        observer->AddSpell(spell);
        s_closed[side][cast.spell]=false;
        cast.observer=observer->id;
        cast.owner=observer->playerOwner;
        cast.learned=r.lessonPower;
        strcpy(cast.notice,r.notice);
        return;
    } while (nextListener(listener));
}

static bool finishLesson(combatManager& b, const CastPlan& cast)
{
    hero* observer=b.Heroes[1-cast.side];
    if (!cast.learned || !observer || observer->id!=cast.observer || observer->playerOwner!=cast.owner)
        return true;
    if (!b.IsQuickCombat()) {
        const MemoryActor actor=MemoryActor::forHero(cast.observer,cast.owner);
        NormalDialog(cast.notice,NORMAL_DIALOG_DEFAULT,-1,-1,RES_SPELL,cast.spell,-1,0,-1,0,-1,0);
        if (!actor.current() || b.Heroes[1-cast.side]!=observer)
            return false;
    }
    if (observer->GetPrimarySkill(ePriSkillPower)<99)
        observer->AdjustPrimarySkill(ePriSkillPower,cast.learned);
    return true;
}

void castBegin(combatManager& b,int spell,int hex)
{
    if (s_cast.sprite[0])
        b.gCurLoadedSpellEffect=eSpellEffectNone;
    restoreCast();
    memset(&s_cast,0,sizeof(s_cast));
    const int side=b.currControl;
    if (!s_battle || unsigned(spell)>=kNumSpells || unsigned(side)>1)
        return;
    hero* h=b.Heroes[side];
    if (!caster(h) || !spellPermitted(h,spell))
        return;
    s_cast.spell=spell;
    s_cast.rage=g_spellTraitsImp[spell].m_mastery_bonus[eMasteryExpert];
    s_cast.side=side;
    s_cast.hex=hex;
    s_cast.source=h->id;
    s_cast.player=h->playerOwner;
    if (!handles(onBattleCast))
        return;
    observeCast(b,s_cast);
    if (!offerPower(b,h,s_cast)) {
        memset(&s_cast,0,sizeof(s_cast));
        return;
    }
    CastDelivery call(CastStart,b);
    snapshotOrder(call,b,s_cast,*h);
    if (!collectOrder(call,h))
        return;

    TSpellTraits& t=g_spellTraitsImp[spell];
    const CastChange& r=call.result.change;
    s_cast.rank=call.input.cast.mastery;
    s_cast.effect=t.m_mastery_bonus[s_cast.rank];
    s_cast.power=t.m_power_factor;
    s_cast.flags=t.m_flags;
    s_cast.lesson=r.lesson!=0;
    s_cast.elemental=r.elemental!=0;
    s_cast.applied=true;
    t.m_mastery_bonus[s_cast.rank]=r.effect;
    t.m_power_factor=r.factor;
    if (r.mirror)
        t.m_flags=(t.m_flags&~SPELL_TARGET_ALWAYS_SINGLE)|SPELL_TARGET_MASS_AT_EXPERT;
    s_cast.rage=t.m_mastery_bonus[eMasteryExpert];
    if (r.sprite[0] && ResourceManager::OpenClassSheets()) {
        strcpy(s_cast.originalSprite,r.originalSprite);
        strcpy(s_cast.sprite,r.sprite);
        b.gCurLoadedSpellEffect=eSpellEffectNone;
    }
    if (r.renew==1) {
        army* a=resolveStack(call.input.subject);
        if (a)
            a->CancelIndividualSpell(spell);
    } else if (r.renew) {
        const int team=r.renew==2 ? side : 1-side;
        for (int i=0; i<b.numArmies[team] && i<21; ++i)
            b.Armies[team][i].CancelIndividualSpell(spell);
    }
    for (int team=0; team<2; ++team) {
        for (int j=0; j<b.numArmies[team] && j<21; ++j) {
            army& a=b.Armies[team][j];
            const int index=team*21+j;
            if (r.speed[index] && a.numTroops>0 && a.armyType==call.input.targets[index].unit)
                a.sMonInfo.speed=r.speed[index];
        }
    }
    // The accepted offer and Clone surcharge follow training and
    // recasting. The game still takes its ordinary spell cost afterward.
    h->mana=short(r.mana);
    show(call.result.notice);
}

// The duration of the scripts replaces the one of the game. A spell for a
// whole army reaches the stacks of its own kind of target. False if the only
// target has resisted.
static bool prolong(combatManager& b,int side,int spell,int hex,int turns)
{
    if (combatManager::ValidHex(hex)) {
        army* a=b.cell[hex].get_army();
        if (a && a->spellInfluence[spell]<=0)
            return false;
        if (a)
            a->spellInfluence[spell]=turns;
        return true;
    }
    const int karma=akSpellTraits[spell].m_karma;
    if (!karma)
        return true;
    const int team=karma>0 ? side : 1-side;
    for (int i=0; i<b.numArmies[team] && i<21; ++i)
        if (b.Armies[team][i].spellInfluence[spell]>0)
            b.Armies[team][i].spellInfluence[spell]=turns;
    return true;
}

// The spell table has already been restored. Pass the expert effect of
// the actual cast to any rules reacting to its resolution.
static void closeCast(combatManager& b,const CastPlan& c,int& turns,int& rage)
{
    if (!s_battle || !c.spell)
        return;
    const int side=c.side;
    hero* h=b.Heroes[side];
    if (!caster(h) || h->id!=c.source || h->playerOwner!=c.player || !handles(onBattleCast))
        return;
    CastDelivery call(CastResolve,b);
    snapshotOrder(call,b,c,*h);
    if (!collectOrder(call,h))
        return;
    const CastFinish& r=call.result.finish;
    if (r.arrowWins)
        setCareerValue(h->id,ArrowWins,r.arrowWins);
    turns=r.turns;
    rage=c.rage;
    if (r.recast) {
        for (int i=0; i<kNumSpells; ++i)
            s_closed[side][i]=r.closed[i]!=0;
        b.bSpellsCast[side]=0;
        if (b.mainWindow && !b.IsQuickCombat() && side==b.currControl && b.IsLocalHuman[side])
            b.mainWindow->WidgetClearStatus(TCombatWindow::COMBAT_CAST_SPELL_ID,
                widget::WIDGET_DIMMED|widget::WIDGET_DIMMED_NODRAW);
    }
    for (int j=0; j<4; ++j) {
        const CastMessage& message=r.messages[j];
        show(message.text);
        if (message.sound[0] && !b.IsQuickCombat())
            launch_sample(message.sound);
    }
}

void castEnd(combatManager& b)
{
    if (s_cast.sprite[0])
        b.gCurLoadedSpellEffect=eSpellEffectNone;
    restoreCast();
    const CastPlan c=s_cast;
    memset(&s_cast,0,sizeof(s_cast));
    const int side=c.side;
    int turns=0,rage=c.rage;
    if (s_battle && c.spell && !finishLesson(b,c))
        return;
    closeCast(b,c,turns,rage);
    masterDone(b,rage);
    if (turns)
        prolong(b,side,c.spell,c.hex,turns);
}

bool spellPermitted(const hero* who,int spell)
{
    if (!s_battle || !gpCombatManager || unsigned(spell)>=kNumSpells)
        return true;
    for (int side=0; side<2; ++side)
        if (who && who==gpCombatManager->Heroes[side])
            return !s_closed[side][spell];
    return true;
}

bool castBoosted()
{
    return s_cast.boosted;
}

// 38661 and 38676
static bool castNote(combatManager& b,const char* hint,int resistance,char* text)
{
    const int side=b.currControl;
    std::auto_ptr<BookCall> book(new BookCall(hint ? TargetHint : CastSummary,b.Heroes[side],side));
    SpellBook& e=book->input;
    if (hint)
        strncpy(e.hint,hint,sizeof(e.hint)-1);
    e.force=s_state.force[side];
    e.ward=resistance;
    e.spent=b.bSpellsCast[side]!=0;
    const int spell=e.power.foresight.spell;
    if (spell>0)
        strncpy(e.prophecy,akSpellTraits[spell].m_name,sizeof(e.prophecy)-1);
    if (!book->read() || !book->result.pages[0][0])
        return false;
    strcpy(text,book->result.pages[0]);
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

bool openingSpell(int side,int spell)
{
    return gpCombatManager && unsigned(side)<2 && spell>0 && s_opening[side]==spell &&
        Cast::active(spell) && Cast::source()==gpCombatManager->Heroes[side];
}

// The last stack a damage spell of the hero has hit learns the hero more.
void castStruck(const army* target,int spell)
{
    s_cast.hitSpell=spell;
    snapshotStack(s_cast.struck,target);
}

void castArrow(const army* target)
{
    snapshotStack(s_cast.arrow,target);
}

// The first successful opening cast is free. The spell goes through the
// normal targeting, damage and animation paths, then the order resumes.
void battlemageCast(combatManager& b,int side)
{
    if (!s_battle || !handles(onBattleCast) || b.InPlacementPhase || unsigned(side)>1 || s_opening[side]!=openingReady)
        return;
    hero* h=b.Heroes[side];
    if (!caster(h) || !h->IsWieldingArtifact(eArtifactSpellbook))
        return;
    CastDelivery call(CastOpening,b);
    BattleCast& e=call.input;
    e.cast.hero=h->id;
    snapshotCastingHero(*h,side,e.leader,e.order);
    e.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
    for (int i=0; i<kNumSpells; ++i)
        e.learned[i]=h->is_in_spellbook(SpellID(i));
    if (!call.collect() || call.result.target<0 || call.result.target>=b.numArmies[1-side])
        return;
    const BattleSpell& strike=call.result.strike;
    const army& target=b.Armies[1-side][call.result.target];
    if (!target.IsActive() || !combatManager::ValidHex(target.gridIndex) ||
        !h->is_in_spellbook(SpellID(strike.spell)))
        return;
    const int mana=h->mana;
    const ECombatSide control=b.currControl;
    const int action=b.giNextAction;
    b.giNextAction=COMBAT_ACTION_NONE;
    b.currControl=ECombatSide(side);
    s_opening[side]=strike.spell;
    b.CastSpell(SpellID(strike.spell),target.gridIndex,combatManager::eCasterHero,-1,
                TSkillMastery(strike.rank),strike.power);
    s_opening[side]=openingSpent;
    b.currControl=control;
    b.giNextAction=action;
    b.bSpellsCast[side]=0;
    if (b.Heroes[side]==h && h->id==e.cast.hero)
        h->mana=short(mana);
}

// 32945 the lessons of a hero.
bool spellStudy(hero* who)
{
    if (!caster(who) || !handles(onSpellBook))
        return false;
    std::auto_ptr<BookCall> book(new BookCall(TrainingPages,who));
    if (!book->read() || !book->result.pages[0][0])
        return false;
    // The four schools, the title and two lines of Fire that did not fit.
    const char* texts[6];
    for (int i=0; i<6; ++i)
        texts[i]=book->result.pages[i];
    if (!haveWindow(WindowKindSpellTraining)) {
        const char* schools[5];
        for (int k=0; k<5; ++k) {
            schools[k]=book->result.labels[k];
            if (!schools[k][0])
                return false;
        }
        int page=0;
        while ((page=askRadio(texts[4],schools,5,page))>=0 && page<4)
            NormalDialog(texts[page],NORMAL_DIALOG_DEFAULT);
        return true;
    }
    return showTexts(WindowKindSpellTraining,texts,1,6);
}

// Each side has eight saved slots. Every slot holds its creature and two
// words of ten three-bit mastery values, with zero meaning no enchantment.
// The low four bits are the old side and replay flags. New records also
// identify the slots, so a second Druid cannot change the first one's picks.
enum { attackMark=1, defenseMark=2, slotShift=4 };

static int druidField(int side,int slot)
{
    return DruidRecord+1+(side*8+slot)*3;
}

static bool memoryRequest(CastDelivery& call,const hero& who,int side)
{
    BattleCast& e=call.input;
    e.cast.hero=who.id;
    e.order.side=side;
    e.order.week=read(CurrentMagicWeek,0);
    adventurer(&who,e.leader);
    return call.collect();
}

static void rememberStack(const hero& who,const army& a,int side,int slot,const CastMemory& memory)
{
    int bits[2]={0,0};
    for (int i=0; i<20; ++i) {
        const int id=memory.spells[i];
        if (!id)
            continue;
        const int rounds=a.spellInfluence[id];
        if (rounds>0 && rounds<=memory.maxRounds)
            bits[i/10]|=(1+(a.get_spell_level(SpellID(id))&3))<<(i%10*3);
    }
    const int first=druidField(side,slot);
    setCareerValue(who.id,first,a.armyType+1);
    setCareerValue(who.id,first+1,bits[0]);
    setCareerValue(who.id,first+2,bits[1]);
}

void rememberMagic(hero* const* who)
{
    if (!handles(onBattleCast) || !gpCombatManager)
        return;
    const combatManager& b=*gpCombatManager;
    for (int side=0; side<2; ++side) {
        const hero* h=who[side];
        if (!caster(h) || unsigned(s_owner[side])>=kNumPlayers || h->playerOwner!=s_owner[side])
            continue;
        CastDelivery call(CastRemember,b);
        call.input.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
        if (!memoryRequest(call,*h,side) || !call.result.memory.maxRounds)
            continue;
        const CastMemory& memory=call.result.memory;
        const int slots=memory.slots;
        // Keep only this battle's spells. An empty draw must still replace
        // the earlier occupant of that slot.
        for (int i=1; i<=48; ++i)
            if (careerValue(h->id,DruidRecord+i))
                setCareerValue(h->id,DruidRecord+i,0);
        for (int slot=0; slot<8 && slot<b.numArmies[side]; ++slot) {
            const army& a=b.Armies[side][slot];
            if ((slots & (1<<slot)) && a.numTroops>0 && a.armyType!=eCreatureNone)
                rememberStack(*h,a,side,slot,memory);
        }
        setCareerValue(h->id,DruidRecord,slots ? (slots<<slotShift)|(side ? defenseMark : attackMark) : 0);
    }
}

// Older saves only know the last three battlefield stack numbers.
static int oldDraws(int side)
{
    int slots=0;
    for (int i=0; i<3; ++i) {
        const int slot=read(DruidDraw,i)-21*side;
        if (unsigned(slot)<8)
            slots|=1<<slot;
    }
    return slots;
}

static void recallStacks(combatManager& b,int side,int from,const CastMemory& memory)
{
    const int id=b.Heroes[side]->id;
    for (int slot=0; slot<8 && slot<b.numArmies[side]; ++slot) {
        army& a=b.Armies[side][slot];
        const int first=druidField(from,slot);
        if (a.numTroops<=0 || !(memory.slots & (1<<slot)) || careerValue(id,first)!=a.armyType+1)
            continue;
        for (int i=0; i<20; ++i) {
            const int level=careerValue(id,first+1+i/10)>>(i%10*3)&7;
            if (!memory.spells[i] || level<1 || level>eMasteryExpert+1)
                continue;
            a.SetSpellInfluence(memory.spells[i],memory.turns,TSkillMastery(level-1),NULL);
            if (memory.sound[0] && !b.IsQuickCombat())
                launch_sample(memory.sound);
        }
    }
}

// A replay restores this hero's unconsumed pre-fight record.
void recallMagic(combatManager& b,bool afterTactics)
{
    if (!s_battle || !handles(onBattleCast))
        return;
    for (int side=0; side<2; ++side) {
        const hero* h=b.Heroes[side];
        if (!caster(h))
            continue;
        s_owner[side]=h->playerOwner;
        const int record=careerValue(h->id,DruidRecord);
        if (!(record & (attackMark|defenseMark)))
            continue;
        const int from=record & attackMark ? 0 : 1;
        const int slots=(record>>slotShift)&255;
        CastDelivery call(CastRecall,b);
        call.input.order.humanBattle=b.IsHuman[0] || b.IsHuman[1];
        call.input.afterTactics=afterTactics;
        call.input.savedSlots=slots ? slots : oldDraws(from);
        if (!memoryRequest(call,*h,side) || !call.result.memory.turns)
            continue;
        setCareerValue(h->id,DruidRecord,0);
        recallStacks(b,side,from,call.result.memory);
    }
}
}
