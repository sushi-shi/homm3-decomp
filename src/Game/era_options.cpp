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
#include "era_options.h"
#include "era_trainer.h"
#include "era_balance.h"
#include "era_ranks.h"
#include "era_gear.h"
#include "era_bank.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "prefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];

static MapOptionsResult s_options;
void resetOptions()
{
    memset(&s_options,0,sizeof(s_options));
}

void configureOptions()
{
    if (!handles(onMapOptions))
        return;
    MapOptions e = {generatedMap(),handles(onBattleExperience),handles(onCommanderRules) || handles(onGearRoll)};
    int i;
    for (i=0; i<kNumArtifactTypes; ++i)
        s_options.artifacts[i]=-1;
    for (i=0; i<kNumSpells; ++i)
        s_options.substitute[i]=-1;
    emit(e,s_options);
}

void applyArtifactRules()
{
    if (!handles(onMapOptions))
        return;
    for (int i=0; i<kNumArtifactTypes; ++i) {
        if (s_options.artifacts[i]>=0 && (i<141 || s_options.artifacts[i] ||
                relicAvailable(i) || (i>=146 && unitAvailable(eCreatureBloodDragon))))
            artifactTable[i].m_disabled=s_options.artifacts[i]!=0;
        if (s_options.noAssembly[i])
            artifactTable[i].m_targetCombo=-1;
    }
}

static bool banned(int id)
{
    return unsigned(id)<kNumSpells && s_options.spells[id]!=0;
}

bool guildBan(int spell)
{
    return s_options.guild && banned(spell);
}

void applyRestrictions(bool loading)
{
    if (s_options.guild)
        for (int i=0; i<kNumSpells; ++i)
            if (banned(i))
                gpGame->spellAllocInfo[i]=gpGame->m_spellDisabledInfo[i]=true;
    if (loading || !s_options.extensions)
        return;

    int reserve=-1;
    if (handles(onHourglass)) {
        const THeroID spare[]={eHeroXeron,eHeroKilgor,eHeroRoland};
        for (int h=0; h<3; ++h) {
            int id=spare[h];
            if (gpGame->m_heroPoolMap[id].none() && gpGame->GetHero(THeroID(id))->playerOwner<0 &&
                gpGame->heroAllocInfo[id]!=hero::HERO_AVAILABILITY_PRISON) {
                reserve=id;
                break;
            }
        }
    }
    for (int id=eHeroSirMullich; id<kNumHeroes; ++id) {
        if (id==reserve || gpGame->GetHero(THeroID(id))->playerOwner>=0 ||
            gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_PRISON)
            continue;
        gpGame->m_heroPoolMap[id].set();
        if (gpGame->heroAllocInfo[id]==hero::HERO_AVAILABILITY_RESERVED)
            gpGame->heroAllocInfo[id]=-1;
    }
}

static int substitute(int level)
{
    int pool[kNumSpells], n=0;
    for (int id=0; id<kNumSpells; ++id)
        if (!banned(id) && id!=eSpellTitansLightningBolt && !gpGame->m_spellDisabledInfo[id] &&
            akSpellTraits[id].m_level==level)
            pool[n++]=id;
    return n ? pool[Random(0,n-1)] : -1;
}

