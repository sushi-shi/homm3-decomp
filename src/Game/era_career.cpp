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
#include "remote.h"
#include "levelupwindow.h"
#include "soundmgr.h"
#include "exec.h"
#include "expansion.h"
#include "era.h"
#include "era_arcana.h"
#include "era_rule_events.h"
#include "era_bonus_table.h"
#include "era_engineering.h"
#include "era_officers.h"
#include "era_commanders.h"
#include "era_relics.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_actor.h"
#include "era_hero_view.h"
#include "era_inventory.h"
#include "era_skills.h"
#include "era_levels.h"
#include "era_level_window.h"
#include "era_window.h"
#include "era_dialog.h"
#include "herotraits.h"
#include "sskilltraits.h"
#include "philai.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era_repairs.h"
#include "bridge.h"
#include "era_store.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
namespace Era {
// Cache the distinction between an explicit zero and an unchanged skill.
// Other event snapshots can still use the normalized nonnegative values.
struct SkillRates {
    SkillRulesResult rules;
    unsigned overrides;
};
static SkillRates s_rates[6];
// PI, line 2946: see mapComplete.
static bool s_rated;

const SkillRulesResult& rates(int rank)
{
    return s_rates[unsigned(rank)<6 ? rank : 0].rules;
}

// ProcessOnMapHeroes reveals each hero's initial sight before the
// scripts install their rates. A later visibility pass records only gains.
int skillValue(const hero* who, int skill, int original)
{
    if (!s_rated || !who || unsigned(skill)>=kNumSecSkills)
        return original;
    const int rank=skillRanks() > 3 ? skillRank(who,skill) : who->SSLevel[skill];
    if (unsigned(rank)>=6 || !(s_rates[rank].overrides & (1u<<skill)))
        return original;
    return rates(rank).skill[skill];
}

float skillPercent(const hero* who, int skill, float original)
{
    if (!s_rated || !who || unsigned(skill)>=kNumSecSkills)
        return original;
    // Ordinary percentage tables end at Expert. Asking for an effective
    // career rank here would need a fresh hero snapshot, including max mana
    // and therefore this same Intelligence percentage.
    const int rank = skillRanks() > 3 ? skillRank(who, skill) : who->SSLevel[skill];
    const SkillRulesResult& rules = rates(rank);
    if (rules.rate[skill])
        return rules.rate[skill] / 10000.0f;
    return unsigned(rank)<6 && (s_rates[rank].overrides & (1u<<skill)) ? rules.skill[skill]/100.0f : original;
}

float skillSpecialty()
{
    return s_rated ? rates(0).specialist/100.0f : 0.05f;
}

int volleyRange(const hero* who)
{
    return s_rated && who ? rates(skillRank(who,eSecSkillSiegeBallistics)).aim : 0;
}

// "Combat_LeadershipDecreasesFactionsNum.dll" (0x44AB70, 0x44B852).
// Count the Angelic Alliance towns as one before applying Leadership.
int unite(const hero* who, int alignments)
{
    const int less=s_rated && who ? rates(skillRank(who,eSecSkillLeadership)).unity : 0;
    return alignments && less ? max(1,alignments-less) : alignments;
}

bool deployTactics() { return !s_rated || rates(0).deploy!=0; }

int movementBySpeed(int rank, const type_movement_constants& table, int slowest)
{
    const SkillRulesResult& rules=rates(rank);
    int speed=min(int(type_movement_constants::MAX_LAND_SPEED),max(0,slowest));
    if (rules.speed[speed])
        speed=rules.speed[speed];
    return max(table.m_land[speed],rules.minLand);
}

int teachLevel(const hero* who)
{
    int rank=skillRank(who,eSecSkillMagicScholar);
    return s_rated && rates(rank).teach>=0 ? rates(rank).teach : (rank ? rank+1 : 0);
}

int learnLevel(const hero* who)
{
    int rank=skillRank(who,eSecSkillEagleEye);
    return s_rated && rates(rank).learn>=0 ? rates(rank).learn : (rank ? rank+1 : 0);
}

static bool specializes(const hero* who, int skill)
{
    const THeroSpecificAbility& a=akHeroSpecificAbilities[who->id];
    return a.m_type==eHeroAbilitySecondarySkill && a.m_subject==skill;
}

// Each equipped kind grants its effect once, even with two equal rings.
bool wornOnce(const hero* who, int artifact)
{
    for (int i=0; i<kNumArtifactSlots; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type==artifact)
            return true;
    return false;
}

// The ordinary mana limit remains available to a rule that only changes
// regeneration. Computing the capacity never calls a refill or a meeting.
int spellLimit(const hero* who)
{
    if (!who)
        return 0;
    const int ordinary=who->GetMaxMana();
    if (!handles(onManaRecovery) || unsigned(who->id)>=kNumHeroes)
        return ordinary;
    ManaRecovery e={0};
    ManaRecoveryResult r={0};
    e.phase=ManaStageLimit;
    e.maximum=ordinary;
    e.mana=who->mana;
    e.level=who->Level;
    e.knowledge=who->GetPrimarySkill(ePriSkillKnowledge);
    e.intelligence=rates(skillRank(who,eSecSkillIntelligence)).skill[eSecSkillIntelligence];
    e.specialist=specializes(who,eSecSkillIntelligence);
    e.specialtyRate=rates(0).specialist;
    r.capacity=max(0,ordinary);
    return emit(e,r) ? r.capacity : ordinary;
}

// Hero and meeting screens inspect the same current stats and equipment.
bool showHeroNote(const hero* who, int topic, bool popup)
{
    if (!handles(onHeroSheet) || !who || unsigned(who->id)>=kNumHeroes)
        return false;
    HeroDetail e={topic};
    DetailNote r;
    adventurer(who,e.leader);
    strncpy(e.name,who->name,sizeof(e.name)-1);
    if (topic==TopicSpecialty) {
        const THeroSpecificAbility& a=akHeroSpecificAbilities[who->id];
        e.female=who->get_sex()==eSexFemale;
        e.ability=a.m_type;
        e.subject=a.m_subject;
        if (a.m_type==eHeroAbilityCreature && unsigned(e.subject)<kNumCreatureAndSiegeWeaponTypes) {
            const TCreatureTypeTraits& t=akCreatureTypeTraits[e.subject];
            e.attack=t.attackSkill;
            e.defense=t.defenseSkill;
            e.tier=t.level;
        }
    } else if (topic==TopicLuck) {
        e.amount=who->luckBonus;
        for (unsigned int t=0; t<gpGame->townPool.size(); ++t) {
            const town& city=gpGame->townPool[t];
            if (city.townType==eTownRampart && city.playerOwner==who->playerOwner &&
                city.HasBuilding(HOLY_GRAIL_ID,true)) {
                e.grail=true;
                break;
            }
        }
    } else if (topic==TopicMana)
        e.amount=recoveryBonus(who,true);
    else if (topic==TopicGathered)
        for (int i=0; i<7; ++i)
            e.counts[i]=read(GatheredTroops,who->id*7+i);
    if (!heroDetail(*who,e,r))
        return false;
    NormalDialog(r.text,popup ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,-1,-1,r.picture,r.item,-1,0,-1,0,-1,0);
    return true;
}

// Both heroes see the same encounter. Check the two grants against the
// original mana limits before changing either hero or the pair's date.
void meetScholar(hero* h, hero* other)
{
    if (!handles(onManaRecovery) || !h || !other || h->id==other->id ||
        unsigned(h->id)>=kNumHeroes || unsigned(other->id)>=kNumHeroes ||
        unsigned(h->playerOwner)>=kNumPlayers || h->playerOwner!=other->playerOwner ||
        gpGame->GetHero(THeroID(h->id))!=h || gpGame->GetHero(THeroID(other->id))!=other)
        return;
    const int key=min(h->id,other->id)*kNumHeroes+max(h->id,other->id);
    ManaRecovery e={0};
    ManaRecoveryResult r={0};
    e.phase=ManaStageMeeting;
    e.human=unsigned(giCurPlayer)<kNumPlayers && gpGame->IsHuman(giCurPlayer);
    e.day=gpGame->get_current_turn()+1;
    e.last=max(0,read(ScholarDate,key));
    hero* heroes[2]={h,other};
    int i;
    for (i=0; i<2; ++i) {
        const hero* who=heroes[i];
        ManaPartner& p=e.pair[i];
        p.hero=who->id;
        p.level=who->Level;
        p.mana=who->mana;
        p.maximum=min(int(SHRT_MAX),spellLimit(who));
        p.scholar=skillValue(who,eSecSkillMagicScholar,0);
        p.specialist=specializes(who,eSecSkillMagicScholar);
    }
    if (!emit(e,r))
        return;
    for (i=0; i<2; ++i)
        if (r.shared[i]>max(0,e.pair[i].maximum-e.pair[i].mana))
            return;
    if (r.mark)
        store(ScholarDate,key,e.day);
    for (i=0; i<2; ++i)
        heroes[i]->mana=short(e.pair[i].mana+r.shared[i]);
}

// 5225 and 5311 recheck the choice on opening the list and before raising
// troops. A choice lost with the rank stays lost when the rank returns.
static int selectedUndead(const hero* who, bool clearInvalid)
{
    if (!s_rated || !rates(0).raiseOther || !who)
        return 0;
    int index=careerValue(who->id,NecroTarget);
    if (unsigned(index)<6 && rates(skillRank(who,eSecSkillNecromancy)).undead[index])
        return index;
    if (index && clearInvalid)
        setCareerValue(who->id,NecroTarget,0);
    return 0;
}

int raisedCreature(const hero* h, int original)
{
    int index=selectedUndead(h,true);
    return index ? rates(skillRank(h,eSecSkillNecromancy)).undead[index] : original;
}

// The creature the skill raises without a choice.
static int usualUndead(const hero* h, int rank)
{
    const SkillRulesResult& rule=rates(rank);
    return rule.raiseItem>=0 && rule.alternate>=0 && h->IsWieldingArtifact(TArtifact(rule.raiseItem)) ?
        rule.alternate : rule.usual;
}

float raisingFactor(const hero* h, float power)
{
    if (!s_rated || !h)
        return power;
    int index=selectedUndead(h,false);
    int rank=skillRank(h,eSecSkillNecromancy);
    if (index && rates(rank).undead[index]!=usualUndead(h,rank))
        power*=rates(rank).raiseRate[index]/100.0f;
    return power*(rates(rank).raisePercent/100.0f);
}

// Expert remains the highest rank in the original tables, icon sheets,
// campaign records and save format. Save the two higher ranks separately.
// They go on to the next map of a campaign (38880 to 38938). Class, lessons,
// upgrades of the machines and all counters begin anew. A rule opens a
// number by name, such as State.hero("careers.path").
static const Store::Run s_runs[] = {
    {0, kNumSecSkills, "careers.rank"}, {ChosenPath, 1, "careers.path"}, {DelayedChoice, 1, "careers.delay"},
    {ActivePath, 1, "careers.shownPath"}, {ActiveLevel, 1, "careers.shownLevel"},
    {CommanderPath, 1, "careers.officer"}, {CommanderKills, 1, "careers.credits"},
    {NecroTarget, 1, "careers.undead"}, {AncientTraining, 8, "careers.ancient"},
    {InheritedPath, 1, "careers.formerOfficer"}, {OfficerSpellId, 1, "careers.officerSpell"},
    {SecondPassive, 1, "careers.secondPassive"}, {SpellPurchase, kNumSpells, "careers.officerBook"},
    {MachineUpgrades, 24, "careers.machine"}, {ServiceBonus, 1, "careers.service"},
    {ResistanceBonus, 1, "careers.resistance"}, {RelicClaims, 1, "careers.relics"},
    {SetVictories, 3, "careers.setVictories"}, {Discoveries, 6, "careers.discoveries"},
    {SpellProgress, kNumSpells, "careers.practice"}, {SpellUpgrade, kNumSpells, "careers.mastery"},
    {ArrowWins, 1, "careers.arrowWins"}, {BattlesWon, 1, "careers.battlesWon"},
    {HeroesDefeated, 1, "careers.heroesDefeated"}, {RingWins, 1, "careers.ringWins"},
    {AncientTotal, 1, "careers.ancientTotal"}, {GearWins, 10, "careers.gearWins"},
    {DruidRecord, 49, "careers.druid"}, {GoblinGold, 1, "careers.goblinGold"},
    {TreatmentGold, 1, "careers.treatmentGold"}, {ChambersTaken, 1, "careers.chambersTaken"},
    {ScoutingGold, 1, "careers.scoutingGold"}, {BruteGold, 1, "careers.bruteGold"},
    {EstateGold, 1, "careers.estateGold"}, {WeaponDamage, 1, "careers.weaponDamage"},
    {SpellDamage, 1, "careers.spellDamage"}, {ScoutLimit, 1, "careers.scoutLimit"},
    {TentCapacity, 1, "careers.tentCapacity"}, {CharmLimit, 1, "careers.charmLimit"},
};
static const Store::Record s_record(s_runs, sizeof(s_runs) / sizeof(s_runs[0]));

static int careerScope(int field)
{
    return field < kNumSecSkills ? Store::ScopeCareer : Store::ScopeHero;
}

int careerValue(int id, int field)
{
    return unsigned(id)<kNumHeroes ? s_record.get(careerScope(field),id,field) : 0;
}

void setCareerValue(int id, int field, int n)
{
    if (unsigned(id)<kNumHeroes)
        s_record.set(careerScope(field),id,field,n);
}

void countCareer(int id, int field, int n)
{
    const int total=careerValue(id,field);
    setCareerValue(id,field,n>0 && total>INT_MAX-n ? INT_MAX : total+n);
}

void resetCareer(int id)
{
    for (int i=0; i<s_record.size(); ++i)
        setCareerValue(id,i,0);
}

// Only an uninterrupted Expert rank may carry Master or Grandmaster.
void changeSkillLevel(const hero* who, int skill, int level)
{
    if (skillRanks() <= 3 || !who || unsigned(skill)>=kNumSecSkills ||
        (level>=eMasteryExpert && who->SSLevel[skill]==eMasteryExpert))
        return;
    if (gpGame && unsigned(who->id)<kNumHeroes && gpGame->GetHero(THeroID(who->id))==who && careerValue(who->id,skill))
        setCareerValue(who->id,skill,0);
}

int skillRank(const hero* who, int skill)
{
    if (!who || unsigned(skill)>=kNumSecSkills)
        return 0;
    int ordinary=who->SSLevel[skill];
    if (ordinary != eMasteryExpert)
        return ordinary;
    if (skillRanks() <= 3)
        return Rules::mastery(*who, ordinary);
    // Master and Grandmaster have one saved rank regardless of which
    // proficiency the player chose to display.
    if (warfareMember(skill) && handles(onWarfare))
        skill=warfareRankSkill();
    int extra=careerValue(who->id,skill);
    return extra>0 && extra<=skillRanks()-ordinary ? ordinary+extra : ordinary;
}

void setRank(hero* who, int skill, int level)
{
    if (!who || unsigned(skill)>=kNumSecSkills || unsigned(level)>unsigned(skillRanks()))
        return;
    setSkill(who,skill,min(level,3));
    if (warfareMember(skill) && handles(onWarfare))
        skill=warfareRankSkill();
    if (skillRanks() > 3)
        setCareerValue(who->id,skill,level>3 && who->SSLevel[skill]==3 ? level-3 : 0);
}

const char* rankName(int rank)
{
    if (s_rated && rates(rank).grade[0])
        return rates(rank).grade;
    if (rank==4)
        return "Master";
    if (rank==5)
        return "Grandmaster";
    return rank>0 && rank<=3 ? gSecondarySkillLevels[rank-1] : "";
}

static THeroTraits s_templates[kNumHeroes];

static void applyTemplate(int id, THeroTraits& t)
{
    HeroTemplate e={id};
    HeroTemplateResult r={{t.m_1stSkill,t.m_2ndSkill},
        {t.m_1stSkillLevel,t.m_2ndSkillLevel},t.m_startsWithSpellbook,t.m_startingSpell,
        {t.m_1stStack,t.m_2ndStack,t.m_3rdStack},
        {t.m_1stStackLow,t.m_2ndStackLow,t.m_3rdStackLow},
        {t.m_1stStackHigh,t.m_2ndStackHigh,t.m_3rdStackHigh},t.m_availableInExpansion,t.m_special};
    if (!emit(e,r))
        return;
    int i;
    for (i=0; i<2; ++i)
        if ((r.skills[i]>=0)!=(r.ranks[i]>0))
            return;
    for (i=0; i<3; ++i) {
        int type=r.unit[i];
        if (type<0)
            continue;
        if ((!unitAvailable(type) && !(i==1 && (type==eCreatureBallista ||
                type==eCreatureFirstAidTent))) || r.low[i]>r.high[i])
            return;
    }
    t.m_availableInExpansion=r.expansion!=0;
    t.m_special=r.special!=0;
    t.m_1stSkill=TSecondarySkill(r.skills[0]);
    t.m_2ndSkill=TSecondarySkill(r.skills[1]);
    t.m_1stSkillLevel=TSkillMastery(r.ranks[0]);
    t.m_2ndSkillLevel=TSkillMastery(r.ranks[1]);
    t.m_startsWithSpellbook=r.book!=0;
    t.m_startingSpell=SpellID(r.spell);
    t.m_1stStack=TCreatureType(r.unit[0]);
    t.m_2ndStack=TCreatureType(r.unit[1]);
    t.m_3rdStack=TCreatureType(r.unit[2]);
    t.m_1stStackLow=r.low[0]; t.m_1stStackHigh=r.high[0];
    t.m_2ndStackLow=r.low[1]; t.m_2ndStackHigh=r.high[1];
    t.m_3rdStackLow=r.low[2]; t.m_3rdStackHigh=r.high[2];
}

// The heroes were made before the scenario opened its scripts, so they still have what
// the table says without them and without pluginTables().
void tableHeroes()
{
    if (!plugins())
        return;
    for (int id=0; id<kNumHeroes; ++id) {
        hero* who=gpGame->GetHero(THeroID(id));
        const THeroTraits& t=g_heroTraitsStorage[id];
        memset(who->SSLevel,0,sizeof(who->SSLevel));
        memset(who->SSOrder,0,sizeof(who->SSOrder));
        who->numSSs=0;
        if (t.m_1stSkill!=eSecSkillNone)
            who->GiveSS(t.m_1stSkill,t.m_1stSkillLevel);
        if (t.m_2ndSkill!=eSecSkillNone)
            who->GiveSS(t.m_2ndSkill,t.m_2ndSkillLevel);
        who->clearArtifactSlot(eArtifactSlotSpellbook);
        if (t.m_startsWithSpellbook)
            who->equip_artifact(TArtifact(eArtifactSpellbook),eArtifactSlotSpellbook);
        for (int spell=0; spell<kNumSpells; ++spell)
            who->SetSpellAccess(SpellID(spell),spell==t.m_startingSpell,false);
    }
}

void careerRates()
{
    memset(s_rates,0,sizeof(s_rates));
    s_rated=handles(onSkillRules);
    if (s_rated)
        for (int rank=0; rank<=5; ++rank) {
            SkillRules e={rank};
            SkillRates& entry=s_rates[rank];
            SkillRulesResult& r=entry.rules;
            int i;
            for (i=0; i<kNumSecSkills; ++i)
                r.skill[i]=-1;
            r.teach=r.learn=-1;
            r.specialist=5;
            r.deploy=true;
            r.raisePercent=100;
            r.raiseItem=-1;
            r.usual=r.alternate=-1;
            emit(e,r);
            for (i=0; i<kNumSecSkills; ++i) {
                if (r.skill[i]>=0)
                    entry.overrides|=1u<<i;
                else
                    r.skill[i]=0;
            }
        }
}

void classTemplates(bool restore)
{
    memset(s_rates,0,sizeof(s_rates));
    s_rated=false;
    if (handles(onHeroTemplate)) {
        if (restore)
            memcpy(g_heroTraitsStorage,s_templates,sizeof(s_templates));
        else {
            memcpy(s_templates,g_heroTraitsStorage,sizeof(s_templates));
            for (int i=0; i<kNumHeroes; ++i)
                applyTemplate(i,g_heroTraitsStorage[i]);
        }
    }
}

static bool validHero(const hero* h)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(h->hero_class)<kNumHeroClasses;
}

