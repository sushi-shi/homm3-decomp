#include "book.h"
#include <climits>
#include <cstdlib>

namespace Era::Native {
namespace {
using namespace creature;

enum Site {
    Artifact=5, Pandora=6, Bank=16, Dwelling=17, MultiDwelling=20, Derelict=24, Utopia=25,
    EventSite=26, Pass=33, Well=49, Mine=53, Monster=54, Pyramid=63, Crypt=84,
    Wreck=85, Castaway=86, Town=98
};
enum class Encounter { Other, Guard, Bank, Chamber };

Encounter encounter(int object,int subtype)
{
    switch (object) {
    case Pyramid:
        if (subtype==15) return Encounter::Chamber;
        return subtype==0 || subtype==57 ? Encounter::Guard : Encounter::Other;
    case Mine: return subtype==7 ? Encounter::Bank : Encounter::Other;
    case Derelict: case Wreck: return subtype==0 ? Encounter::Bank : Encounter::Other;
    case Bank: case Utopia: case Crypt: return Encounter::Bank;
    case Castaway: return subtype==0 ? Encounter::Guard : Encounter::Other;
    case Artifact: case Pandora: case Dwelling: case MultiDwelling: case EventSite:
    case Pass: case Well: case Monster: case Town:
        return Encounter::Guard;
    default: return Encounter::Other;
    }
}

bool commander(int id) { return id>=paladinA && id<=astralSpiritD; }
bool soldier(int id)
{
    switch (id) {
    case notUsed1: case notUsed2: case notUsed3: case notUsed4:
    case catapult: case ballista: case firstAidTent: case ammoCart: case arrowTowers:
    case emissaryOfWar: case emissaryOfPeace: case emissaryOfMana: case emissaryOfLore:
        return false;
    default: return unsigned(id)<=dracolich && !commander(id);
    }
}

void select(TurnResult& r,int kind,bool exposed=false)
{
    r.walk=WalkObjects;
    const int row=r.objects.count++;
    r.objects.rows[row]={kind,-1,exposed,row!=0};
}

// Each row follows one town's dwellings in tier order. The upper and
// lower rows keep regular troops and their upgraded forms separate.
constexpr int families[][7]={
    {pikeman,archer,griffin,swordsman,monk,cavalier,angel},
    {halberdier,marksman,royalGriffin,crusader,zealot,champion,archangel},
    {centaur,dwarf,woodElf,pegasus,dendroidGuard,unicorn,greenDragon},
    {centaurCaptain,battleDwarf,grandElf,silverPegasus,dendroidSoldier,warUnicorn,goldDragon},
    {gremlin,stoneGargoyle,stoneGolem,mage,genie,naga,giant},
    {masterGremlin,obsidianGargoyle,ironGolem,archMage,masterGenie,nagaQueen,titan},
    {imp,gog,hellHound,demon,pitFiend,efreeti,devil},
    {familiar,magog,cerberus,hornedDemon,pitLord,efreetSultan,archDevil},
    {skeleton,walkingDead,wight,vampire,lich,blackKnight,boneDragon},
    {skeletonWarrior,zombie,wraith,vampireLord,powerLich,dreadKnight,ghostDragon},
    {troglodyte,harpy,beholder,medusa,minotaur,manticore,redDragon},
    {infernalTroglodyte,harpyHag,evilEye,medusaQueen,minotaurKing,scorpicore,blackDragon},
    {goblin,wolfRider,orc,ogre,roc,cyclops,behemoth},
    {hobgoblin,wolfRaider,orcChieftain,ogreMage,thunderbird,cyclopsKing,ancientBehemoth},
    {gnoll,lizardman,serpentFly,basilisk,gorgon,wyvern,hydra},
    {gnollMarauder,lizardWarrior,dragonFly,greaterBasilisk,mightyGorgon,wyvernMonarch,chaosHydra},
    {pixie,airElemental,waterElemental,fireElemental,earthElemental,psychicElemental,firebird},
    {sprite,stormElemental,iceElemental,energyElemental,magmaElemental,magicElemental,phoenix}
};

// Keep the encounter's original die and seed sequence when the odds
// fit. Finer probabilities still resolve in a single committed draw.
bool drawChance(const Book& b,int points,int faces)
{
    const int scaled=points*faces;
    if (scaled%10000==0) return b.roll(1,faces)<=scaled/10000;
    return b.roll(1,10000)<=points;
}

void promote(const Book& b,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || !e.first || e.day!=1) return;
    if (e.subject==TurnSubjectSummary) {
        select(r,Monster,true);
        r.objects.replace=1;
        return;
    }
    const auto& m=e.monster;
    if (e.subject!=TurnSubjectObject || e.site.kind!=Monster || m.custom || m.noGrowth ||
        m.mood<=0 || m.mood>=10 || m.count<2 || m.fight<=0 || unsigned(m.tier)>=6) return;
    // The host quotes the target's actual fight value before any edit.
    if (m.target>=0) {
        if (m.comparison<=m.fight) return;
        const int64_t budget=int64_t(m.count)*m.fight;
        const auto n=(budget+m.comparison/2)/m.comparison;
        if (n<1 || n>4000 || n>=m.count) return;
        r.monster.action=MonsterChangeReplace;
        r.monster.keepLoot=1;
        r.monster.count=int(n);
        return;
    }
    for (const auto& family:families)
        if (family[m.tier]==e.site.subtype) {
            if (drawChance(b,b.measure("higher_tiers",Metric::Chance,0),4)) {
                const int room=6-m.tier;
                const int jump=b.measure("higher_tiers",Metric::Limit,room,0,0,1,room);
                r.monster.action=MonsterChangeQuote;
                r.compare=family[m.tier+b.roll(1,jump)];
            }
            return;
        }
}

void selectBands(const Book& b,const MapScan& e,MapScanResult& r)
{
    if ((e.stage==SiteStageMood && b.has("relentless_bands")) ||
        (e.stage==SiteStageStrength && (b.has("neutral_growth") || b.has("double_neutrals")))) {
        r.count=1;
        r.kinds[0]=Monster;
        r.compare=bloodDragon;
    }
}

int headStart(const Book& b,int tier)
{
    constexpr int ordinary[]{20,18,15,12,8,6,5,3};
    constexpr int veteran[]{40,35,30,25,20,15,10,8};
    return (b.has("veteran_guards")?veteran:ordinary)[std::clamp(tier,0,7)];
}

void prepareBand(const Book& b,const MapSite& e,MapSiteResult& r)
{
    const auto& m=e.monster;
    if (e.object!=Monster || m.locked || !m.count || m.mood<=0 || m.mood>10 || !soldier(e.subtype)) return;
    if (e.stage==SiteStageMood && m.mood<10) {
        r.action=SiteActionMood;
        r.mood=std::min(10,m.mood+b.roll(1,3));
    } else if (e.stage==SiteStageStrength && m.tier>=0 && m.count<4000) {
        r.action=SiteActionStrength;
        int n=m.count;
        if (b.has("neutral_growth")) {
            const int expensive=m.comparison>0?m.comparison:10000;
            const int tier=m.tier>=6 && m.fight>=expensive ? 7 : m.tier;
            n+=headStart(b,tier)+b.roll(0,4);
        }
        r.count=b.has("double_neutrals") ?
            b.measure("double_neutrals",Metric::Growth,n,0,0,1,4000) : std::min(n,4000);
    }
}

void standGround(const Book&,const AdventureQuery& e,AdventureQueryResult& r)
{
    if (e.purpose!=QueryPurposeDisposition || e.band.left || e.disposition<=0 || e.disposition>10) return;
    r.handled=r.stay=1;
    r.mood=e.disposition;
}

// The game already applied its weekly tenth with fractional carry.
// The extra growth is faster for low tiers and stops at a tier budget.
void reinforce(const Book& b,const StackGrowth& e,StackGrowthResult& r)
{
    if (!soldier(e.unit) || e.count<1 || e.tier<0) return;
    const int tier=1+std::min(e.tier,6);
    const int limit=b.measure("neutral_growth",Metric::Limit,4000,tier,0,4000,500000,unitsOf(e.unit,e.count));
    r.count=b.measure("neutral_growth",Metric::Growth,e.count,tier,0,1,limit,unitsOf(e.unit,e.count));
}

void weeklyTraining(const Book& b,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || !e.first || e.weekday!=1 || e.day<=1) return;
    if (e.subject==TurnSubjectSummary) {
        select(r,Monster,true);
        r.objects.upgrades=1;
    } else if (e.subject==TurnSubjectObject && e.site.kind==Monster && e.monster.upgrade>=0 &&
               !e.monster.noGrowth && !e.monster.custom && e.monster.mood>0 &&
               e.monster.count>0 && e.monster.count<=4000 && e.site.replacements<(e.site.total+19)/20) {
        r.monster.upgrade=b.roll(1,6)==1;
    }
}

