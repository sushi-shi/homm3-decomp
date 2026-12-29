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
#include "era_actor.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "era_options.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_factions.h"
#include "era_profile.h"
#include "era_trainer.h"
#include "era_balance.h"
#include "era_ranks.h"
#include "era_changes.h"
#include "era_gear.h"
#include "era_bank.h"
#include "era_party.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "prefs.h"
#include "bridge.h"
#include "state.h"
#include "era_cells.h"
#include "era_dialog.h"
#include "era_window.h"

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <algorithm>
#include <string>

namespace Era {

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];

static MapOptionsResult s_options;
static EngineOptionsResult s_engine;

const EngineOptionsResult& engine() { return s_engine; }
bool cheatsDisabled() { return s_engine.noCheats!=0; }

// An empty profile leaves the normal dwelling rules in force.
void resetOptions()
{
    memset(&s_options,0,sizeof(s_options));
    memset(&s_engine,0,sizeof(s_engine));
    s_engine.normalDwellings=true;
}

static void configureEngine()
{
    if (!handles(onEngineOptions))
        return;
    EngineOptions e = {commandersEnabled()};
    emit(e,s_engine);
    if (!unitAvailable(eCreatureSylvanCentaur))
        s_engine.centaurs=false;
}

void configureOptions()
{
    configureEngine();
    if (!handles(onMapOptions))
        return;
    MapOptions e = {generatedMap(),handles(onBattleExperience),commandersEnabled() || handles(onGearRoll)};
    int i;
    for (i=0; i<kNumArtifactTypes; ++i)
        s_options.artifacts[i]=-1;
    for (i=0; i<kNumSpells; ++i)
        s_options.substitute[i]=-1;
    emit(e,s_options);
}

void applyArtifactRules()
{
    // Enable installed relics before the map's own restrictions are read.
    if (advancedClasses())
        for (int relic=141; relic<=143; ++relic)
            if (relicAvailable(relic))
                artifactTable[relic].m_disabled=false;
    TArtifactTraits& banner = artifactTable[eArtifactWarlordsBanner];
    if (handles(onBattleExperience) && banner.m_name && *banner.m_name)
        banner.m_disabled = false;
    if (!handles(onMapOptions))
        return;
    for (int i=0; i<kNumArtifactTypes; ++i) {
        if (i>=141 && s_options.artifacts[i]>=0 && (s_options.artifacts[i] ||
                relicAvailable(i) || (i>=146 && unitAvailable(eCreatureBloodDragon))))
            artifactTable[i].m_disabled=s_options.artifacts[i]!=0;
        if (s_options.noAssembly[i])
            artifactTable[i].m_targetCombo=-1;
    }
}

static bool forbidden(int id)
{
    return unsigned(id)<kNumSpells && s_options.spells[id]!=0;
}

// New adventure rewards follow the scroll and treasure policy.
bool optionBan(int spell)
{
    return s_options.scrolls && forbidden(spell);
}

bool guildBan(int spell)
{
    return s_options.guild && forbidden(spell);
}

bool extensionHeroes()
{
    return s_options.extensions;
}

static int drawSpell(int level);

// Run after faction and class presets. Leave campaign transfers and
// the spellbooks supplied by the scenario author intact.
static void banStartingSpells()
{
    bool any=false;
    int spell;
    for (spell=0; spell<kNumSpells; ++spell)
        any=any || forbidden(spell);
    if (!any)
        return;
    for (int h=0; h<kNumHeroes; ++h) {
        hero* who=gpGame->GetHero(THeroID(h));
        if (who->id!=h || gpGame->heroExtraPool[h].m_customSpells)
            continue;
        for (spell=0; spell<kNumSpells; ++spell) {
            if (!forbidden(spell) || !who->is_in_spellbook(SpellID(spell)))
                continue;
            who->SetSpellAccess(SpellID(spell),false,false);
            int next=s_options.substitute[spell];
            if (unsigned(next)>=kNumSpells || forbidden(next) || gpGame->m_spellDisabledInfo[next])
                next=drawSpell(akSpellTraits[spell].m_level);
            if (next>=0)
                who->AddSpell(next);
        }
    }
}

