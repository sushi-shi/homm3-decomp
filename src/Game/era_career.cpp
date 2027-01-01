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
#include "era_relics.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_hero_view.h"
#include "era_skills.h"
#include "era_levels.h"
#include "era_window.h"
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
extern THeroClassTraits g_heroClassTraits[kNumHeroClasses];
namespace Era {
// What the rules made of a rank of a skill, in hundredths of its own unit. The
// places they left alone keep the number of the game.
//
//            pathfinding archery ...
//   Basic         2500      -1
//   ...
//   Grandmaster   7500      -1
enum { SkillGrades = CatalogMasteryGrandmaster+1, Untouched = -1 };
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
    if (unsigned(skill)>=kNumSecSkills || rank<eMasteryBasic || rank>=SkillGrades || amount<0)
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
    const int rank=skillRanks() > eMasteryExpert ? skillRank(who,skill) : who->SSLevel[skill];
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
// campaign records and save format. The two higher ranks have numbers of
// their own, which careers.luau knows as `rank`. They go on to the next map
// of a campaign.
static const Store::Run s_runs[] = {{0, kNumSecSkills, "careers.rank"}};
static const Store::Record s_record(s_runs, 1);

static int higherRank(int id, int skill)
{
    return unsigned(id)<kNumHeroes ? s_record.get(Store::ScopeCareer,id,skill) : 0;
}

static void setHigherRank(int id, int skill, int n)
{
    if (unsigned(id)<kNumHeroes)
        s_record.set(Store::ScopeCareer,id,skill,n);
}

void resetCareer(int id)
{
    Store::expire(id);
}

// Only an uninterrupted Expert rank may carry Master or Grandmaster.
void changeSkillLevel(const hero* who, int skill, int level)
{
    if (skillRanks() <= eMasteryExpert || !who || unsigned(skill)>=kNumSecSkills ||
        (level>=eMasteryExpert && who->SSLevel[skill]==eMasteryExpert))
        return;
    if (gpGame && unsigned(who->id)<kNumHeroes && gpGame->GetHero(THeroID(who->id))==who && higherRank(who->id,skill))
        setHigherRank(who->id,skill,0);
}

int skillRank(const hero* who, int skill)
{
    if (!who || unsigned(skill)>=kNumSecSkills)
        return eMasteryNone;
    int ordinary=who->SSLevel[skill];
    if (ordinary != eMasteryExpert)
        return ordinary;
    if (skillRanks() <= eMasteryExpert)
        return expertRank(*who, skill);
    // Master and Grandmaster have one saved rank regardless of which
    // proficiency the player chose to display.
    skill=rankSkill(skill);
    int extra=higherRank(who->id,skill);
    return extra>0 && extra<=skillRanks()-ordinary ? ordinary+extra : ordinary;
}

void setRank(hero* who, int skill, int level)
{
    if (!who || unsigned(skill)>=kNumSecSkills || unsigned(level)>unsigned(skillRanks()))
        return;
    setSkill(who,skill,min(level,int(eMasteryExpert)));
    skill=rankSkill(skill);
    if (skillRanks() > eMasteryExpert)
        setHigherRank(who->id,skill,level>eMasteryExpert && who->SSLevel[skill]==eMasteryExpert ? level-eMasteryExpert : 0);
}

const char* rankName(int rank)
{
    if (rank==CatalogMasteryMaster)
        return "Master";
    if (rank==CatalogMasteryGrandmaster)
        return "Grandmaster";
    return rank>eMasteryNone && rank<=eMasteryExpert ? gSecondarySkillLevels[rank-1] : "";
}

static THeroTraits s_templates[kNumHeroes];
static char s_startingSkills[kNumHeroClasses][kNumPrimarySkills];

// The heroes were made before the scenario opened its scripts, so they still have what
// the table says without them and without pluginTables().
void tableHeroes()
{
    if (!plugins())
        return;
    for (int id=0; id<kNumHeroes; ++id) {
        hero* who=gpGame->GetHero(THeroID(id));
        const THeroTraits& t=g_heroTraitsStorage[id];
        // The map's own name, if any, is applied after these defaults.
        if (t.m_name != s_templates[id].m_name) {
            strncpy(who->name, t.m_name, kMaxHeroNameLength);
            who->name[kMaxHeroNameLength] = 0;
        }
        if (t.m_sex != s_templates[id].m_sex)
            who->set_sex(t.m_sex);
        const char* skills = akHeroClassTraits[t.m_class].m_initialPrimarySkill;
        const bool changed = t.m_class != s_templates[id].m_class ||
            memcmp(skills, s_startingSkills[t.m_class], sizeof(s_startingSkills[0])) != 0;
        if (changed) {
            who->hero_class = t.m_class;
            for (int stat = 0; stat < kNumPrimarySkills; ++stat)
                who->SetPrimarySkill(stat, skills[stat]);
        }
        memset(who->SSLevel,0,sizeof(who->SSLevel));
        memset(who->SSOrder,0,sizeof(who->SSOrder));
        who->numSSs=0;
        if (t.m_1stSkill!=eSecSkillNone)
            who->GiveSS(t.m_1stSkill,t.m_1stSkillLevel);
        if (t.m_2ndSkill!=eSecSkillNone)
            who->GiveSS(t.m_2ndSkill,t.m_2ndSkillLevel);
        if (changed)
            who->mana = static_cast<i16>(who->GetMaxMana());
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
    if (restore ? kept : !kept) {
        memcpy(restore ? g_heroTraitsStorage : s_templates, restore ? s_templates : g_heroTraitsStorage, sizeof(s_templates));
        for (int i = 0; i < kNumHeroClasses; ++i) {
            char* skills = g_heroClassTraits[i].m_initialPrimarySkill;
            char* saved = s_startingSkills[i];
            memcpy(restore ? skills : saved, restore ? saved : skills, sizeof(s_startingSkills[0]));
        }
    }
    kept = !restore;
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
enum { OrdinaryRanks = 3, HigherRanks = 2, BeforeBasic = 2, ExpertOffer = BeforeBasic+eMasteryExpert, HigherOffers = 87 };
int skillOffer(int skill, int rank)
{
    return rank>eMasteryExpert ? HigherOffers+HigherRanks*skill+rank-CatalogMasteryMaster : OrdinaryRanks*skill+BeforeBasic+rank;
}

int offeredSkill(int offer)
{
    return offer<HigherOffers ? offer/OrdinaryRanks-1 : (offer-HigherOffers)/HigherRanks;
}

int offeredRank(int offer)
{
    return offer<HigherOffers ? offer%OrdinaryRanks+eMasteryBasic : (offer-HigherOffers)%HigherRanks+CatalogMasteryMaster;
}

// The frame that shows an offer. Without the original's archive the higher
// ranks look like Expert.
int offeredFrame(int offer)
{
    return offer<HigherOffers || (classMedia() && ResourceManager::OpenClassSheets()) ? offer : OrdinaryRanks*offeredSkill(offer)+ExpertOffer;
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
    if (skillRanks()<=eMasteryExpert || gbInNewGameSetup || who->playerOwner<0)
        return false;
    int options[hero::LEVEL_UP_SKILL_CHOICES], n=0;
    for (int i=0; i<hero::LEVEL_UP_SKILL_CHOICES; ++i)
        if (plan.mayOffer(who,offered[i]) && (!n || offered[i]!=options[0]))
            options[n++]=offered[i];
    const bool local=localHero(who);
    int choice=0;
    bool judged=!local && n>1;
    if (local && LevelBatch::beginLevel(who)) {
        int offers[hero::LEVEL_UP_SKILL_CHOICES]={NO_SKILL_CHOICE,NO_SKILL_CHOICE};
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