// Mixed armies are drawn once at the start of the map. A faction's own
// troops get twice the weight of friendly neighbors at the same tier.
// A neutral's recruiting preference belongs to the encounter. It does
// not change that creature's native terrain or alignment in a hero army.
int home(int id,int faction)
{
    if (unsigned(faction)<9) return faction;
    switch (id) {
    case halfling: case peasant: case rogue: case warZealot: return 0;
    case faerieDragon: case sharpshooter: case sylvanCentaur: return 1;
    case goldGolem: case diamondGolem: case azureDragon: case enchanter:
    case arcticSharpshooter: case santaGremlin: return 2;
    case lavaSharpshooter: case hellSteed: return 3;
    case mummy: case ghost: case nightmare: case dracolich: return 4;
    case boar: case nomad: case troll: case werewolf: return 6;
    case rustDragon: case gorynych: return 7;
    case crystalDragon: case fireMessenger: case earthMessenger: case airMessenger:
    case waterMessenger: case sorceress: return 8;
    default: return id>=supremeArchangel && id<=sacredPhoenix ? id-supremeArchangel : -1;
    }
}

int affinityWeight(int a,int b)
{
    constexpr int allies[]{0,0,1,2,2,2,3,3,1};
    if (a==b) return 2;
    return unsigned(a)<9 && unsigned(b)<9 && allies[a]==allies[b] ? 1 : 0;
}