static void restrictCell(NewmapCell& c)
{
    if (c.type>=SHRINE1 && c.type<=SHRINE3 && s_options.shrines && banned(c.GetShrineSpell())) {
        int spell=substitute(c.type-SHRINE1+1);
        c.shrine_info.spell=SpellID(spell<0 ? eSpellMagicBolt : spell);
    } else if (c.type==SCHOLAR && s_options.scholars && c.GetScholarAward()==const_scholar_spell &&
               banned(c.GetScholarSpell())) {
        int replacement=substitute(akSpellTraits[c.GetScholarSpell()].m_level);
        if (replacement>=0)
            c.scholar_info.spell=SpellID(replacement);
        else
            c.SetScholar(const_scholar_primary_skill,TPrimarySkill(Random(0,3)),TSecondarySkill(0),SpellID(0));
    } else if (c.type==SPELL_SCROLL && s_options.scrolls) {
        int old=c.IsCustomized() ? c.custom_spell_scroll_info.spell : c.extraInfo;
        if (!banned(old))
            return;
        int next=substitute(akSpellTraits[old].m_level);
        if (next<0)
            next=eSpellMagicBolt;
        if (c.IsCustomized())
            c.custom_spell_scroll_info.spell=SpellID(next);
        else
            c.extraInfo=next;
    } else if (c.type==BLACK_BOX && s_options.scrolls &&
               c.black_box_info.index<gpGame->worldMap.BlackBoxList.size()) {
        BlackBoxData::TSpellList& contents=gpGame->worldMap.BlackBoxList[c.black_box_info.index].Spells;
        for (int i=contents.size()-1; i>=0; --i)
            if (banned(contents[i]))
                contents.erase(contents.begin()+i);
        return;
    } else
        return;
    if (unsigned(c.object_type_index)<gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[c.object_type_index].extraInfo=c.extraInfo;
}

void restrictSources()
{
    if (s_options.starting)
        for (int h=0; h<kNumHeroes; ++h) {
            hero* who=gpGame->GetHero(THeroID(h));
            if (who->id!=h)
                continue;
            for (int spell=0; spell<kNumSpells; ++spell) {
                if (!banned(spell) || !who->is_in_spellbook(SpellID(spell)))
                    continue;
                who->SetSpellAccess(SpellID(spell),false,false);
                int next=s_options.substitute[spell];
                if (next>=0 && !banned(next) && !gpGame->m_spellDisabledInfo[next])
                    who->AddSpell(next);
            }
            if (h==eHeroGem && factionPolicy().rampart && banned(eSpellSummonBoat))
                who->SetSpellAccess(eSpellCure,false,false);
        }

    if (s_options.shrines || s_options.scholars || s_options.scrolls)
        for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
            for (int y=0; y<MAP_HEIGHT; ++y)
                for (int x=0; x<MAP_WIDTH; ++x) {
                    NewmapCell* c=gpGame->worldMap.cell(x,y,z);
                    if (c->is_trigger)
                        restrictCell(*c);
                }
}

bool chooseNeutralTown(TownExtra& data)
{
    if (!handles(onTownSelection) || data.playerOwner>=0 || unsigned(data.townType)>=kNumTownTypes)
        return false;
    TownSelection e = {data.townType,roll16()};
    TownSelectionResult r = {-1};
    int i;
    for (i=0; i<7; ++i) {
        int id=data.bCustomArmies ? data.townArmy.armies[i] : -1;
        e.tiers[i]=unitAvailable(id) ? akCreatureTypeTraits[id].level : -1;
        e.roll[i]=Random(0,1);
        r.line[i]=-1;
    }
    if (!emit(e,r) || r.faction<0 || r.faction==data.townType)
        return false;
    data.townType=TTownType(r.faction);
    if (data.bCustomArmies)
        for (i=0; i<7; ++i)
            if (r.line[i]>=0 && e.tiers[i]>=0)
                data.townArmy.armies[i]=gDwellingType[r.faction][r.line[i]];
    if (data.bCustomBuildings)
        for (i=0; i<TOWN_EVENT_BUILDING_SLOTS; ++i) {
            int building=g_eventBuildingIds[r.faction][i];
            if (unsigned(building)>=MAX_BUILDING_TYPE) {
                data.BuildingBuiltMask&=~bitNumber[i];
                data.BuildingDisabledMask&=~bitNumber[i];
            } else if (building>=MAGE_GUILD_ID && building<=MAGE_GUILD5_ID &&
                       building-MAGE_GUILD_ID>=r.guild) {
                data.BuildingBuiltMask&=~bitNumber[i];
                data.BuildingDisabledMask|=bitNumber[i];
            }
        }
    return true;
}

void construction(town& city,int building)
{
    if (trainingOption(Builder) && city.playerOwner==giCurPlayer && unsigned(giCurPlayer)<8)
        city.builtThisTurn=0;
    if (!handles(onConstruction) || city.id<0 || unsigned(city.playerOwner)>=kNumPlayers)
        return;
    int day=gpGame->get_current_turn();
    int count=read(ConstructionDay,city.id)==day ? read(ConstructionCount,city.id) : 0;
    Construction e = {count,gpGame->sSetup.difficulty,!gpGame->IsHuman(city.playerOwner)};
    if (e.ai && count==1)
        city.get_build_cost(type_building_id(building),e.prices);
    ConstructionResult r = {0};
    if (!emit(e,r))
        return;
    store(ConstructionDay,city.id,day);
    store(ConstructionCount,city.id,count<2 ? count+1 : 2);
    if (r.allowSecond && !count)
        city.builtThisTurn=0;
    long* funds=gpGame->player[city.playerOwner].resources;
    if (e.ai && count==1)
        for (int i=0; i<NUM_RESOURCES; ++i)
            if (r.refund[i]<=e.prices[i] && funds[i]<=INT_MAX-r.refund[i])
                funds[i]+=r.refund[i];
}

static bool confirm(const char* body)
{
    NormalDialog(body,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
}

static void inform(const char* body,bool popup=false)
{
    NormalDialog(body,popup ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

// Plan against a copy of the seven slots. Neither XP nor the original
// formations change before consent, even for an order that needs merging.
bool purchase(town& city,bool ask)
{
    if (!handles(onBulkOrder) || unsigned(city.townType)>=kNumTownTypes ||
        unsigned(city.playerOwner)>=kNumPlayers || city.playerOwner!=giCurPlayer ||
        (ask && !gpGame->IsLocalHuman(city.playerOwner)))
        return false;
    armyGroup& group=city.get_army();
    long* resources=gpGame->player[city.playerOwner].resources;
    int slot[7];
    BulkOrder e = {{0}};
    int i;
    for (i=0; i<7; ++i) {
        e.funds[i]=resources[i];
        e.troops[i].unit=group.armies[i];
        e.troops[i].count=group.armies[i]>=0 ? group.numTroops[i] : 0;
        slot[i]=city.population[7+i]>0 ? 7+i : i;
        RecruitmentLine& line=e.lines[i];
        line.unit=gDwellingType[city.townType][slot[i]];
        if (unitAvailable(line.unit) && city.population[slot[i]]>0) {
            line.stock=city.population[slot[i]];
            for (int j=0; j<NUM_RESOURCES; ++j)
                line.cost[j]=akCreatureTypeTraits[line.unit].cost[j];
        }
    }
    e.funds[7]=read(Mithril,city.playerOwner);
    BulkOrderResult r = {{0}};
    if (!emit(e,r))
        return false;

    int target[7], kind[7], total[7]={0}, price[7]={0}, buy[7];
    for (i=0; i<7; ++i) {
        kind[i]=e.troops[i].unit;
        target[i]=i;
        if (kind[i]<0)
            continue;
        for (int j=0; j<i; ++j)
            if (kind[j]==kind[i]) {
                target[i]=j;
                kind[i]=-1;
                break;
            }
        if (e.troops[i].count>INT_MAX-total[target[i]])
            return false;
        total[target[i]]+=e.troops[i].count;
    }
    char text[1024]="{Recruit all troops?}\n";
    bool any=false;
    for (i=6; i>=0; --i) {
        int count=r.purchase[i];
        if (!count)
            continue;
        RecruitmentLine& line=e.lines[i];
        if (count>line.stock)
            return false;
        int dest=-1;
        int j;
        for (j=0; j<7; ++j) {
            if (kind[j]==line.unit) {
                dest=j;
                break;
            }
            if (kind[j]<0 && dest<0)
                dest=j;
        }
        if (dest<0 || total[dest]>INT_MAX-count)
            return false;
        buy[i]=dest;
        kind[dest]=line.unit;
        total[dest]+=count;
        for (j=0; j<NUM_RESOURCES; ++j) {
            __int64 cost=__int64(count)*line.cost[j]+price[j];
            if (cost>0 && cost>resources[j])
                return false;
            price[j]=int(cost);
        }
        any=true;
        if (ask)
            sprintf(text+strlen(text),"\n%d %.60s",count,GetArmyName(TCreatureType(line.unit),count));
    }
    if (!any) {
        if (ask && *r.notice)
            inform(r.notice);
        return true;
    }
    if (ask) {
        strcat(text,"\n");
        for (i=0; i<NUM_RESOURCES; ++i)
            if (price[i])
                sprintf(text+strlen(text),"\n%d %.40s",price[i],gResourceNames[i]);
        if (!confirm(text))
            return true;
    }
    for (i=0; i<7; ++i) {
        if (target[i]!=i) {
            int n=group.numTroops[target[i]]+group.numTroops[i];
            splitRanks(group,i,group,target[i],n);
            group.numTroops[target[i]]=n;
            group.armies[i]=eCreatureNone;
            group.numTroops[i]=0;
        }
        resources[i]-=price[i];
    }
    for (i=6; i>=0; --i)
        if (r.purchase[i]) {
            int dest=buy[i];
            group.armies[dest]=TCreatureType(e.lines[i].unit);
            group.numTroops[dest]=total[dest];
            city.population[slot[i]]-=short(r.purchase[i]);
        }
    syncRanks(group);
    return true;
}

bool heroBar(hero* who,bool movement)
{
    if (!who || (movement ? !s_options.movement : !s_options.mana))
        return false;
    int flag=movement ? hero::HERO_FLAG_VISITED_STABLES : hero::HERO_FLAG_VISITED_MAGIC_WELL;
    char text[200];
    sprintf(text,"{%.32s}\n\n%s: %d / %d\n%s %s",who->name,
            movement ? "Movement" : "Spell points",movement ? who->currMobility : who->mana,
            movement ? who->maxMobility : who->GetMaxMana(),movement ? "Stables" : "Magic Well",
            (who->flags & flag) ? "visited" : "not visited");
    inform(text,true);
    return true;
}

bool skillOrder(hero* who,bool shift,bool ctrl,bool ask)
{
    if (!handles(onSkillOrder) || !who || who->playerOwner!=giCurPlayer ||
        unsigned(who->numSSs)>kNumSecSkills)
        return false;
    SkillOrder e = {shift,ctrl,who->numSSs};
    SkillOrderResult r = {{0}};
    int used=0;
    int i;
    for (i=0; i<kNumSecSkills; ++i) {
        int skill=i<e.count ? who->GetNthSS(i) : -1;
        if (i<e.count && (skill<0 || !who->SSLevel[skill]))
            return false;
        e.sequence[i]=r.sequence[i]=skill;
        if (skill>=0)
            used|=1<<skill;
    }
    if (!emit(e,r))
        return false;
    if (r.display) {
        if (!ask)
            return true;
        if (!e.count)
            inform("This hero has no secondary skills.");
        for (i=0; i<e.count; i+=8) {
            char page[700];
            sprintf(page,"{%.32s - Skills %d to %d}\n",who->name,i+1,i+8<e.count ? i+8 : e.count);
            for (int j=i; j<i+8 && j<e.count; ++j) {
                int skill=e.sequence[j];
                sprintf(page+strlen(page),"\n%.56s (%d)",akSSkillTraits[skill].m_name,
                        int(who->SSLevel[skill]));
            }
            inform(page);
        }
        return true;
    }
    for (i=0; i<e.count; ++i) {
        int skill=r.sequence[i];
        if (skill<0 || !(used & (1<<skill)))
            return false;
        used&=~(1<<skill);
    }
    for (i=0; i<e.count; ++i)
        who->SSOrder[r.sequence[i]]=static_cast<unsigned char>(i+1);
    return true;
}

void editSign(NewmapCell* cell,const type_point& p,int owner,bool ask)
{
    if (!s_options.signs || unsigned(owner)>=kNumPlayers || cell->extraInfo>=gpGame->signPool.size())
        return;
    store(ReadSign,tile(p),read(ReadSign,tile(p))|(1<<owner));
    if (ask && confirm("Replace the message on this sign?")) {
        char line[240];
        Sign& sign=gpGame->signPool[cell->extraInfo];
        if (textInput("Sign","Write a message for visitors.",line,sizeof(line)) && *line) {
            sign.signText=line;
            sign.hasText=1;
        }
    }
}

bool readSign(NewmapCell* cell,const type_point& p,int owner)
{
    if (!s_options.signs || unsigned(owner)>=kNumPlayers || cell->extraInfo>=gpGame->signPool.size() ||
        !(read(ReadSign,tile(p))&(1<<owner)))
        return false;
    const Sign& sign=gpGame->signPool[cell->extraInfo];
    if (!sign.hasText)
        return false;
    inform(sign.signText.c_str(),true);
    return true;
}

static int messageMask(int owner)
{
    int saved=read(MessageMask,owner);
    return saved ? saved-1 : s_options.muted;
}

bool showMessage(int owner,Notice topic)
{
    return !s_options.messages || unsigned(owner)>=kNumPlayers || !(messageMask(owner)&(1<<topic));
}

bool messageSettings(int owner)
{
    if (!s_options.messages || unsigned(owner)>=kNumPlayers || !gpGame->IsLocalHuman(owner))
        return false;
    const char* names[]={"Sorcery","Cards of Prophecy","Quick Combat","Loan Bank"};
    int mask=messageMask(owner);
    for (;;) {
        char items[4][64];
        const char* menu[5];
        for (int i=0; i<4; ++i) {
            sprintf(items[i],"%s: %s",names[i],(mask&(1<<i)) ? "Off" : "On");
            menu[i]=items[i];
        }
        menu[4]="Done";
        int choice=choose("Show messages",menu,5);
        if (choice<0 || choice==4)
            return true;
        mask^=1<<choice;
        store(MessageMask,owner,mask+1);
    }
}

QuickChoice::QuickChoice(bool human) : m_mode(gConfig.QuickCombat)
{
    if (human && s_options.quickChoice && showMessage(giCurPlayer,CombatNotice))
        gConfig.QuickCombat=confirm("Resolve this battle with Quick Combat?") ? 1 : 0;
}

QuickChoice::~QuickChoice()
{
    gConfig.QuickCombat=m_mode;
}

} // namespace Era