static bool eligible(const hero* h) { return hasCareers() && validHero(h); }

static void standing(int id, int& path, int& level)
{
    path=careerValue(id,ActivePath);
    level=careerValue(id,ActiveLevel);
    if (unsigned(path)>kMaxCareerPath || unsigned(level)>5)
        path=level=0;
}

void snapshotClassFacts(const hero& h, ClassFacts& facts)
{
    const int id=h.id;
    facts.profession=h.hero_class;
    facts.human=unsigned(h.playerOwner)<kNumPlayers && gpGame->IsHuman(h.playerOwner);
    facts.chosen=careerValue(id,ChosenPath);
    if (unsigned(facts.chosen)>kMaxCareerPath)
        facts.chosen=0;
    facts.wait=careerValue(id,DelayedChoice)>h.Level;
    for (int slot=0; slot<kNumArtifactSlots; ++slot) {
        int item=h.get_artifact(TArtifactSlot(slot)).type;
        if (unsigned(item)<kNumArtifactTypes)
            ++facts.equipped[item];
    }
    facts.commander=careerValue(id,CommanderPath);
    facts.kills=max(0,careerValue(id,CommanderKills));
    standing(id,facts.path,facts.standing);
}

static bool evaluate(const hero* h, ClassInfo& r, Career* current=NULL)
{
    if (!eligible(h))
        return false;
    HeroSheet e={0};
    snapshotHeroSheet(e,*h,SheetCareer,0);
    strncpy(e.hero,h->name,sizeof(e.hero)-1);
    snapshotClassFacts(*h,e.career);
    HeroSheetResult sheet;
    if (!projectHeroSheet(e,sheet,0))
        return false;
    r=sheet.career;
    if (current) {
        current->path=r.path;
        current->level=r.level;
        memcpy(current->skills,e.ranks,sizeof(current->skills));
    }
    return true;
}