void muster(const Book& b,const MixSeed& e,MixSeedResult& r)
{
    if (!soldier(e.unit) || e.count<2 || e.fight[e.unit]<1 || e.tier[e.unit]<0) return;
    struct Candidate { int unit, tickets; };
    std::vector<Candidate> pool;
    const int64_t budget=int64_t(e.count)*e.fight[e.unit];
    const int town=home(e.unit,e.faction[e.unit]);
    int tickets=0;
    for (int id=0;id<=dracolich;++id) {
        if (!soldier(id) || id==e.unit || e.tier[id]<0 || e.fight[id]<1 ||
            e.fight[id]>budget/2 || std::abs(e.tier[id]-e.tier[e.unit])>1) continue;
        const int weight=affinityWeight(town,home(id,e.faction[id]));
        if (weight) {
            tickets+=weight;
            pool.push_back({id,weight});
        }
    }
    if (!tickets) return;
    constexpr int sizes[]{2,2,2,3,3,3,3,4,4,4,4,5,5,5,6,6,7,7};
    const int target=sizes[b.roll(0,17)];
    const int variety=b.measure("mixed_neutrals",Metric::Limit,7,0,0,2,7);
    const int kinds=std::min({target,int(pool.size()+1),b.roll(2,variety)});
    int unit[7]={e.unit}, amount[7]={}, used=1;
    int64_t remaining=budget;
    // Reserve at least a third for the creature visible on the map.
    for (int k=1;k<kinds;++k) {
        int draw=b.roll(1,tickets);
        for (auto it=pool.begin();it!=pool.end();++it) {
            if ((draw-=it->tickets)>0) continue;
            const int id=it->unit;
            const int64_t share=(remaining-(budget+2)/3)/(kinds-k);
            const int n=int(std::min<int64_t>(40000,share/e.fight[id]));
            if (n>0) {
                amount[used]=n;
                unit[used++]=id;
                remaining-=int64_t(n)*e.fight[id];
            }
            tickets-=it->tickets;
            pool.erase(it);
            break;
        }
    }
    if (used==1) return;
    amount[0]=int(remaining/e.fight[e.unit]);
    remaining%=e.fight[e.unit];
    for (int i=1;i<used && remaining>0;++i) {
        const int added=int(std::min<int64_t>(40000-amount[i],remaining/e.fight[unit[i]]));
        amount[i]+=added;
        remaining-=int64_t(added)*e.fight[unit[i]];
    }
    // Split the largest remaining group first. Every slot gets a whole
    // creature, including the center stack of the original kind.
    while (used<target) {
        const int at=int(std::max_element(amount,amount+used)-amount);
        if (amount[at]<2) break;
        unit[used]=unit[at];
        amount[used]=amount[at]/2;
        amount[at]-=amount[used++];
    }
    constexpr int order[]{3,2,4,1,5,0,6};
    r.known=1;
    for (int i=0;i<used;++i) {
        auto& slot=r.slots[order[i]];
        slot.unit=unit[i];
        slot.weight=amount[i];
        r.count+=amount[i];
    }
}

