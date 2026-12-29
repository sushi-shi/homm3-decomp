#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "townmgr.h"
#include "soundmgr.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "creature_bank_types.h"
#include "sskilltraits.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "cmbtmgr.h"
#include "misc.h"
#include "era.h"
#include "era_arcana.h"
#include "era_actor.h"
#include "era_hits.h"
#include "era_officers.h"
#include "era_relics.h"
#include "era_creatures.h"
#include "era_career.h"
#include "era_achievements.h"
#include "era_sorcery.h"
#include "era_window.h"
#include "era_dialog.h"
#include "era_demolition.h"
#include "era_rewards.h"
#include "era_skills.h"
#include "era_ranks.h"
#include "era_night.h"
#include "era_repairs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

static bool active(const hero* h)
{
    return advancedClasses() && h && unsigned(h->id)<kNumHeroes &&
           unsigned(h->playerOwner)<kNumPlayers && unsigned(h->hero_class)<kNumHeroClasses;
}

static hero* marketVisitor(const town& city)
{
    if (unsigned(city.occupyingHero)>=kNumHeroes || unsigned(giCurPlayer)>=kNumPlayers ||
        city.playerOwner!=giCurPlayer || !gpGame->IsLocalHuman(giCurPlayer))
        return NULL;
    hero* who=gpGame->GetHero(city.occupyingHero);
    return active(who) && who->id==city.occupyingHero && who->playerOwner==giCurPlayer ? who : NULL;
}

// Ss_Popup.txt, the Market of Time, lines 35109 to 35299. Each blow after the first
// look costs 1000 gold and takes one rank in three cases.
//
//   +----------------------+
//   |       [shaman]       |     welcome -> choose a skill -> look -> blow
//   |         text         |       -> blow -> ... -> forgotten
//   |  [o] name  [o] name  |
//   |  [o] name  [o] name  |     The marked skill lies under two pictures. A
//   |  ...                 |     click on them is the first look as well.
//   |    [OK]     [Stop]   |
//   +----------------------+
class MarketWindow : public WindowDriver {
    enum { Text=2, Caption, Caption2, Marker, Marker2, Skill=10, Name=20, Places=10, Row=22, Stop=30721, Hit };
    enum { Welcome, Choose, Blow, Forgotten };
    const town& m_city;
    hero* m_who;
    const int m_owner;
    const THeroID m_visitor;
    int m_known[kNumSecSkills];
    int m_count;
    bool m_chosen;
    TimeMarket m_state;
    TimeMarketResult m_words;

    static int left(int place) { return place%2 ? 180 : 36; }
    static int top(int place) { return 158+place/2*Row; }

    bool current() const
    {
        return giCurPlayer==m_owner && m_city.occupyingHero==m_visitor && marketVisitor(m_city)==m_who;
    }

    void ask(int phase, WindowResult& r)
    {
        i32& gold=gpGame->player[m_owner].resources[GOLD];
        m_state.phase=phase;
        if (m_state.skill>=0)
            m_state.rank=skillRank(m_who,m_state.skill);
        m_state.gold=max(0L,gold);
        m_state.helmet=m_who->get_artifact(eArtifactSlotHead).type>0;
        memset(&m_words,0,sizeof(m_words));
        TimeMarket e=m_state;
        e.skill=max(0,int(e.skill));
        if (!emit(e,m_words)) {
            r.close=WindowCloseCancel;
            return;
        }
        for (int i=0; i<2; ++i)
            if (m_words.sounds[i][0])
                launch_sample(m_words.sounds[i]);
        if (m_words.cost) {
            if (!current() || phase!=Blow || m_state.skill<0 || !m_state.rank || m_words.cost>gold ||
                skillRank(m_who,m_state.skill)!=m_state.rank) {
                r.close=WindowCloseCancel;
                return;
            }
            gold-=m_words.cost;
            if (m_words.lower) {
                setRank(m_who,m_state.skill,m_state.rank-1);
                reviewCareer(m_who,false);
            }
        }
        m_state.count+=m_words.go!=0;
        setText(r,Text,m_words.text);
        setText(r,Caption,m_words.accept);
        setText(r,Caption2,m_words.cancel);
    }