// Stored standing is the last promotion the hero saw. Combat and travel
// use the chosen tracks that still qualify with this equipment and officer.
static void currentCareer(const hero* h, Career& state, int* points)
{
    memset(&state,0,sizeof(state));
    if (!h)
        return;
    ClassInfo r;
    if (hasCareers() && (points || careerValue(h->id,ChosenPath)) && evaluate(h,r,&state)) {
        if (points)
            memcpy(points,r.points,sizeof(r.points));
        return;
    }
    for (int i=0; i<kNumSecSkills; ++i)
        state.skills[i]=skillRank(h,i);
}

void getCareer(const hero* h, Career& state)
{
    currentCareer(h,state,NULL);
}

void adventurer(const hero* who, Adventurer& info)
{
    info.hero=who->id;
    int j;
    for (j=0; j<3; ++j)
        info.victories[j]=min(999,max(0,careerValue(who->id,SetVictories+j)));
    for (j=0; j<6; ++j)
        info.discoveries[j]=min(1000,max(0,careerValue(who->id,Discoveries+j)));
    info.profession=who->hero_class;
    info.level=who->Level;
    info.human=unsigned(who->playerOwner)<kNumPlayers && gpGame->IsHuman(who->playerOwner);
    const THeroSpecificAbility& a=akHeroSpecificAbilities[who->id];
    info.specialty=a.m_type==eHeroAbilitySecondarySkill && unsigned(a.m_subject)<kNumSecSkills ? a.m_subject : -1;
    info.spellSpecialty=a.m_type==eHeroAbilitySpell && unsigned(a.m_subject)<kNumSpells ? a.m_subject : -1;
    currentCareer(who,info.career,info.points);
    int i;
    for (i=0; i<kNumArtifactSlots; ++i) {
        int type=who->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(type)<kNumArtifactTypes)
            info.worn[type]=1;
    }
    for (i=0; i<4; ++i)
        info.primary[i]=who->GetPrimarySkill(i);
    info.commander=careerValue(who->id,CommanderPath);
    info.kills=max(0,careerValue(who->id,CommanderKills));
}