std::string quantity(int n,bool exact)
{
    if (exact) return std::to_string(n);
    constexpr int thresholds[]{5,10,20,50,100,250,500,1000,4000,10000,20000};
    constexpr const char* words[]{"A few","Several","A pack of","Lots of","A horde of",
        "A throng of","A swarm of","Zounds of","A legion of","4,000+","10,000+","20,000+"};
    for (unsigned i=0;i<sizeof thresholds/sizeof *thresholds;++i)
        if (n<thresholds[i]) return words[i];
    return words[11];
}

void scout(const Book& b,const MixView& e,MixViewResult& r)
{
    if (r.hide || !e.count) return;
    r.exact=e.rules.exact;
    r.single=e.hint || e.rules.regular || !b.has("scouting_reports");
    const std::string number=quantity(e.count,r.exact);
    if (r.single) {
        const std::string band=e.rules.enabled ? std::string("troops led by ")+e.name : e.name;
        label(r.text,e.map?"{"+number+"}\n"+band:number+" "+band);
        return;
    }
    std::string report="{"+std::string(e.name)+"}";
    for (int i=0;i<7;++i)
        if (e.counts[i]>0) report+="\n"+quantity(e.counts[i],r.exact)+" "+e.names[i];
    label(r.text,report);
}

void growth(const Book&,const Scenario&,ScenarioResult& r) { r.guardGrowth=1; }
void initialBank(const Book&,const ChallengeWeek& e,ChallengeWeekResult& r) { r.banks=e.options.day==1; }

void bankBonus(const Book& b,const BankGrowth& e,BankGrowthResult& r)
{
    const int slots=int(std::count_if(e.tiers,e.tiers+7,[](int tier){return tier>=0;}));
    if (!slots) return;
    int carry=0;
    for (int i=0;i<7;++i) {
        if (e.tiers[i]<0) continue;
        carry+=headStart(b,e.tiers[i]);
        r.extra[i]=carry/slots;
        carry%=slots;
    }
}

int weeklyGuard(const Book& b,int n,bool veteran)
{
    if (n<=0 || n>=500000) return n;
    return b.measure(veteran?"veteran_guards":"guard_growth",Metric::Growth,n,0,0,n+1,500000);
}

void fillBank(const Book& b,const GuardView& g,GuardChange& r,int kind)
{
    // An empty bank is marked on the day following its defeat.
    r.timer=g.timer>0 ? g.timer-1 : b.measure("guard_growth",Metric::Duration,0,0,0,1)-1;
    r.action=r.timer ? GuardActionTimer : GuardActionRefill;
    if (r.timer) return;
    if (kind==Utopia && !b.has("dragonmaster")) {
        r.guards[0]={faerieDragon,3};
        r.guards[1]={rustDragon,2};
        r.guards[2]={crystalDragon,2};
        r.guards[3]={azureDragon,1};
        if (g.dragons) {
            r.guards[4]={diamondDragon,3};
            r.guards[5]={darknessDragon,3};
        }
        r.loot=70000;
        r.quality=4;
        r.artifacts=7;
    } else if (kind==Crypt) {
        r.guards[0]={skeletonWarrior,20};
        r.guards[1]={zombie,20};
        r.guards[2]={wight,20};
        r.guards[3]={vampire,10};
        r.guards[4]={vampireLord,6};
        r.guards[5]={lich,3};
        r.loot=6000;
        r.quality=r.artifacts=2;
        r.reverse=1;
    }
    // Other banks draw fresh guards and treasure from the scenario.
}

void trainBank(const Book& b,const GuardView& g,GuardChange& r,int week,bool veteran)
{
    int first=-1, officer=-1;
    for (int i=0;i<7;++i) {
        const auto& stack=g.army[i];
        if (stack.count<=0 || commander(stack.unit)) continue;
        if (first<0) first=i;
        if (officer<0 && unsigned(stack.faction)<9) officer=g.officers[stack.faction];
    }
    // Reopened sites catch up to the world once. Each occupied slot
    // receives one increase per week, including a Monday reopening.
    const int start=g.fresh?1:week;
    for (int i=0;i<7;++i) {
        auto& row=r.guards[i];
        if (!row.count && first>=0) {
            if (i==6) {
                if (officer>=0) row={officer,1};
            } else {
                row={g.army[first].unit,1+g.army[first].count/2};
            }
        }
        if (row.count && !commander(row.unit))
            for (int w=start;w<=week && row.count<500000;++w)
                row.count=weeklyGuard(b,row.count,veteran);
        int funds=g.rewards[i];
        for (int w=start;w<=week && funds>0 && funds<INT_MAX;++w)
            funds=b.measure("guard_growth",Metric::Reward,funds,0,0,funds+int(w%3==0));
        r.rewards[i]=funds;
    }
    r.rewardUnit=g.rewardUnit;
    r.troops=g.troops;
    if (g.rewardUnit>=0 && g.troops>0)
        r.troops=std::min(127,g.troops+week/3-(start-1)/3);
}

