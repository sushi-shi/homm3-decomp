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
    enum {
        Welcome = TimeMarketPhaseWelcome, Choose = TimeMarketPhaseChoose, Blow = TimeMarketPhaseBlow,
        Forgotten = TimeMarketPhaseForgotten
    };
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