// Runs right after the map is read. The random artifacts of the map are drawn later. The spells
// of random shrines come from a list of their own, which this ban does not reach.
void applyRestrictions(bool loading)
{
    int i;
    if (s_options.guild && s_options.shrines && s_options.scholars && s_options.scrolls && s_options.starting)
        for (i=0; i<kNumSpells; ++i)
            if (forbidden(i))
                gpGame->spellAllocInfo[i]=gpGame->m_spellDisabledInfo[i]=true;
    if (!loading && handles(onMapOptions)) {
        for (i=0; i<kNumArtifacts; ++i)
            if (s_options.artifacts[i]>0)
                gpGame->reservedArtifactInfo[i]=true;
        // UN:A in scripts 53 and 78 sets these bans before any player visits a place.
        // Keep them out of the players' knowledge flags.
        unsigned bans = 0;
        for (i = 0; i < ExtraBanCount && FirstExtraBan+i < kNumArtifactTypes; ++i)
            if (s_options.artifacts[FirstExtraBan+i] > 0)
                bans |= 1u << i;
        store(ArtifactBans, 0, bans);
    }
    // 1000 es, lines 65-70. The Tyrant gets the first chance to take
    // these heroes before option 100 releases them to all taverns.
    if (!loading && !handles(onTyrant))
        offerExtensionHeroes(-1);
}

// Prefer the same level. On a restricted map take the nearest available
// level, or leave the authored site alone if there is no legal spell.
static int drawSpell(int level)
{
    int deck[kNumSpells], count=0, distance=INT_MAX;
    for (int i=0; i<kNumSpells; ++i) {
        if (i==eSpellTitansLightningBolt || forbidden(i) || gpGame->m_spellDisabledInfo[i] ||
                akSpellTraits[i].m_school==const_invalid_school)
            continue;
        const int difference=abs(akSpellTraits[i].m_level-level);
        if (difference<distance) {
            distance=difference;
            count=0;
        }
        if (difference==distance)
            deck[count++]=i;
    }
    return count ? deck[Random(0,count-1)] : eSpellNone;
}

