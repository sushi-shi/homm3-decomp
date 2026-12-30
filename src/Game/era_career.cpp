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
#include "era_rules.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era_repairs.h"
#include "era_hooks.h"
#include "bridge.h"
#include "era_store.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
namespace Era {
// What the rules made of a rank of a skill, in hundredths of its own unit. The
// places they left alone keep the number of the game.
//
//            pathfinding archery ...
//   Basic         2500      -1
//   ...
//   Grandmaster   7500      -1
enum { SkillGrades = 6, Untouched = -1 };
static int s_power[SkillGrades][kNumSecSkills];
static bool s_changed;

void plainSkillPower()
{
    for (int rank=0; rank<SkillGrades; ++rank)
        for (int skill=0; skill<kNumSecSkills; ++skill)
            s_power[rank][skill]=Untouched;
    s_changed=false;
}

bool setSkillPower(int skill, int rank, int amount)
{
    if (unsigned(skill)>=kNumSecSkills || rank<1 || rank>=SkillGrades || amount<0)
        return false;
    s_power[rank][skill]=amount;
    s_changed=true;
    return true;
}

// Ordinary percentage tables end at Expert. Asking for an effective
// career rank here would need a fresh hero snapshot, including max mana
// and therefore this same Intelligence percentage.
static int power(const hero* who, int skill)
{
    if (!s_changed || !who || unsigned(skill)>=kNumSecSkills)
        return Untouched;
    const int rank=skillRanks() > 3 ? skillRank(who,skill) : who->SSLevel[skill];
    return unsigned(rank)<SkillGrades ? s_power[rank][skill] : Untouched;
}

int skillValue(const hero* who, int skill, int original)
{
    const int amount=power(who,skill);
    return amount==Untouched ? original : amount/100;
}

float skillPercent(const hero* who, int skill, float original)
{
    const int amount=power(who,skill);
    return amount==Untouched ? original : amount/10000.0f;
}

float skillSpecialty() { return setting(World::SettingSkillSpecialty)/100.0f; }

int volleyRange(const hero* who) { return who ? max(0,heroNumber(HeroNumberLongRange,who,0)) : 0; }

// "Combat_LeadershipDecreasesFactionsNum.dll" (0x44AB70, 0x44B852). The
// towns of the Angelic Alliance already count as one.
int unite(const hero* who, int alignments)
{
    return who ? max(0,heroNumber(HeroNumberFactions,who,alignments,alignments)) : alignments;
}

int movementBySpeed(const hero& who, const type_movement_constants& table, int slowest)
{
    const int speed=heroNumber(HeroNumberMarchSpeed,&who,slowest,slowest);
    const int points=table.m_land[min(int(type_movement_constants::MAX_LAND_SPEED),max(0,speed))];
    return max(0,heroNumber(HeroNumberMarch,&who,points,points));
}

int teachLevel(const hero* who)
{
    const int rank=skillRank(who,eSecSkillMagicScholar), level=rank ? rank+1 : 0;
    return max(0,heroNumber(HeroNumberTeaching,who,level,level));
}

int learnLevel(const hero* who)
{
    const int rank=skillRank(who,eSecSkillEagleEye);
    return rank ? rank+1 : 0;
}

// Each equipped kind grants its effect once, even with two equal rings.
bool wornOnce(const hero* who, int artifact)
{
    for (int i=0; i<kNumArtifactSlots; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type==artifact)
            return true;
    return false;
}

// Computing the capacity never calls a refill or a meeting.
int spellLimit(const hero* who)
{
    return who ? manaLimit(*who, who->GetMaxMana()) : 0;
}

int raisedCreature(const hero* h, int original)
{
    const int unit=h ? heroNumber(HeroNumberRaised,h,original) : original;
    return unitAvailable(unit) ? unit : original;
}

// The rules work in millionths, which keeps every percentage of a percentage.
float raisingFactor(const hero* h, float power)
{
    const int share=int(power*1000000+0.5f);
    const int raised=h ? heroNumber(HeroNumberRaising,h,share,share) : share;
    return raised==share ? power : max(0,raised)/1000000.0f;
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
    if (rank==4)
        return "Master";
    if (rank==5)
        return "Grandmaster";
    return rank>0 && rank<=3 ? gSecondarySkillLevels[rank-1] : "";
}

static THeroTraits s_templates[kNumHeroes];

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

// The rows with which heroes begin, before the rules change them.
void classTemplates(bool restore)
{
    static bool kept;
    if (restore ? kept : !kept)
        memcpy(restore ? g_heroTraitsStorage : s_templates, restore ? s_templates : g_heroTraitsStorage, sizeof(s_templates));
    kept = !restore;
}

static bool validHero(const hero* h)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(h->hero_class)<kNumHeroClasses;
}

// The class that counted when the rules last looked at the hero.
static void currentCareer(const hero* h, Career& state)
{
    memset(&state,0,sizeof(state));
    if (!h)
        return;
    for (int i=0; i<kNumSecSkills; ++i)
        state.skills[i]=skillRank(h,i);
    const int path=careerValue(h->id,ActivePath), level=careerValue(h->id,ActiveLevel);
    if (hasCareers() && unsigned(path)<=kMaxCareerPath && unsigned(level)<=5) {
        state.path=path;
        state.level=level;
    }
}

void getCareer(const hero* h, Career& state)
{
    currentCareer(h,state);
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
    currentCareer(who,info.career);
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

// With ranks above Expert the game's own dialog does not know what it offers.
bool rankedLevel(hero* who, LevelPlan& plan, const char* note, const int* offered)
{
    if (skillRanks()<=3 || gbInNewGameSetup || who->playerOwner<0)
        return false;
    int options[2], n=0;
    for (int i=0; i<2; ++i)
        if (plan.mayOffer(who,offered[i]) && (!n || offered[i]!=options[0]))
            options[n++]=offered[i];
    const bool local=localHero(who);
    int choice=0;
    bool judged=!local && n>1;
    if (local && LevelBatch::beginLevel(who)) {
        int offers[2]={NO_SKILL_CHOICE,NO_SKILL_CHOICE};
        for (int j=0; j<n; ++j)
            offers[j]=skillOffer(options[j],plan.ranks[options[j]]+1);
        TLevelUpWindow window(who,plan.primary<0 ? NO_SKILL_CHOICE : plan.primary,note,offers[0],offers[1]);
        if (gpGame->IsMultiplayer() && g_turnDuration.IsExpired())
            giDialogTimeout=DIALOG_TIMEOUT_MS;
        window.DoModal(false);
        choice=gpWindowManager->dialogReturn==TLevelUpWindow::SKILLICON_2_ID;
        judged=gpWindowManager->dialogReturn==DIALOG_RETURN_TIMEOUT && n>1;
    } else if (local)
        judged=n>1;
    if (!plan.unchanged(who) || local!=localHero(who))
        return true;
    if (judged) {
        // Score virtual ranks without exposing them to a nested hero view.
        hero judge=*who;
        memcpy(judge.SSLevel,plan.levels,sizeof(plan.levels));
        choice=AI_choose_secondary_skill(&judge,TSecondarySkill(options[0]),TSecondarySkill(options[1]),true)==options[1];
    }
    if (choice<n) {
        const int skill=options[choice];
        setRank(who,skill,plan.ranks[skill]+1);
        if (skillRank(who,skill)>plan.ranks[skill])
            plan.learned=skill;
    }
    return true;
}
}
