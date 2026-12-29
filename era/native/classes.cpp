#include "book.h"
#include "../../include/Game/era_classes.h"
#include "../../include/Game/era_hero_view.h"
#include <climits>
#include <cmath>
#include <iterator>

namespace Era::Native {
namespace {
using std::string;
using std::to_string;

// The host owns the per-map selection and restores it before calculating ranks.
enum ClassOption {
    SpellTrainer=1, EasierClasses=2, UndeadChoices=4, ShortSpells=8,
    ChooseCareer=16, OpenMastery=32, Deployment=64, WeakOfficers=128,
    ClassicDiplomacy=256, ClassicIcons=512
};

bool enabled(const Book& b, ClassOption option)
{
    return (b.setting("advanced_classes") & option) != 0;
}

bool oneOf(int value, std::initializer_list<int> values)
{
    return std::find(values.begin(),values.end(),value)!=values.end();
}

int amount(int64_t n, int maximum=INT_MAX)
{
    return int(std::clamp<int64_t>(n,0,maximum));
}

int percent(int value,int rate)
{
    return amount(int64_t(value)*rate/100);
}

bool chance(const Book& b, int rate)
{
    return rate>=100 || (rate>0 && b.roll(1,100)<=rate);
}

#include "classes/heroes.inc"
#include "classes/progression.inc"
#include "classes/skills.inc"
#include "classes/equipment.inc"
#include "classes/adventure.inc"
#include "classes/officers.inc"
#include "classes/workshop.inc"
#include "classes/rewards.inc"
#include "classes/magic.inc"
#include "classes/casting.inc"
#include "classes/spell_hits.inc"
#include "classes/mastery.inc"
#include "classes/hits.inc"
#include "classes/stage.inc"
#include "classes/spell_book.inc"
#include "classes/controls.inc"
#include "classes/bonus.inc"
#include "classes/windows.inc"
}

void classes(Book& b)
{
    const char* key="advanced_classes";
    b.configure(key,SpellTrainer|UndeadChoices|ChooseCareer);
    b.metrics(key,{Metric::Limit,Metric::Reward,Metric::Cost,Metric::Growth,Metric::Power,
                   Metric::Health,Metric::Chance,Metric::Duration});
    b.system(key,
        classScenario,heroTemplate,heroPreset,champion,creatureSpecialty,machines,
        artifact,equipment,describe,skillRules,terrain,manaRecovery,diplomacyScan,disposition,
        levelUp,personSheet,personControl,introduction,shortcuts,bonusTableText,classWindow,
        enter,visited,quote,nobility,scout,morning,prize,magicWeek,
        townServices,workshop,timeMarket,describeStack,deploy,
        officerCareer,officerGrowth,officerMenu,officerSecret,officerAura,officerStats,officerSpell,
        spellDefinition,spellShare,spellBook,battleCast,training,stage,
        hit,hitStart,hitOver,hitPrize,action,strike,estimate,damage,reward);
    b.priority(key,onTurn,1700);
    b.priority(key,onScreenCommand,100);
    b.priority(key,onAdventureEnter,100);
    b.priority(key,onAdventureQuote,100);
    b.priority(key,onAdventureEnd,1000);
    b.priority(key,onCommanderStats,-1);
    b.priority(key,onHeroLevel,550);
    b.priority(key,onTownCommand,550);
    b.priority(key,onBattleDeploy,550);
    b.priority(key,onBattleAction,550);
    b.priority(key,onBattleCast,550);
    b.priority(key,onBattleReward,550);
    b.priority(key,onBattleStrike,600);

    b.metrics("third_class",{Metric::Chance});
    b.system("third_class",identity,threeChoices,threeTitles);
    b.priority("third_class",onHeroLevel,420);
}
}