static void keepSetup(const NewmapCell& c)
{
    if (unsigned(c.object_type_index)<gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[c.object_type_index].extraInfo=c.extraInfo;
}

// Gives the objects of the finished map other spells for the banned ones.
void restrictSources()
{
    if (s_options.starting && !gbInCampaign)
        banStartingSpells();
    NewmapCell* c;
    if (s_options.shrines)
        for (int kind=SHRINE1; kind<=SHRINE3; ++kind) {
            type_point at(-1,0,0);
            while ((c=nextObject(kind,-1,at))!=NULL) {
                if (unsigned(c->GetShrineSpell())<kNumSpells && !forbidden(c->GetShrineSpell()))
                    continue;
                int spell=drawSpell(kind-SHRINE1+1);
                if (spell<0)
                    continue;
                c->shrine_info.spell=SpellID(spell);
                keepSetup(*c);
            }
        }
    if (s_options.scholars) {
        type_point at(-1,0,0);
        while ((c=nextObject(SCHOLAR,-1,at))!=NULL) {
            if (c->GetScholarAward()!=const_scholar_spell)
                continue;
            // The typed ten-bit field already holds the spell ID.
            const int spell=c->GetScholarSpell();
            if (unsigned(spell)<kNumSpells && !forbidden(spell))
                continue;
            int next=unsigned(spell)<kNumSpells ? drawSpell(akSpellTraits[spell].m_level) : eSpellNone;
            if (next>=0)
                c->scholar_info.spell=SpellID(next);
            else
                c->SetScholar(const_scholar_primary_skill,TPrimarySkill(Random(0,3)),
                              TSecondarySkill(0),SpellID(0));
            keepSetup(*c);
        }
    }
    if (!s_options.scrolls)
        return;
    type_point scroll(-1,0,0);
    while ((c=nextObject(SPELL_SCROLL,-1,scroll))!=NULL) {
        int old=c->IsCustomized() ? c->custom_spell_scroll_info.spell : c->extraInfo;
        if (unsigned(old)<kNumSpells && !optionBan(old))
            continue;
        const int replacement=drawSpell(unsigned(old)<kNumSpells ? akSpellTraits[old].m_level : 1);
        if (replacement<0)
            continue;
        if (c->IsCustomized())
            c->custom_spell_scroll_info.spell=replacement;
        else
            c->extraInfo=replacement;
        keepSetup(*c);
    }
    // Keep the order of the surviving rewards, including duplicates.
    type_point box(-1,0,0);
    while ((c=nextObject(BLACK_BOX,-1,box))!=NULL) {
        if (unsigned(c->black_box_info.get_index())>=gpGame->worldMap.BlackBoxList.size())
            continue;
        BlackBoxData::TSpellList& contents=gpGame->worldMap.BlackBoxList[c->black_box_info.get_index()].Spells;
        contents.erase(std::remove_if(contents.begin(),contents.end(),forbidden),contents.end());
    }
}

// The last selection is a local setup preference. The map stores the
// resulting towns themselves, so a save never runs the lottery again.
static int chooseTownTypes()
{
    static const char section[] = "Neutral towns", key[] = "Allowed";
    const char* dir=profileDirectory();
    const std::string path=std::string(dir ? dir : ".")+"\\rules.ini";
    TownTypes e = {GetPrivateProfileIntA(section,key,-1,path.c_str())};
    int i;
    for (i=0; i<kNumTownTypes; ++i)
        strncpy(e.names[i],gTownTypeNames[i+1],sizeof(e.names[i])-1);
    int mask=0;
    while (!mask) {
        TownTypesResult r;
        BoxResult answer;
        memset(&r,0,sizeof(r));
        if (e.last<-1 || e.last>511)
            e.last=-1;
        if (!emit(e,r))
            return 0;
        showBox(r.box,answer);
        for (i=0; i<kNumTownTypes; ++i)
            if (answer.marks[i])
                mask|=1<<i;
        e.last=mask;
        if (!mask)
            NormalDialog(r.deny,NORMAL_DIALOG_DEFAULT);
    }
    char bits[8];
    sprintf(bits,"%d",mask);
    if (!WritePrivateProfileStringA(section,key,bits,path.c_str()))
        report("The types of the neutral towns cannot be saved.");
    return mask;
}

// Keep the troop count, tier and upgrade state. The original Conflux
// elemental upgrades can have a different trait level from their dwelling.
bool changeNeutralTown(town& city,int allowed)
{
    if (city.playerOwner >= 0 || unsigned(city.townType) >= kNumTownTypes ||
        !(allowed & 511) || (allowed & (1 << city.townType)))
        return false;
    armyGroup& troops = city.ownTroops();
    TownSelection e = {city.townType,allowed};
    bool upgraded[7] = {false};
    int i;
    for (i = 0; i < 7; ++i) {
        const int unit = troops.armies[i];
        e.tiers[i] = -1;
        if (!troops.numTroops[i] || !unitAvailable(unit))
            continue;
        e.tiers[i] = akCreatureTypeTraits[unit].level;
        for (int slot = 0; slot < TOWN_DWELLING_SLOTS; ++slot)
            if (unit == gDwellingType[city.townType][slot]) {
                e.tiers[i] = slot % kNumCreatureTypesPerTown;
                upgraded[i] = slot >= kNumCreatureTypesPerTown;
                break;
            }
    }
    TownSelectionResult r = {-1};
    for (i = 0; i < 7; ++i)
        r.line[i] = -1;
    if (!emit(e,r) || unsigned(r.faction) >= kNumTownTypes || !(allowed & (1 << r.faction)) ||
        r.level < 1 || r.level > MAGE_GUILD_LEVELS)
        return false;
    for (i = 0; i < 7; ++i)
        if (r.line[i] >= 0) {
            if (upgraded[i])
                r.line[i] += kNumCreatureTypesPerTown;
            if (unsigned(r.line[i]) >= TOWN_DWELLING_SLOTS ||
                !unitAvailable(gDwellingType[r.faction][r.line[i]]))
                return false;
        }

    // Retain map restrictions, including a disabled shipyard or Grail
    // objective. New faction buildings use that faction's legal mask.
    __int64 disabled = 0;
    for (i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (city.is_disabled(type_building_id(i)))
            disabled |= bitNumber[i];
    if (city.boatX == town::TOWN_DOCK_SITE_NONE)
        disabled |= bitNumber[DOCK_ID];
    TownExtra setup;
    if (unsigned(city.id) < gpGame->townExtraPool.size()) {
        const TownExtra& original = gpGame->townExtraPool[city.id];
        setup.m_fixedSpells = original.m_fixedSpells;
        if (original.bCustomBuildings)
            for (i = 0; i < TOWN_EVENT_BUILDING_SLOTS; ++i) {
                const int building = g_eventBuildingIds[r.faction][i];
                if (building < MAX_BUILDING_TYPE && (original.BuildingDisabledMask & bitNumber[i]))
                    disabled |= bitNumber[building];
            }
    }
    const int built = min(int(city.mageLevel),r.level);
    city.townType = static_cast<signed char>(r.faction);
    city.set_legal_buildings(disabled);
    for (i = 0; i < 7; ++i)
        if (r.line[i] >= 0)
            troops.armies[i] = gDwellingType[r.faction][r.line[i]];
    for (i = 0; i < MAX_BUILDING_TYPE; ++i)
        if (!(gTownEligibleBuildMask[r.faction] & bitNumber[i]))
            city.demolish(type_building_id(i));
    for (i = r.level; i < MAGE_GUILD_LEVELS; ++i) {
        const int floor = MAGE_GUILD_ID + i;
        city.demolish(type_building_id(floor));
        city.permit(~bitNumber[floor],0);
    }
    if (built > 0)
        city.mark(type_building_id(MAGE_GUILD_ID + built - 1));
    city.update_full_building_mask();
    // The normal guild draw respects both spell ban masks, fixed map
    // spells, town weights and the Tower's extra slot. Empty pools end
    // in empty slots without drawing or retrying.
    city.initialize_spells(&setup);
    return true;
}

void changeNeutralTowns()
{
    if (!handles(onTownSelection))
        return;
    const int allowed=chooseTownTypes();
    type_point at(-1,0,0);
    NewmapCell* c;
    while ((c=nextObject(TOWN,-1,at))!=NULL) {
        // ConvertObject needs the actual town trigger, even under a hero.
        Uncovered bare(c);
        if (!c->is_trigger || c->type != TOWN ||
            gpGame->worldMap.ObjectTypes.size() >= TMapObjectIndex::absent)
            continue;
        unsigned id=c->get_map_extraInfo();
        if (id<gpGame->townPool.size() && changeNeutralTown(gpGame->townPool[id],allowed)) {
            c->objectIndex=gpGame->townPool[id].townType;
            gpGame->ConvertObject(c);
        }
    }
}

void trainerBuilding(town& city)
{
    // TrainerX checks flag 1000 (trainer.erm 4585) on the current turn.
    if (trainingOption(Builder) && city.playerOwner==giCurPlayer && gpGame->IsLocalHuman(giCurPlayer))
        city.builtThisTurn=0;
}

// Called only after a successful purchase. Town events and grants
// neither spend an order nor refund the value of a free structure.
void construction(town& city,int building)
{
    if (!handles(onConstruction) || building==DOCK_WITH_BOAT_ID ||
        city.id<0 || unsigned(city.playerOwner)>=kNumPlayers)
        return;
    int day=gpGame->get_current_turn();
    int count=read(ConstructionDay,city.id)==day ? read(ConstructionCount,city.id) : 0;
    if (count>=2)
        return;
    Construction e = {count,gpGame->sSetup.difficulty,!gpGame->IsHuman(city.playerOwner)};
    if (e.ai && count)
        city.get_build_cost(type_building_id(building),e.prices);
    ConstructionResult r = {0};
    if (!emit(e,r))
        return;
    store(ConstructionDay,city.id,day);
    store(ConstructionCount,city.id,count+1);
    if (r.allowSecond && !count)
        city.builtThisTurn=0;
    i32* funds=gpGame->player[city.playerOwner].resources;
    if (e.ai && count)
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
    armyGroup& group=city.defenders();
    i32* resources=gpGame->player[city.playerOwner].resources;
    TroopSlot before[7];
    if (!snapshotArmy(before, group))
        return false;
    const int player=city.playerOwner, faction=city.townType;
    short stock[14];
    for (int k=0; k<14; ++k)
        stock[k]=city.population[k];
    int slot[7], target[7];
    BulkOrder e;
    memset(&e,0,sizeof(e));
    strncpy(e.town,city.cName.c_str(),sizeof(e.town)-1);
    int i;
    for (i=0; i<7; ++i) {
        e.funds[i]=resources[i];
        const TroopSlot& resident=before[i];
        target[i]=i;
        e.troops[i].unit=resident.unit;
        e.troops[i].count=resident.count;
        // The basket may use a slot freed by merging ordinary residents.
        // Keep separate standards and trained groups intact.
        if (resident.count && !resident.experience && !resident.banners)
            for (int prior=0; prior<i; ++prior) {
                if (e.troops[prior].unit!=resident.unit || before[prior].experience || before[prior].banners ||
                    e.troops[prior].count>INT_MAX-resident.count)
                    continue;
                target[i]=prior;
                e.troops[prior].count+=resident.count;
                e.troops[i].unit=eCreatureNone;
                e.troops[i].count=0;
                break;
            }
        slot[i]=city.population[7+i]>0 ? 7+i : i;
        RecruitmentLine& line=e.lines[i];
        line.unit=gDwellingType[city.townType][slot[i]];
        if (unitAvailable(line.unit) && city.population[slot[i]]>0) {
            line.stock=city.population[slot[i]];
            strncpy(line.one,GetArmyName(TCreatureType(line.unit),1),sizeof(line.one)-1);
            strncpy(line.many,GetArmyName(TCreatureType(line.unit),2),sizeof(line.many)-1);
            for (int j=0; j<NUM_RESOURCES; ++j) {
                line.cost[j]=akCreatureTypeTraits[line.unit].cost[j];
                if (line.cost[j]<0)
                    return false;
            }
        }
    }
    e.funds[7]=read(Mithril,city.playerOwner);
    BulkOrderResult r;
    memset(&r,0,sizeof(r));
    r.picture=-1;
    if (!emit(e,r))
        return false;

    int kind[7], total[7], price[7]={0};
    for (i=0; i<7; ++i) {
        kind[i]=e.troops[i].unit;
        total[i]=e.troops[i].count;
    }
    bool any=false;
    for (i=6; i>=0; --i) {
        int count=r.purchase[i];
        if (!count)
            continue;
        RecruitmentLine& line=e.lines[i];
        if (count<0 || count>line.stock)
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
        kind[dest]=line.unit;
        total[dest]+=count;
        for (j=0; j<NUM_RESOURCES; ++j) {
            __int64 cost=__int64(count)*line.cost[j]+price[j];
            if (cost>0 && cost>resources[j])
                return false;
            price[j]=int(cost);
        }
        any=true;
    }
    if (!any) {
        if (ask && *r.notice)
            inform(r.notice);
        return true;
    }
    if (ask) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,GOLD,price[GOLD]);
        if (r.picture>=0)
            addPicture(pictures,r.picture,price[r.picture]);
        if (!showPictures(r.ask,pictures,true))
            return true;
    }
    // A modal confirmation can outlive the offer. Recheck the garrison,
    // funds, prices and both dwelling stocks before writing any orders.
    if (city.playerOwner!=player || city.townType!=faction || player!=giCurPlayer ||
        &city.defenders()!=&group || !matchesArmy(before,group))
        return true;
    RankMerge ranks;
    armyGroup after=group;
    for (i=0; i<7; ++i) {
        if (e.funds[i]!=resources[i] || stock[i]!=city.population[i] || stock[i+7]!=city.population[i+7])
            return true;
        if (r.purchase[i]) {
            if (e.lines[i].unit!=gDwellingType[faction][slot[i]])
                return true;
            for (int j=0; j<NUM_RESOURCES; ++j)
                if (e.lines[i].cost[j]!=akCreatureTypeTraits[e.lines[i].unit].cost[j])
                    return true;
        }
        if (target[i]!=i)
            ranks.combine(target[i], i);
        after.armies[i]=TCreatureType(kind[i]);
        after.numTroops[i]=total[i];
    }
    if (!ranks.commit(group,after))
        return true;
    group=after;
    for (i=0; i<NUM_RESOURCES; ++i)
        resources[i]-=price[i];
    for (i=6; i>=0; --i)
        if (r.purchase[i]) {
            // The order comes off the basic and the upgraded kind of the level.
            for (int kindOf=i; kindOf<14; kindOf+=7)
                city.population[kindOf]=city.population[kindOf]>r.purchase[i] ?
                    short(city.population[kindOf]-r.purchase[i]) : 0;
        }
    return true;
}

