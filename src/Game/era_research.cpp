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
#include "textresource.h"
#include "era_town_menu.h"
#include "soundmgr.h"
#include "misc.h"
#include "era.h"
#include "era_research.h"
#include "era_actor.h"
#include "era_dialog.h"
#include "era_inventory.h"
#include "era_rule_orders.h"
#include "era_changes.h"
#include "era_buttons.h"
#include "era_enhancement.h"
#include "era_classes.h"
#include "era_options.h"
#include "era_window.h"
#include "window.h"
#include "widget.h"
#include "townmgr.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <string.h>

namespace Era {

bool learnScroll(hero& student, int spell, i32& gold, int price)
{
    if (unsigned(spell)>=kNumSpells || price<0 || gold<price ||
        !student.IsWieldingArtifact(eArtifactSpellbook) || student.is_in_spellbook(SpellID(spell)))
        return false;
    if (!takeArtifact(&student, type_artifact(SpellID(spell)), true))
        return false;
    student.AddSpell(spell);
    gold-=price;
    return true;
}

// The visitor owns the scrolls, even when the garrison could buy a book.
// A positive slot identifies the first copy, checking the worn slots before
// the backpack. Replacing that copy during the question voids the quote.
static bool studentQuote(const MemoryActor& visit, int id, const ScreenCommand& input, GuildQuote& e)
{
    if (!visit.current() || giCurPlayer!=input.player || gpGame->GetLocalPlayerGamePos()!=input.player)
        return false;
    const town& city=gpGame->townPool[id];
    if (city.occupyingHero!=input.hero || unsigned(city.townType)>=kNumTownTypes)
        return false;
    e.view=GuildViewScroll;
    e.faction=city.townType;
    e.hero=input.hero;
    e.campaignId=currentCampaignId();
    e.gold=gpGame->player[input.player].resources[GOLD];
    e.student.guild=city.mageLevel;
    if (e.hero==-1)
        return true;
    const hero* who=unsigned(e.hero)<kNumHeroes ? gpGame->GetHero(THeroID(e.hero)) : NULL;
    if (!who || who->id!=e.hero || who->playerOwner!=input.player)
        return false;
    e.hasBook=who->IsWieldingArtifact(eArtifactSpellbook);
    e.student.guild=min(e.student.guild,MAX_SPELL_LEVEL_WITHOUT_WISDOM+who->SSLevel[eSecSkillWisdom]);
    for (int i=0;i<kNumArtifactSlots+HERO_BACKPACK_CAPACITY;++i) {
        const type_artifact& item=i<kNumArtifactSlots
            ? who->get_artifact(TArtifactSlot(i)) : who->get_backpack(i-kNumArtifactSlots);
        if (item.type!=eArtifactSpellScroll || unsigned(item.spell)>=kNumSpells ||
            gpGame->m_spellDisabledInfo[item.spell] || item.spell==eSpellTitansLightningBolt)
            continue;
        StudyScroll& slot=e.student.spells[item.spell];
        if (!slot.slot) {
            slot.slot=i+1;
            slot.known=who->is_in_spellbook(SpellID(item.spell));
            slot.level=akSpellTraits[item.spell].m_level;
            slot.mana=akSpellTraits[item.spell].m_manaCost[0];
        }
    }
    return true;
}

bool guildClick(town& city, int modifiers)
{
    if (!handles(onScreenCommand) || !handles(onGuildQuote) || city.playerOwner<0 ||
        city.playerOwner!=giCurPlayer || city.playerOwner!=gpGame->GetLocalPlayerGamePos())
        return false;
    const int id=city.id;
    const MemoryActor visit=MemoryActor::forTown(id,city.playerOwner);
    if (!visit.current() || &gpGame->townPool[id]!=&city)
        return false;
    ScreenCommand e={TownScreen,InputLeft};
    e.role=TargetGuild;
    e.hero=city.occupyingHero;
    e.player=city.playerOwner;
    e.localSide=true;
    screenModifiers(e,modifiers);
    ScreenCommandResult r={0};
    Listener owner;
    if (!screenCommand(e,r,owner))
        return false;
    if (r.action!=RequestStudy)
        return true;
    Listener teacher;
    bool found=firstListener(onGuildQuote,teacher);
    while (found && strcmp(teacher.module,owner.module))
        found=nextListener(teacher);
    if (!found) {
        rejectRequest(owner,"missing guild quote for the requested lesson");
        return true;
    }

    // Let the visitor inspect every distinct, legal lesson in one list.
    // A normal guild visit remains the first choice, including after a
    // purchase, and there is no special input gesture to remember.
    bool learned=false;
    while (activeListener(teacher)) {
        GuildQuote quote={0};
        if (!studentQuote(visit,id,e,quote))
            break;
        std::vector<Rules::Option> rows;
        rows.push_back(Rules::Option(-1,0,0,"Visit the Mage Guild"));
        for (int spell=0;spell<kNumSpells;++spell) {
            const StudyScroll& item=quote.student.spells[spell];
            if (!quote.hasBook || !item.slot || item.known || item.level>quote.student.guild)
                continue;
            quote.shelf.spell=spell;
            GuildQuoteResult reply={{0}};
            if (!emitOne(teacher,quote,reply) || !reply.lesson.offer)
                continue;
            const ScrollOffer& lesson=reply.lesson;
            if (lesson.spell!=spell || lesson.price<0 || !lesson.ask[0])
                continue;
            rows.push_back(Rules::Option(spell,item.slot,lesson.price,lesson.ask));
        }
        if (rows.size()==1)
            return learned;
        const int chosen=Rules::selectOption("Study consumes one scroll and permanently teaches the spell.",rows);
        if (chosen<0 || !activeListener(teacher))
            break;
        quote.shelf.spell=0;
        GuildQuote after={0};
        if (!studentQuote(visit,id,e,after) || memcmp(&quote,&after,sizeof(quote)))
            break;
        if (!chosen)
            return false;
        const Rules::Option& choice=rows[chosen];
        const int chosenSpell=choice.index;
        after.shelf.spell=chosenSpell;
        GuildQuoteResult checked={{0}};
        if (!emitOne(teacher,after,checked) || after.student.spells[chosenSpell].slot!=choice.choice ||
            !checked.lesson.offer || checked.lesson.spell!=chosenSpell || checked.lesson.price!=choice.target)
            break;
        const ScrollOffer& lesson=checked.lesson;
        i32& gold=gpGame->player[e.player].resources[GOLD];
        if (gold<lesson.price) {
            NormalDialog(lesson.insufficient,NORMAL_DIALOG_DEFAULT);
        } else if (learnScroll(*gpGame->GetHero(THeroID(e.hero)),chosenSpell,gold,lesson.price)) {
            learned=true;
            refreshDialog();
        } else {
            break;
        }
    }
    return true;
}

static int position(int row,int column)
{
    return row*MAGE_GUILD_COLUMNS+column;
}

static int pending(const town& city)
{
    const int slot=read(ResearchPending,city.id)-1;
    return unsigned(slot)<30 && !(read(ResearchLocks,city.id)&(1<<slot)) ? slot : -1;
}

bool pendingResearch(const town& city,int row,int column)
{
    return handles(onGuildAction) && pending(city)==position(row,column);
}

// Bit 30 of the locks says that the town had its lists set up. The game does
// this once, for the towns there are when the map starts.
enum { RESEARCH_TOWN=1<<30 };

static bool rules(const town& city,GuildLabels& r)
{
    if (!handles(onGuildQuote) || city.id<0 || unsigned(city.townType)>=kNumTownTypes)
        return false;
    GuildQuote e={0};
    e.options=enhancements();
    e.faction=city.townType;
    GuildQuoteResult reply={{0}};
    if (!emit(e,reply))
        return false;
    r=reply.labels;
    return true;
}

bool researchPrepared(const town& city)
{
    return city.id>=0 && (read(ResearchLocks,city.id)&RESEARCH_TOWN)!=0;
}

bool researchEnabled(const town& city)
{
    return handles(onGuildAction) && researchPrepared(city) &&
        !(city.townType==eTownConflux && city.HasBuilding(HOLY_GRAIL_ID,true));
}

static void loadQueue(const town& city,int row,ResearchDeck& deck)
{
    int key=(city.id*5+row)*71;
    int count=min(kNumSpells,read(ResearchQueue,key));
    deck.count=0;
    for (int i=0;i<count;++i) {
        int spell=read(ResearchQueue,key+i+1)-1;
        if (unsigned(spell)<kNumSpells)
            deck.cards[deck.count++]=spell;
    }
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
    if (pending(city)==slot)
        store(ResearchPending,city.id,0);
    store(ResearchLocks,city.id,read(ResearchLocks,city.id)|(1<<slot));
}

static bool validDeck(const GuildAction& e,const GuildActionResult& r)
{
    // A Library consumes a saved reserve and never grants another draw.
    bool allowed[kNumSpells]={false};
    int i;
    if (e.stage==1) {
        for (i=0;i<e.prior.count;++i)
            allowed[e.prior.cards[i]]=true;
    } else {
        for (i=0;i<kNumSpells;++i)
            allowed[i]=e.eligible[i];
        if (e.faction==eTownTower && !e.library) {
            const int hidden=e.current[gSpellLimits[e.level-1]];
            if (hidden>=0)
                allowed[hidden]=true;
        }
    }
    const int visible=gSpellLimits[e.level-1]+e.library;
    for (i=0;i<MAGE_GUILD_COLUMNS;++i) {
        if (e.current[i]>=0 && (i<visible || r.locked[i] || e.required[i]))
            allowed[e.current[i]]=false;
        if ((e.required[i] && !r.locked[i]) || (r.locked[i] && (e.stage==1 || e.current[i]<0)))
            return false;
    }
    for (i=0;i<r.deck.count;++i) {
        const int spell=r.deck.cards[i];
        if (unsigned(spell)>=kNumSpells || !allowed[spell])
            return false;
        allowed[spell]=false;
    }
    return true;
}

static bool pool(const town& city,int row,bool built,ResearchDeck& deck,int& locks,const TownExtra* setup=NULL)
{
    GuildAction e={0};
    e.stage=built ? 1 : 0;
    e.faction=city.townType;
    e.library=city.townType==eTownTower && city.HasBuilding(LIBRARY_ID,true);
    e.level=row+1;
    e.choose=-1;
    for (int col=0;col<MAGE_GUILD_COLUMNS;++col) {
        int spell=col<=gSpellLimits[row] ? city.townSpells[row][col] : -1;
        e.current[col]=unsigned(spell)<kNumSpells ? spell : -1;
        e.required[col]=setup && e.current[col]>=0 && setup->m_fixedSpells[spell];
    }
    for (int id=0;id<kNumSpells;++id)
        e.eligible[id]=akSpellTraits[id].m_level==e.level &&
            akSpellTraits[id].m_townGetsItChance[city.townType]>0 && akSpellTraits[id].m_name &&
            !gpGame->m_spellDisabledInfo[id] && !city.SpellDisabledMask[id] && !guildBan(id);
    if (built)
        loadQueue(city,row,e.prior);
    Listener who;
    for (bool more=firstListener(onGuildAction,who);more;more=nextListener(who)) {
        GuildActionResult r={0};
        r.spell=-1;
        if (!emitOne(who,e,r) || !r.commit || !activeListener(who))
            continue;
        if (r.spell!=-1 || r.permanent || !validDeck(e,r)) {
            rejectRequest(who,"invalid guild reserve or lock");
            continue;
        }
        for (int i=0;i<MAGE_GUILD_COLUMNS;++i)
            if (r.locked[i])
                locks|=1<<position(row,i);
        deck=r.deck;
        return true;
    }
    return false;
}

static void emptyLevel(const town& city,int row)
{
    for (int col=0;col<city.maxTownSpellAvailable[row] && col<MAGE_GUILD_COLUMNS;++col)
        if (pending(city)!=position(row,col))
            seal(city,position(row,col));
}

// gem_spell_research.erm srm_SetUpTown. A level that has no other spell to
// offer is permanent from the start.
void startResearch(town& city,const TownExtra* setup)
{
    if (!handles(onGuildAction) || city.id<0)
        return;
    GuildLabels config={0};
    store(ResearchLocks,city.id,0);
    store(ResearchPending,city.id,0);
    store(ResearchDay,city.id,0);
    if (!rules(city,config) || !config.enabled)
        return;
    ResearchDeck decks[5];
    int locks=RESEARCH_TOWN;
    int row;
    for (row=0;row<5;++row)
        if (!pool(city,row,false,decks[row],locks,setup))
            return;
    store(ResearchLocks,city.id,locks);
    for (row=0;row<5;++row) {
        saveQueue(city,row,decks[row]);
        if (!decks[row].count)
            emptyLevel(city,row);
    }
}

void startResearch()
{
    if (!handles(onGuildAction))
        return;
    // InitTowns indexes both pools by the map's town id. The extra data
    // exists only for original towns and is absent on reload.
    for (int i=0;i<gpGame->townPool.size();++i) {
        town& city=gpGame->townPool[i];
        const TownExtra* setup=unsigned(city.id)<gpGame->townExtraPool.size() ?
            &gpGame->townExtraPool[city.id] : NULL;
        startResearch(city,setup);
    }
}

void researchLibrary(town& city)
{
    if (!handles(onGuildAction) || !researchPrepared(city) ||
        city.townType!=eTownTower || !city.HasBuilding(LIBRARY_ID,true))
        return;
    for (int row=0;row<5;++row) {
        ResearchDeck deck={0};
        loadQueue(city,row,deck);
        int locks=0;
        if (!deck.count || !pool(city,row,true,deck,locks))
            continue;
        saveQueue(city,row,deck);
        if (!deck.count)
            emptyLevel(city,row);
    }
}

static bool quoteShelf(const town& city,int row,int col,
                    GuildShelf& e,GuildTerms& r)
{
    if (unsigned(row)>=5 || unsigned(col)>=6 || row>=city.mageLevel ||
        col>=city.maxTownSpellAvailable[row] || unsigned(giCurPlayer)>=kNumPlayers || !researchEnabled(city))
        return false;
    e.level=row+1;
    e.slot=position(row,col);
    e.spell=city.townSpells[row][col];
    e.active=pending(city);
    if (unsigned(e.spell)>=kNumSpells || unsigned(e.active+1)>30)
        return false;
    strncpy(e.name,akSpellTraits[e.spell].m_name,sizeof(e.name)-1);
    loadQueue(city,row,e.deck);
    // Building a Library can remove the last draw. A paid pending
    // scroll still needs the owner's explicit free completion.
    int scrolls=gSpellLimits[row]+(city.townType==eTownTower && city.HasBuilding(LIBRARY_ID,true));
    e.permanent=(read(ResearchLocks,city.id)&(1<<e.slot)) ||
        (e.active!=e.slot && (!e.deck.count || city.maxTownSpellAvailable[row]<scrolls));
    e.spent=read(ResearchDay,city.id)==gpGame->get_current_turn();
    e.turn=gpGame->IsLocalHuman(giCurPlayer);
    e.owned=e.turn && city.playerOwner==giCurPlayer;
    for (int m=0;m<7;++m)
        e.wallet[m]=gpGame->player[giCurPlayer].resources[m];
    GuildQuote query={0};
    query.view=GuildViewShelf;
    query.faction=city.townType;
    query.shelf=e;
    GuildQuoteResult reply={{0}};
    if (!emit(query,reply) || reply.terms.offers>e.deck.count)
        return false;
    r=reply.terms;
    return true;
}

static bool validChoice(const GuildAction& e,const GuildActionResult& r)
{
    const GuildShelf& shelf=e.shelf;
    if (r.permanent!=e.finish)
        return false;
    int i;
    for (i=0;i<MAGE_GUILD_COLUMNS;++i)
        if (r.locked[i])
            return false;
    if (e.choose<0)
        return !r.deck.count && r.spell==shelf.spell;
    if (r.deck.count!=shelf.deck.count || r.spell!=shelf.deck.cards[e.choose])
        return false;
    // The slot and its reserve can change places, never their combined contents.
    int counts[kNumSpells]={0};
    ++counts[shelf.spell];
    --counts[r.spell];
    for (i=0;i<shelf.deck.count;++i) {
        if (unsigned(r.deck.cards[i])>=kNumSpells)
            return false;
        ++counts[shelf.deck.cards[i]];
        --counts[r.deck.cards[i]];
    }
    for (i=0;i<kNumSpells;++i)
        if (counts[i])
            return false;
    return true;
}

bool researchSpell(town& city,int row,int col,int choice,bool finish,
                   const GuildShelf* shown,const GuildTerms* quote)
{
    GuildAction e={0};
    GuildTerms terms={0};
    GuildShelf& shelf=e.shelf;
    if (choice< -1 || choice>1 || !quoteShelf(city,row,col,shelf,terms) ||
        !shelf.owned || shelf.permanent || choice>=terms.offers)
        return false;
    if (choice<0 && (!finish || shelf.active!=shelf.slot))
        return false;
    if (shown && (shelf.spell!=shown->spell || shelf.slot!=shown->slot || shelf.active!=shown->active ||
        shelf.spent!=shown->spent || shelf.permanent!=shown->permanent || shelf.owned!=shown->owned ||
        shelf.deck.count!=shown->deck.count || memcmp(shelf.deck.cards,shown->deck.cards,shelf.deck.count*sizeof(int)) ||
        memcmp(shelf.wallet,shown->wallet,sizeof(shelf.wallet))))
        return false;
    if (quote && (terms.offers!=quote->offers || memcmp(terms.price,quote->price,sizeof(terms.price))))
        return false;
    Wallet funds={0};
    ResourceDelta payment={0};
    if (!snapshotWallet(funds,giCurPlayer))
        return false;
    if (choice>=0)
        for (int m=0;m<7;++m)
            payment.change[m]=-terms.price[m];
    e.stage=2;
    e.faction=city.townType;
    e.library=city.townType==eTownTower && city.HasBuilding(LIBRARY_ID,true);
    e.level=row+1;
    e.choose=choice;
    e.finish=finish;
    e.offers=terms.offers;
    Listener who;
    for (bool more=firstListener(onGuildAction,who);more;more=nextListener(who)) {
        GuildActionResult r={0};
        r.spell=-1;
        if (!emitOne(who,e,r) || !r.commit || !activeListener(who))
            continue;
        if (!validChoice(e,r)) {
            rejectRequest(who,"invalid guild spell exchange");
            continue;
        }
        if (!canAdjust(funds,payment))
            return false;
        if (choice>=0) {
            applyChange(funds,payment);
            city.townSpells[row][col]=SpellID(r.spell);
            saveQueue(city,row,r.deck);
            if (city.townType==eTownTower && !e.library && r.deck.count &&
                !(read(ResearchLocks,city.id)&(1<<position(row,gSpellLimits[row]))))
                city.townSpells[row][gSpellLimits[row]]=SpellID(r.deck.cards[0]);
            store(ResearchDay,city.id,gpGame->get_current_turn());
            store(ResearchPending,city.id,shelf.slot+1);
        }
        if (r.permanent)
            seal(city,shelf.slot);
        // The guests learn when the guild closes, as for any other spell.
        return true;
    }
    return false;
}

// The description starts with the name in braces. A text that already names
// the spell takes only what follows (gem_spell_research.erm 483-497).
static std::string details(const GuildShelf& e,const GuildTerms& r)
{
    const char* text=akSpellTraits[e.spell].m_description[0];
    std::string all=r.popup;
    if (r.open)
        return all+text;
    if (text[0]=='{')
        return all+(strlen(text)>strlen(e.name) ? text+strlen(e.name)+1 : "");
    return all+"\n\n"+text;
}

// IF:Q1/9: the spell with its picture, a popup for the right button.
static void showSpell(int spell,const char* text,int action)
{
    NormalDialog(text,action==WindowActionRight ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                 -1,-1,RES_SPELL,spell);
}

static void showSpell(int spell,int action)
{
    showSpell(spell,akSpellTraits[spell].m_description[0],action);
}

// Window 507, lines 194-265 and 624-714: the price of a new spell.
class ResearchDriver : public WindowDriver {
    enum { Finish=20, FinishBox=21, Scroll=15, Pay=30722, Cancel=30721 };
    const GuildShelf& m_e;
    const GuildTerms& m_r;

public:
    bool pay;
    bool finish;

