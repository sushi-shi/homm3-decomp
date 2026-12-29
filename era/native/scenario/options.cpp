#include "../book.h"
#include <climits>

namespace Era::Native {
namespace {
void campaign(const Book&, const Scenario& e, ScenarioResult& r)
{
    static const struct { const char* campaign; int hero; char art; int maps; } portraits[] = {
        {"hc1 - warlords of the wasteland",102,'W',8},
        {"hc2 - conquest of the underworld",6,'U',8},
        {"hc3 - masters of the elements",147,'E',8},
        {"hc4 - clash of the dragons",148,'C',8},
        {"hc5 - the world tree",102,'W',5},
        {"hc6 - the fiery moon",102,'W',5},
        {"hc7 - revolt of the beastmasters",112,'B',8},
        {"hc8 - the sword of frost",151,'F',8}
    };
    std::string file=e.campaign;
    for (char& ch:file)
        if (ch>='A' && ch<='Z') ch=char(ch-'A'+'a');
    if (file.size()>=4 && file.compare(file.size()-4,4,".h3c")==0)
        file.erase(file.size()-4);
    for (const auto& entry:portraits) {
        if (file!=entry.campaign || e.scenario<1 || e.scenario>entry.maps) continue;
        r.portrait=entry.hero;
        const std::string prefix=std::string("Tarnum")+entry.art;
        label(r.portraitSmall,prefix+"S.pcx");
        label(r.portraitLarge,prefix+"L.pcx");
    }
}

void reveal(const Book& b, const NewGame& e, NewGameResult& r)
{
    label(r.title,b.text.open_map.choosePlayers());
    for (int i=0;i<8;++i) {
        if (!e.players[i].occupied) continue;
        r.reveal[i]=e.players[i].human;
        label(r.rows[i],std::string(e.colors[i])+"  "+e.names[i]);
    }
}

void townless(const Book&,const Scenario&,ScenarioResult& r){ r.allowTownless=1; }
void tavern(const Book&,const Scenario&,ScenarioResult& r){ r.tavernPreview=1; }
void inspect(const Book&,const Scenario&,ScenarioResult& r){ r.artifactInfo=1; }
void assembly(const Book&,const Scenario&,ScenarioResult& r){ r.singleSlot=1; }
void settlements(const Book&,const StartingTown&,StartingTownResult& r){ r.removeForts=1; }

void storage(const Book& b,const CityCapacity& e,CityCapacityResult& r)
{
    if (unsigned(e.town)>=9) return;
    static constexpr int tier[]{2,1,1,0,0,0,0,0,0};
    static constexpr int bonus[]{3,4,4,8,6,7,8,6,10};
    const int scale=e.castle?4:e.citadel?3:2;
    int64_t weekly=int64_t(std::max(e.growth,0))*scale/2;
    if (e.horde && e.tier==tier[e.town]) weekly+=bonus[e.town];
    if (e.secondHorde && e.town==1 && e.tier==4) weekly+=2;
    if (e.secondHorde && e.town==3 && e.tier==2) weekly+=3;
    r.limit=b.measure("dwelling_limits",Metric::Limit,int(std::min<int64_t>(INT_MAX,weekly)),0,0,0,32767);
}

void upgrade(const Book&,const TownUpgrade& e,TownUpgradeResult& r)
{
    if (r.target<0 && e.upgradedDwelling && e.upgrade>=0) r.target=e.upgrade;
}

void roads(const Book& b,const TerrainCost& e,TerrainCostResult& r)
{
    static constexpr int steps[]{10,20,5,20,25,15,5,10};
    static constexpr int fixed[]{100,0,80,65,50};
    if (unsigned(e.surface)>=13) return;
    for (int rank=0;rank<4;++rank)
        r.cost[rank]=e.surface<8 ?
            b.measure("terrain_costs",Metric::Power,100+3*steps[e.surface],rank,0,1,1000) :
            fixed[e.surface-8];
}

void marching(const Book& b,const SkillRules& e,SkillRulesResult& r)
{
    if (e.rank<=0) return;
    const int floor=b.measure("marching",Metric::Limit,0,std::min(e.rank,3),0,0,20);
    for (int speed=0;speed<floor;++speed)
        r.speed[speed]=std::max(r.speed[speed],floor);
}

void sailing(const Book& b,const SkillRules& e,SkillRulesResult& r)
{
    if (e.rank<=0) return;
    const int bonus=b.measure("seamanship",Metric::Power,0,std::min(e.rank,3),0,0,3);
    r.seaAttack+=bonus;
    r.seaDefense+=bonus;
}

void ringSet(const Book& b,const SkillRules&,SkillRulesResult& r)
{
    r.setPieces[0]=item::garnitureOfInterference;
    r.setPieces[1]=item::surcoatOfCounterpoise;
    r.setPieces[2]=item::bootsOfPolarity;
    r.suppressor=item::orbOfVulnerability;
    r.setBonus=b.measure("resistance_set",Metric::Chance,0)/100;
}

void formation(const Book& b,const FieldTactics& e,FieldTacticsResult& r)
{
    r.speed=b.measure("forced_march",Metric::Power,0,e.tactics,0,0,3);
    r.replace=1;
}

void shortcut(const Book&,const BattlePrepare& e,BattlePrepareResult& r)
{
    if (e.stage==2 && e.attacker>=0 && e.armies && (!e.leftTroops || !e.rightTroops))
        r.shortcut=1;
}

void quick(const Book& b,const BattlePrepare& e,BattlePrepareResult& r)
{
    if (e.stage==2 && e.show && !e.shortcut && (e.leftHuman || e.rightHuman)) {
        r.mode=5;
        label(r.prompt,b.text.battle_choice.quickCombat());
    }
}

void fortification(const Book& b,const FortificationDamage& e,FortificationDamageResult& r)
{
    r.damage=b.measure("siege_mastery",Metric::Power,r.damage,e.ballistics);
}

void health(const Book& b,const Health& e,HealthResult& r)
{
    r.extra=0;
    const int rank=e.elixir?5:e.vitality+e.life+2*e.lifeblood;
    r.percent=e.living && rank>0 ? b.measure("life_relics",Metric::Health,0,rank,0,0,100) : 0;
}

int skillLevel(int rank,int specialist)
{
    return rank+(rank>0 && specialist);
}

void medicine(const Book& b,const Health& e,HealthResult& r)
{
    if (e.living && e.firstAid>0)
        r.medicine+=b.measure("medicine",Metric::Health,0,skillLevel(e.firstAid,e.specialist),0,0,100);
}

void healing(const Book& b,const FirstAid& e,FirstAidResult& r)
{
    const int n=b.measure("medicine",Metric::Power,0,skillLevel(e.mastery,e.specialist),0,0,10000);
    const int64_t count=std::max(0,e.tents);
    r.minHeal=int(std::min<int64_t>(INT_MAX,(n+1)*count));
    r.maxHeal=int(std::min<int64_t>(INT_MAX,(n+25)*count));
}

void tents(const Book& b,const FieldHospital& e,FieldHospitalResult& r)
{
    if (e.specialist) r.spells=std::clamp(e.rank,1,3);
    if (!e.rank) return;
    r.tents+=b.measure("field_hospital",Metric::Growth,e.specialist?2:1,e.rank,
                       e.upgraded?0:e.level,0,1000-r.tents);
    r.cure=std::min(e.rank,3);
}

void rescue(const Book& game,const FieldRescue& e,FieldRescueResult& r)
{
    const int budget=game.measure("first_aid",Metric::Power,game.roll(1,50),e.rank+e.ammo,e.level);
    // Every affordable casualty group gets one ticket. A run of empty
    // slots no longer makes the group after the gap more likely.
    int tickets[7], count=0;
    for (int i=0;i<7;++i)
        if (e.losses[i]>0 && e.health[i]>0 && e.health[i]<=budget)
            tickets[count++]=i;
    if (!count) return;
    r.slot=tickets[game.roll(0,count-1)];
    r.count=std::min(e.losses[r.slot],budget/e.health[r.slot]);
    const auto& text=game.text.first_aid;
    label(r.notice,r.count==1 ? text.rescueOne(e.hero) : text.rescueMany(num::count{r.count}, str::hero{e.hero}));
}

void ownLosses(const Book&,const BattleResult& e,BattleResultResult& r)
{
    if (!e.stage) r.raiseFrom=1;
}

void raising(const Book& b,const Necromancy& e,NecromancyResult& r)
{
    if (e.mastery>0) r.percent=b.measure("fallen_allies",Metric::Power,0,e.mastery,0,0,100);
}

// Existing skeletons never pay for a new award. Keep the low-level
// allowance generous and taper its slope at the two original thresholds.
void taper(const Book& b,const SkeletonGain& e,SkeletonGainResult& r)
{
    int64_t start=0, finish=0;
    for (int i=0;i<7;++i) {
        start+=e.start[i];
        finish+=e.finish[i];
    }
    const int count=int(std::clamp<int64_t>(start,0,INT_MAX));
    const auto allowance=b.measure("raising_limit",Metric::Limit,count);
    auto excess=finish-start-allowance;
    for (int i=0;excess>0 && i<7;++i) {
        r.remove[i]=int(std::min<int64_t>(excess,std::max(0,e.finish[i]-e.start[i])));
        excess-=r.remove[i];
    }
}

void helpers(const Book& b,const Retinue& e,RetinueResult& r)
{
    if (e.leader!=creature::santaGremlin || e.originalSlot!=-1 || e.hp<=0 || e.hp>=75) return;
    r.hp=b.measure("winter_guard",Metric::Health,e.hp,0,0,1,e.hp);
    r.shots=std::min(e.shots,1);
}

int snow(const Book& b,const DamageContext& hit,int damage)
{
    const auto& group=hit.impact.source.stack;
    constexpr int iceBolt=16;
    if (hit.step==0 && hit.spell==iceBolt && hit.selection==-1 && damage>0 &&
        group.unit==creature::santaGremlin && group.count>0)
        return int(std::min<int64_t>(damage,int64_t(b.measure("winter_guard",Metric::Power,0))*group.count));
    return damage;
}
void winter(const Book& b,const BattleDamage& e,BattleDamageResult& r) { r.damage=snow(b,e.hit,r.damage); }
void estimate(const Book& b,const BattleEstimate& e,BattleEstimateResult& r) { r.damage=snow(b,e.hit,r.damage); }

void duration(const Book& b,const ElementalWard& e,ElementalWardResult& r)
{
    if (!e.harmful || !e.enchantment || e.rounds<=0 || e.spell<=14 || e.spell>=66) return;
    int rank=-1;
    for (int school=0;school<4;++school)
        if (e.school&(1<<school)) rank=std::max(rank,e.wards[school]);
    if (rank>=0)
        r.rounds=b.measure("elemental_protection",Metric::Duration,e.rounds,rank,0,1,e.rounds);
}
}

void scenario(Book& b)
{
    b.system("chronicles",campaign);
    b.system("open_map",reveal);
    b.system("nomads",townless);
    b.system("tavern_preview",tavern);
    b.system("artifact_details",inspect);
    b.system("single_slot",assembly);
    b.system("unfortified_towns",settlements);
    b.system("dwelling_limits",storage);
    b.metrics("dwelling_limits",{Metric::Limit});
    b.system("universal_training",upgrade);
    b.system("terrain_costs",roads);
    b.metrics("terrain_costs",{Metric::Power});
    b.system("marching",marching);
    b.metrics("marching",{Metric::Limit});
    b.system("seamanship",sailing);
    b.metrics("seamanship",{Metric::Power});
    b.system("resistance_set",ringSet);
    b.metrics("resistance_set",{Metric::Chance});
    b.system("forced_march",formation);
    b.metrics("forced_march",{Metric::Power});
    b.system("lone_heroes",shortcut);
    b.priority("lone_heroes",onBattlePrepare,480);
    b.system("battle_choice",quick);
    b.priority("battle_choice",onBattlePrepare,470);
    b.system("siege_mastery",fortification);
    b.metrics("siege_mastery",{Metric::Power});
    b.system("life_relics",health);
    b.metrics("life_relics",{Metric::Health});
    b.system("medicine",medicine,healing);
    b.metrics("medicine",{Metric::Health,Metric::Power});
    b.system("field_hospital",tents);
    b.metrics("field_hospital",{Metric::Growth});
    b.system("first_aid",rescue);
    b.metrics("first_aid",{Metric::Power});
    b.system("fallen_allies",ownLosses,raising);
    b.metrics("fallen_allies",{Metric::Power});
    b.system("elemental_protection",duration);
    b.metrics("elemental_protection",{Metric::Duration});
    b.system("raising_limit",taper);
    b.metrics("raising_limit",{Metric::Limit});
    b.system("winter_guard",helpers,winter,estimate);
    b.metrics("winter_guard",{Metric::Power,Metric::Health});
    b.priority("winter_guard",onBattleDamage,-100);
    b.priority("winter_guard",onBattleEstimate,-100);
}
}
