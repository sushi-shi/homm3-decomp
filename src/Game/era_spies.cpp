#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "sskilltraits.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_guild.h"
#include "era_creatures.h"
#include "era_spies.h"
#include "era_actor.h"
#include "era_ten_skills.h"
#include "era_hero_view.h"
#include "era_inventory.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_window.h"
#include "castle.h"
#include "spelldefs.h"
#include "era_store.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {

static int spy(int id, SpyField field)
{
    return read(SpyRecord,id*SpyFieldCount+field);
}

static void record(int id, SpyField field, int value)
{
    store(SpyRecord,id*SpyFieldCount+field,value);
}

// A newly initialized pool hero has no standing orders. Initializing a
// temporary copy of the same hero must leave the live player's orders alone.
// Option 795 (967-973) clears the instruction, but keeps hired assassins.
void resetHeroOrders(const hero& who)
{
    if (!gpGame || unsigned(who.id)>=kNumHeroes || gpGame->GetHero(THeroID(who.id))!=&who)
        return;
    forgetSpy(who.id);
    // The assassins of a hero may strike again.
    Store::set("night_patrols.resting", Store::ScopeHero, who.id, 0);
}

void forgetSpy(int id)
{
    if (hasProvider("assignments") && unsigned(id)<kNumHeroes)
        for (int i=0; i<SpyFieldCount; ++i)
            record(id,SpyField(i),0);
}

bool hasSpy(int id)
{
    return unsigned(id)<kNumHeroes && hasProvider("assignments") && spy(id,Duty)!=0;
}

bool trainSpy(int id)
{
    Listener listener;
    if (!provider(onHeroAssignment,"assignments",listener) || unsigned(id)>=kNumHeroes || hasSpy(id))
        return false;
    record(id,Duty,1);
    return true;
}

// Older saves can have a town flag left by a dead or withdrawn spy.
// The assignment itself is authoritative, never that flag.
static int counterSpy(int city)
{
    int owner=gpGame->GetTown(city)->playerOwner;
    if (unsigned(owner)>=8)
        return -1;
    for (int id=0; id<kNumHeroes; ++id)
        if (gpGame->heroPool[id].playerOwner==owner && spy(id,Duty)==-city-2)
            return id;
    return -1;
}

void releaseCounterSpies(int city)
{
    if (!hasProvider("assignments") || unsigned(city)>=gpGame->townPool.size())
        return;
    for (int id=0; id<kNumHeroes; ++id)
        if (spy(id,Duty)==-city-2)
            record(id,Duty,1);
}