    ResearchDriver(const GuildShelf& e,const GuildTerms& r) : m_e(e),m_r(r),pay(false),finish(false) {}
    virtual void answer(const Window& e,WindowResult& r)
    {
        int i;
        char cost[16];
        switch (e.action) {
        case WindowActionOpen:
            setOwner(r,giCurPlayer);
            enableItem(r,Finish,m_r.open && m_e.owned);
            if (m_r.open) {
                setSpot(r,Finish,167,446);
                setSpot(r,FinishBox,166,445);
            }
            enableItem(r,Pay,m_r.offers>0);
            setFrame(r,Scroll,m_e.spell);
            setText(r,1,m_r.title);
            setText(r,2,m_e.name);
            setText(r,3,m_r.about);
            setText(r,4,m_r.notice);
            for (i=6;i<=10;++i) {
                sprintf(cost,"%d",m_r.price[i==6 ? 1 : i-4]);
                setText(r,i,cost);
            }
            setHint(r,Scroll,m_e.name);
            setHint(r,Pay,m_r.pay);
            setHint(r,Finish,m_r.finish);
            setHint(r,Cancel,m_r.cancel);
            break;
        case WindowActionPress:
        case WindowActionRight:
            if (e.item==Scroll)
                showSpell(m_e.spell,e.action);
            break;
        case WindowActionRelease:
            finish=e.item==Finish;
            pay=e.item==Pay;
            if (finish || pay || e.item==Cancel)
                r.close=WindowCloseAccept;
            break;
        }
    }
};

// Window 508, lines 285-437 and 716-752: one of two new spells, or the only one.
class OfferDriver : public WindowDriver {
    enum { End=1, Keep=2, Left=5, Right=6, Head=11, LeftName=12, RightName=13, Mark=10 };
    const GuildShelf& m_e;
    const GuildTerms& m_r;