bool heroBar(hero* who,bool movement)
{
    if (!who || !handles(onHeroBar))
        return false;
    HeroBar e = {!movement,movement ? who->currMobility : who->mana,
                 (who->flags & (movement ? hero::HERO_FLAG_VISITED_STABLES : hero::HERO_FLAG_VISITED_MAGIC_WELL))!=0};
    strncpy(e.name,who->name,sizeof(e.name)-1);
    HeroBarResult r = {{0}};
    if (!emit(e,r) || !*r.text)
        return false;
    NormalDialog(r.text,NORMAL_DIALOG_POPUP);
    return true;
}

enum { ListSkills, RotateSkills, SwapSkills };

static bool hiddenSkill(const hero* who,int click,int step,int slot,HiddenSkillResult& r)
{
    HiddenSkill e;
    memset(&e,0,sizeof(e));
    e.click=click;
    e.step=step;
    e.slot=slot;
    strncpy(e.hero,who->name,sizeof(e.hero)-1);
    memset(&r,0,sizeof(r));
    r.other=-1;
    int i;
    for (i=0; i<8; ++i)
        r.pictures[i]=-1;
    const int representative=warfareIcon(who);
    e.count=shownSkills();
    for (i=0; i<kNumSecSkills; ++i) {
        if (representative && warfareMember(i) && i!=representative)
            continue;
        e.level[i]=who->SSLevel[i];
        e.order[i]=who->SSLevel[i] && who->SSOrder[i]<=kNumSecSkills ? who->SSOrder[i] : 0;
        r.order[i]=e.order[i];
        strncpy(e.names[i],akSSkillTraits[i].m_name,sizeof(e.names[i])-1);
    }
    return emit(e,r);
}