static bool localHero(const hero* h)
{
    return !gbInNewGameSetup && unsigned(h->playerOwner)<kNumPlayers && gpGame->IsLocalHuman(h->playerOwner);
}

static void showClass(const hero* h, int window, const ClassInfo& r)
{
    if (!haveWindow(window)) {
        NormalDialog(r.heading, NORMAL_DIALOG_DEFAULT);
        return;
    }
    enum { Points=0, Chosen=3, Limits=4, Woman=8, Pictures=9, OldIcons=11, Ranks=16, Shares=44 };
    WindowState state;
    state.player=h->playerOwner;
    state.subject=h->id;
    state.name=h->name;
    int i;
    for (i=0; i<3; ++i)
        state.values[Points+i]=r.points[i];
    state.values[Chosen]=r.chosen;
    for (i=0; i<4; ++i)
        state.values[Limits+i]=r.thresholds[i];
    state.values[Woman]=h->get_sex()!=eSexMale;
    for (i=0; i<2; ++i)
        state.values[Pictures+i]=max(1,read(ClassPicture,i));
    state.values[OldIcons]=r.oldIcons;
    for (i=0; i<kNumSecSkills; ++i)
        state.values[Ranks+i]=skillRank(h,i);
    for (i=0; i<9; ++i)
        state.values[Shares+i]=r.shares[i];
    showWindow(window,state);
}