    int spell(int side) const { return m_e.deck.cards[side]; }

public:
    int chosen;
    bool finish;

    OfferDriver(const GuildShelf& e,const GuildTerms& r)
        : m_e(e),m_r(r),chosen(r.offers==1 ? 0 : -1),finish(false) {}
    virtual void answer(const Window& e,WindowResult& r)
    {
        const int side=e.item-Left;
        const bool picture=side>=0 && side<m_r.offers;
        int i;
        switch (e.action) {
        case WindowActionOpen: {
            enableItem(r,End,m_r.offers==1);
            enableItem(r,Keep,m_r.offers==1);
            setText(r,Head,m_r.head);
            setHint(r,End,m_r.accept);
            setHint(r,Keep,m_r.decline);
            bool wide=false;
            for (i=0;i<m_r.offers;++i) {
                const char* name=akSpellTraits[spell(i)].m_abbreviated_name;
                wide=wide || strlen(name)>15;
                setFrame(r,Left+i,spell(i));
                setText(r,LeftName+i,name);
                setHint(r,Left+i,name);
            }
            if (m_r.offers==1) {
                change(r,WindowChangeX,Left,86);
                change(r,WindowChangeX,LeftName,74);
                change(r,WindowChangeX,Right,86);
            }
            if (wide) {
                change(r,WindowChangeHeight,LeftName,44);
                change(r,WindowChangeHeight,RightName,44);
            }
            break;
        }
        case WindowActionPress:
            if (!picture)
                break;
            // The second click on the same spell explains it.
            if (chosen==side) {
                showSpell(spell(side),e.action);
                break;
            }
            chosen=side;
            setFrame(r,Left+Mark,side==0);
            setFrame(r,Right+Mark,side==1);
            enableItem(r,End,true);
            enableItem(r,Keep,true);
            break;
        case WindowActionRight:
            if (picture)
                showSpell(spell(side),e.action);
            break;
        case WindowActionRelease:
            if (e.item!=End && e.item!=Keep)
                break;
            finish=e.item==End;
            r.close=WindowCloseAccept;
            break;
        }
    }
};

// Window 509, lines 772-864: the spells still to come, a paragraph for each level
// of the guild. In the order of the spells, so it does not tell the next offers.
class SpellsDriver : public WindowDriver {
    enum { Items=117, Level=200, Head=210, Left=16, Right=552, Step=52, Row=40, OkayBox=30720, Okay=30721, Enter=30722 };
    const town& m_city;
    const GuildLabels& m_rules;
    bool m_popup;

public:
    SpellsDriver(const town& city,const GuildLabels& rules,bool popup)
        : m_city(city),m_rules(rules),m_popup(popup) {}
    virtual void answer(const Window& e,WindowResult& r)
    {
        switch (e.action) {
        case WindowActionOpen: {
            int id;
            setOwner(r,giCurPlayer);
            for (id=0;id<Items;++id)
                setVisible(r,id,false);
            setText(r,Head,m_rules.head);
            int y=42;
            for (int row=0;row<m_city.mageLevel;++row) {
                ResearchDeck deck={0};
                loadQueue(m_city,row,deck);
                if (!deck.count)
                    continue;
                change(r,WindowChangeY,Level+row,y);
                setText(r,Level+row,m_rules.levels[row].title);
                y+=18;
                bool included[kNumSpells]={false};
                for (int i=0;i<deck.count;++i)
                    included[deck.cards[i]]=true;
                int x=Left;
                for (id=0;id<kNumSpells;++id) {
                    if (!included[id])
                        continue;
                    if (x>Right) {
                        y+=Row;
                        x=Left;
                    }
                    setVisible(r,id,true);
                    setSpot(r,id,x,y);
                    setFrame(r,id,id+1);
                    x+=Step;
                }
                y+=Row;
            }
            if (m_popup)
                for (id=OkayBox;id<=Enter;++id)
                    setVisible(r,id,false);
            break;
        }
        case WindowActionPress:
        case WindowActionRight:
            if (e.item>=0 && e.item<kNumSpells)
                showSpell(e.item,WindowActionRight);
            break;
        case WindowActionRelease:
            if (e.item==Okay || e.item==Enter)
                r.close=WindowCloseAccept;
            break;
        }
    }
};

// Window 506, the guild itself (lines 39-184, 440-444, 521-618, 1110-1240).
// A scroll has the number 10 * level + place, both from zero. The cover of a
// permanent spell has 200 more and lies five pixels higher.
class GuildDriver : public WindowDriver {
    enum { Slots=42, Orb=42, Help=43, Tower=44, Empty=6, OrbSpell=48, Resource=50, Gold=56, Cover=200, Exit=30722,
           HiddenX=331, HiddenY=150 };
    town& m_city;
    GuildLabels m_rules;
    const MemoryActor m_map;
    const int m_town,m_player,m_owner;