static bool skillPictures(const HiddenSkillResult& r,bool ask)
{
    std::vector<type_dialog_resource> pictures;
    for (int i=0; i<8; ++i)
        if (r.pictures[i]>=0)
            addPicture(pictures,RES_SECONDARY_SKILL,r.pictures[i]);
    // WoG 53 pages through the pictures with IF:N, but uses IF:M for
    // the empty list and IF:Q for the offers to swap skills.
    return showPictures(r.text,pictures,ask,!ask && !pictures.empty() ? EightPictures : ThreePictures);
}

// Only an explicit reorder writes the hero's display order. Never change
// the learning count, mastery, or which three skills represent Warfare.
bool skillOrder(hero* who,bool shift,bool ctrl,bool ask)
{
    if (!handles(onHiddenSkill) || !who || unsigned(who->id)>=kNumHeroes ||
        who->playerOwner!=giCurPlayer || !gpGame->IsLocalHuman(giCurPlayer) || (shift && ctrl))
        return false;
    const MemoryActor actor=MemoryActor::forHero(who->id,who->playerOwner);
    if (!actor.current())
        return false;
    HiddenSkillResult r;
    int i;
    if (shift) {
        if (!hiddenSkill(who,RotateSkills,0,1,r))
            return false;
        for (i=0; i<kNumSecSkills; ++i)
            who->SSOrder[i]=static_cast<unsigned char>(r.order[i]);
        if (ask && who->numSSs>1)
            refreshHero();
        return true;
    }
    if (!ctrl) {
        for (i=0; i==0 || (r.more && i<4); ++i) {
            if (!hiddenSkill(who,ListSkills,i,1,r))
                return false;
            if (ask)
                skillPictures(r,false);
            if (!actor.current())
                break;
        }
        return true;
    }
    bool found=false;
    int slot=1;
    // Do not immediately offer back a skill displaced by an earlier swap.
    bool displaced[kNumSecSkills]={false};
    for (i=0; i<kNumSecSkills; ++i) {
        if (displaced[i])
            continue;
        if (!hiddenSkill(who,SwapSkills,i,slot,r))
            return false;
        if (!r.found) {
            if (i==kNumSecSkills-1 && !found && ask)
                inform(r.text);
            continue;
        }
        found=true;
        if (unsigned(r.other)>=kNumSecSkills || !who->SSLevel[i] || !who->SSLevel[r.other])
            continue;
        const unsigned char old=who->SSOrder[i], other=who->SSOrder[r.other];
        const bool accepted=!ask || skillPictures(r,true);
        if (!actor.current() || giCurPlayer!=who->playerOwner ||
            who->SSOrder[i]!=old || who->SSOrder[r.other]!=other ||
            !who->SSLevel[i] || !who->SSLevel[r.other])
            return true;
        if (!accepted)
            continue;
        who->SSOrder[i]=other;
        who->SSOrder[r.other]=old;
        displaced[r.other]=true;
        if (ask)
            refreshHero();
        ++slot;
    }
    return true;
}