    void clear(WindowResult& r) const
    {
        for (int i=0; i<Places; ++i) {
            setVisible(r,Skill+i,false);
            setVisible(r,Name+i,false);
        }
        setVisible(r,Marker,false);
        setVisible(r,Marker2,false);
    }

    void list(WindowResult& r)
    {
        for (int i=0; i<m_count && i<Places; ++i) {
            setVisible(r,Skill+i,true);
            setVisible(r,Name+i,true);
            setFrame(r,Skill+i,m_known[i]);
            setSpot(r,Name+i,left(i)+25,top(i));
            setText(r,Name+i,akSSkillTraits[m_known[i]].m_name);
        }
    }

    void mark(int place, WindowResult& r)
    {
        m_state.skill=m_known[place];
        m_state.count=1;
        setVisible(r,Marker,true);
        setVisible(r,Marker2,true);
        setSpot(r,Marker,left(place)-5,top(place)-2);
        setSpot(r,Marker2,left(place)+119,top(place)-2);
        enableItem(r,Hit,true);
    }

    void strike(WindowResult& r)
    {
        m_chosen=true;
        ask(skillRank(m_who,m_state.skill) ? Blow : Forgotten,r);
    }

public:
    MarketWindow(const town& city,hero* who) : m_city(city),m_who(who),m_owner(who->playerOwner),
        m_visitor(city.occupyingHero),m_count(0),m_chosen(false)
    {
        memset(&m_state,0,sizeof(m_state));
        m_state.skill=-1;
        // Both views include unplaced skills and show a joined Warfare
        // rank once. Its two mirrors must not displace other lessons.
        const int machine=warfareIcon(who);
        for (int i=0; i<kNumSecSkills; ++i)
            if (who->SSLevel[i] && (!machine || !warfareMember(i) || machine==i))
                m_known[m_count++]=i;
    }
    bool fits() const { return m_count<=Places; }
    bool chosen() const { return m_chosen; }