namespace {
enum AssignmentStage {
    StageOpen = HeroAssignmentStageOpen, StageAnswer = HeroAssignmentStageAnswer,
    StageAuthorize = HeroAssignmentStageAuthorize, StageResolve = HeroAssignmentStageResolve,
    StageSurvey = HeroAssignmentStageSurvey
};
enum SurveyKind {
    SurveyNone = TownSurveyKindNone, SurveyTreasury = TownSurveyKindTreasury,
    SurveyBuilding = TownSurveyKindBuilding, SurveyGuild = TownSurveyKindGuild,
    SurveyStationed = TownSurveyKindGarrison, SurveyVisiting = TownSurveyKindVisitor
};

int assignedCity(int duty)
{
    return duty<=-2 ? -(duty+2) : duty>=2 ? duty-2 : -1;
}

bool revealed(const town& site,int viewer)
{
    return mapExtra && unsigned(viewer)<kNumPlayers && unsigned(site.mapX)<MAP_WIDTH &&
        unsigned(site.mapY)<MAP_HEIGHT && unsigned(site.mapZ)<gpGame->GetNumMapLevels() &&
        (*GetMapExtraPtr(site.mapX,site.mapY,site.mapZ)&(1<<viewer))!=0;
}

bool identify(HeroAssignment& e,const hero& h,int city)
{
    const int duty=spy(h.id,Duty);
    e.hero=h.id;
    e.owner=h.playerOwner;
    for (int skill=0; skill<kNumSecSkills; ++skill)
        e.skills[skill]=h.SSLevel[skill];
    e.trained=duty!=0;
    e.waiting=duty==1;
    e.guarding=duty<0;
    e.elapsed=gpGame->get_current_turn()-spy(h.id,Departure);
    e.success=spy(h.id,Successes);
    e.city=e.spell=-1;
    if (city<0)
        return true;
    if (unsigned(city)>=gpGame->townPool.size() || city>=72)
        return false;
    const town& site=*gpGame->GetTown(city);
    if (site.id!=city || unsigned(site.townType)>=9)
        return false;
    e.city=city;
    e.town=site.townType;
    e.neutral=site.playerOwner<0;
    const bool allied=!e.neutral && gpGame->OnSameTeam(h.playerOwner,site.playerOwner);
    e.home=site.playerOwner==h.playerOwner || (!e.waiting && allied);
    strncpy(e.name,site.cName.c_str(),sizeof(e.name)-1);
    if (e.waiting && e.home)
        e.occupied=counterSpy(city)>=0;
    if (e.waiting && !e.home && !allied)
        e.revealed=revealed(site,h.playerOwner);
    return true;
}

typedef std::vector<type_dialog_resource> Pictures;

bool show(const Box& box,const char* caption)
{
    Pictures pictures;
    for (int i=0; i<3; ++i) {
        const int kind=box.pictures[i].kind, number=box.pictures[i].number;
        if (kind==-1 || (!kind && !number))
            continue;
        if (!validDialogPicture(kind,number) && !(kind==RES_COLOR && unsigned(number)<kNumPlayers) &&
            !(unsigned(kind-RES_BUILDING_TT_0)<9 && unsigned(number)<44))
            return false;
        addPicture(pictures,kind,number);
    }
    PictureWords label;
    if (*caption)
        label.add(RES_MONSTER,eCreatureRogue,caption);
    return showPictures(box.text,pictures,box.kind==BoxQuestion);
}

static bool library(const town& site)
{
    return site.townType==eTownTower && site.HasBuilding(LIBRARY_ID,false);
}

static int guildSpell(const town& site, int level, int slot)
{
    int spell=withheldScroll(site,level,slot) ? -1 : site.townSpells[level][slot];
    return unsigned(spell)<kNumSpells ? spell : -1;
}

// Looking up a public spell name reveals nothing about a particular guild.
static int spellNamed(const char* wanted)
{
    for (int id=0; id<kNumSpells; ++id)
        if (id!=eSpellTitansLightningBolt && akSpellTraits[id].m_name &&
            !stricmp(akSpellTraits[id].m_name,wanted))
            return id;
    return -1;
}

static int findSpell(const town& site, int id)
{
    int extra=library(site);
    for (int level=0; level<site.mageLevel && level<5; ++level)
        for (int slot=0; slot<5-level+extra; ++slot) {
            int spell=guildSpell(site,level,slot);
            if (spell==id && spell!=eSpellTitansLightningBolt)
                return spell;
        }
    return -1;
}

// Snapshot all report pages before opening the first window. A report
// can show both visiting and stationed heroes, each with a fresh view.
struct ReportPage {
    std::string text;
    int kind,number;
    ReportPage(const char* line,int icon=-1,int id=0) : text(line),kind(icon),number(id) {}
};
typedef std::vector<ReportPage> ReportPages;

bool appendPage(const Listener& listener,HeroAssignment& e,ReportPages& pages)
{
    HeroAssignmentResult r={0};
    if (!emitOne(listener,e,r))
        return false;
    if (r.task || r.step || (r.box.kind && r.box.kind!=BoxMessage)) {
        rejectRequest(listener,"a report may only return notices");
        return false;
    }
    if (!r.box.kind)
        return true;
    const BoxItem& icon=r.box.pictures[0];
    const int kind=icon.kind==RES_BUILDING_TT_0+e.town && unsigned(icon.number)<44 ? icon.kind : -1;
    pages.push_back(ReportPage(r.box.text,kind,icon.number));
    for (int i=0; i<2; ++i)
        if (r.follow[i][0])
            pages.push_back(ReportPage(r.follow[i]));
    return true;
}

static void describeHero(TownSurvey& p,const hero& who,int kind)
{
    memset(&p,0,sizeof(p));
    p.kind=kind;
    strncpy(p.name,who.name,sizeof(p.name)-1);
    p.values[0]=who.Level;
    int i;
    for (i=0; i<4; ++i)
        p.values[i+1]=who.GetStoredPrimarySkill(i);
    for (i=0; i<kNumSecSkills; ++i)
        if (who.SSLevel[i] && who.SSLevel[i]<=3 && akSSkillTraits[i].m_name) {
            std::string skill=std::string(gSecondarySkillLevels[who.SSLevel[i]-1])+" "+akSSkillTraits[i].m_name;
            strncpy(p.skills[i],skill.c_str(),sizeof(p.skills[i])-1);
        }
    for (i=0; i<kNumArtifactSlots; ++i) {
        int id=who.get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id)<kNumArtifactTypes && akArtifactTraits[id].m_name)
            strncpy(p.items[i],akArtifactTraits[id].m_name,sizeof(p.items[i])-1);
    }
}

