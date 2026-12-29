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
#include "era_research.h"
#include "era_enhancement.h"
#include "era_classes.h"
#include "era_options.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <string.h>

namespace Era {

static int position(int row,int column)
{
    return row*MAGE_GUILD_COLUMNS+column;
}

static int pending(const town& city)
{
    return read(ResearchPending,city.id)-1;
}

bool pendingResearch(const town& city,int row,int column)
{
    return handles(onGuildResearch) && pending(city)==position(row,column);
}

// The map stores mandatory spells only when the town is created. Keep
// their slots protected in the same bit set as finished research.
void setupResearch(town& city,const TownExtra& setup)
{
    if (!handles(onGuildResearch) || city.id<0)
        return;
    int mask=0;
    for (int row=0;row<5;++row)
        for (int col=0;col<=gSpellLimits[row];++col) {
            int spell=city.townSpells[row][col];
            if (unsigned(spell)<kNumSpells && setup.m_fixedSpells[spell])
                mask|=1<<position(row,col);
        }
    store(ResearchLocks,city.id,mask);
    store(ResearchPending,city.id,0);
    store(ResearchDay,city.id,0);
    for (int i=0;i<5;++i)
        store(ResearchQueue,(city.id*5+i)*71,0);
}

static bool rules(const town& city,ResearchRulesResult& r)
{
    if (!handles(onResearchRules) || city.id<0 || unsigned(city.townType)>=kNumTownTypes)
        return false;
    ResearchRules e={enhancements(),city.townType,city.HasBuilding(HOLY_GRAIL_ID,true)};
    if (!emit(e,r) || (e.grail && city.townType==eTownConflux))
        return false;
    // A settings change cannot strand a paid scroll. The player can
    // finish it for free, then continue with the normal guild window.
    return r.enabled || pending(city)>=0;
}

bool researchEnabled(const town& city)
{
    ResearchRulesResult r={0};
    return rules(city,r);
}

static bool pool(const town& city,int row,ResearchDeck& deck)
{
    GuildPool e={0};
    GuildPoolResult r={0};
    e.town=city.id;
    e.faction=city.townType;
    e.library=city.townType==eTownTower && city.HasBuilding(LIBRARY_ID,true);
    e.level=row+1;
    e.seed=read(ScriptSeed,0) ^ (city.mapX<<8) ^ (city.mapY<<16) ^ (city.mapZ<<24);
    int reserve=gSpellLimits[row];
    for (int col=0;col<6;++col) {
        int spell=col<=reserve ? city.townSpells[row][col] : -1;
        e.current[col]=unsigned(spell)<kNumSpells ? spell : -1;
    }
    for (int id=0;id<kNumSpells;++id) {
        const TSpellTraits& t=akSpellTraits[id];
        e.eligible[id]=t.m_level==e.level && t.m_townGetsItChance[city.townType]>0 &&
            t.m_name && !gpGame->m_spellDisabledInfo[id] && !city.SpellDisabledMask[id] &&
            !guildBan(id) && id!=eSpellTitansLightningBolt;
    }
    if (!e.library && city.townType==eTownTower && e.current[reserve]>=0 &&
        (read(ResearchLocks,city.id)&(1<<position(row,reserve))))
        e.eligible[e.current[reserve]]=false;

    int base=(city.id*5+row)*71;
    int count=read(ResearchQueue,base);
    if (unsigned(count)>kNumSpells)
        return false;
    for (int i=0;i<count;++i) {
        int spell=read(ResearchQueue,base+i+1)-1;
        if (unsigned(spell)<kNumSpells)
            e.prior.cards[e.prior.count++]=spell;
    }
    if (!emit(e,r))
        return false;
    for (int k=0;k<r.deck.count;++k) {
        int card=r.deck.cards[k];
        if (unsigned(card)>=kNumSpells || !e.eligible[card])
            return false;
        e.eligible[card]=false;
        for (int j=0;j<reserve+e.library;++j)
            if (card==e.current[j])
                return false;
    }
    deck=r.deck;
    return true;
}

static void saveQueue(const town& city,int row,const ResearchDeck& deck)
{
    int key=(city.id*5+row)*71;
    int previous=min(kNumSpells,read(ResearchQueue,key));
    store(ResearchQueue,key,deck.count);
    for (int i=0;i<max(previous,deck.count);++i)
        store(ResearchQueue,key+i+1,i<deck.count ? deck.cards[i]+1 : 0);
}

static void seal(const town& city,int slot)
{
    store(ResearchLocks,city.id,read(ResearchLocks,city.id)|(1<<slot));
    store(ResearchPending,city.id,0);
}

void researchLibrary(town& city)
{
    if (!handles(onGuildPool) || city.id<0 || city.townType!=eTownTower ||
        !city.HasBuilding(LIBRARY_ID,true))
        return;
    for (int row=0;row<5;++row) {
        ResearchDeck deck={0};
        if (!pool(city,row,deck))
            continue;
        saveQueue(city,row,deck);
        if (!deck.count && pending(city)>=0 && pending(city)/6==row)
            seal(city,pending(city));
    }
}

static bool prepare(const town& city,int row,int col,int choice,bool finish,
                    GuildResearch& e,GuildResearchResult& r)
{
    ResearchRulesResult config={0};
    if (unsigned(row)>=5 || unsigned(col)>=6 || row>=city.mageLevel ||
        col>=city.maxTownSpellAvailable[row] || unsigned(giCurPlayer)>=kNumPlayers ||
        !rules(city,config) || row>=config.maximum)
        return false;
    e.level=row+1;
    e.slot=position(row,col);
    e.spell=city.townSpells[row][col];
    e.active=pending(city);
    if (unsigned(e.spell)>=kNumSpells || unsigned(e.active+1)>30 ||
        !pool(city,row,e.deck))
        return false;
    e.permanent=(read(ResearchLocks,city.id)&(1<<e.slot))!=0;
    e.spent=!config.enabled || read(ResearchDay,city.id)==gpGame->get_current_turn();
    e.owned=city.playerOwner==giCurPlayer && gpGame->IsLocalHuman(giCurPlayer);
    for (int m=0;m<7;++m)
        e.wallet[m]=gpGame->player[giCurPlayer].resources[m];
    e.choose=choice;
    e.finish=finish;
    r.spell=-1;
    return emit(e,r);
}

bool researchSpell(town& city,int row,int col,int choice,bool finish)
{
    GuildResearch e={0};
    GuildResearchResult r={0};
    if (choice< -1 || choice>1 || !prepare(city,row,col,choice,finish,e,r) ||
        !r.commit || !e.owned || e.permanent || (e.active>=0 && e.active!=e.slot))
        return false;
    if (choice<0) {
        if (e.active!=e.slot || !r.permanent || r.spell!=e.spell)
            return false;
        seal(city,e.slot);
    } else {
        if (e.spent || choice>=r.offers || choice>=e.deck.count ||
            r.spell!=e.deck.cards[choice] || r.deck.count!=e.deck.count)
            return false;
        // The result must be a permutation of this level, with the old
        // spell re-entering the pool. Check all costs before changing gold.
        bool present[kNumSpells]={false};
        present[e.spell]=true;
        for (int i=0;i<e.deck.count;++i)
            if (i!=choice)
                present[e.deck.cards[i]]=true;
        for (int n=0;n<r.deck.count;++n) {
            int id=r.deck.cards[n];
            if (unsigned(id)>=kNumSpells || !present[id])
                return false;
            present[id]=false;
        }
        playerData& p=gpGame->player[giCurPlayer];
        for (int j=0;j<7;++j)
            if (r.price[j]>p.resources[j])
                return false;
        for (int m=0;m<7;++m)
            p.resources[m]-=r.price[m];
        city.townSpells[row][col]=SpellID(r.spell);
        saveQueue(city,row,r.deck);
        if (city.townType==eTownTower && !city.HasBuilding(LIBRARY_ID,true) && r.deck.count &&
            !(read(ResearchLocks,city.id)&(1<<position(row,gSpellLimits[row]))))
            city.townSpells[row][gSpellLimits[row]]=SpellID(r.deck.cards[0]);
        store(ResearchDay,city.id,gpGame->get_current_turn());
        if (r.permanent)
            seal(city,e.slot);
        else
            store(ResearchPending,city.id,e.slot+1);
    }
    if (r.permanent)
        city.GiveSpells(NULL);
    return true;
}

void researchHint(const town& city,int row,int col)
{
    GuildResearch e={0};
    GuildResearchResult r={0};
    if (prepare(city,row,col,-1,false,e,r) && r.hint[0] &&
        strlen(gText)+strlen(r.hint)+4<sizeof(gText)) {
        strcat(gText," - ");
        strcat(gText,r.hint);
    }
}

bool researchScroll(town& city,int row,int col,bool right)
{
    GuildResearch e={0};
    GuildResearchResult r={0};
    if (!prepare(city,row,col,-1,false,e,r))
        return false;
    const TSpellTraits& spell=akSpellTraits[e.spell];
    std::string title="{";
    title+=spell.m_name;
    title+="}\n";
    if (right || (!r.open && !r.offers)) {
        std::string text=title+r.hint+"\n\n"+r.notice+"\n\n"+spell.m_description[0];
        NormalDialog(text.c_str(),right ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                     -1,-1,RES_SPELL,e.spell);
        return true;
    }
    std::string question=title+r.notice;
    if (r.open)
        question+="\nWhile research is open, heroes cannot learn this spell here.";
    if (r.offers)
        question+="\nPaying commits you to a new spell. Escape keeps the first choice under research.";
    const char* actions[3];
    int n=0;
    if (r.offers)
        actions[n++]=r.open ? "Pay and continue" : "Pay and research";
    int end=n;
    if (r.open)
        actions[n++]="Finish this spell for free";
    actions[n++]="Cancel";
    int choice=choose(question.c_str(),actions,n);
    if (choice<0 || choice==n-1)
        return true;
    if (choice==end) {
        researchSpell(city,row,col,-1,true);
        return true;
    }
    const char* names[2];
    const char* details[2];
    if (r.offers>e.deck.count)
        return true;
    for (int i=0;i<r.offers;++i) {
        const TSpellTraits& candidate=akSpellTraits[e.deck.cards[i]];
        names[i]=candidate.m_name;
        details[i]=candidate.m_description[0];
    }
    int selected=r.offers==1 ? 0 :
        chooseDetails("{Select a spell}\nRight-click a spell for its description.",names,r.offers,details);
    bool finish=false;
    if (selected<0)
        selected=0;
    else {
        std::string prompt="{";
        prompt+=names[selected];
        prompt+="}\n\n";
        prompt+=details[selected];
        prompt+="\n\nFinish now to teach this spell and lock its slot? You can also keep researching on another day.";
        NormalDialog(prompt.c_str(),NORMAL_DIALOG_YESNO,-1,-1,RES_SPELL,e.deck.cards[selected]);
        finish=gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
    }
    if (!researchSpell(city,row,col,selected,finish))
        NormalDialog("Research could not be completed. No resources were spent.",NORMAL_DIALOG_DEFAULT);
    return true;
}

void researchHelp(const town& city,bool list)
{
    ResearchRulesResult r={0};
    if (!rules(city,r))
        return;
    if (!list) {
        NormalDialog(r.help,NORMAL_DIALOG_DEFAULT);
        return;
    }
    // Sort by spell number for the reference list. Revealing the queue
    // order here would also reveal both choices before the player pays.
    std::string info="{Available spells}\n";
    for (int row=0;row<r.maximum;++row) {
        ResearchDeck deck={0};
        if (!pool(city,row,deck))
            continue;
        char line[48];
        sprintf(line,"\n{Level %d}  ",row+1);
        info+=line;
        bool included[kNumSpells]={false};
        for (int i=0;i<deck.count;++i)
            included[deck.cards[i]]=true;
        int n=0;
        for (int id=0;id<kNumSpells;++id)
            if (included[id]) {
                if (n++) info+=", ";
                info+=akSpellTraits[id].m_name;
            }
        if (!n) info+="None";
        info+="\n";
    }
    NormalDialog(info.c_str(),NORMAL_DIALOG_POPUP);
}

}