    void choosePlain()
    {
        const MemoryActor actor=MemoryActor::forHero(m_visitor,m_owner);
        std::auto_ptr<WindowResult> result(new WindowResult);
        memset(result.get(),0,sizeof(*result));
        ask(Welcome,*result);
        if (result->close)
            return;
        int first=0;
        while (actor.current() && current()) {
            const char* rows[12];
            int count=0;
            while (count<Places && first+count<m_count) {
                rows[count]=akSSkillTraits[m_known[first+count]].m_name;
                ++count;
            }
            int buttons=count;
            if (!fits())
                rows[buttons++]="More skills";
            rows[buttons++]="Stop";
            const int choice=askRadio(m_words.text,rows,buttons,buttons-1);
            if (!actor.current() || !current() || choice<0 || choice>=buttons-1)
                return;
            if (choice<count) {
                m_state.skill=m_known[first+choice];
                m_state.count=1;
                break;
            }
            first=first+count>=m_count ? 0 : first+count;
        }
        while (m_state.skill>=0 && actor.current() && current()) {
            memset(result.get(),0,sizeof(*result));
            strike(*result);
            if (result->close)
                return;
            if (!m_words.go || !skillRank(m_who,m_state.skill)) {
                NormalDialog(m_words.text,NORMAL_DIALOG_DEFAULT);
                return;
            }
            NormalDialog(m_words.text,NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
                return;
        }
    }

    virtual void answer(const Window& e, WindowResult& r)
    {
        if (!current()) {
            r.close=WindowCloseCancel;
            return;
        }
        if (e.action==WindowActionOpen) {
            clear(r);
            ask(Welcome,r);
        } else if (e.action==WindowActionPress && e.item>=Skill && e.item<Name+Places) {
            if ((e.item-Skill)%Places<m_count)
                mark((e.item-Skill)%Places,r);
        } else if (e.action!=WindowActionRelease) {
            return;
        } else if (e.item==Stop) {
            launch_sample("Wi_WS_04.wav");
            launch_sample("WoodDRClose.wav");
            r.close=WindowCloseCancel;
        } else if ((e.item==Marker || e.item==Marker2) && m_state.skill>=0) {
            clear(r);
            strike(r);
        } else if (e.item==Hit && m_state.skill<0) {
            enableItem(r,Hit,false);
            ask(Choose,r);
            list(r);
        } else if (e.item==Hit && m_state.phase==Forgotten) {
            r.close=WindowCloseAccept;
        } else if (e.item==Hit) {
            if (m_state.count==1)
                clear(r);
            strike(r);
        }
    }
};

// The menu button and marketplace right-click bind the same current visitor.
bool timeMarket(town& city)
{
    if (!advancedClasses() || !handles(onTimeMarket))
        return false;
    hero* who=marketVisitor(city);
    if (!who)
        return false;
    MarketWindow driver(city,who);
    launch_sample("Warlock Bank 01.wav");
    WindowState state;
    state.player=who->playerOwner;
    state.subject=who->id;
    state.name=who->name;
    if (!haveWindow(WindowKindTimeMarket) || !driver.fits())
        driver.choosePlain();
    else
        showWindow(WindowKindTimeMarket,state,&driver);
    if (gpTownManager && gpTownManager->currTown==&city)
        refreshDialog(); // 35125, after closing the Market of Time
    // Without demolition the game shows its text if no skill was chosen (35091).
    return demolition() || driver.chosen();
}

void snapshotStock(int player)
{
    if (!advancedClasses())
        return;
    for (int i=0; i<8; ++i)
        store(PreviousStock,player*8+i,i==7 ? read(Mithril,player) : gpGame->player[player].resources[i]);
}

// Nobility waits for the hero's town: once a week, again after the offer was
// declined or found no dwelling, or not at all until the next week.
enum { eNobilityDone, eNobilityReady, eNobilityDeclined };

void nobleWeek()
{
    if (!advancedClasses() || gpGame->day!=1)
        return;
    for (int id=0; id<kNumHeroes; ++id)
        if (gpGame->GetHero(THeroID(id))->playerOwner>=0)
            store(NobleGrowth,id,eNobilityReady);
}

static bool roams(const hero* who)
{
    Career current;
    getCareer(who,current);
    return (current.path==4 || current.path==5) && current.level>=4;
}

// Plunder_Ability returns the hero to these movement points.
void noteStride(hero* who)
{
    if (active(who) && roams(who))
        store(StepStart,who->id,max(0,int(who->currMobility)));
}

// The creature shown at each level comes from the upgraded dwelling when built.
static bool recruits(hero* who,town& site,int occasion,NobilityResult& r,int* units,int* dwelling)
{
    if (!handles(onNobility) || unsigned(site.townType)>=9)
        return false;
    Nobility e={{0}};
    adventurer(who,e.leader);
    strncpy(e.name,who->name,sizeof(e.name)-1);
    e.occasion=occasion;
    for (int i=0; i<7; ++i) {
        e.units[i]=-1;
        dwelling[i]=i;
        if (site.HasBuilding(DWELLING_0_UPG_ID+i,true))
            dwelling[i]+=7;
        else if (!site.HasBuilding(DWELLING_0_ID+i,true))
            continue;
        int type=gDwellingType[site.townType][dwelling[i]];
        if (unitAvailable(type))
            e.units[i]=type;
    }
    memcpy(units,e.units,sizeof(e.units));
    return emit(e,r);
}

static void addRecruits(short& stock,int bonus)
{
    stock=short(stock+min(bonus,SHRT_MAX-stock));
}

// Each tier has a single available dwelling. Use the same stock that
// supplied the picture, whether the recruits come from Nobility or Plunder.
static void settle(town& site,const NobilityResult& r,const int* units,const int* dwelling)
{
    for (int i=0; i<7; ++i)
        if (units[i]>=0)
            addRecruits(site.population[dwelling[i]],r.bonus[i]);
}

// The hero sets out. A computer player's hero that stands in the town of a
// computer player leaves the recruits of Nobility behind.
void heroSteps(hero* who)
{
    if (!active(who))
        return;
    if (read(NobleGrowth,who->id)==eNobilityDeclined)
        store(NobleGrowth,who->id,eNobilityReady);
    if (!gpGame->IsHuman(who->playerOwner) && read(NobleGrowth,who->id) && who->SSLevel[eSecSkillNavigation]) {
        int id=gpGame->GetTownId(who->mapX,who->mapY,who->mapZ);
        town* site=id<0 ? NULL : gpGame->GetTown(id);
        if (site && site->playerOwner>=0 && !gpGame->IsHuman(site->playerOwner)) {
            NobilityResult r={{0}};
            int units[7],dwelling[7];
            store(NobleGrowth,who->id,eNobilityDone);
            if (recruits(who,*site,1,r,units,dwelling))
                settle(*site,r,units,dwelling);
        }
    }
    noteStride(who);
}

static bool nobleGuest(int id,town& site,int item)
{
    if (unsigned(id)>=kNumHeroes)
        return false;
    hero* who=gpGame->GetHero(THeroID(id));
    int state=read(NobleGrowth,id);
    if (state==eNobilityDeclined && item>=CASTLE_FORT_ID && item<=CASTLE_CASTLE_ID)
        state=eNobilityReady;
    if (!active(who) || state!=eNobilityReady || !who->SSLevel[eSecSkillNavigation])
        return false;
    NobilityResult r={{0}};
    int units[7],dwelling[7];
    if (!recruits(who,site,0,r,units,dwelling))
        return false;
    TNormalDialogInfo offer;
    offer.dialog_text=r.text;
    offer.x=offer.y=DIALOG_CENTER;
    offer.width=256;
    offer.height=128;
    offer.text_widget_x=20;
    offer.text_widget_y=30;
    offer.iMBType=NORMAL_DIALOG_YESNO;
    offer.iSpecial=NORMAL_DIALOG_NO_SPECIAL;
    offer.timeout=0;
    int n=0, i;
    for (i=0; i<7; ++i)
        if (units[i]>=0 && r.bonus[i]>0)
            offer.icons[n++].set(RES_MONSTER,r.bonus[i]<<16 | units[i]);
    for (i=n; i<TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; ++i)
        offer.icons[i].set(const_no_resource,-1);
    store(NobleGrowth,id,eNobilityDeclined);
    if (!n)
        return false;
    CalculateNormalDialogSize(offer);
    DoNormalDialog(offer);
    if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
        return true;
    store(NobleGrowth,id,eNobilityDone);
    settle(site,r,units,dwelling);
    return true;
}

// Every left click on the town screen asks first the visitor, then the
// garrison. Fort, Citadel and Castle ask again after a refusal.
bool nobleGuests(town& site,int item)
{
    if (!advancedClasses())
        return false;
    bool visitor=nobleGuest(site.occupyingHero,site,item);
    return nobleGuest(site.garrisonHero,site,item) || visitor;
}

// A defeated guard outside a town is not a conquest. Both unguarded
// entries and successful sieges come here after the game changes owners.
void plunderTown(hero* who,town& site,int previous)
{
    if (!active(who) || site.playerOwner!=who->playerOwner ||
        (previous!=NO_PLAYER && (unsigned(previous)>=kNumPlayers || gpGame->OnSameTeam(previous,site.playerOwner))))
        return;
    int day=gpGame->get_current_turn();
    if (day<read(PlunderedTown,site.id))
        return;
    NobilityResult r={{0}};
    int units[7],dwelling[7];
    if (!recruits(who,site,2,r,units,dwelling) || !r.gold)
        return;
    if (gpGame->IsLocalHuman(who->playerOwner))
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT);
    const i32 stock=gpGame->player[who->playerOwner].resources[GOLD];
    who->GiveResource(GOLD,min(r.gold,INT_MAX-max(0,int(stock))));
    store(PlunderedTown,site.id,day+14);
    settle(site,r,units,dwelling);
    if (gpGame->IsLocalHuman(who->playerOwner))
        refreshDialog(); // 8558
}