bool surveyTown(const Listener& listener,const hero& h,int city,bool economy,ReportPages& pages)
{
    HeroAssignment e={0};
    if (!identify(e,h,city))
        return false;
    const town& site=*gpGame->GetTown(city);
    e.stage=StageSurvey;
    TownSurvey& p=e.survey;
    p.kind=SurveyTreasury;
    p.revealed=economy;
    Wallet treasury;
    if (p.revealed && snapshotWallet(treasury,site.playerOwner))
        for (int i=0; i<8; ++i)
            p.values[i]=treasury.resources[i];
    if (!appendPage(listener,e,pages))
        return false;
    memset(&p,0,sizeof(p));
    p.kind=SurveyBuilding;
    for (int b=0; b<44; ++b)
        if (site.HasBuilding(b,false)) {
            p.building=b;
            if (!appendPage(listener,e,pages))
                return false;
        }
    if (site.mageLevel>0) {
        memset(&p,0,sizeof(p));
        p.kind=SurveyGuild;
        p.guild=min(5,int(site.mageLevel));
        p.library=library(site);
        for (int level=0; level<p.guild; ++level)
            for (int slot=0; slot<5-level+p.library; ++slot) {
                int spell=guildSpell(site,level,slot);
                const char* title=spell>=0 ? akSpellTraits[spell].m_name : NULL;
                if (title)
                    strncpy(p.spells[level*6+slot],title,sizeof(p.spells[0])-1);
            }
        if (!appendPage(listener,e,pages))
            return false;
    }
    if (unsigned(site.garrisonHero)<kNumHeroes) {
        describeHero(p,*gpGame->GetHero(site.garrisonHero),SurveyStationed);
        if (!appendPage(listener,e,pages))
            return false;
    }
    if (unsigned(site.occupyingHero)<kNumHeroes) {
        describeHero(p,*gpGame->GetHero(site.occupyingHero),SurveyVisiting);
        if (!appendPage(listener,e,pages))
            return false;
    }
    return true;
}

static void demolish(town& site,int target)
{
    __int64 mask=0;
    for (int id=0; id<MAX_BUILDING_TYPE; ++id)
        if (id!=target && site.HasBuilding(id,false))
            mask|=bitNumber[id];
    site.set_mask(mask);
    if (target<5 && site.mageLevel>target)
        site.mageLevel=target;
    site.set_spells_available();
}

static void countAttempts(int id, int count)
{
    record(id,Attempts,count);
    record(id,PriorDay,gpGame->get_current_turn());
}

// An authorization query sees no enemy inventory or funds. The host
// supplies the payer, recipient and precise item only when it accepts.
bool authorized(const Listener& listener,HeroAssignment& e,TownTask job,const hero& h,int city)
{
    if (!identify(e,h,city) || !e.trained)
        return false;
    e.task=job;
    e.stage=StageAuthorize;
    if (job==PostScout || job==PostGuard) {
        if (!e.waiting || (job==PostGuard ? !e.home || e.occupied : e.home || !e.revealed))
            return false;
    } else if (e.waiting || (job!=RecallScout && (e.guarding || e.home)))
        return false;
    HeroAssignmentResult permits={0};
    return emitOne(listener,e,permits) && permits.accept && !permits.task &&
        !permits.step && !permits.box.kind;
}