static void choiceCommand(const hero& h, int view, bool interactive, HeroCommand& e)
{
    memset(&e,0,sizeof(e));
    e.view=view;
    e.control=view==SheetCareer ? ControlCareer : ControlSkill;
    e.hero=h.id;
    e.owner=unsigned(h.playerOwner)<kNumPlayers ? h.playerOwner : -1;
    const int viewer=gpGame ? gpGame->GetLocalPlayerGamePos() : -1;
    e.viewer=unsigned(viewer)<kNumPlayers ? viewer : -1;
    e.interactive=interactive && localHero(&h);
    e.held=eArtifactNone;
    e.skill=-1;
    e.level=h.Level;
    e.limit=maxSkills();
    strncpy(e.name,h.name,sizeof(e.name)-1);
    for (int i=0; i<kNumSecSkills; ++i)
        e.ranks[i]=skillRank(&h,i);
    if (view==SheetCareer)
        snapshotClassFacts(h,e.career);
    else {
        e.skill=eSecSkillNecromancy;
        e.mastery=e.ranks[e.skill];
        e.slot=selectedUndead(&h,false);
        e.value=usualUndead(&h,e.mastery);
    }
}

static bool extraChoiceAction(const HeroCommandResult& r)
{
    return r.mask || useRequested(r.use) || r.study.selected || r.study.sound ||
        r.price || r.page || r.disable || r.title[0];
}