// The mornings of all heroes from the second day on, rule by rule as the scripts
// go: lines 8564, 10154, 10178, 16135, 16720, 19415 and 19670. The names and the
// order of the choices are those of schema.py.
void careerMorning(int player)
{
    turnClock(player,true);
    enum { dayGrowth, dayFirebird, dayEstates, dayStatue, dayPendant, dayStores, dayGlyph };
    if (!advancedClasses() || !handles(onCareerDay) || gpGame->get_current_turn()<=1)
        return;
    static const int kinds[10]={109,110,111,112,113,114,115,116,117,eArtifactCornucopia};
    static CareerDay e;
    static CareerDayResult r;
    int first=0;
    while (first<kNumPlayers && gpGame->playerDead[first])
        ++first;
    for (int phase=dayGrowth; phase<=dayGlyph; ++phase) {
        // The first player settles packed income for every owner exactly once.
        if (phase==dayStores ? player!=first : phase!=dayEstates && gpGame->day!=1)
            continue;
        bool goodsGiven=false;
        for (int id=0; id<kNumHeroes; ++id) {
            hero* who=gpGame->GetHero(THeroID(id));
            if (!active(who) || (phase!=dayStores && who->playerOwner!=player))
                continue;
            memset(&e,0,sizeof(e));
            memset(&r,0,sizeof(r));
            e.phase=phase;
            adventurer(who,e.leader);
            strncpy(e.name,who->name,sizeof(e.name)-1);
            int i;
            for (i=0; i<7; ++i) {
                readCompany(e.troops[i],who,i);
                if (e.troops[i].unit>=0)
                    strncpy(e.names[i],akCreatureTypeTraits[e.troops[i].unit].m_plural_name,sizeof(e.names[i])-1);
            }
            for (i=0; i<10; ++i) {
                e.supplies[i].total=carried(who,kinds[i]);
                for (int slot=0; slot<kNumArtifactSlots; ++slot)
                    e.supplies[i].worn+=who->get_artifact(TArtifactSlot(slot)).type==kinds[i];
            }
            r.unit=r.picture=-1;
            if (!emit(e,r))
                continue;
            armyGroup& group=who->heroArmy;
            for (i=0; i<7; ++i) {
                if (r.extra[i] && e.troops[i].unit>=0)
                    group.numTroops[i]+=min(r.extra[i],INT_MAX-group.numTroops[i]);
                if (r.gathered[i])
                    store(GatheredTroops,id*7+i,read(GatheredTroops,id*7+i)+r.gathered[i]);
            }
            if (r.unit>=0 && unitAvailable(r.unit))
                addStack(group,r.unit,r.recruits,-1);
            syncRanks(group);
            i32* stock=gpGame->player[who->playerOwner].resources;
            for (i=0; i<NUM_RESOURCES; ++i) {
                stock[i]=min(i32(INT_MAX-r.goods[i]),stock[i])+r.goods[i];
                if (r.goods[i])
                    goodsGiven=true;
            }
            if (r.text[0] && gpGame->IsLocalHuman(player))
                NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,r.picture,r.item,-1,0,-1,0,-1,0);
            if (r.experience)
                who->GiveExperience(min(r.experience,INT_MAX-who->experience),true,false);
        }
        // 10204. All seven specialists share one redraw before the next
        // morning messages, including the Pendant and the week of magic.
        if (phase==dayEstates && goodsGiven && gpGame->IsLocalHuman(player))
            refreshMapResources();
    }
}