bool resolve(const Listener& listener,HeroAssignment& e,HeroAssignmentResult& answer)
{
    e.stage=StageResolve;

    memset(&answer,0,sizeof(answer));
    if (!emitOne(listener,e,answer))
        return false;
    if (answer.task || answer.step || (answer.box.kind && answer.box.kind!=BoxMessage) ||
        (answer.outcome.retry && e.task!=Sabotage)) {
        rejectRequest(listener,"a mission must return a single result");
        return false;
    }
    return true;
}
} // namespace

bool issueAssignment(hero& who,TownTask job,int index,HeroAssignmentResult& answer)
{
    Listener listener;
    if (!provider(onHeroAssignment,"assignments",listener) || !gpGame || unsigned(who.id)>=kNumHeroes ||
        gpGame->GetHero(THeroID(who.id))!=&who || unsigned(who.playerOwner)>=kNumPlayers ||
        !MemoryActor::forHero(who.id,who.playerOwner).current())
        return false;
    const bool post=job==PostScout || job==PostGuard;
    const int city=post ? index : assignedCity(spy(who.id,Duty));
    if (unsigned(city)>=gpGame->townPool.size() || job<=NoTask || job>Sabotage || (!post &&
        unsigned(index)>=(job==StealScroll ? kNumSpells : job==StealResource ? 8 : job==DwellingRaid ? 7 : 1)))
        return false;
    HeroAssignment command={0};
    if (!authorized(listener,command,job,who,city))
        return false;
    if (post) {
        record(who.id,Duty,job==PostGuard ? -city-2 : city+2);
        record(who.id,Departure,gpGame->get_current_turn());
        return true;
    }
    if (job==RecallScout) {
        record(who.id,Duty,1);
        return true;
    }
    hero* h=&who;
    town& site=*gpGame->GetTown(city);
    const int owner=site.playerOwner;
    if ((job==StealScroll || job==StealResource) && unsigned(owner)>=kNumPlayers)
        return false;
    if (job==StealScroll && !canReceiveArtifact(h,eArtifactSpellScroll,false))
        return false;
    TownTarget& e=command.target;
    e.action=job-Report;
    e.affiliation=unsigned(h->hero_class)<kNumHeroClasses ? h->hero_class/2 : -1;
    e.town=site.townType;
    e.fort=site.HasBuilding(CASTLE_CASTLE_ID,false) ? 3 :
           site.HasBuilding(CASTLE_CITADEL_ID,false) ? 2 : site.HasBuilding(CASTLE_FORT_ID,false) ? 1 : 0;
    const int guard=counterSpy(city);
    e.guard=guard>=0;
    if (e.guard)
        e.guardElapsed=gpGame->get_current_turn()-spy(guard,Departure);
    e.success=spy(h->id,Successes);
    e.attempts=spy(h->id,Attempts);
    e.sameDay=spy(h->id,PriorDay)==gpGame->get_current_turn();
    e.spell=-1;
    if (job==StealScroll)
        e.spell=findSpell(site,index);
    else
        e.index=index;
    int i;
    for (i=0; i<7; ++i) {
        e.units[i]=site.ownTroops().armies[i];
        if (unitAvailable(e.units[i])) {
            e.tiers[i]=max(0,min(10,akCreatureTypeTraits[e.units[i]].level+1));
            e.counts[i]=max(0,site.ownTroops().numTroops[i]);
        } else
            e.units[i]=-1;
    }
    Wallet source, destination;
    if (job==StealResource) {
        if (owner==h->playerOwner || !snapshotWallet(source,owner) ||
            !snapshotWallet(destination,h->playerOwner))
            return false;
        e.available=min(max(0,source.resources[index]),INT_MAX-max(0,destination.resources[index]));
    } else if (job==DwellingRaid)
        e.available=max(0,max(site.population[index],site.population[index+7]));
    for (i=0; i<44; ++i)
        e.built[i]=site.HasBuilding(i,false);
    if (!resolve(listener,command,answer))
        return false;
    const TownOutcome& r=answer.outcome;
    if (!r.exposure || (r.amount && job!=StealResource && job!=GarrisonRaid && job!=DwellingRaid) ||
        (r.demolish>=0 && (job!=Sabotage || !e.built[r.demolish])) ||
        (r.copied && (job!=StealScroll || e.spell<0 || e.spell!=index)) ||
        (r.resources && job!=Report) ||
        (r.lost && (r.amount || r.attempts || r.demolish>=0 || r.copied || r.resources)))
        return false;
    if (r.lost) {
        forgetSpy(h->id);
        return true;
    }
    if (job==StealResource && r.amount) {
        ResourceDelta debit={{0}}, credit={{0}};
        debit.change[index]=-r.amount;
        credit.change[index]=r.amount;
        if (r.amount>e.available || site.playerOwner!=source.player || h->playerOwner!=destination.player ||
            !canAdjust(source,debit) || !canAdjust(destination,credit))
            return false;
        applyChange(source,debit);
        applyChange(destination,credit);
    } else if (r.copied) {
        if (!h->GiveArtifact(type_artifact(SpellID(index)),false,false))
            return false;
    } else if (job==GarrisonRaid && r.amount) {
        if (unsigned(r.slot)>=7 || e.units[r.slot]<0 || !r.left || r.left!=e.counts[r.slot]-r.amount)
            return false;
        site.ownTroops().numTroops[r.slot]=r.left;
    } else if (job==DwellingRaid && r.amount) {
        if (r.amount>e.available)
            return false;
        for (i=index; i<14; i+=7)
            site.population[i]=max(0,site.population[i]-r.amount);
    } else if (job==Sabotage && r.demolish>=0 && e.built[r.demolish])
        demolish(site,r.demolish);
    if (r.recordAttempts)
        countAttempts(h->id,r.attempts);
    record(h->id,Successes,r.success);
    return true;
}