    bool current() const
    {
        return m_map.current() && giCurPlayer==m_player && m_city.id==m_town && m_city.playerOwner==m_owner;
    }

    bool owner() const
    {
        return m_player==m_owner && gpGame->IsLocalHuman(m_player);
    }

    static int slotOf(int item)
    {
        return item>=0 && item<Slots && item%10<MAGE_GUILD_COLUMNS ? position(item/10,item%10) : -1;
    }
    bool present(int row,int col) const { return row<m_city.mageLevel && col<m_city.maxTownSpellAvailable[row]; }

    int scrolls(int row) const
    {
        return gSpellLimits[row]+(m_city.townType==eTownTower && m_city.HasBuilding(LIBRARY_ID,true));
    }

    void amounts(WindowResult& r) const
    {
        for (int i=0;i<=7;++i)
            setText(r,Resource+i,amountText(i==7 ? read(Mithril,giCurPlayer) :
                gpGame->player[giCurPlayer].resources[i]).c_str());
    }

    // Lines 1120-1216. The guild shows all rows through the highest
    // reachable level. The initial value survives if the search fails.
    void scrolls(WindowResult& r) const
    {
        const int open=pending(m_city);
        int highest=MAGE_GUILD_LEVELS-1;
        for (int level=highest;level>=0;--level)
            if (m_city.can_ever_build(type_building_id(level))) {
                highest=level;
                break;
            }
        for (int row=0;row<MAGE_GUILD_LEVELS;++row) {
            for (int col=0;col<=gSpellLimits[row];++col) {
                const int item=row*10+col;
                if (row>highest || col>=scrolls(row)) {
                    // Behind the view of the towers.
                    setSpot(r,item,HiddenX,HiddenY);
                    continue;
                }
                if (!present(row,col) || position(row,col)==open) {
                    setSprite(r,item,"TPMAGES.def",1);
                    if (present(row,col))
                        change(r,WindowChangeHeight,item,63);
                    continue;
                }
                setSprite(r,item,"SpellScr.def",m_city.townSpells[row][col]);
                GuildShelf e={0};
                GuildTerms one={0};
                if (quoteShelf(m_city,row,col,e,one) && e.permanent) {
                    const widget* scroll=window->GetWidget(item);
                    if (scroll)
                        setSpot(r,Cover+item,scroll->x,scroll->y-5);
                }
            }
        }
        const bool available=open>=0 && owner();
        enableItem(r,Orb,available);
        setSprite(r,Orb,available ? "splsph_a.def" : "emptSpel.def",0);
        if (available)
            setSprite(r,OrbSpell,"spells.def",
                      m_city.townSpells[open/MAGE_GUILD_COLUMNS][open%MAGE_GUILD_COLUMNS]);
        else
            setSprite(r,OrbSpell,"emptSpel.def",0);
    }

