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
#include "module_memory.h"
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
    return h && unsigned(h->id)<kNumHeroes &&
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
    if (!handles(onTimeMarket))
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
    if (!handles(onScreenCommand))
        return;
    for (int i=0; i<8; ++i)
        store(PreviousStock,player*8+i,i==7 ? read(Mithril,player) : gpGame->player[player].resources[i]);
}

// A movement quote can refund part of the cost of the current step.
void noteStride(hero* who)
{
    if (handles(onAdventureQuote) && active(who))
        store(StepStart,who->id,max(0,int(who->currMobility)));
}

// The quoted dwelling and its stock must still be current after an offer.
static void describeTown(const hero* who,const town& site,TownRecruits& e,int* dwelling)
{
    adventurer(who,e.leader);
    strncpy(e.name,who->name,sizeof(e.name)-1);
    e.day=gpGame->get_current_turn();
    e.weekday=gpGame->day;
    e.town=site.id;
    e.faction=site.townType;
    e.humanTown=gpGame->IsHuman(site.playerOwner);
    for (int i=0; i<7; ++i) {
        e.units[i]=-1;
        dwelling[i]=i;
        if (site.HasBuilding(DWELLING_0_UPG_ID+i,true))
            dwelling[i]+=7;
        else if (!site.HasBuilding(DWELLING_0_ID+i,true))
            continue;
        int type=gDwellingType[site.townType][dwelling[i]];
        if (unitAvailable(type)) {
            e.units[i]=type;
            e.population[i]=site.population[dwelling[i]];
        }
    }
}

static bool allocateRecruits(hero* who,town& site,int occasion,bool fort,bool allied)
{
    Listener listener;
    if (!active(who) || unsigned(site.townType)>=kNumTownTypes || unsigned(site.playerOwner)>=kNumPlayers ||
        !firstListener(onTownRecruits,listener))
        return false;
    const MemoryActor visitor=MemoryActor::forHero(who->id,who->playerOwner);
    const MemoryActor city=MemoryActor::forTown(site.id,site.playerOwner);
    const MemoryActor& subject=occasion==RecruitOccasionConquest ? city : visitor;
    bool redraw=false;
    do {
        if (!visitor.current() || !city.current())
            break;
        TownRecruits e={{0}};
        int dwelling[7];
        e.occasion=occasion;
        e.fort=fort;
        e.allied=allied;
        describeTown(who,site,e,dwelling);
        TownRecruitsResult r={0};
        if (!readMemory(listener,subject,e.memory) || !emitOne(listener,e,r) || r.action==RecruitActionPass)
            continue;
        const bool ask=r.action==RecruitActionOffer;
        const bool local=gpGame->IsLocalHuman(who->playerOwner);
        const bool silent=r.action==RecruitActionRemember;
        const i32 gold=gpGame->player[who->playerOwner].resources[GOLD];
        bool legal=(!ask || (local && r.text[0])) && (!silent || (!r.gold && !r.text[0])) &&
                   r.gold<=INT_MAX-max(0,int(gold));
        std::vector<type_dialog_resource> pictures;
        for (int i=0; i<7; ++i) {
            if (!r.bonus[i])
                continue;
            if (silent || e.units[i]<0 || r.bonus[i]>SHRT_MAX-e.population[i])
                legal=false;
            else if (ask)
                addPicture(pictures,RES_MONSTER,(r.bonus[i]<<16) | e.units[i]);
        }
        if (!legal) {
            rejectRequest(listener,"invalid town recruitment or reward");
            continue;
        }
        if (ask && r.gold)
            addPicture(pictures,GOLD,r.gold);
        const bool accepted=!ask || showPictures(r.text,pictures,true,EightPictures);
        if (ask) {
            redraw=true;
            if (!visitor.current() || !city.current() || !activeListener(listener) ||
                gpGame->player[who->playerOwner].resources[GOLD]!=gold ||
                (occasion==RecruitOccasionGuest && site.occupyingHero!=who->id && site.garrisonHero!=who->id))
                break;
            TownRecruits now={{0}};
            now.occasion=e.occasion;
            now.fort=e.fort;
            now.allied=e.allied;
            describeTown(who,site,now,dwelling);
            memcpy(now.memory,e.memory,sizeof(e.memory));
            if (memcmp(&now,&e,sizeof(e)))
                break;
        }
        PendingMemory pending;
        if (!prepareMemory(listener,subject,e.memory,accepted ? r.memory : r.declined,pending))
            continue;
        commitMemory(pending);
        if (!accepted || silent)
            continue;
        for (int tier=0; tier<7; ++tier)
            if (r.bonus[tier])
                site.population[dwelling[tier]]+=short(r.bonus[tier]);
        if (r.gold)
            who->GiveResource(GOLD,r.gold);
        if (!ask && local && r.text[0])
            NormalDialog(r.text,NORMAL_DIALOG_DEFAULT);
        redraw=true;
    } while (nextListener(listener));
    return redraw;
}

void heroSteps(hero* who)
{
    if (!active(who))
        return;
    if (handles(onTownRecruits)) {
        int id=gpGame->GetTownId(who->mapX,who->mapY,who->mapZ);
        town* site=id<0 ? NULL : gpGame->GetTown(id);
        if (site && site->playerOwner>=0 && gpGame->OnSameTeam(who->playerOwner,site->playerOwner))
            allocateRecruits(who,*site,RecruitOccasionDeparture,false,false);
    }
    noteStride(who);
}

bool guestRecruits(town& site,int item)
{
    if (!handles(onTownRecruits))
        return false;
    const bool fort=item>=CASTLE_FORT_ID && item<=CASTLE_CASTLE_ID;
    bool redraw=false;
    if (unsigned(site.occupyingHero)<kNumHeroes)
        redraw=allocateRecruits(gpGame->GetHero(site.occupyingHero),site,RecruitOccasionGuest,fort,false);
    if (unsigned(site.garrisonHero)<kNumHeroes)
        redraw=allocateRecruits(gpGame->GetHero(site.garrisonHero),site,RecruitOccasionGuest,fort,false) || redraw;
    return redraw;
}

// Only completed claims reach this point, including unguarded entries.
void conquestRecruits(hero* who,town& site,int previous)
{
    if (!handles(onTownRecruits) || !active(who) || site.playerOwner!=who->playerOwner ||
        (previous!=NO_PLAYER && unsigned(previous)>=kNumPlayers))
        return;
    bool allied=previous!=NO_PLAYER && gpGame->OnSameTeam(previous,site.playerOwner);
    if (allocateRecruits(who,site,RecruitOccasionConquest,false,allied) && gpGame->IsLocalHuman(who->playerOwner))
        refreshDialog();
}

// The original's handlers after a battle, in their order.
void spoils(hero* const* sides,const int units[2][7],const int counts[2][7],int winner,bool human)
{
    if (!fieldRewards(FieldRecovery,sides,winner,human,units,counts))
        return;
    if (human) {
        // 8993. Only the accepted fight counts, after the losing hero has lost its owner.
        rememberMagic(sides);
    }
    if (handles(onHitPrize))
        payHits();
    if (!fieldRewards(FieldSpoils,sides,winner,human))
        return;
    if (keptOwner(sides[0],0))
        officerWear(sides[0]);
    if (!fieldRewards(FieldTrophies,sides,winner,human))
        return;
    if (!fieldRewards(FieldSupplies,sides,winner,human))
        return;
    if (human)
        officerSecrets(sides);
}
}