void editSign(NewmapCell* cell,const type_point& p,int owner,bool ask)
{
    if (!handles(onSignPost) || unsigned(owner)>=kNumPlayers || !cell ||
        owner!=giCurPlayer || !gpGame->IsLocalHuman(owner) || cell->extraInfo>=gpGame->signPool.size())
        return;
    const MemoryActor reader=MemoryActor::forPlayer(owner);
    const type_point place=p;
    const unsigned id=cell->extraInfo;
    SignPost e = {owner};
    SignPostResult r = {{0}};
    if (!reader.current() || !emit(e,r))
        return;
    // The visit has happened even if the player declines to write.
    store(ReadSign,tile(place),read(ReadSign,tile(place))|(1<<owner));
    if (!ask || !confirm(r.ask) || !reader.current() || owner!=giCurPlayer)
        return;
    char line[64];
    if (!askText("",r.title,line,sizeof(line)) || !line[strspn(line," \t\r\n")] ||
        !reader.current() || owner!=giCurPlayer || id>=gpGame->signPool.size())
        return;
    const NewmapCell* current=gpGame->get_cell(place);
    if (current->get_map_object()!=SIGN || current->get_map_extraInfo()!=id)
        return;
    Sign& sign=gpGame->signPool[id];
    sign.signText=line;
    sign.hasText=1;
}