static bool changedClass(const HeroCommandResult& r)
{
    static const ClassInfo empty={{0}};
    return memcmp(&r.career,&empty,sizeof(empty))!=0;
}

static bool validChoices(const HeroCommand& e, const HeroCommandResult& r)
{
    if (!e.interactive || e.career.wait || extraChoiceAction(r) || !r.prompt[0] ||
        r.cancel>=r.count || r.delay || r.amount)
        return false;
    if (e.view==SheetDetails) {
        if (r.count!=7 || r.cancel!=6 || changedClass(r))
            return false;
        for (int j=0; j<r.count; ++j) {
            const HeroChoice& row=r.choices[j];
            if (!row.label[0] || row.path || row.delay)
                return false;
        }
        return true;
    }
    if (!r.choices[r.cancel].delay)
        return false;
    for (int i=0; i<r.count; ++i) {
        const HeroChoice& row=r.choices[i];
        if (!row.label[0] || (!row.path)==(!row.delay))
            return false;
        if (row.path) {
            if (row.path==e.career.chosen)
                return false;
            for (int j=0; j<i; ++j)
                if (r.choices[j].path==row.path)
                    return false;
        }
    }
    return true;
}

static bool validAdvance(const HeroCommand& e, const HeroCommandResult& r, const HeroChoice* picked)
{
    const ClassInfo& info=r.career;
    const int chosen=e.career.chosen;
    // The provider decides which paths may replace or combine with others.
    // A suspended choice keeps its ID but has no active rank.
    if (r.action!=CommandAdvance || extraChoiceAction(r) || r.amount || r.prompt[0] ||
        (info.path ? !info.chosen || !info.level : info.level!=0))
        return false;
    if (!picked)
        return !r.count && !r.delay && (!e.career.wait || info.chosen==chosen);
    return r.delay==picked->delay && info.chosen==(picked->path ? picked->path : chosen);
}

// The dialog may replace the active game. Rebuild the question from the
// same hero and listener before accepting a preference or promotion.
static bool answerChoice(hero*& h, const MemoryActor& actor, Listener& listener,
                         const HeroCommand& e, const HeroCommandResult& offer,
                         HeroCommandResult& answer)
{
    if (!actor.current() || gpGame->GetHero(THeroID(e.hero))!=h)
        return false;
    const int turn=gpGame->get_current_turn();
    const char* labels[10];
    for (int i=0; i<offer.count; ++i)
        labels[i]=offer.choices[i].label;
    const bool preference=e.view==SheetDetails;
    int index=askRadio(offer.prompt,labels,offer.count,preference ? e.slot : offer.cancel);
    if (!actor.current() || !activeListener(listener) || gpGame->get_current_turn()!=turn)
        return false;
    h=gpGame->GetHero(THeroID(e.hero));
    if (!validHero(h) || (!preference && !hasCareers()))
        return false;
    HeroCommand current;
    choiceCommand(*h,e.view,true,current);
    if (memcmp(&e,&current,sizeof(e)))
        return false;
    if (index<0)
        index=offer.cancel;
    if (index>=offer.count)
        return false;
    if (preference && index==offer.cancel)
        return true;
    current.phase=CommandInput;
    current.amount=index+1;
    if (!emitOne(listener,current,answer) || !actor.current())
        return false;
    if (answer.count!=offer.count || answer.cancel!=offer.cancel ||
        memcmp(answer.choices,offer.choices,sizeof(offer.choices))) {
        rejectRequest(listener,"hero choices changed during selection");
        return false;
    }
    if (preference) {
        if (answer.action==CommandPreference && !extraChoiceAction(answer) && !changedClass(answer) &&
            !answer.delay && !answer.prompt[0] && (!answer.amount ||
             (answer.amount==index && rates(e.mastery).undead[index])))
            return true;
    } else if (validAdvance(current,answer,&offer.choices[index]))
        return true;
    rejectRequest(listener,"choice does not match the offered action");
    return false;
}

