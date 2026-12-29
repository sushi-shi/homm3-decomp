#include "companions.h"
#include "ranks.h"
#include <climits>
#include <cmath>

namespace Era::Native {
namespace {
using std::to_string;

int bounded(int64_t value,int ceiling=INT_MAX)
{
    return int(std::clamp<int64_t>(value,0,ceiling));
}

// A hero owns at most one Commander. The paid and enhanced profiles
// change enrollment and training without creating another combatant.
enum Class { Paladin, Hierophant, Guardian, Succubus, SoulEater, Brute, Ogre, Shaman, Spirit };
enum Stat { Attack, Defense, Health, Damage, Magic, Speed, Resistance };
enum Talent { Pierce, Fear, Maximum, FreeAttack, Shooting, Unlimited, Adjacent, Shield,
              Block, Twice, Paralyze, Regenerate, Stare, Charge, Flight };
struct Role {
    const char* name;
    int spell, second;
    Talent innate;
};
constexpr Role roles[]={
    {"Paladin",37,41,Unlimited},       {"Hierophant",27,49,Shield},
    {"Temple Guardian",44,-1,Shooting},{"Succubus",29,43,Flight},
    {"Soul Eater",39,-1,Fear},         {"Brute",43,46,FreeAttack},
    {"Ogre Leader",46,58,Block},       {"Shaman",53,51,Stare},
    {"Astral Spirit",58,-1,Pierce}
};
constexpr const char* stats[]={"Attack","Defense","Health","Damage","Magic","Speed"};
const char* talent(int id,bool enhanced)
{
    static constexpr const char* names[]={
        "Pierce defense","Fear","Maximum damage","No retaliation","Shooting",
        "Endless retaliation","Attack all adjacent","Fire Shield","Block","Double strike",
        "Paralysis","Regeneration","Death stare","Charge","Flight"};
    if (enhanced && id==Shield) return "Magic Mirror";
    if (enhanced && id==Stare) return "Poison";
    return names[id];
}
bool has(const Commander& c,int id) { return (c.abilities & (1<<id))!=0; }
bool wearing(const Commander& c,int id)
{
    for (int item:c.equipment)
        if (item==id) return true;
    return false;
}
int trained(const int (&skills)[6],int threshold=1)
{
    return int(std::count_if(skills,skills+6,[=](int n){return n>=threshold;}));
}
int innate(int faction) { return 1<<roles[faction].innate; }

// Choose one provider for the roster and all its prices and awards.
// The other selected profiles still contribute their optional mechanics.
const char* commanderProfile(const Book& b)
{
    if (b.has("commanders")) return "commanders";
    if (b.has("enhanced_commanders")) return "enhanced_commanders";
    if (b.has("hire_commanders")) return "hire_commanders";
    return b.has("commander_class") ? "commander_class" : "officers";
}

int64_t paladinTraining(const Book& b,int earned)
{
    // Measure the extra share of the award. Signed corrections take back
    // the same share. Keep the sum wide until applying it to the record.
    const int bonus=b.measure(commanderProfile(b),Metric::Reward,earned<0 ? -earned : earned);
    return int64_t(earned)+(earned<0 ? -bonus : bonus);
}

void commanderRules(const Book& b,const CommanderRules& e,CommanderRulesResult& r)
{
    r.enabled=1;
    r.enhanced=b.has("enhanced_commanders");
    r.choose=b.has("commander_class");
    r.starts=!b.has("hire_commanders") && !r.choose;
    r.limit=b.has("six_commander_skills") ? b.measure("six_commander_skills",Metric::Limit,4,0,0,4,6) : 4;
    if (r.enhanced) r.initialAbilities=innate(e.faction);
    if (r.choose) {
        const auto& text=b.text.commander_class;
        label(r.title,text.title());
        label(r.automatic,text.automatic());
        label(r.cancel,text.cancel());
    }
}

enum { Absent, Alive, Dead };
constexpr int monsterPicture=21;

void recruit(const Book& b,const TownCommand& e,TownCommandResult& r)
{
    if (e.origin!=TownSourceCommander || (e.step!=TownStepStart && e.step!=TownStepInput)) return;
    const auto& n=e.npc;
    if (n.status==Alive) return;
    auto& offer=r.offer;
    Prompt& p=offer.prompt;
    r.action=TownResponseOffer;
    p.kind=PromptNotice;
    p.count=1;
    const bool hire=n.status==Absent;
    const int guild=std::min(n.level/10,3);
    if (!hire && n.mage<guild) {
        label(p.text,n.guild[guild-1]);
        p.pictures[0].kind=monsterPicture;
        p.pictures[0].number=creature::paladinA+n.faction;
        return;
    }
    const int cost=hire ? 1000 : b.measure(commanderProfile(b),Metric::Cost,0,0,n.level+1);
    p.pictures[0].kind=resource::gold;
    p.pictures[0].number=cost;
    if (e.wallet.resources[resource::gold]<cost) {
        label(p.text,hire ? "You need 1,000 gold to hire a Commander." :
                            "You need "+to_string(cost)+" gold to revive your Commander.");
        return;
    }
    p.kind=PromptQuestion;
    r.payment.change[resource::gold]=-cost;
    if (!hire) {
        offer.operation=TownRecruitRevive;
        label(p.text,cost ? "Revive your Commander for "+to_string(cost)+" gold?" :
                            "Revive your Commander for free?");
        auto& icon=p.pictures[cost ? 1 : 0];
        icon.kind=monsterPicture;
        icon.number=creature::paladinA+n.faction;
        p.count=cost ? 2 : 1;
        return;
    }
    // The host checks that the price and question survive the class menu.
    // Only the accepted class determines innate powers and starting XP.
    label(p.text,"Hire a Commander for 1,000 gold?");
    offer.operation=TownRecruitHire;
    offer.faction=unsigned(n.choice)<9 ? n.choice :
        n.enhanced && !n.select ? e.city.faction : n.faction;
    offer.abilities=n.bonus | (n.enhanced ? innate(offer.faction) : 0);
    if (n.mapRules&128) offer.experience=offer.faction==Paladin ? bounded(paladinTraining(b,5000)) : 5000;
}

constexpr int levels[]={
    0,1000,2000,3200,4600,6200,8000,10000,12200,14700,
    17500,20600,24320,28784,34140,40567,48279,57533,68637,81961,
    97949,117134,140156,167782,200933,240714,288451,345735,414475,496963,
    595948,714730,857268,1028313,1233567,1479871,1775435,2130111,2555722,3066455,
    3679334,4414788,5297332,6356384,7627246,9152280,10982320,13178368,15813625,18975933,
    22770702,27324424,32788890,39346249,47215079,56657675,67988790,81586128,97902933,117483099,
    140979298,169174736,203009261,243610691,292332407,350798469,420957739,505148863,606178211,727413428,
    872895688,1047474816,1256969772,1508363724,1810036464
};
constexpr int weights[18][6]={
    {5,15,20,5,35,20},{13,35,5,20,7,20},{13,5,20,20,35,7},{35,13,7,20,5,20},
    {10,5,20,20,15,30},{30,15,35,10,5,5},{20,13,5,35,7,20},{10,15,30,20,5,20},
    {15,10,10,5,20,40},{5,10,15,20,10,40},{5,9,30,18,25,13},{20,5,20,30,10,15},
    {5,25,5,5,25,35},{20,15,10,5,30,20},{35,5,15,5,10,30},{35,30,5,5,10,15},
    {15,10,20,30,5,20},{30,20,20,15,5,10}
};
bool due(int level,int xp) { return level<74 && xp>=levels[level+1]; }

void promote(const Book& b,const CommanderProgress& e,CommanderProgressResult& r)
{
    enum { Award, Train, Answer };
    enum { Pass, Credit, Offer, Promote };
    const Commander& c=e.npc;
    if (c.status!=Alive) return;
    r.learn=-1;
    if (e.phase==Award) {
        const bool classes=b.has("advanced_classes");
        int64_t gain=e.earned;
        if (c.faction==Paladin && (e.initial || !classes)) gain=paladinTraining(b,e.earned);
        r.action=Credit;
        r.experience=bounded(c.experience+gain);
        r.refresh=1;
        r.remaining=due(c.level,r.experience);
        if (c.spoils && c.faction==Brute) {
            r.consume=1;
            if (!classes) r.gold=bounded(gain/2);
        }
        return;
    }
    if (!due(c.level,c.experience)) return;
    const int known=trained(c.skills);
    const auto& weight=weights[unsigned(e.archetype)<18 ? e.archetype : 2*c.faction];
    int choices[6], count=0, total=0;
    for (int i=0;i<6;++i) {
        const int rank=c.skills[i];
        if (!rank ? known<e.limit : rank<4 ? known>rank :
            rank==4 && trained(c.skills,2)>=4) {
            choices[count++]=i;
            total+=weight[i];
        }
    }
    // The fifteen talent IDs are the pairs in lexicographic order.
    int first=-1, id=0;
    for (int a=0;a<5;++a)
        for (int d=a+1;d<6;++d,++id) {
            if (c.skills[a]<4 || c.skills[d]<4 || has(c,id)) continue;
            if (first<0) first=6+id;
            if (count<6) choices[count++]=6+id;
        }
    if (e.human && e.phase==Train) {
        r.action=Offer;
        r.automatic=due(c.level+3,c.experience);
        r.offers=count;
        std::copy_n(choices,count,r.options);
        return;
    }
    if (e.human) {
        if (e.phase!=Answer || (e.choice>=0 &&
            std::find(choices,choices+count,e.choice)==choices+count)) return;
        r.learn=e.choice;
    } else if (first>=0) {
        r.learn=first;
    } else if (total) {
        int roll=b.roll(1,total);
        for (int i=0;i<count;++i)
            if ((roll-=weight[choices[i]])<=0) { r.learn=choices[i]; break; }
    }
    r.action=Promote;
    r.resistance=r.learn==Magic && c.resistanceRank<5;
    r.remaining=due(c.level+1,c.experience);
}

constexpr int ordinary[7][5]={
    {2,5,9,15,25},{4,10,18,30,50},{10,25,45,70,100},{10,25,45,70,100},
    {1,3,6,14,29},{1,2,3,4,6},{5,15,35,60,90}
};
constexpr int enhanced[7][5]={
    {4,10,18,30,50},{8,20,36,60,100},{20,50,90,140,200},{20,50,90,140,200},
    {2,5,10,20,40},{2,3,5,7,9},{10,20,40,65,90}
};
constexpr int careerArmor[]={3,7,12,18,25}, careerResist[]={5,10,15,25,35};
int summonPower(int rank,int power)
{
    constexpr int weight[]={1,1,4,27,256,3125};
    double amount=std::round((double(power)*weight[rank]+1)/(weight[rank]+1));
    int value=0;
    while (amount>0.70) { amount/=2; ++value; }
    return value;
}

void bow(CommanderStatsResult& r,CommanderGearText& text,int wins,bool archer)
{
    r.ranged=archer || wins>=5;
    r.overWalls=archer || wins>=25;
    r.longShot=wins>=(archer ? 25 : 50);
    if (archer) {
        text.row=r.longShot ? 245 : 244;
        if (!r.longShot) text.first=25-wins;
    } else if (r.longShot) text.row=249;
    else if (r.overWalls) text={248,50-wins,0,0};
    else if (r.ranged) text={247,25-wins,50-wins,0};
    else text={246,5-wins,25-wins,50-wins};
}

void numbers(const Book& b,const CommanderStats& e,CommanderStatsResult& r)
{
    const Commander& c=e.npc;
    const int role=c.faction;
    const bool classes=b.has("advanced_classes");
    const bool ring=wearing(c,item::slavasRingOfPower);
    const char* profile=commanderProfile(b);
    const int hp=b.measure(profile,Metric::Health,40,0,c.level+1,1,1000000);
    const int damage=b.measure(profile,Metric::Power,12,0,c.level+1,1,1000000);
    int64_t value[]={5+c.stones[1],5+c.stones[2],std::max(1,hp+c.healthOffset),
        std::max(1,damage+c.damageOffset),1+c.stones[0],(e.enhanced ? 5 : 4)+c.stones[3],5};
    const auto grow=[&](int i,int n) {
        value[i]+=(i==Health || i==Damage) ? value[i]*n/100 : n;
    };
    for (int i=Attack;i<=Resistance;++i) {
        int rank=i==Resistance ? c.resistanceRank : c.skills[i];
        if (ring) rank=std::max(rank,2);
        if (!rank) continue;
        const int* curve=e.enhanced ? enhanced[i] : ordinary[i];
        if (classes && !e.enhanced) {
            if (i==Attack || i==Defense) curve=careerArmor;
            if (i==Resistance) curve=careerResist;
        }
        grow(i,curve[rank-1]);
    }
    r.ranged=has(c,Shooting);
    for (int i=0;i<6;++i) {
        const int gear=c.equipment[i], won=c.battles[i];
        if (gear<item::axeOfSmashing || gear>item::slavasRingOfPower) continue;
        auto& text=r.gear[i];
        text.row=226+gear-item::axeOfSmashing;
        if (gear==item::bowOfSeeking) bow(r,text,won,has(c,Shooting));
        static constexpr int growth[][3]={
            {Attack,5,6},{Health,12,1},{Damage,12,1},{-1,0,0},{Magic,1,10},
            {Speed,1,10},{-1,0,0},{-1,0,0},{Defense,5,6},{-1,0,0}};
        const auto& bonus=growth[gear-item::axeOfSmashing];
        if (bonus[0]<0) continue;
        text.first=bonus[1]+won/bonus[2];
        text.second=text.first+1;
        text.third=bonus[2]-won%bonus[2];
        grow(bonus[0],text.first);
    }
    r.attack=bounded(value[Attack],1000);
    r.defense=bounded(value[Defense],1000);
    r.hp=bounded(value[Health],1000000);
    r.high=bounded(value[Damage],1000000);
    r.low=has(c,Maximum) ? r.high : r.high/2;
    r.speed=bounded(value[Speed],99);
    r.resistance=bounded(value[Resistance],100);
    r.displayPower=r.power=bounded(value[Magic],1000000);
    if (e.enhanced && role==Spirit) r.power=summonPower(c.skills[Magic],r.power);
    if (role==SoulEater) r.power=std::max(1,r.power/4);
    r.spell=e.enhanced && role==Guardian ? 48 : roles[role].spell;
    r.additional=e.enhanced ? roles[role].second : -1;
    r.casts=std::max(ring ? 2 : 1,c.skills[Magic]+1);
    const int percent=std::min(20,5+c.level/2);
    r.share=role==Shaman && !classes ? 50 : 0;
    r.bribe=role==Succubus && !classes ? percent : 0;
    r.lure=role==Spirit && !classes ? percent : 0;
    r.halveDefense=has(c,Pierce);
    r.fear=has(c,Fear);
    r.freeAttack=has(c,FreeAttack);
    r.unlimited=has(c,Unlimited);
    r.adjacent=has(c,Adjacent);
    r.shield=has(c,Shield);
    r.block=has(c,Block) ? 30 : 0;
    r.twice=has(c,Twice);
    r.paralyze=has(c,Paralyze) ? 50 : 0;
    r.regeneration=has(c,Regenerate);
    r.deathStare=has(c,Stare);
    r.charge=has(c,Charge);
    r.flight=has(c,Flight);
    r.breath=wearing(c,item::dragonEyeRing);
    if (c.status==Alive) {
        const int64_t offense=int64_t(r.speed)*(r.ranged ? 2 : 1)*r.high*(r.attack+e.heroAttack);
        r.worth=bounded((offense+int64_t(r.hp)*(r.defense+e.heroDefense))/4);
    }
    r.next=c.level<74 ? levels[c.level+1] : 0;
    label(r.title,roles[role].name);
    if (b.has("field_artillery")) {
        if (role==Hierophant) label(r.classText,b.text.field_artillery.openGroundTent());
        if (role==Ogre) label(r.classText,b.text.field_artillery.openGroundBallista());
    }
    std::string learned;
    for (int i=0;i<15;++i)
        if (has(c,i)) {
            if (!learned.empty()) learned+=", ";
            learned+=talent(i,e.enhanced);
        }
    std::snprintf(r.description,sizeof r.description,
        "{%s   Level %d}\nExperience %d\nAttack %d   Defense %d   Health %d\n"
        "Damage %d-%d   Speed %d\nPower %d   Resistance %d%%\n%s",
        r.title,c.level+1,c.experience,r.attack,r.defense,r.hp,r.low,r.high,r.speed,
        r.displayPower,r.resistance,learned.c_str());
}

void button(const Book&,const ScreenControls& e,ScreenControlsResult& r)
{
    if (e.screen!=2 || e.room<=r.count) return; // Hero screen
    auto& p=r.items[r.count++];
    label(p.name,"Commander");
    label(p.sprite,"bttnNPC.def");
    label(p.hint,"Open the Commander sheet or give the held artifact to the Commander.");
    p.x=316;
    p.y=17;
    p.width=90;
    p.height=40;
}
void openSheet(const Book&,const ScreenCommand& e,ScreenCommandResult& r)
{
    if (e.screen==2 && !std::strcmp(e.button,"Commander") && e.device!=InputKeyboard &&
        e.down==(e.device==InputRight)) {
        r.action=RequestPanel;
        r.panel=OpenCommander;
    }
}

void deploy(const Book&,const BattleDeploy& e,BattleDeployResult& r)
{
    if (e.stage!=1) return; // Commander deployment
    if (!e.commanderHex) {
        const int home=e.side ? 98 : 88;
        int best=INT_MAX;
        // Odd rows sit half a hex to the left. Columns 0 and 16 are impassable.
        for (int h=1;h<186;++h) {
            if (h%17==0 || h%17==16 || e.blocked[h]) continue;
            const int row=h/17, dy=row-home/17;
            const int dx=2*(h%17-home%17)+home/17%2-row%2;
            const int distance=dx*dx+3*dy*dy;
            if (distance<best) {
                best=distance;
                r.commanderHex=h;
            }
        }
        if (!r.commanderHex) return;
    }
    if (e.support || (e.surrounded && e.limit)) return;
    if (e.faction==Hierophant) {
        r.support=1;
        r.number=e.level+1;
    } else if (e.faction==Ogre) {
        r.support=2;
        r.number=(e.level+1)/4+1;
    }
    if (e.limit>0) r.number=std::min(e.limit,r.number);
}

// Splitting a stack never changes the number recruited from that species.
// Award whole shares first, then the largest fractions in army order.
void persuade(const Book&,const BattlePrepare& e,BattlePrepareResult& r)
{
    const bool recruit=e.stage==4 && e.defendingPlayer<0 && e.defender<0;
    const bool reserve=e.stage==5 && e.localAttacker && e.rival>=0;
    const int percent=recruit ? e.bribe : reserve ? e.lure : 0;
    if (!percent) return;
    int fraction[7];
    for (int i=0;i<7;++i) {
        const int64_t scaled=int64_t(e.enemy[i].count)*percent;
        r.take[i]=int(scaled/100);
        fraction[i]=int(scaled%100);
    }
    for (int i=0;i<7;++i) {
        bool seen=false;
        for (int j=0;j<i;++j)
            if (e.enemy[j].unit==e.enemy[i].unit) seen=true;
        if (seen) continue;
        int sum=0;
        for (int j=i;j<7;++j)
            if (e.enemy[j].unit==e.enemy[i].unit) sum+=fraction[j];
        while (sum>=100) {
            int best=i;
            for (int j=i+1;j<7;++j)
                if (e.enemy[j].unit==e.enemy[i].unit && fraction[j]>fraction[best]) best=j;
            ++r.take[best];
            fraction[best]=0;
            sum-=100;
        }
    }
    if (reserve || e.localAttacker) return;
    Gift own[7];
    std::copy_n(e.army,7,own);
    for (int i=0;i<7;++i) {
        const int unit=e.enemy[i].unit, count=r.take[i];
        if (!count) continue;
        int selected=-1;
        for (int j=0;j<7;++j) {
            if (own[j].unit==unit && own[j].count<=INT_MAX-count) { selected=j; break; }
            if (selected<0 && own[j].unit<0) selected=j;
        }
        if (selected<0) r.take[i]=0;
        else {
            own[selected].unit=unit;
            own[selected].count+=count;
        }
    }
}

void settle(const Book&,const BattleResult& e,BattleResultResult& r)
{
    enum { Pass, Survive, Protect, Fall };
    if (e.stage!=4 || e.npc.status!=Alive) return;
    if (!e.survived) {
        r.commander=wearing(e.npc,item::helmOfImmortality) ? Protect : Fall;
        return;
    }
    r.commander=Survive;
    for (int i=0;i<6;++i) r.credit[i]=e.npc.equipment[i]>=0 && e.npc.battles[i]<10000;
}

enum Site { Sanctuary=80, Chest=101, Hut=113 };

void sanctuary(const Book& b,const AdventureUse& e,AdventureUseResult& r)
{
    const auto& visit=e.offer.visit;
    if (visit.object!=Sanctuary || e.companion.status!=PupilDead) return;
    auto& yes=r.options[0];
    r.mode=visit.human ? AdventureConfirm : AdventureGive;
    r.pick=yes.id=1;
    yes.change.training=LessonGrantRevive;
    if (!visit.human) return;
    // Keep an offering fixed for the site, including across refusals.
    const int cost=b.measure("commander_sanctuary",Metric::Cost,0);
    int material=(visit.x+visit.y+visit.z)%2 ? resource::gems : resource::crystal;
    if (visit.wallet.resources[material]<cost)
        material=material==resource::gems ? resource::crystal : resource::gems;
    const int portrait=creature::paladinA+e.companion.faction;
    r.pictures[0].kind=monsterPicture;
    r.pictures[0].id=65536+portrait;
    const auto& text=b.text.commander_sanctuary;
    if (!cost || visit.wallet.resources[material]<cost) {
        label(r.text,text.freeRevival());
    } else {
        if (material==resource::gems)
            label(r.text,cost==1 ? text.offerGem() : text.offerGems(cost));
        else
            label(r.text,cost==1 ? text.offerCrystal() : text.offerCrystals(cost));
        r.pictures[1].kind=material;
        r.pictures[1].id=cost;
        yes.change.payment.change[material]=-cost;
    }
    label(yes.after,text.revived());
    yes.receipt.kind=monsterPicture;
    yes.receipt.id=portrait;
}

bool canStudy(const CompanionLesson& c,int stat)
{
    return c.skills[stat]<5 && (c.skills[stat] || trained(c.skills)<c.limit);
}

struct Lesson {
    int kind, trait;
    std::string name(const CompanionLesson& c) const
    {
        if (kind==LessonGrantAbility) return talent(trait,c.enhanced);
        return std::string(stats[trait])+" "+to_string(std::min(5,c.skills[trait]+1));
    }
    bool available(const CompanionLesson& c,int topic) const
    {
        return c.status==PupilAlive && (kind==LessonGrantAbility ?
            !(c.abilities&(1<<trait)) : !(c.lessons&(1<<topic)) && canStudy(c,trait));
    }
    void apply(AdventureChange& change) const
    {
        change.training=kind;
        change.trait=trait;
    }
};
constexpr Lesson rank(int stat) { return {LessonGrantRank,stat}; }
constexpr Lesson ability(Talent trait) { return {LessonGrantAbility,trait}; }

// A single lesson table supplies previews and the second pupil's choice.
constexpr Lesson lessons[28]={
    rank(Attack),ability(Shooting),ability(Charge),rank(Speed),rank(Damage),rank(Defense),
    ability(Twice),rank(Magic),rank(Health),ability(Block),rank(Attack),rank(Damage),
    ability(Stare),rank(Speed),ability(Shield),ability(Flight),rank(Speed),ability(Paralyze),
    rank(Magic),ability(Adjacent),ability(FreeAttack),rank(Defense),ability(Maximum),
    ability(Unlimited),rank(Health),ability(Fear),ability(Pierce),ability(Regenerate)
};
bool lessonAt(const AdventureOffer& e)
{
    return e.visit.object==Hut && e.lesson.kind==SubjectSecondary && unsigned(e.lesson.topic)<28;
}

void lessonHint(const Book& game,const AdventureQuery& e,AdventureQueryResult& r)
{
    if (!commandersActive(game) || !e.offer.used || !lessonAt(e.offer) ||
        (e.purpose!=QueryPurposePopup && e.purpose!=QueryPurposeHint)) return;
    const auto& c=e.companion;
    const int topic=e.offer.lesson.topic;
    const auto& lesson=lessons[topic];
    const auto& words=game.text.commander_witch_huts;
    auto subject=lesson.name(c);
    if (c.status!=PupilDisabled && !lesson.available(c,topic)) subject=words.unavailable(subject);
    std::string text=e.hint;
    if (e.purpose==QueryPurposePopup) text+="\n"+words.popup(str::commanderLesson{subject},
        str::heroLesson{e.offer.lesson.name});
    else text+=" / "+words.hint(subject);
    if (e.purpose==QueryPurposeHint && text.size()>=248) return;
    label(r.hint,text);
    r.handled=1;
}

void teach(const Book& game,const AdventureUse& e,AdventureUseResult& r)
{
    if (!lessonAt(e.offer)) return;
    const int topic=e.offer.lesson.topic;
    const auto& lesson=lessons[topic];
    if (!lesson.available(e.companion,topic)) return;
    r.mode=e.offer.visit.human ? AdventureConfirm : AdventureGive;
    r.pick=r.options[0].id=1;
    lesson.apply(r.options[0].change);
    if (e.offer.visit.human)
        label(r.text,game.text.commander_witch_huts.learn(lesson.name(e.companion)));
}

void stone(const Book& game,const AdventureUse& e,AdventureUseResult& r)
{
    const Adventure& site=e.offer.visit;
    const CompanionLesson& c=e.companion;
    const int kind=site.subtype-7;
    if (site.object!=Chest || unsigned(kind)>3 || c.status==PupilDisabled) return;
    r.mode=AdventureRefuse;
    if (c.status!=PupilAlive) {
        label(r.text,"A living Commander is needed to use this Power Stone.");
        return;
    }
    auto& change=r.options[0].change;
    if (!c.enhanced) {
        constexpr int gains[]={1,2,2,1};
        constexpr Stat skill[]={Magic,Attack,Defense,Speed};
        if (c.stones[kind]>=100000) {
            label(r.text,"This Commander can no longer benefit from this Power Stone.");
            return;
        }
        change.training=LessonGrantBoost;
        change.trait=kind;
        change.points=std::min(gains[kind],100000-c.stones[kind]);
        change.mark=VisitMarkStone;
        label(r.text,"Your Commander gains "+to_string(change.points)+" "+stats[skill[kind]]+".");
    } else {
        // Draw only from legal choices. A full roster may still improve
        // the known member of a pair even when the lower stat is unknown.
        int pool[15], size=0;
        if (kind==0) {
            for (int i=0;i<15;++i)
                if (!(c.abilities&(1<<i))) pool[size++]=i;
        } else {
            constexpr int pairs[][2]={{Attack,Damage},{Defense,Health},{Magic,Speed}};
            for (int i:pairs[kind-1]) {
                if (!canStudy(c,i)) continue;
                if (size && c.skills[i]>c.skills[pool[0]]) continue;
                if (size && c.skills[i]<c.skills[pool[0]]) size=0;
                pool[size++]=i;
            }
        }
        const auto& text=game.text.enhanced_commanders;
        if (!size) {
            label(r.text,text.stoneMastered());
            return;
        }
        const int topic=pool[game.roll(0,size-1)];
        const Lesson lesson=kind ? rank(topic) : ability(Talent(topic));
        lesson.apply(change);
        change.mark=VisitMarkSpentStone;
        const auto subject=lesson.name(c);
        label(r.text,c.name[0] ? text.stoneLesson(str::commander{c.name},
            str::lesson{subject}) : text.stoneLessonUnnamed(subject));
    }
    r.mode=AdventureGive;
    r.pick=r.options[0].id=1;
}

// Assign a shared identity per artifact type at map creation. The game
// saves these values alongside the distinct loans for each worn slot.
using GearMessages=decltype(Book::text.commander_gear);
struct Gear {
    int slot, primary;
    Message<> GearMessages::*attribute;
    Message<> GearMessages::*effect;
};
constexpr Gear pieces[]={
    {4,1,&GearMessages::attack,&GearMessages::axe},
    {6,2,&GearMessages::defense,&GearMessages::mail},
    {4,1,&GearMessages::attack,&GearMessages::sword},
    {1,2,&GearMessages::defense,&GearMessages::helm},
    {3,4,&GearMessages::power,&GearMessages::pendant},
    {8,8,&GearMessages::knowledge,&GearMessages::boots},
    {5,1,&GearMessages::attack,&GearMessages::bow},
    {7,12,&GearMessages::powerAndKnowledge,&GearMessages::dragonEye},
    {5,2,&GearMessages::defense,&GearMessages::shield},
    {7,15,&GearMessages::allPrimarySkills,&GearMessages::ring}
};

void assignGear(const Book& b,const GearRoll& e,GearRollResult& r)
{
    int pool[28], size=0;
    for (int i=0;i<28;++i)
        if (e.available[i] && !(e.warfare && (i==skill::ballistics || i==skill::artillery || i==skill::firstAid)))
            pool[size++]=i;
    for (int i=0;i<10;++i) {
        r.slots[i]=pieces[i].slot;
        r.mask[i]=pieces[i].primary;
        r.values[i]=b.roll(1,5);
        r.lessons[i]=-1;
        if (!size) continue;
        const int chosen=b.roll(0,size-1);
        r.lessons[i]=pool[chosen];
        pool[chosen]=pool[--size];
    }
}
void describeGear(const Book& b,const GearText& e,GearTextResult& r)
{
    const int index=e.item-item::axeOfSmashing;
    if (unsigned(index)>=10) return;
    const Gear& gear=pieces[index];
    const auto& words=b.text.commander_gear;
    std::string text=words.hero(str::artifact{b.name(thingArtifact,e.item)},
        num::bonus{e.value}, str::stat{(words.*gear.attribute)()});
    if (e.skill[0]) text+=" "+words.skill(e.skill);
    label(r.text,text+"\n\n"+words.commander((words.*gear.effect)()));
}
void equip(const Book&,const Equipment& e,EquipmentResult& r)
{
    if (e.temporary || e.slot<0) return;
    if (e.phase==EquipmentPhaseEquip && unsigned(e.assigned)<28 && e.skills[e.assigned]<3) {
        r.skill=e.assigned;
        r.rank=e.skills[r.skill]==2 ? EquipmentRankTeach : EquipmentRankLend;
    } else if (e.phase==EquipmentPhaseRemove && unsigned(e.loan)<28 &&
               e.skills[e.loan]>0 && e.skills[e.loan]<3) {
        r.skill=e.loan;
        r.rank=EquipmentRankRelease;
    }
}

enum HenchLife { New, Declined, Active, Fallen };
const char* henchProfile(const Book& b)
{
    if (b.has("henchman_settings")) return "henchman_settings";
    return b.has("enhanced_henchmen") ? "enhanced_henchmen" : "henchmen";
}

int henchHealth(const Book& b,int growth)
{
    return b.measure(henchProfile(b),Metric::Health,growth,0,0,0,1000000);
}

void henchRules(const Book& b,const HenchRules&,HenchRulesResult& r)
{
    auto& s=r.settings;
    s.enhanced=b.has("enhanced_henchmen") || b.has("henchman_settings");
    s.minimum=0;
    s.maximum=1000;
    s.base=6;
    s.random=4;
    s.level=10;
    s.daily=1;
    s.ai=100;
    s.loss=s.enhanced ? 0 : 100;
    if (s.enhanced) {
        s.battlePercent=5;
        s.ranks=s.banners=persistentRanks(b);
        s.magic=10;
        s.extra=30;
        s.returnUnit=s.scaled=s.campaign=s.guards=1;
    }
}

constexpr const char* banners[]={
    "Health","Attack","Defense","Damage","Speed","Experience","Piercing","Blocking","Retaliation"
};
void henchTexts(const Book& b,const HenchTexts& e,HenchTextsResult& r)
{
    std::string help="Choose one creature from your army to fight beside you. A Henchman starts with "
        "+1 to minimum damage, +2 to maximum damage and +"+to_string(henchHealth(b,0))+
        " Health. Fighting, hero levels and days "
        "add experience. Stronger creatures usually need more experience per level. "
        "Visit your town to revive a fallen Henchman.";
    if (e.settings.revive) help+=" Right-click the hero crest to revive anywhere.";
    if (e.settings.banners) help+=" Right-click the crest to change a Warlord's Banner.";
    if (b.has("henchman_settings")) help+=" "+b.text.henchman_settings.growthHint();
    label(r.help,help);
    label(r.cannot,"No eligible creature can leave your army.");
    label(r.ask,"Choose one of your troops as your Henchman before battle?\n\n"
        "Select No to stop reminders. You can always recruit later by clicking your hero's crest.");
    label(r.choose,"Select a creature to serve as your Henchman");
    label(r.dismiss,"Dismiss Henchman");
    label(r.decline,"Cancel");
    label(r.poor,"You need more gold to revive this Henchman.");
    label(r.title,"Henchman's Banner");
    label(r.give,"Give a Warlord's Banner to your Henchman?");
    label(r.none,"There is no Warlord's Banner in your backpack.");
    constexpr const char* effects[]={
        "+2 Health and double the rank bonus","+2 Attack and double the rank bonus",
        "+2 Defense and double the rank bonus","+1 Damage and double the rank bonus",
        "+1 Speed and double the rank bonus","+50% stack experience",
        "Ignore 25% of enemy Defense","25% chance to block half the damage",
        "Two extra retaliations","Return banner to the hero","Cancel"
    };
    for (int i=0;i<11;++i) label(r.effects[i],effects[i]);
}

bool eligible(int id)
{
    return unsigned(id)<=creature::dracolich &&
        !(id>=creature::notUsed1 && id<=creature::notUsed4 && !(id%2)) &&
        !(id>=creature::catapult && id<=creature::arrowTowers) &&
        !(id>=creature::emissaryOfWar && id<=creature::emissaryOfLore) &&
        !(id>=creature::paladinA && id<=creature::astralSpiritD);
}

void enroll(const Book& b,const HenchSelect& e,HenchSelectResult& r)
{
    auto& n=r.npc;
    const auto& s=e.settings;
    if (e.slot==-2) {
        n={-1,Declined,0,0,e.npc.status==New ? e.npc.banner : -1};
        return;
    }
    if (!e.human) {
        // Once recruited, the same individual returns even if the hero's
        // best shooter changes. Town revival handles fallen recruits.
        if (n.status==New) {
            int bestShots=-1, bestFight=-1;
            const auto consider=[&](int unit,int shots,int fight) {
                if (eligible(unit) && (shots>bestShots || (shots==bestShots && fight>bestFight))) {
                    n.unit=unit;
                    n.status=Active;
                    bestShots=shots;
                    bestFight=fight;
                }
            };
            for (int i=0;i<7;++i)
                if (e.troops[i].count>0) consider(e.troops[i].unit,e.shots[i],e.troops[i].fight);
            if (n.status==New)
                for (const auto& a:e.field) consider(a.unit,a.shots,a.fight);
        }
        if (n.status==Active && s.banners && n.banner<0 && e.hasBanner) {
            n.banner=b.roll(0,8);
            r.banner=1;
        }
        return;
    }
    int64_t left=0;
    for (const auto& troop:e.troops)
        if (troop.unit>=0 && troop.count>0) left+=troop.count;
    const bool returning=s.returnUnit && e.npc.status==Active;
    if (left<2 && !e.empty && !returning) return;
    for (int i=0;i<7;++i) r.slots[i]=eligible(e.troops[i].unit) && e.troops[i].count>0;
    if (unsigned(e.slot)>=7 || !r.slots[e.slot]) return;
    const auto& candidate=e.troops[e.slot];
    r.remove=e.slot;
    n.unit=candidate.unit;
    n.status=Active;
    n.experience-=int(int64_t(n.experience)*s.loss/100);
    n.stackXP=s.ranks ? candidate.experience : 0;
    if (returning) r.give=e.npc.unit;
}

struct RankCurve {
    int maximum, reserve, rate;
};
RankCurve rankCurve(int id,int level)
{
    constexpr int reserve[]={12250,21000,26250,28000,26250,21000,12250,14700};
    const int tier=(id>=creature::azureDragon && id<=creature::rustDragon) ||
        (id>=creature::supremeArchangel && id<=creature::sacredPhoenix) || id==creature::dracolich
        ? 8 : std::clamp(level+1,1,7);
    return {tier==8 ? 147000 : tier*17500,reserve[tier-1],std::max(20,55-5*tier)};
}

int growth(int base,int extra,int64_t percent)
{
    return bounded((int64_t(base)+extra)*percent/100-base,1000000);
}

void henchStats(const Book& b,const HenchStats& e,HenchStatsResult& r)
{
    const auto& n=e.npc;
    const auto& s=e.settings;
    if (n.unit<0) return;
    const int fight=e.fight>=13 ? e.fight : e.ai>=13 ? e.ai : 650;
    // Enhanced training values a unit in single precision before the
    // advancement rule converts its strength to a whole XP threshold.
    const int strength=s.scaled ? int(std::pow(float(fight),0.6f)) : fight;
    const char* profile=henchProfile(b);
    const int rate=b.measure(profile,Metric::Limit,strength,0,0,3);
    const int xp=bounded(int64_t(n.experience)+int64_t(std::max(0,e.level-1))*s.level+
                         int64_t(std::max(0,e.day-1))*s.daily);
    r.level=xp/rate+1;
    r.experience=xp;
    r.requirement=rate;
    r.price=e.human ? b.measure(profile,Metric::Cost,std::max(0,e.gold),0,r.level) : 0;
    const int64_t damage=100+int64_t(xp)*100/rate;
    r.attack=growth(e.attack,xp/250,100+xp/25);
    r.defense=growth(e.defense,xp/250,100+xp/25);
    r.low=growth(e.low,1,damage);
    r.high=growth(e.high,2,damage);
    r.health=henchHealth(b,growth(e.health,0,damage));
    r.speed=std::min(99,growth(e.speed,xp/1000,100+xp/50)+std::max(0,e.tactics));
    if (s.extra && e.spells>0) r.bonusCasts=std::max(0,e.knowledge-1)/s.extra;
    r.bonusDamage=std::max(0,e.power-1)*s.magic;
    r.guards=s.guards && n.unit==creature::santaGremlin ? std::min(1000000,r.level) : 1;
    std::string info;
    if (s.ranks) {
        const auto curve=rankCurve(n.unit,e.tier);
        r.stackXP=bounded(int64_t(n.stackXP)*(e.human ? 1 : e.difficulty+1),curve.maximum+curve.reserve);
        info+="\nRank "+to_string(e.rank);
        if (s.banners)
            info+=std::string("   Banner ")+(n.banner<0 ? "None" : banners[n.banner]);
    }
    if (n.status==Fallen) info+="\n{Fallen}";
    if (e.offer) info+="\n\nChoose a new Henchman?";
    label(r.hint,"Henchman level "+to_string(r.level));
    label(r.revive,"Revive your level "+to_string(r.level)+" Henchman for "+to_string(r.price)+" gold?");
    std::snprintf(r.info,sizeof r.info,
        "{Henchman level %d}\nExperience %d   Battle %d   Bonus %d\n%d per level   %d to next level\n"
        "Attack %d   Defense %d   Health %d\nDamage %d-%d   Speed %d%s",
        r.level,xp,n.experience,xp-n.experience,rate,rate-xp%rate,
        e.attack+r.attack,e.defense+r.defense,e.health+r.health,e.low+r.low,e.high+r.high,
        e.speed+r.speed,info.c_str());
}

void reward(const Book& b,const HenchReward& e,HenchRewardResult& r)
{
    const auto& s=e.settings;
    auto& n=r.npc;
    if (n.unit<0) return;
    if (!e.alive) {
        n.status=Fallen;
        if (s.ranks) n.stackXP=0;
        return;
    }
    if (n.status!=Active || (s.enhanced && e.gain<=0)) return;
    const int award=s.enhanced && s.battlePercent ? b.measure(henchProfile(b),Metric::Reward,e.gain) : 0;
    const int64_t share=int64_t(award)*s.battlePercent/100;
    const int xp=std::clamp(bounded(s.base+b.roll(0,s.random)+share+e.level*s.perLevel),s.minimum,s.maximum);
    n.experience=bounded(int64_t(n.experience)+int64_t(xp)*(e.human ? 100 : s.ai)/100);
    if (!s.ranks) return;
    const auto curve=rankCurve(n.unit,e.tier);
    const int gain=n.unit==creature::skeleton || n.unit==creature::skeletonWarrior ? e.gain/2 : e.gain;
    int points=std::min(curve.maximum*curve.rate/100,gain);
    if (s.banners && n.banner==5) points+=points/2;
    n.stackXP=std::min(curve.maximum+curve.reserve,n.stackXP+points);
}

void prepare(const Book& b,const BattlePrepare& e,BattlePrepareResult& r)
{
    // Strategic estimates skip the deployment and survival of both
    // individuals. Use headless tactical combat for computer-led armies.
    if (e.stage==2 && !e.leftHuman && !e.rightHuman && !e.shortcut && e.armies &&
        (e.attacker>=0 || e.defender>=0)) r.route=1;
    if (e.stage==4 || e.stage==5) persuade(b,e,r);
}
}

void companions(Book& b)
{
    for (const char* key:{"commanders","hire_commanders","commander_class","enhanced_commanders","officers"}) {
        b.system(key);
        b.metrics(key,{Metric::Cost,Metric::Reward,Metric::Health,Metric::Power});
    }
    if (commandersActive(b))
        b.system(commanderProfile(b),commanderRules,recruit,promote,numbers,button,openSheet,prepare,deploy,settle,stone);
    b.system("six_commander_skills");
    b.metrics("six_commander_skills",{Metric::Limit});
    b.system("commander_gear",assignGear,describeGear,equip);
    b.system("commander_sanctuary",sanctuary);
    b.metrics("commander_sanctuary",{Metric::Cost});
    b.system("commander_witch_huts",lessonHint,teach);
    b.system("henchmen");
    b.metrics("henchmen",{Metric::Cost,Metric::Health,Metric::Limit});
    for (const char* key:{"enhanced_henchmen","henchman_settings"}) {
        b.system(key);
        b.metrics(key,{Metric::Cost,Metric::Health,Metric::Limit,Metric::Reward});
    }
    const char* hench=henchProfile(b);
    b.system(hench,henchRules,henchTexts,enroll,henchStats,reward);
    if (b.has(hench) && !commandersActive(b)) b.add(hench,prepare);
}
}