bool readSign(NewmapCell* cell,const type_point& p,int owner)
{
    if (!handles(onSignPost) || unsigned(owner)>=kNumPlayers || !gpGame->IsLocalHuman(owner) ||
        !cell || cell->extraInfo>=gpGame->signPool.size() ||
        !(read(ReadSign,tile(p))&(1<<owner)))
        return false;
    inform(signLine(*cell,p),true);
    return true;
}

// Each save keeps its own choices. New games start from the profile.
// Editing one seat never resets another player's saved preferences.
static bool messageFile(char (&path)[MAX_PATH])
{
    const char* dir=profileDirectory();
    if (dir && strlen(dir)+20>=MAX_PATH)
        return false;
    sprintf(path,"%s\\era-messages.txt",dir ? dir : ".");
    return true;
}

static void loadMessages(int* bits)
{
    char path[MAX_PATH];
    FILE* in=messageFile(path) ? fopen(path,"rt") : NULL;
    int muted;
    const bool current=in && fscanf(in,"%d %d %d %d %d",&muted,&bits[0],&bits[1],&bits[2],&bits[3])==5 &&
                          muted==s_options.muted;
    if (in)
        fclose(in);
    for (int i=0; i<4; ++i)
        bits[i]=current ? (bits[i]&255) : ((s_options.muted&(1<<i)) ? 255 : 0);
}

