#include "book.h"
#include "../../include/Game/adventureobjecttype.h"

namespace Era::Native {
namespace {
enum Find { None, Mana, Resource, Recruits, Morale, Luck, Experience, Movement, Sight, Patrol, Camp };
enum Award { Empty, Primary, Secondary, Spell, Goods, Relic };
enum Action { Pass, Inspect, Reveal, Visit };
constexpr int warehouse=142;

void backdrop(const Book&,const Battlefield& e,BattlefieldResult& r)
{
    if (e.quick || e.siege || e.object==TOWN || unsigned(e.terrain)>=9 || (e.terrain==8 && e.opponent))
        return;
    const int kind=e.opponent ? HERO : e.object;
    static constexpr const char* ground[]={"","Magi","Curs","Holy","Evil","Clov","Luci","Fier","","Clou"};
    if (kind==DRAGON_CITY) label(r.stem,"BnUt");
    else if (kind==CREATURE_BANK) label(r.stem,"BnNg");
    else if (kind==SEPULCHER) label(r.stem,"BnCr");
    else if (kind==MINE && e.subtype==7) label(r.stem,"GrMn");
    else if (unsigned(e.magic)<10 && *ground[e.magic]) label(r.stem,ground[e.magic]);
    else label(r.stem,"Gr"+std::to_string(e.terrain));
}
void variant(const Book&,const Backdrop& e,BackdropResult& r)
{
    if (e.variants>0) r.index=int(unsigned(e.tile)%unsigned(e.variants));
}

// The caller commits this step before executing the next one. Route
// evaluation and previews never spend a ticket.
void find(const Book& game,const ScoutLand& e,ScoutLandResult& r)
{
    if (!e.open || e.rank<=0) return;
    const int chance=game.measure("trail_finds",Metric::Chance,0,std::min(e.rank,3));
    if (!chance) return;
    // Keep the stock 1-in-1200, 800 and 600 dice per outcome. Other
    // rates may need a separate ticket to give the twelve finds equal odds.
    int n;
    if (chance>=4 && 120000%chance==0) {
        n=game.roll(1,120000/chance);
        if (n>12) return;
    } else {
        if (game.roll(1,10000)>chance) return;
        n=game.roll(1,12);
    }
    if (!e.human && n>10) return;
    std::string text=e.hero;
    switch (n) {
    case 1:
        r.find=Mana; r.amount=20; text+=" finds a spring of magic."; break;
    case 2:
        r.find=Resource; r.kind=resource::gold; r.amount=game.roll(1,25)*100;
        text+=" discovers a buried purse."; break;
    case 3: case 4:
        r.find=Resource; r.kind=game.roll(0,5);
        r.amount=game.roll(1,3)+(n==4?3:0);
        if (r.kind==resource::ore || r.kind==resource::wood) r.amount*=2;
        text+=" recovers supplies from an abandoned cart."; break;
    case 5: r.find=Recruits; return;
    case 6: r.find=Morale; r.amount=1; text+="'s scouts bring back good news."; break;
    case 7: r.find=Luck; r.amount=1; text+=" finds a four-leaf clover."; break;
    case 8: r.find=Experience; r.amount=(e.level+game.roll(0,20))*50; text+=" discovers an old field manual."; break;
    case 9: r.find=Movement; r.amount=400; text+=" discovers a shortcut."; break;
    case 10: r.find=Sight; r.amount=16+3*e.rank; text+=" finds a lookout point."; break;
    case 11: r.find=Patrol; return;
    case 12: r.find=Camp; return;
    }
    label(r.notice,text);
}
void stray(const Book& game,const Stray& e,StrayResult& r)
{
    const int tier=e.week<2 ? 2 : e.week<3 ? 5 : 6;
    const int ceiling=e.fight[creature::bloodDragon]>0 ? e.fight[creature::bloodDragon] : 12000;
    std::vector<int> candidates;
    for (int i=0;i<197;++i) {
        if ((i>=122 && i<=128 && !(i&1)) || (i>=creature::catapult && i<=creature::arrowTowers) ||
            (i>=creature::emissaryOfWar && i<=creature::emissaryOfLore) ||
            (i>=creature::paladinA && i<=creature::astralSpiritD)) continue;
        if (e.high[i]>0 && e.tier[i]>=0 && e.tier[i]<=tier && e.fight[i]>0 && e.fight[i]<ceiling)
            candidates.push_back(i);
    }
    if (!candidates.empty()) r.unit=candidates[game.roll(0,int(candidates.size())-1)];
}
void meeting(const Book&,const ScoutBand& e,ScoutBandResult& r)
{
    if (e.count<=0) return;
    const std::string group=std::to_string(e.count)+" "+(e.count==1 ? e.singular : e.plural);
    if (e.find==Recruits) label(r.notice,std::string(e.hero)+" meets "+group+" looking for work.");
    else if (e.find==Patrol) label(r.notice,"A patrol of "+group+" is passing by. Challenge them?");
    else label(r.notice,"Scouts report a camp with "+group+". Attack?");
}

int extra(const Book& b,int id,int level,int mastery)
{
    if (mastery<2) return 0;
    return b.measure("treasure_sense",Metric::Reward,0,mastery,level,0,32767,priceOf(id));
}
void enrich(const Book& b,const AdventureQuote& e,AdventureQuoteResult& r)
{
    if (e.sorcery<2) return;
    const auto& g=e.goods;
    if (g.quantity>=g.limit) return;
    if (g.kind==GoodsChest) r.increase=std::min(g.limit-g.quantity,e.sorcery-1);
    else if (g.kind==GoodsPile) {
        r.increase=std::min(g.limit-g.quantity,extra(b,g.resource,e.visit.level,e.sorcery));
        if (r.increase && e.notices && e.visit.human)
            label(r.notice,"Sorcery reveals "+std::to_string(int64_t(r.increase)*g.unit)+" more "+e.name+".");
    }
}

void inspect(const Book& b,const AdventureLook& e,AdventureLookResult& r)
{
    if (e.phase!=LookInspect || !e.visible || !e.sameLevel || e.mastery<=0) return;
    const int reach=b.measure("treasure_sense",Metric::Limit,0,e.mastery,e.level,0,1000);
    if (e.distanceSquared>=reach*reach) return;
    switch (e.object) {
    case SHRINE1: case SHRINE2: case SHRINE3: case WITCH_HUT: case TREE_OF_KNOWLEDGE:
    case CREATURE_BANK: case SEPULCHER: case DRAGON_CITY: case DERELICT_SHIP: case SHIPWRECK: case UNIVERSITY:
        r.action=Reveal;
        return;
    case TRAINING_GROUNDS: case POWER_SCHOOL: case GARDEN_OF_REVELATION:
    case MYSTICAL_GARDEN: case WATER_WHEEL: case WINDMILL: case warehouse: {
        r.seen=e.object==MYSTICAL_GARDEN && e.amount<=0 && e.human;
        if (e.amount<=0 && (!e.flagged || e.mine)) return;
        if (e.mastery>=3) {
            r.action=Visit;
            if (e.flagged) r.radius=3;
            if (!e.human) { r.movement=1; return; }
            label(r.prompt,std::string("Visit ")+e.name+" from here?");
        } else {
            if (!e.human) return;
            r.action=Inspect;
            label(r.prompt,e.name);
        }
        if (e.amount>0) r.pictures[0]={e.item,e.amount};
        return;
    }
    }
    if (!e.human) return;
    std::string message=*e.name ? e.name : "Scouts' report";
    constexpr int artifact=8, spell=9, experience=17, secondary=20, primary=31;
    const int gold=resource::gold;
    switch (e.object) {
    case SIGN: case OCEAN_BOTTLE:
        message=*e.text ? e.text : "The message is blank.";
        break;
    case FLOTSAM:
        if (e.amount==1) r.pictures[0]={resource::wood,5};
        else if (e.amount==2 || e.amount==3) {
            r.pictures[0]={resource::wood,5*(e.amount-1)};
            r.pictures[1]={gold,100*(e.amount-1)};
        } else message+=" is empty.";
        break;
    case TREASURE_CHEST:
        if (e.award==Relic) r.pictures[0]={artifact,e.item};
        else if (e.award==Goods && e.amount>500) {
            r.pictures[0]={gold,e.amount};
            r.pictures[1]={experience,e.amount-500};
        } else return;
        break;
    case RESOURCE: case CAMPFIRE: case ARTIFACT: case SPELL_SCROLL: case SCHOLAR:
    case PYRAMID: case SHIPWRECK_SURVIVOR: case SEA_CHEST: case WAGON: case DEAD_GUY:
    case LEAN_TO: case WARRIOR_TOMB:
        if (e.object==PYRAMID && e.subtype!=0) return;
        if (e.award==Primary) r.pictures[0]={primary+e.item,1};
        else if (e.award==Secondary) r.pictures[0]={secondary,e.item*3+3+(e.rank<3 ? e.rank : 0)};
        else if (e.award==Spell) {
            r.pictures[0]={spell,e.item};
            if (*e.label) message+="\n"+std::string(e.label)+(e.known?" (known)":"");
        } else if (e.award==Goods) {
            const int scale=e.item==gold && e.object==RESOURCE ? 100 : 1;
            const int added=e.object==RESOURCE ? extra(b,e.item,e.level,e.mastery) : 0;
            r.pictures[0]={e.item,int(std::min<int64_t>(INT_MAX,int64_t(e.amount)*scale))};
            if (added) message+="\nSorcery adds "+std::to_string(added*scale)+".";
            if (e.object==CAMPFIRE) r.pictures[1]={gold,e.amount*100};
        } else if (e.award==Relic) {
            r.pictures[0]={artifact,e.item};
            if (*e.text) message+="\n"+std::string(e.text);
            if (e.object==SEA_CHEST) r.pictures[1]={gold,1000};
        } else message+=" is empty.";
        break;
    default: return;
    }
    if (*e.guards) message+="\n\n"+std::string(e.guarded)+"\n"+e.guards;
    label(r.prompt,message);
    r.action=Inspect;
}
}

void travel(Book& b)
{
    b.system("battlefields",backdrop,variant);
    b.system("trail_finds",find,stray,meeting);
    b.metrics("trail_finds",{Metric::Chance});
    b.system("treasure_sense",inspect,enrich);
    b.metrics("treasure_sense",{Metric::Limit,Metric::Reward});
    b.priority("treasure_sense",onAdventureLook,550);
    b.priority("treasure_sense",onAdventureQuote,550);
}
}