// Resolve duplicate names in map order, without retaining any lookup.
static int townNamed(const char* wanted,int viewer)
{
    int found=-1;
    for (int i=0; i<gpGame->townPool.size(); ++i) {
        const town& site=*gpGame->GetTown(i);
        if (site.playerOwner!=viewer && (!revealed(site,viewer) ||
            (site.playerOwner>=0 && gpGame->OnSameTeam(viewer,site.playerOwner))))
            continue;
        if (!stricmp(site.cName.c_str(),wanted) &&
            (found<0 || tile(site.get_location())<tile(gpGame->GetTown(found)->get_location())))
            found=i;
    }
    return found;
}

namespace {
// Private to this click. The hero, assignment, skill, map, acting seat
// and target town must all still be the same after a modal operation.
class AssignmentSource {
    const HeroAuthority& m_authority;
    const HeroCommand& m_command;
    int m_duty,m_sent,m_city,m_rank;
    MemoryActor m_site;
    std::string m_name;
public:
    AssignmentSource(const HeroAuthority& authority,const HeroCommand& command,const hero& h)
        : m_authority(authority), m_command(command), m_duty(spy(h.id,Duty)), m_sent(spy(h.id,Departure)),
          m_city(assignedCity(m_duty)), m_rank(h.SSLevel[command.skill]),
          m_site(unsigned(m_city)<gpGame->townPool.size() ?
              MemoryActor::forTown(m_city,gpGame->GetTown(m_city)->playerOwner,true) : MemoryActor::forMap())
    {
        if (unsigned(m_city)<gpGame->townPool.size())
            m_name=gpGame->GetTown(m_city)->cName.c_str();
    }

    int city() const { return m_city; }