void guardDay(const Book& b,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseDay || e.day<=1) return;
    const bool monday=e.weekday==1;
    if (e.subject==TurnSubjectSummary) {
        for (int kind:{Bank,Derelict,Utopia,Crypt,Wreck,Mine}) select(r,kind);
        if (monday)
            for (int kind:{Town,EventSite,Pandora}) select(r,kind);
        return;
    }
    if (e.subject!=TurnSubjectObject) return;
    const auto& g=e.guard;
    auto& out=r.guard;
    if (g.kind==GuardKindBank && g.empty) {
        fillBank(b,g,out,e.site.kind);
        return;
    }
    if (g.kind!=GuardKindMine && !monday && !g.fresh) return;
    if (g.kind!=GuardKindBank && g.kind!=GuardKindTown && g.kind!=GuardKindMine && g.kind!=GuardKindEvent) return;
    out.action=GuardActionReplace;
    for (int i=0;i<7;++i) out.guards[i]={g.army[i].unit,g.army[i].count};
    const bool veteran=b.has("veteran_guards");
    if (g.kind==GuardKindBank) {
        trainBank(b,g,out,e.week,veteran);
        return;
    }
    bool added=false;
    for (int i=0;i<7;++i) {
        auto& stack=out.guards[i];
        switch (g.kind) {
        case GuardKindMine:
            stack.unit=g.ghosts?ghost:troglodyte;
            if (stack.count<500000) {
                const int n=std::max(50,stack.count);
                const auto extra=std::max<int64_t>(1,int64_t(n)*b.roll(1,3)/100);
                const int next=int(std::min<int64_t>(500000,n+extra));
                stack.count=std::min(500000,next+b.roll(1,3));
            }
            break;
        case GuardKindEvent:
            if (stack.count>0 && !commander(stack.unit)) stack.count=weeklyGuard(b,stack.count,false);
            break;
        case GuardKindTown: {
            const int tier=stack.count ? g.army[i].level : std::min(e.week,i);
            if (stack.count>0 && !commander(stack.unit))
                stack.count=weeklyGuard(b,stack.count,veteran);
            if (unsigned(tier)>=7 || g.base[tier]<0) break;
            if (!stack.count && !added && g.growth[tier]>0) {
                stack={g.base[tier],std::max(1,g.growth[tier]*(veteran?4:3)/2)};
                added=true;
            }
            if (stack.count>0 && stack.unit==g.base[tier] && g.upgraded[tier]>=0 && b.roll(1,10)==1)
                stack.unit=g.upgraded[tier];
            break;
        }
        }
    }
}

bool trains(const Book& b)
{
    return b.has("neutral_training") || b.has("veteran_guards") || b.has("guard_talents");
}

void guardRanks(const Book&,const Scenario&,ScenarioResult& r) { r.temporaryRanks=1; }

void training(const Book& b,const GuardTraining& e,GuardTrainingResult& r)
{
    r.neutral=!e.townOwned && !e.owned;
    if (r.neutral && encounter(e.object,e.subtype)!=Encounter::Other && trains(b)) r.enabled=1;
}

// Computers must also resolve rank effects and guard abilities on the
// battlefield. The strategic estimate has no deployment or round stages.
void tactical(const Book&,const BattlePrepare& e,BattlePrepareResult& r)
{
    if (e.stage==2 && !e.leftHuman && !e.rightHuman && e.defendingPlayer<0 && e.defender<0 &&
        e.attacker>=0 && e.armies && e.leftTroops && e.rightTroops && !e.shortcut)
        r.route=1;
}

void captain(const Book& b,const GuardForce& e,GuardForceResult& r)
{
    constexpr int spells[]{37,27,44,29,53,43,46,53,58};
    constexpr int powers[][6]={
        {13,2,0,8,9,4},{5,0,11,10,8,4},{5,2,11,9,8,4},
        {14,5,7,0,10,4},{2,1,9,3,12,4},{13,0,1,8,9,4},
        {2,0,1,9,13,4},{7,1,6,11,10,4},{14,5,13,6,11,3}
    };
    constexpr char symbols[]="DOMNSEAIB2PRGCF";
    const int type=e.unit-paladinD;
    const int week=std::clamp((e.day-1)/7,1,120);
    const bool veteran=b.has("veteran_guards");
    r.commander=r.casts=1;
    r.attack=r.defense=6+(veteran?4:2)*week;
    r.health=50+(veteran?100:50)*week;
    r.high=9+(veteran?12:2)*week;
    r.low=r.high/2;
    r.speed=6+week/3;
    r.spell=spells[type];
    r.power=std::min(6,2+week/3);
    r.resistance=std::min(100,3+2*week);
    std::string info="Abilities";
    for (int i=0;i<std::min(6,1+week/3);++i) {
        const int power=powers[type][i];
        r.abilities|=1<<power;
        info+=" ";
        info+=symbols[power];
    }
    label(r.info,info);
}