bool chooseUndead(hero* h)
{
    Listener listener;
    if (!validHero(h) || !localHero(h) || !rates(0).raiseOther ||
        !h->SSLevel[eSecSkillNecromancy] || !firstListener(onHeroCommand,listener))
        return false;
    // Losing the skill clears the old preference even when Cancel follows.
    selectedUndead(h,true);
    HeroCommand e;
    choiceCommand(*h,SheetDetails,true,e);
    const MemoryActor actor=MemoryActor::forHero(e.hero,e.owner);
    do {
        HeroCommandResult offer={0};
        if (!emitOne(listener,e,offer) || offer.action==CommandPass)
            continue;
        if (offer.action!=CommandChoose || !validChoices(e,offer)) {
            rejectRequest(listener,"invalid creature choices");
            continue;
        }
        HeroCommandResult answer={0};
        if (!answerChoice(h,actor,listener,e,offer,answer))
            return false;
        if (answer.action==CommandPreference)
            setCareerValue(e.hero,NecroTarget,answer.amount);
        return true;
    } while (nextListener(listener));
    return false;
}

// A level or map event may review a class silently. Only the local hero
// who received a question can answer it, and only for the same choices.
static bool review(hero* h, bool interactive, ClassInfo& r)
{
    Listener listener;
    if (!eligible(h) || !firstListener(onHeroCommand,listener))
        return false;
    HeroCommand e;
    choiceCommand(*h,SheetCareer,interactive,e);
    do {
        HeroCommandResult result={0};
        if (!emitOne(listener,e,result) || result.action==CommandPass)
            continue;
        const MemoryActor actor=MemoryActor::forHero(e.hero,e.owner);
        if (result.action==CommandChoose) {
            if (!validChoices(e,result)) {
                rejectRequest(listener,"invalid class choices");
                continue;
            }
            HeroCommandResult answer={0};
            if (!answerChoice(h,actor,listener,e,result,answer))
                return false;
            result=answer;
        } else if (!validAdvance(e,result,NULL)) {
            rejectRequest(listener,"invalid class change");
            continue;
        }
        r=result.career;
        if (result.delay)
            setCareerValue(e.hero,DelayedChoice,e.level+result.delay);
        setCareerValue(e.hero,ChosenPath,r.chosen);
        setCareerValue(e.hero,ActivePath,r.path);
        setCareerValue(e.hero,ActiveLevel,r.level);
        if (e.interactive && r.promoted) {
            showClass(h,WindowKindPromotion,r);
            return actor.current();
        }
        return true;
    } while (nextListener(listener));
    return false;
}

void reviewCareer(hero* who, bool interactive)
{
    ClassInfo r;
    review(who,interactive,r);
}

const char* occupation(const hero* who)
{
    static char titles[kNumHeroes][36];
    ClassInfo r;
    if (!evaluate(who,r) || !r.title[0])
        return NULL;
    strcpy(titles[who->id],r.title);
    return titles[who->id];
}

bool careerInfo(hero* who, int view, bool popup)
{
    if (view==5 || view==6)
        return showHeroNote(who,view==5 ? TopicLuck : TopicMana,popup);
    if (view==7)
        return showHeroNote(who,TopicSpecialty,popup);
    if (view==9)
        return artifactSets();
    if (view==8)
        return bonusTable(who);
    if (view==3)
        return spellStudy(who);
    ClassInfo r;
    if (view==1 && !review(who,true,r))
        return false;
    if (!evaluate(who,r))
        return false;
    if (view==0)
        showClass(who,WindowKindClassTable,r);
    else if (view==1 && r.path) {
        // 2773, 2776. Rebuild the hero screen even with a stack selected.
        // Split dims behind window 667 and its saved background restores
        // that state on close.
        refreshHero();
        showClass(who,shownSkills()<10 ? WindowKindHeroClass : WindowKindHeroClassTen,r);
    } else
        NormalDialog(view==1 ? r.notice : r.heading, view==1 ? NORMAL_DIALOG_DEFAULT : NORMAL_DIALOG_POPUP);
    return true;
}