    // Lines 547-616.
    void hints(WindowResult& r) const
    {
        const int open=pending(m_city);
        for (int row=0;row<m_city.mageLevel;++row)
            for (int col=0;present(row,col);++col) {
                GuildShelf e={0};
                GuildTerms one={0};
                if (!quoteShelf(m_city,row,col,e,one))
                    continue;
                if (e.slot==open && !owner()) {
                    setHint(r,row*10+col,"Under research");
                    continue;
                }
                ScreenHint hint={HintGuild};
                hint.screen=GuildScreen;
                hint.player=giCurPlayer;
                strcpy(hint.name,e.name);
                strcpy(hint.original,one.hint);
                const std::string text=screenHint(hint);
                setHint(r,row*10+col+(e.permanent ? Cover : 0),text.c_str());
                if (e.slot==open)
                    setHint(r,Orb,text.c_str());
            }
        setHint(r,Exit,m_rules.leave);
    }

    int guest() const
    {
        return m_city.occupyingHero>=0 ? m_city.occupyingHero : m_city.garrisonHero;
    }

    // Lines 1218-1283. The guild stays open whatever the player answers.
    void sellBook(WindowResult& r)
    {
        const int id=guest();
        hero* who=unsigned(id)<kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
        if (!who || who->playerOwner!=giCurPlayer || m_city.playerOwner!=giCurPlayer ||
            !gpGame->IsLocalHuman(giCurPlayer))
            return;
        const MemoryActor actor=MemoryActor::forHero(id,giCurPlayer);
        Wallet funds={0};
        if (!snapshotWallet(funds,giCurPlayer))
            return;
        GuildQuote e={0};
        e.view=GuildViewBook;
        e.faction=m_city.townType;
        e.campaignId=currentCampaignId();
        e.hero=id;
        e.hasBook=who->HasArtifact(eArtifactSpellbook);
        e.gold=funds.resources[GOLD];
        e.cost=SPELLBOOK_GOLD_COST;
        GuildQuoteResult reply={{0}};
        if (!emit(e,reply) || e.hasBook || !reply.sale)
            return;
        if (reply.sale==1) {
            NormalDialog((*GameText)[GENERAL_TEXT_YOG_REJECTS_MAGIC],NORMAL_DIALOG_DEFAULT);
            return;
        }
        if (reply.sale==2) {
            NormalDialog(reply.message,NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,eArtifactSpellbook);
            return;
        }
        ResourceDelta payment={0};
        payment.change[GOLD]=-reply.bookPrice;
        if (!canAdjust(funds,payment))
            return;
        NormalDialog(reply.message,NORMAL_DIALOG_YESNO,-1,-1,RES_ARTIFACT,eArtifactSpellbook);
        if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT || !actor.current() ||
            !current() || guest()!=id || currentCampaignId()!=e.campaignId || !canAdjust(funds,payment))
            return;
        who=gpGame->GetHero(THeroID(id));
        if (who->HasArtifact(eArtifactSpellbook) || !who->GiveArtifact(type_artifact(eArtifactSpellbook),false,false))
            return;
        applyChange(funds,payment);
        char left[16];
        sprintf(left,"%d",gpGame->player[giCurPlayer].resources[GOLD]);
        setText(r,Gold,left);
        if (gpGame->sMapHeader.m_victoryCondition.CheckForArtifactWin())
            CheckEndGame(END_GAME_FORCE_NONE);
    }