void enchant(const GuardForce& e,GuardForceResult& r)
{
    r.bless=e.living;
    r.precision=e.shooter;
    r.mind=e.tier==6;
    r.fire=(r.mind && e.faction==3) || e.unit==hellBaron;
    switch (e.unit) {
    case skeleton: case skeletonWarrior: case wight: case wraith: case ghost:
    case boneDragon: case ghostDragon: case airElemental: case stormElemental:
        r.extra=28; r.mastery=3; break;
    case genie: case masterGenie: case efreeti: case efreetSultan: case ogreMage: case santaGremlin:
        r.extra=36; r.mastery=2; break;
    case fireElemental: case firebird: r.extra=29; r.mastery=1; break;
    case energyElemental: case phoenix: r.extra=29; r.mastery=2; break;
    }
}

void forces(const Book& b,const GuardForce& e,GuardForceResult& r)
{
    enum { Setup, Placed, Round, Joined };
    if (e.side!=1 || !e.neutral || e.summoned || e.stage==Round) return;
    const auto kind=encounter(e.object,e.subtype);
    if (kind==Encounter::Other) return;
    if (e.stage==Setup && e.unit>=paladinD && e.unit<=astralSpiritD && kind==Encounter::Bank) {
        captain(b,e,r);
        return;
    }
    if (b.has("silence_guards") && r.casts && (e.stage==Placed || e.stage==Joined)) {
        const int spell=r.spell;
        if ((spell>=27 && spell<=34) || spell==36 || spell==41 || spell==43 || spell==44 ||
            spell==46 || spell==48 || spell==49 || spell==51 || spell==53 || spell==55 ||
            spell==56 || spell==58 || e.unit==ogreMage || e.unit==iceElemental ||
            e.unit==magmaElemental || e.unit==stormElemental || e.unit==energyElemental)
            r.casts=0;
    }
    if (!soldier(e.unit)) return;
    const bool veteran=b.has("veteran_guards");
    if (e.stage==Setup || e.stage==Joined) {
        if (veteran) r.rank=10;
        else if (b.has("neutral_training") && kind!=Encounter::Chamber) {
            const int tier=1+std::max(0,e.tier);
            const int difficulty=1+std::clamp(e.difficulty,0,4);
            const int days=b.measure("neutral_training",Metric::Duration,0,tier,difficulty,1);
            r.rank=std::min(std::max(0,e.day-1)/days,std::clamp(e.heroLevel+e.difficulty,1,10));
        }
        // A temporary floor never removes earned rank.
        r.exact=0;
    }
    if (e.stage!=Placed && e.stage!=Joined) return;
    if (b.has("hardened_guards")) {
        const int gain=std::min(100,1+e.day/(veteran?4:14));
        r.attack+=gain;
        r.defense+=gain;
        r.percent[0]+=5*gain;
        r.speed+=int(e.day>=(veteran?57:85))+int(veteran && e.day>=169);
        enchant(e,r);
    }
}

void talents(const Book& b,const GuardTalent& e,GuardTalentResult& r)
{
    if (!soldier(e.unit) || e.room<=0 || encounter(e.object,e.subtype)==Encounter::Other) return;
    std::vector<int> available;
    for (int n=1;n<=30;++n) {
        // Slots 2 and 3 have the same ability in the native talent list.
        if (n==3 || (e.owned&(1<<(n-1))) || (n==17 && e.casts>3) ||
            ((n==13 || n==16) && e.shots<=0)) continue;
        available.push_back(n);
    }
    const int count=std::min(e.room,b.has("veteran_guards")?4:2);
    for (int i=0;i<count && !available.empty();++i) {
        const int pos=b.roll(0,int(available.size()-1));
        r.picks[i]=available[pos];
        available[pos]=available.back();
        available.pop_back();
    }
}