// A promotable Expert counts as Advanced for the draw. A class first
// awarded by this level affects eligibility starting at the next level.
void prepareLevel(hero* who, LevelPlan& plan)
{
    if (eligible(who) && who->playerOwner >= 0 && !gbInNewGameSetup) {
        ClassInfo r;
        if (!evaluate(who, r))
            return;
        for (int i=0; i<kNumSecSkills; ++i)
            if (r.permitted[i] && skillRanks()>3 && skillRank(who,i)<skillRanks())
                plan.levels[i]=2;
        review(who, true, r);
        if (!plan.unchanged(who))
            return;
    }
    runLevel(who, plan, HeroLevelPhasePrepare);
}

// Each offer names a frame of the original's secskill.def. After the 28
// skills with three ranks come two frames of each skill for the higher ranks.
//
//     0..2    3 .. 86               87 .. 142
//     empty   Basic Advanced Expert  Master Grandmaster
int skillOffer(int skill, int rank)
{
    return rank>3 ? 87+2*skill+rank-4 : 3*skill+2+rank;
}

int offeredSkill(int offer)
{
    return offer<87 ? offer/3-1 : (offer-87)/2;
}

int offeredRank(int offer)
{
    return offer<87 ? offer%3+1 : (offer-87)%2+4;
}

// The skill as the message box takes it, and the frame that shows it. Without
// the original's archive the higher ranks look like Expert.
int skillPicture(const hero* who, int skill)
{
    return skillOffer(skill,skillRank(who,skill));
}

int offeredFrame(int offer)
{
    return offer<87 || (classMedia() && ResourceManager::OpenClassSheets()) ? offer : 3*offeredSkill(offer)+5;
}

const char* skillSheet(const char* name)
{
    if (!classMedia() || !ResourceManager::OpenClassSheets())
        return name;
    return !strcmp(name,"secsk82.def") ? "acskil82.def" : !strcmp(name,"secsk32.def") ? "acskil32.def" : "acskil44.def";
}

static int askSkill(hero* who, const LevelPlan& plan, const int* skills, int n)
{
    int offers[3]={-1,-1,-1};
    for (int i=0; i<n; ++i)
        offers[i]=skillOffer(skills[i],skillRank(who,skills[i])+1);
    if (plan.third)
        return max(0,askThreeSkills(who,plan.primary,offers));
    if (!LevelBatch::beginLevel(who))
        return n>1 ? -1 : 0;
    TLevelUpWindow window(who,plan.banked ? NO_SKILL_CHOICE : plan.primary,plan.note,
                          n>0 ? offers[0] : NO_SKILL_CHOICE,n>1 ? offers[1] : NO_SKILL_CHOICE);
    if (gpGame->IsMultiplayer() && g_turnDuration.IsExpired())
        giDialogTimeout=DIALOG_TIMEOUT_MS;
    window.DoModal(false);
    return gpWindowManager->dialogReturn==TLevelUpWindow::SKILLICON_2_ID ? 1 :
           gpWindowManager->dialogReturn==DIALOG_RETURN_TIMEOUT && n>1 ? -1 : 0;
}

bool careerPromotion(hero* who, LevelPlan& plan, int first, int second)
{
    if (skillRanks()<=3 || !eligible(who) || gbInNewGameSetup || who->playerOwner<0)
        return false;
    int options[3]={first,second,eSecSkillNone};
    int i;
    if (plan.third)
        for (i=0; i<3; ++i)
            options[i]=plan.options[i];
    // Never pass a promotable Expert back to the original three-rank dialog,
    // even when a rule rejects the offers.
    int n=0;
    for (i=0; i<3; ++i) {
        const int sk=options[i];
        if (sk<0 || plan.levels[sk]>=3 || skillRank(who,sk)>=skillRanks() ||
            (!plan.levels[sk] && (plan.forbidden[sk] || learnedSkills(who)>=maxSkills())))
            continue;
        int j;
        for (j=0; j<n; ++j)
            if (sk==options[j] || (plan.warfare && warfareMember(sk) && warfareMember(options[j])))
                break;
        if (j==n)
            options[n++]=sk;
    }
    const bool local=localHero(who);
    int choice=local ? askSkill(who,plan,options,n) : plan.third ? plan.selected : -1;
    if (!plan.unchanged(who) || local!=localHero(who))
        return true;
    if (choice<0) {
        // Score virtual ranks without exposing them to a nested hero view.
        hero judge=*who;
        memcpy(judge.SSLevel,plan.levels,sizeof(plan.levels));
        choice=0;
        for (i=1; i<n; ++i)
            if (AI_choose_secondary_skill(&judge,TSecondarySkill(options[choice]),
                                          TSecondarySkill(options[i]),true)==options[i])
                choice=i;
    }
    if (choice<n) {
        const int skill=options[choice];
        if (!who->SSLevel[skill] && (plan.forbidden[skill] || learnedSkills(who)>=maxSkills()))
            return true;
        const int before=skillRank(who,skill);
        setRank(who,skill,before+1);
        plan.selected=choice;
        if (skillRank(who,skill)>before)
            plan.learned=skill;
    }
    runLevel(who,plan,HeroLevelPhaseLearned);
    return true;
}
}