static void saveMessages(int owner,const MessageMenuResult& menu)
{
    int bits[4];
    loadMessages(bits);
    const int seat=1<<owner;
    for (int i=0; i<4; ++i)
        if (*menu.rows[i])
            bits[i]=(bits[i]&~seat)|(read(MessageMask,i)&seat);
    char path[MAX_PATH];
    FILE* out=messageFile(path) ? fopen(path,"wt") : NULL;
    if (!out) {
        report("The switches of the messages cannot be saved.");
        return;
    }
    fprintf(out,"%d %d %d %d %d\n",int(s_options.muted),bits[0],bits[1],bits[2],bits[3]);
    fclose(out);
}

void startMessages()
{
    if (!s_options.messages)
        return;
    int bits[4];
    loadMessages(bits);
    for (int i=0; i<4; ++i)
        store(MessageMask,i,bits[i]);
}

bool showMessage(int owner,Notice topic)
{
    return !s_options.messages || unsigned(owner)>=kNumPlayers || !(read(MessageMask,topic)&(1<<owner));
}

bool messageSettings(int owner)
{
    if (!handles(onMessageMenu) || unsigned(owner)>=kNumPlayers || owner!=giCurPlayer ||
        !gpGame->IsLocalHuman(owner))
        return false;
    MessageMenu e = {owner};
    MessageMenuResult r = {{0}};
    if (!emit(e,r))
        return false;
    if (*r.none) {
        inform(r.none);
        return true;
    }
    const MemoryActor actor=MemoryActor::forPlayer(owner);
    Box box;
    BoxResult answer;
    beginBox(box,BoxCheck,r.title);
    box.count=4;
    int i;
    for (i=0; i<4; ++i) {
        strncpy(box.rows[i],r.rows[i],sizeof(box.rows[0])-1);
        box.marks[i]=(read(MessageMask,i)&(1<<owner))!=0;
    }
    showBox(box,answer);
    if (!actor.current() || giCurPlayer!=owner)
        return true;
    // Empty rows belong to inactive modules. Their stored preferences
    // are still needed when a different map enables them.
    for (i=0; i<4; ++i)
        if (*r.rows[i])
            store(MessageMask,i,answer.marks[i] ? read(MessageMask,i)|(1<<owner) : read(MessageMask,i)&~(1<<owner));
    saveMessages(owner,r);
    return true;
}

} // namespace Era