void spells(const Book& b,const GuardBuffs& e,GuardBuffsResult& r)
{
    if (e.stacks<=0) return;
    // One draw for the whole army. Swap hand-to-hand and ranged
    // benefits as needed and avoid living-only spells on undead.
    int deck[]{27,28,29,30,31,32,33,36,41,43,46,48,49,51,53,55,58};
    r.count=b.has("veteran_guards")?4:2;
    for (int i=0;i<r.count;++i) {
        std::swap(deck[i],deck[b.roll(i,16)]);
        for (int s=0;s<e.stacks;++s) {
            int spell=deck[i];
            if (spell==43 && e.shooter[s]) spell=44;
            if (e.undead[s]) {
                if (spell==41) spell=46;
                if (spell==48) spell=51;
                if (spell==49) spell=27;
            }
            r.buffs[4*s+i]=spell;
        }
    }
}

void leader(const Book& b,const NeutralLeader&,NeutralLeaderResult& r)
{
    r.lead=b.has("led_neutrals") || drawChance(b,b.measure("wandering_leaders",Metric::Chance,0),4);
}

void visitor(const Book& b,const Visitor& e,VisitorResult& r)
{
    if (e.level<10) return;
    const int chance=b.measure("guard_champions",Metric::Chance,0,0,e.level);
    if (!drawChance(b,chance,100)) return;
    r.commander=e.officer>=0 ? e.officer : b.roll(paladinD,astralSpiritD);
    label(r.text,"A wandering Commander has come to the guards' aid!");
}

void visitorStats(const Book& b,const VisitorStats& e,VisitorStatsResult& r)
{
    auto& t=r.stats;
    const int week=1+(e.options.day-1)/7;
    t.attack=2*e.attack+week;
    t.defense=2*e.defense+week;
    t.hp=std::min(5000000,(e.health/9+200*e.level+100*week+50)/2);
    t.speed=e.level/10+1+b.roll(0,1)+(t.hp>=500000)+(t.hp>=1000000)+(t.hp>=5000000);
    t.low=e.health/275+5*e.level+5+b.roll(0,30);
    t.high=std::max(t.low,e.health/200+5*e.level+31+b.roll(0,55));
    int wards[]{30,31,32,33};
    for (int i=0;i<1+(e.level>=25)+(e.level>=35);++i) {
        std::swap(wards[i],wards[b.roll(i,3)]);
        r.protections[i]=wards[i];
    }
    const int shield=b.roll(0,2);
    if (e.level>=25 && shield>=1) r.protections[3]=28;
    if (e.level>=30 && shield<=1) r.protections[4]=27;
}

void mirror(const Book& b,const OfficerStats& e,OfficerStatsResult& r)
{
    const auto& rival=e.mirror;
    if (e.ai || (e.visited && e.commander) || rival.hp<=0 || rival.speed<=0) return;
    auto& t=r.stats;
    const auto share=[](int base,int other,int percent){
        return int(std::min<int64_t>(INT_MAX,base+int64_t(other)*percent/100));
    };
    if (e.commander) {
        t.attack=share(0,rival.attack,b.roll(20,130));
        t.defense=share(0,rival.defense,b.roll(20,130));
        t.hp=share(0,rival.hp,b.roll(30,140));
        const int damage=b.roll(40,160);
        t.low=share(0,rival.low,damage);
        t.high=share(0,rival.high,damage);
        t.speed=std::max(4,share(1,rival.speed,b.roll(30,90)));
    } else {
        t.attack=share(t.attack,rival.attack,b.roll(30,100));
        t.defense=share(t.defense,rival.defense,b.roll(30,100));
        t.hp=share(t.hp,rival.hp,b.roll(40,120));
        t.low=share(t.low,rival.low,b.roll(50,130));
        t.high=share(t.high,rival.high,b.roll(50,150));
        ++t.speed;
    }
}

// One difficulty measure prices both combat experience and the chance
// of extra loot. Alternative ranks and leader rates never stack.
int challenge(const Book& b)
{
    int points=10;
    if (b.has("neutral_growth")) points+=6;
    if (b.has("double_neutrals")) points+=10;
    if (b.has("higher_tiers")) points+=4;
    if (b.has("guard_growth")) points+=8;
    if (b.has("mixed_neutrals")) points+=5;
    if (b.has("relentless_bands")) points+=3;
    if (b.has("hardened_guards")) points+=12;
    if (b.has("guard_enchantments")) points+=7;
    if (b.has("guard_talents")) points+=10;
    if (b.has("guard_champions")) points+=5;
    points+=b.has("led_neutrals")?10:b.has("wandering_leaders")?3:0;
    points+=b.has("veteran_guards")?20:b.has("neutral_training")?7:0;
    return std::min(points,100);
}