    void press(WindowResult& r,int slot)
    {
        const int row=slot/MAGE_GUILD_COLUMNS;
        const int col=slot%MAGE_GUILD_COLUMNS;
        GuildShelf e={0};
        GuildTerms one={0};
        if (!owner() || !quoteShelf(m_city,row,col,e,one))
            return;
        WindowState state;
        state.player=giCurPlayer;
        ResearchDriver ask(e,one);
        showWindow(WindowKindResearch,state,&ask);
        if (!current())
            return;
        if (ask.pay && one.offers) {
            if (!haveWindow(WindowKindChoice))
                return;
            OfferDriver offer(e,one);
            // Pay authorizes the draw. Closing the offer leaves the first
            // spell pending, so a player cannot preview alternatives for free.
            const bool picked=showWindow(WindowKindChoice,state,&offer) && offer.chosen>=0;
            if (!current() || !researchSpell(m_city,row,col,picked ? offer.chosen : 0,
                                             picked && offer.finish,&e,&one))
                return;
        } else if (!ask.finish || !researchSpell(m_city,row,col,-1,true,&e,&one))
            return;
        scrolls(r);
        amounts(r);
        hints(r);
        strcpy(r.sound,"BUILDTWN.wav");
    }

public:
    GuildDriver(town& city,const GuildLabels& rules)
        : m_city(city),m_rules(rules),m_map(MemoryActor::forMap()),m_town(city.id),
          m_player(giCurPlayer),m_owner(city.playerOwner) {}
    virtual void answer(const Window& e,WindowResult& r)
    {
        if (!current()) {
            r.close=WindowCloseAccept;
            return;
        }
        const bool cover=e.item>=Cover && e.item<Cover+Slots;
        const int item=cover ? e.item-Cover : e.item;
        const int slot=item==Orb ? pending(m_city) : slotOf(item);
        switch (e.action) {
        case WindowActionOpen:
            setVisible(r,Empty,false);
            change(r,WindowChangePicture,Tower,0,mageGuildPicture(m_city.townType));
            scrolls(r);
            amounts(r);
            hints(r);
            break;
        case WindowActionShown:
            if (owner() && enhancementSetting("ResearchGreeting",1)) {
                NormalDialog(m_rules.greeting,NORMAL_DIALOG_DEFAULT);
                if (!keepEnhancementSetting("ResearchGreeting",0))
                    report("Could not save your research greeting preference.");
            }
            if (current())
                sellBook(r);
            break;
        case WindowActionPress:
        case WindowActionRight:
            if (e.item==Help) {
                if (e.action==WindowActionRight)
                    list(true);
            } else if (item>=0 && item<=Orb && slot>=0 && (owner() || slot!=pending(m_city))) {
                ScreenCommand input={0};
                input.screen=GuildScreen;
                input.role=TargetGuildSpell;
                input.device=e.action==WindowActionRight ? InputRight : InputLeft;
                input.down=true;
                input.covered=cover;
                input.slot=slot;
                input.player=giCurPlayer;
                input.hero=guest();
                input.digit=-1;
                screenModifiers(input,0);
                ScreenCommandResult result={0};
                Listener who;
                if (!screenCommand(input,result,who))
                    break;
                if (result.action==RequestResearch && !cover && owner()) {
                    press(r,slot);
                    break;
                }
                GuildShelf about={0};
                GuildTerms one={0};
                if ((result.action==RequestInspect || !owner()) &&
                    quoteShelf(m_city,slot/MAGE_GUILD_COLUMNS,slot%MAGE_GUILD_COLUMNS,about,one))
                    showSpell(about.spell,details(about,one).c_str(),e.action);
            }
            break;
        case WindowActionRelease:
            if (e.item==Exit)
                r.close=WindowCloseAccept;
            else if (e.item==Help && owner()) {
                NormalDialog(m_rules.help,NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT && current())
                    list(false);
            }
            break;
        }
    }

    void list(bool popup)
    {
        if (!owner())
            return;
        WindowState state;
        state.player=giCurPlayer;
        state.popup=popup;
        SpellsDriver driver(m_city,m_rules,popup);
        showWindow(WindowKindSpells,state,&driver);
    }
};

bool researchGuild(town& city)
{
    GuildLabels r={0};
    if (!researchEnabled(city) || !rules(city,r) || !haveWindow(WindowKindGuild))
        return false;
    GuildDriver driver(city,r);
    WindowState state;
    state.player=giCurPlayer;
    showWindow(WindowKindGuild,state,&driver);
    return true;
}

}
