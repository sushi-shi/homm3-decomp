#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_engineering.h"
#include "era_actor.h"
#include "era_dialog.h"
#include "era_machines.h"
#include "bridge.h"
#include "state.h"

namespace Era {

enum { kUpgrades=24 };

static bool eligible(const hero* h)
{
    return h && unsigned(h->id)<kNumHeroes &&
        unsigned(h->hero_class)<kNumHeroClasses && unsigned(h->playerOwner)<kNumPlayers;
}

int upgradeRank(const hero* h,int id)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(id)>=kUpgrades)
        return 0;
    return min(3,max(0,careerValue(h->id,MachineUpgrades+id)));
}

void engineering(const hero* h,Engineering& plan)
{
    for (int i=0; i<kUpgrades; ++i)
        plan.levels[i]=upgradeRank(h,i);
    plan.maintained=min(1000,max(0,careerValue(h->id,ServiceBonus)));
    plan.resisted=min(1000,max(0,careerValue(h->id,ResistanceBonus)));
}

bool canUpgrade(const Engineering& plan,const EngineeringChange& edit)
{
    return unsigned(edit.index)<kUpgrades && edit.expected==plan.levels[edit.index] &&
        edit.rank==edit.expected+1 && edit.rank<=3;
}

void describeLessons(hero* who,HeroLevel& level)
{
    if (!eligible(who))
        return;
    adventurer(who,level.leader);
    engineering(who,level.plan);
}

bool checkLesson(const HeroLevel& e,const HeroLevelResult& result)
{
    const EquipmentLesson& r=result.lesson;
    if (!r.upgrade.rank && !r.primary)
        return !r.note[0] && !r.praise[0];
    if (e.phase!=HeroLevelPhaseLessons || result.action!=HeroLevelActionTrain ||
        !e.career || !e.owned || e.leader.hero!=e.hero)
        return false;
    return (r.upgrade.rank ? canUpgrade(e.plan,r.upgrade) : !r.note[0]) &&
           (r.primary || !r.praise[0]);
}

void applyLessons(hero* h,const HeroLevel& e,const HeroLevelResult& result)
{
    const EquipmentLesson& r=result.lesson;
    if (r.upgrade.rank)
        setCareerValue(h->id,MachineUpgrades+r.upgrade.index,r.upgrade.rank);
    const bool show=gpGame->IsLocalHuman(h->playerOwner);
    const MemoryActor actor=MemoryActor::forHero(e.hero,e.owner);
    if (r.note[0] && show) {
        NormalDialog(r.note,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        if (!actor.current() || h->Level!=e.level)
            return;
    }
    if (r.primary && primaryRoom(h,r.primary-1)) {
        if (show) {
            NormalDialog(r.praise,NORMAL_DIALOG_DEFAULT,-1,-1,RES_PRIMARY_SKILL_ATTACK+r.primary-1,1,-1,0,-1,0,-1,0);
            if (!actor.current() || h->Level!=e.level || !primaryRoom(h,r.primary-1))
                return;
        }
        h->AdjustPrimarySkill(r.primary-1,1);
        if (show)
            refreshMapLocators(); // 19785, before the ordinary level window
    }
}

// The artifact popup and combat stack window use the same current stats.
void snapshotGear(const hero* h,GearDetails& gear)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses ||
        unsigned(h->playerOwner)>=kNumPlayers)
        return;
    gear.present=true;
    adventurer(h,gear.leader);
    engineering(h,gear.plan);
    gear.mana=h->mana;
    gear.maximum=spellLimit(h);
    for (int side=0; side<2; ++side)
        if (read(TentHealed,2+side)==h->id+1)
            gear.healed=max(0,read(TentHealed,side));
}

// An upgrade remains on the hero when a machine is lost. Each benefit
// selects its own rank and can require a currently equipped machine.
static const SkillRulesResult* supplies(const hero* h,const SupplySource& source)
{
    if (!h || unsigned(h->id)>=kNumHeroes || !handles(onSkillRules) ||
        (source.machine && !machineAmount(h,source.machine-1)))
        return NULL;
    return &rates(upgradeRank(h,source.upgrade));
}

int supplyDistance(const hero* h)
{
    const SkillRulesResult* rank=eligible(h) ? supplies(h,rates(0).movementSource) : NULL;
    return rank ? rank->movementSupplies : 0;
}

int supplyMana(const hero* h)
{
    const SkillRulesResult* rank=supplies(h,rates(0).manaSource);
    return rank ? rank->manaSupplies : 0;
}

// 13609 nobody has healed anybody yet.
void clearCare()
{
    for (int i=0; i<4; ++i)
        store(TentHealed,i,0);
}
}