void experience(const Book& b,const BattleResult& e,BattleResultResult& r)
{
    if (e.stage!=1 || e.simulated || e.side!=0 || e.winner<0 || e.loser>=0 || e.experience<=0) return;
    r.setExperience=1;
    r.experience=b.measure("guard_rewards",Metric::Reward,e.experience,0,challenge(b),0,e.ceiling);
}

void prize(const Book& b,const ChallengePrize& e,ChallengePrizeResult& r)
{
    if (e.lost || (!e.commander && !b.has("guard_rewards"))) return;
    const int chance=e.commander ? 0 : b.measure("guard_rewards",Metric::Chance,0,0,challenge(b));
    if (!e.commander && !drawChance(b,chance,100)) return;
    const int kind=b.roll(0,e.commander?4:chance>=7500?8:chance>=6000?7:6);
    r.resource=r.primary=-1;
    if (kind<(e.commander?2:3)) {
        const int base=1+e.level/(e.commander?5:8);
        r.resource=b.roll(0,6);
        r.count=r.resource==resource::gold ? base*(e.commander?750:500)+b.roll(100,1500) :
            base+b.roll(0,e.commander?4:2);
    } else if (kind==(e.commander?2:3)) {
        r.primary=b.roll(0,3);
    } else if (kind==7 && e.book) {
        r.spell=1;
    } else if (kind==8) {
        r.artifact=b.roll(1,3)==1?4:2;
    } else {
        const int scale=(e.level>=30?2:1)*(e.level>=40?2:1)*(e.level>=50?4:1);
        r.experience=e.commander ? 3000+std::min(15000000,e.experience)*3/100 :
            int(std::min<int64_t>(15000000,int64_t(e.level)*300*scale));
        r.experience=std::min(r.experience,INT_MAX-e.experience);
    }
    label(r.text,std::string(e.name)+(e.commander?" wins a trophy from the Commander.":
        " uncovers a reward among the defeated guards."));
}
}

void guards(Book& b)
{
    b.system("higher_tiers",promote);
    b.system("neutral_growth",reinforce,weeklyTraining);
    b.system("double_neutrals");
    b.system("relentless_bands",standGround);
    b.system("mixed_neutrals",muster);
    b.system("scouting_reports");
    b.system("guard_growth",growth,initialBank,bankBonus,guardDay);
    b.system("neutral_training");
    b.system("veteran_guards");
    b.system("hardened_guards");
    b.system("guard_talents",talents);
    b.system("guard_enchantments",spells);
    b.system("silence_guards");
    b.system("guard_champions",visitor,visitorStats,mirror);
    b.system("guard_rewards",experience);
    b.system("wandering_leaders");
    b.system("led_neutrals");

    b.metrics("higher_tiers",{Metric::Chance,Metric::Limit});
    b.metrics("neutral_growth",{Metric::Growth,Metric::Limit});
    b.metrics("double_neutrals",{Metric::Growth});
    b.metrics("mixed_neutrals",{Metric::Limit});
    b.metrics("guard_growth",{Metric::Growth,Metric::Reward,Metric::Duration});
    b.metrics("veteran_guards",{Metric::Growth});
    b.metrics("neutral_training",{Metric::Duration});
    b.metrics("guard_champions",{Metric::Chance});
    b.metrics("guard_rewards",{Metric::Reward,Metric::Chance});
    b.metrics("wandering_leaders",{Metric::Chance});

    if (b.has("neutral_growth") || b.has("double_neutrals") || b.has("relentless_bands")) {
        b.add("bands",selectBands);
        b.add("bands",prepareBand);
    }
    if (b.has("scouting_reports") || b.has("mixed_neutrals") || b.has("neutral_growth"))
        b.add("scouting",scout);
    if (b.has("wandering_leaders") || b.has("led_neutrals"))
        b.add("leaders",leader);
    if (b.has("guard_rewards") || b.has("guard_champions"))
        b.add("guard_prizes",prize);
    if (trains(b)) b.add("guard_ranks",guardRanks);
    if (trains(b) || b.has("guard_growth") || b.has("hardened_guards") || b.has("silence_guards")) {
        b.add("guards",training);
        b.add("guards",forces);
    }
    if (trains(b) || b.has("guard_growth") || b.has("hardened_guards") || b.has("silence_guards") ||
        b.has("guard_rewards") || b.has("guard_enchantments"))
        b.add("guards",tactical);
}
}