// The original's handlers after a battle, in their order.
void spoils(hero* const* sides,const int units[2][7],const int counts[2][7],int winner,bool human)
{
    if (!handles(onBattleReward) ||
        !fieldRewards(FieldRecovery,sides,winner,human,units,counts))
        return;
    if (!advancedClasses()) {
        if (fieldRewards(FieldTrophies,sides,winner,human))
            fieldRewards(FieldSupplies,sides,winner,human);
        return;
    }
    hero* left=sides[0];
    if (human) {
        // 8993. Only the accepted fight counts, after the losing hero has lost its owner.
        rememberMagic(sides);
    }
    payHits();
    setPrizes(sides,human,winner);
    const bool kept=active(left) && keptOwner(left,0);
    if (kept) {
        officerWear(left);
        setWins(left);
    }
    if (!fieldRewards(FieldTrophies,sides,winner,human))
        return;
    bankPrizes(left,human,winner);
    if (!fieldRewards(FieldSupplies,sides,winner,human))
        return;
    if (human)
        officerSecrets(sides);
    // 35014. The fights the hero has survived, for the table of bonuses.
    if (kept) {
        setCareerValue(left->id,BattlesWon,careerValue(left->id,BattlesWon)+1);
        if (sides[1])
            setCareerValue(left->id,HeroesDefeated,careerValue(left->id,HeroesDefeated)+1);
    }
}
}