    hero* current() const
    {
        hero* h=selectedHero(m_authority,m_command);
        if (!h || spy(h->id,Duty)!=m_duty || spy(h->id,Departure)!=m_sent ||
            h->SSLevel[m_command.skill]!=m_rank || !m_site.current())
            return NULL;
        if (m_city>=0 && (unsigned(m_city)>=gpGame->townPool.size() ||
            m_name!=gpGame->GetTown(m_city)->cName.c_str()))
            return NULL;
        return h;
    }
};

struct AssignmentAnswer {
    int step, reply;
    char line[64];
};

// Never forward a row number that the listener did not offer. In
// particular, no marked row and a Cancel row both finish the click.
bool ask(const Listener& listener,const HeroAssignmentResult& r,AssignmentAnswer& answer)
{
    const Box& box=r.box;
    memset(&answer,0,sizeof(answer));
    answer.step=r.step;
    if (box.kind==BoxRadio && box.count>0 && unsigned(box.start)<unsigned(box.count)) {
        for (int i=0; i<box.count; ++i)
            if (!box.rows[i][0])
                return false;
        int row=showBox(box)-1;
        if (unsigned(row)>=unsigned(box.count) || !r.keys[row])
            return false;
        answer.reply=r.keys[row];
        return true;
    }
    if (box.kind==BoxLine)
        return askText(box.text,box.title,answer.line,sizeof(answer.line)) &&
               answer.line[strspn(answer.line," \t\r\n")]!=0;
    if (box.kind==BoxQuestion) {
        answer.reply=show(box,r.caption);
        return true;
    }
    rejectRequest(listener,"a hero order needs a question, a selection or a line");
    return false;
}

bool presentReport(const Listener& listener,const AssignmentSource& source,bool economy)
{
    hero* h=source.current();
    ReportPages pages;
    if (!h || !surveyTown(listener,*h,source.city(),economy,pages))
        return false;
    for (unsigned i=0; i<pages.size(); ++i) {
        if (!activeListener(listener) || !source.current())
            return false;
        Pictures pictures;
        if (pages[i].kind>=0)
            addPicture(pictures,pages[i].kind,pages[i].number);
        showPictures(pages[i].text.c_str(),pictures,false);
    }
    return true;
}
} // namespace

bool heroAssignment(const HeroAuthority& authority,const HeroCommand& command,const Listener& claimant)
{
    Listener listener;
    if (!provides(claimant,"assignments") || !provider(onHeroAssignment,"assignments",listener) ||
        claimant.generation!=listener.generation || command.view!=SheetHero || command.control!=ControlSkill ||
        unsigned(command.skill)>=kNumSecSkills || !command.mastery || command.part!=SkillPartPicture ||
        !command.down || command.right)
        return false;
    hero* h=selectedHero(authority,command);
    if (!h)
        return false;
    // A counter-spy loaded from an old save may no longer be on home soil.
    const int duty=spy(h->id,Duty), city=assignedCity(duty);
    if (duty<0 && (unsigned(city)>=gpGame->townPool.size() ||
                   gpGame->GetTown(city)->playerOwner!=h->playerOwner))
        record(h->id,Duty,1);

    AssignmentSource source(authority,command,*h);
    AssignmentAnswer answer={0};
    for (int i=0; i<8; ++i) {
        h=source.current();
        if (!h || !activeListener(listener))
            return true;
        HeroAssignment e={0};
        const int target=answer.line[0] && source.city()<0 ? townNamed(answer.line,h->playerOwner) : source.city();
        if (!identify(e,*h,target))
            return true;
        e.stage=answer.step ? StageAnswer : StageOpen;
        e.step=answer.step;
        e.reply=answer.reply;
        strcpy(e.line,answer.line);
        if (answer.line[0] && source.city()>=0) {
            e.spell=spellNamed(answer.line);
            e.scrollSpace=canReceiveArtifact(h,eArtifactSpellScroll,false);
        }

        HeroAssignmentResult r={0};
        if (!emitOne(listener,e,r))
            return true;
        if (r.step) {
            if (r.task || r.accept || r.index || r.outcome.exposure || i==7) {
                rejectRequest(listener,"a bounded assignment question cannot commit an action");
                return true;
            }
            if (!ask(listener,r,answer))
                return true;
            continue;
        }
        if (r.box.kind && r.box.kind!=BoxMessage) {
            rejectRequest(listener,"a final hero order may only show a notice");
            return true;
        }
        const TownTask task=TownTask(r.task);
        if (task!=NoTask) {
            const bool post=task==PostScout || task==PostGuard;
            if ((post && !e.line[0]) || (task==StealScroll && (e.spell!=r.index || !e.scrollSpace)))
                return true;
            if (!issueAssignment(*h,task,post ? e.city : r.index,r))
                return true;
            if (task==Report && !r.outcome.lost) {
                presentReport(listener,source,r.outcome.resources!=0);
                return true;
            }
        }
        if (r.box.kind==BoxMessage)
            show(r.box,r.caption);
        if (task==StealScroll && !r.outcome.lost && activeListener(listener) && source.current())
            refreshHero();
        return true;
    }
    return true;
}
}
