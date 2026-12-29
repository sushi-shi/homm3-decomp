#include "book.h"
#include <climits>

namespace Era::Native {
namespace {
using std::to_string;

// Equipment and purchase records use this order. The creature roster has a
// different order and the catapult is never offered for sale.
enum Machine { Ballista, Cart, Tent, Catapult };
constexpr int proficiencies[]{skill::ballistics, skill::artillery, skill::firstAid};

bool member(int id)
{
    return id==skill::ballistics || id==skill::artillery || id==skill::firstAid;
}

void warfare(const Book&, const Warfare& e, WarfareResult& r)
{
    enum { Initialize, Set, Cycle, Choose };
    r.level=e.change==Set ? e.level : *std::max_element(e.mastery,e.mastery+3);
    int icon=member(e.current) ? e.current : int(skill::artillery);
    if (e.change==Choose && member(e.skill)) icon=e.skill;
    if (e.change==Cycle)
        icon=icon==skill::artillery ? skill::firstAid :
             icon==skill::firstAid ? skill::ballistics : skill::artillery;
    r.representative=r.level ? icon : -1;
}

void warfareOffer(const Book&, const HeroLevel& e, HeroLevelResult& r)
{
    constexpr int Enter=5, WarfareChoice=7;
    if (e.phase!=Enter) return;
    r.action=WarfareChoice;
    r.representative=e.representative;
    if (member(r.representative)) return;
    r.representative=skill::artillery;
    if (e.forbidden[skill::artillery])
        for (int id:proficiencies)
            if (!e.forbidden[id]) {
                r.representative=id;
                break;
            }
}

void warfareText(const Book&, const WarfareText&, WarfareTextResult& r)
{
    label(r.text,"{Warfare}\n\nArtillery, Ballistics and First Aid share one rank and one skill slot. "
        "Improving or forgetting any of them affects all three. Choose which icon to display.");
}

void skillName(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind==2 && !e.rank && member(e.id)) label(r.text,"Warfare");
}

void repairText(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind==2 && e.rank && member(e.id))
        label(r.text,std::string(r.text)+"\nReduces the price and travel time of field repairs after victory.");
}

// Final settlement takes a new snapshot for every offer. A declined or
// unaffordable repair still leaves the other machines eligible.
void repairs(const Book& b, const BattleReward& e, BattleRewardResult& r)
{
    if (e.stage!=0 || e.winner<0 || unsigned(e.step)>=4 || (e.human && !e.interactive)) return;
    const bool specialist=(e.ability==0 && member(e.subject)) ||
        ((e.ability==1 || e.ability==4) && e.subject>=creature::catapult && e.subject<=creature::ammoCart);
    const int points=e.siege+e.artillery+e.aid+specialist;
    if (points<=0) return;
    constexpr int order[]{Catapult,Ballista,Cart,Tent};
    r.more=e.step<3;
    const int slot=order[e.step];
    const auto& machine=e.machines[slot];
    if (!machine.lost || machine.cost<0) return;
    const int fee=b.measure("field_repairs",Metric::Cost,machine.cost,points);
    if (fee>e.wallet.resources[resource::gold]) return;
    r.equip=1;
    r.slot=slot;
    r.time=b.measure("field_repairs",Metric::Duration,200,points);
    r.payment.change[resource::gold]=-fee;
    if (e.interactive) {
        r.offer=1;
        label(r.prompt,std::string(e.hero)+" can repair the "+b.name(thingUnit,machine.unit)+
            " for "+to_string(fee)+" gold and "+to_string(r.time)+" movement points. Proceed?");
    }
}

void capture(const Book&, const Scenario&, ScenarioResult& r) { r.captureMachines=1; }

void discard(const Book& b, const HeroCommand& e, HeroCommandResult& r)
{
    constexpr int HeroSheet=0, EquipmentControl=4, Start=0, Accept=1, Confirm=3, ConsumeItem=11;
    const ArtifactControl& a=e.artifact;
    if (e.view!=HeroSheet || e.control!=EquipmentControl || !e.down || e.right || !e.ctrl || e.shift || e.alt ||
        e.owner<0 || e.viewer!=e.owner || a.packed || a.machines<=0 ||
        (e.phase!=Start && e.phase!=Accept)) return;
    // The equipment service has already checked that this installed item
    // belongs to the clicked slot. The object held on the cursor is separate.
    r.use.slot=e.slot;
    r.use.gain=ItemGainDiscard;
    r.use.amount=a.machines;
    r.action=e.phase==Start ? Confirm : ConsumeItem;
    if (e.phase==Start)
        label(r.prompt,"Discard "+b.name(thingArtifact,a.item)+" (quantity "+to_string(a.machines)+")?");
}

void artilleryText(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind==1 && e.id==item::ballista)
        label(r.text,"{Ballista}\n\nA hero with Artillery can fire one opening shot. "
            "It targets the most valuable projected casualties and deals damage multiplied by Artillery rank.");
}

// All seven lines reserve against the same purse. The host has combined
// compatible residents on a copy, keeping trained groups in their own slots.
void recruit(const Book&, const BulkOrder& e, BulkOrderResult& r)
{
    static constexpr const char* names[]{"wood","mercury","ore","sulfur","crystal","gems","gold"};
    int free=0, spent[7]{};
    std::map<int,int> present;
    for (const auto& t:e.troops) {
        if (t.unit<0 || t.count<=0) ++free;
        else present.emplace(t.unit,t.count);
    }
    bool stock=false, room=false;
    std::string list;
    for (int tier=6; tier>=0; --tier) {
        const auto& line=e.lines[tier];
        if (line.unit<0 || line.stock<=0) continue;
        stock=true;
        const auto found=present.find(line.unit);
        const bool merge=found!=present.end();
        const int space=merge ? INT_MAX-found->second : free ? INT_MAX : 0;
        room|=space>0;
        int n=std::min(space,line.stock);
        for (int i=0;i<7;++i)
            if (line.cost[i]>0) n=std::min(n,(std::max(0,e.funds[i])-spent[i])/line.cost[i]);
        if (n<=0) {
            list+="\n"+std::string(line.many)+(space ? " (cannot afford)" : " (no room)");
            continue;
        }
        if (!merge) --free;
        present[line.unit]+=n;
        r.purchase[tier]=n;
        list+="\n"+to_string(n)+" "+(n==1 ? line.one : line.many);
        for (int i=0;i<7;++i) spent[i]+=n*line.cost[i];
    }
    const std::string town="{"+std::string(e.town)+"}\n\n";
    if (std::none_of(r.purchase,r.purchase+7,[](int n){ return n>0; })) {
        label(r.notice,town+(!stock ? "No troops available." :
            !room ? "No room for new troops." : "Insufficient resources."));
        return;
    }
    std::string price;
    for (int i=6;i>=0;--i)
        if (spent[i]) {
            if (!price.empty()) price+=", ";
            price+=to_string(spent[i])+" "+names[i];
            if (i!=resource::gold) r.picture=i;
        }
    label(r.ask,town+"Recruit defenders for "+(price.empty() ? "free" : price)+"?\n"+list);
}

void recruitHint(const Book&, const TownNote& e, TownNoteResult& r)
{
    if (e.kind==3) label(r.message,"Buy all affordable troops");
}

void supply(const Book&, const Scenario&, ScenarioResult& r) { r.upgradedTent=1; }
void workshops(const Book&, const MachineRules&, MachineRulesResult& r) { r.levels=1; }

void inventory(const Book&, const MachineRules&, MachineRulesResult& r)
{
    r.numbers=1;
    r.prices[Ballista]=1500;
    r.prices[Cart]=r.prices[Tent]=750;
}

void field(const Book& b, const MachineRules&, MachineRulesResult& r)
{
    r.field=1;
    r.cartMovement=10;
    r.extraLimit=1;
    if (!b.has("machine_stock"))
        std::fill(r.prices,r.prices+3,b.measure("field_artillery",Metric::Cost,0));
}

void weapons(const Book&, const Creature& e, CreatureResult& r)
{
    if (e.id==creature::ballista) {
        r.minDamage=4;
        r.maxDamage=6;
    }
    if (e.id==creature::ammoCart || e.id==creature::firstAidTent) r.hitPoints=150;
}

void fieldText(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind!=0) return;
    if (e.id==creature::catapult) label(r.text,"Attacks walls in a siege. Can crush a soldier in the field.");
    if (e.id==creature::firstAidTent) label(r.text,"Heals wounds and revives casualties in surviving groups.");
    if (e.id==creature::ammoCart) label(r.text,"Supplies ammunition and returns 10 movement points per step on land.");
}

void reserve(const StockOrder& e, StockOrderResult& r, int slot)
{
    const StockOffer& offer=e.offers[slot];
    if (!offer.built) return;
    int count=std::min(offer.room,offer.stock);
    for (int i=0;i<7;++i) {
        if (!offer.price[i]) continue;
        const int funds=std::max(0,e.wallet.resources[i])+r.payment.change[i];
        count=std::min(count,funds/offer.price[i]);
    }
    if (e.human) {
        if (offer.selected>count) return;
        count=offer.selected;
    }
    if (count<=0) return;
    r.quantities[slot]=count;
    for (int i=0;i<7;++i) r.payment.change[i]-=count*offer.price[i];
}

void order(const Book& b, const StockOrder& e, StockOrderResult& r)
{
    if (e.phase==OrderPhaseWeekly || e.phase==OrderPhaseFounded) {
        r.action=OrderActionRefill;
        for (const auto& offer:e.offers) {
            if (offer.counter==OrderCounterNone) continue;
            int& n=r.quantities[offer.machine];
            if (e.phase==OrderPhaseFounded || !offer.built) {
                n=1;
                continue;
            }
            // Town stock carries forward. Factories receive a fresh batch.
            const int stock=offer.counter==OrderCounterFactory || e.day==1 ? 0 : offer.stock;
            const int limit=b.measure("machine_stock",Metric::Limit,SHRT_MAX,0,0,1,SHRT_MAX);
            n=b.measure("machine_stock",Metric::Growth,stock,0,0,0,limit);
        }
        return;
    }
    if (e.phase==OrderPhaseMorning || e.hero<0 || (e.town>=0 && e.owner!=e.wallet.player)) return;
    if (e.phase==OrderPhaseEvening && (e.day%3 || (e.garrison && e.visitor))) return;
    if (e.human && e.step==OrderStepOpen) {
        r.action=OrderActionBrowse;
        return;
    }
    // Even an empty purchase consumes the visit. The unstocked standard
    // recruitment path must never sell an extra machine.
    r.action=OrderActionDeliver;
    if (e.town<0) {
        for (int i:{Tent,Ballista,Cart}) reserve(e,r,i);
    } else if (e.slot>=0) {
        reserve(e,r,e.slot);
    } else {
        const int first=e.phase==OrderPhaseVisit ? OrderCounterSmithy : OrderCounterYard;
        for (int pass=0;pass<2;++pass)
            for (const auto& offer:e.offers)
                if ((offer.counter!=first)==pass) reserve(e,r,offer.machine);
    }
}

// A level-one machine starts at full strength. Combat, the workshop
// quote and the hero's equipment panel use the same percentage.
int efficiency(const Book& b, int rank, int level)
{
    return b.measure("machine_upgrades",Metric::Power,100,rank,level,100,INT_MAX/4);
}

int health(const Book& b, int machine, int level, int hero, int rank)
{
    switch (machine) {
    case Ballista: return 200+level*50;
    case Cart: return 90+level*10;
    case Tent: return 125+level*25;
    default: return b.has("field_artillery") ? 250 :
        b.measure("machine_upgrades",Metric::Health,450,rank,hero,1);
    }
}

int ammunition(const Book& b, int rank)
{
    return b.has("machine_upgrades") && rank ? 1<<rank : 24;
}

std::string strength(const Book& b, int machine, int level, int hero, int rank)
{
    std::string text=to_string(health(b,machine,level,hero,rank))+" HP. ";
    switch (machine) {
    case Ballista:
        text+=to_string(efficiency(b,rank,level))+"% damage.";
        if (rank) text+=" Reduces enemy speed by "+to_string(rank)+".";
        break;
    case Cart:
        text+="Restores "+to_string(level)+" mana each round.";
        break;
    case Tent:
        text+=to_string(efficiency(b,rank,level))+"% healing. Can revive fallen soldiers.";
        break;
    case Catapult:
        if (!rank) return "Targets walls in a siege. Learn Ballistics for open battles.";
        text+=to_string(ammunition(b,rank))+" shots in the field. Sets the target on fire.";
        break;
    }
    return text;
}

int upgradePrice(const StockOffer& offer, int nextLevel)
{
    static constexpr int divisor[]{5,4,3};
    return int(std::min<int64_t>(INT_MAX,int64_t(offer.price[resource::gold])*nextLevel/divisor[offer.machine]));
}

void improve(const Book& b, const StockOrder& e, StockOrderResult& r)
{
    if (e.town<0 || e.owner!=e.wallet.player || e.hero<0) return;
    int left=std::max(0,3-e.used);
    const int gold=e.wallet.resources[resource::gold];
    if (!e.human) {
        if (e.phase!=OrderPhaseVisit && e.phase!=OrderPhaseMorning && e.phase!=OrderPhaseClick) return;
        for (const auto& offer:e.offers) {
            if (!offer.built || !offer.owned || (e.slot>=0 && e.slot!=offer.machine)) continue;
            int& n=r.quantities[offer.machine];
            while (left && offer.level+n<e.heroLevel) {
                const int price=upgradePrice(offer,offer.level+n+1);
                if (price>gold-r.cost) break;
                r.cost+=price;
                ++n;
                --left;
            }
        }
        if (left<3-e.used) {
            r.action=OrderActionImprove;
            r.payment.change[resource::gold]=-r.cost;
        }
        return;
    }
    if (e.phase!=OrderPhaseClick || e.slot<0) return;
    const StockOffer& offer=e.offers[e.slot];
    if (!offer.built || !offer.owned) return;
    r.action=OrderActionImprove;
    const int level=offer.level+1;
    r.cost=upgradePrice(offer,level);
    std::string reason;
    if (!left) reason="The town has used all three upgrades today.";
    else if (level>e.heroLevel) reason="The machine has reached the hero's level.";
    else if (gold<r.cost) reason="Insufficient gold.";
    if (reason.empty()) {
        r.payment.change[resource::gold]=-r.cost;
        r.quantities[e.slot]=1;
    } else if (e.step==OrderStepRepeatOffer) return;
    const std::string next="Level "+to_string(level)+" "+offer.title;
    label(r.item,next);
    label(r.details,next+"\n\n"+strength(b,e.slot,level,e.heroLevel,offer.skill));
    label(r.text,"{"+std::string(offer.building)+"}\n\nUpgrade "+e.name+"'s "+offer.title+
        " to level "+to_string(level)+" for "+to_string(r.cost)+" gold?\n\n"+
        (reason.empty() ? std::string(r.details)+"\n"+to_string(left)+" upgrades remaining today." : reason));
}

void note(const Book& b, const MachineNote& e, MachineNoteResult& r)
{
    enum { Hint, Popup, Question, Stack };
    const int level=e.machine==Catapult ? e.skill : e.level;
    const std::string title=std::string(e.title)+" - level "+to_string(level);
    if (e.kind==Hint) {
        label(r.text,title);
    } else if (e.kind==Question) {
        label(r.text,title+"\n\n"+(e.disabled ? "Deploy " : "Leave behind ")+e.name+"'s "+e.title+" in battle?");
    } else {
        std::string text=e.kind==Popup ? title+"\n\n" : *e.old ? std::string(e.old)+"\n" : "";
        text+=strength(b,e.machine,e.level,e.heroLevel,e.skill);
        if (e.kind==Stack && e.machine==Cart) text+=" Restores up to "+to_string(e.mana)+" mana.";
        label(r.text,text);
    }
}

void quantities(const Book&, const MachineNumber& e, MachineNumberResult& r)
{
    if (e.bank) return;
    const int extra=e.crowd>0 ? std::max(1,e.crowd/750) : std::max(0,e.owned-1);
    r.count=e.amount+std::min(extra,INT_MAX-e.amount);
}

void counts(const Book&, const MachineCount& e, MachineCountResult& r)
{
    label(r.text,std::string(e.name)+(e.kind ? "'s war machines" : " has "+to_string(e.count)+" "+e.title+"."));
}

// One field deployment owns both profiles. An existing formation keeps its
// troops and original casualty limit. A new one uses the hero's Ballistics.
void stack(const Book& b, const MachineStack& e, MachineStackResult& r)
{
    if (e.away) return;
    const bool enhanced=b.has("field_artillery");
    if (e.machine==Catapult) {
        if (!e.amount && !e.skill) return;
        if (!e.amount) r.full=r.count=enhanced ? e.skill : 1;
        r.low=5;
        r.high=enhanced ? std::max(5,10+e.attack+e.defense) : 200;
        r.shots=ammunition(b,e.skill);
        if (enhanced && e.trained) {
            r.noRange=1;
            r.penetration=50;
        }
    } else if (b.has("machine_upgrades")) {
        if (e.machine==Ballista) r.damagePercent=efficiency(b,e.skill,e.owned);
        if (e.machine==Cart) r.mana=e.owned;
    } else return;
    r.health=health(b,e.machine,e.owned,e.level,e.skill);
}

void critical(const Book& b, const MachineHit& e, MachineHitResult& r)
{
    if (e.machine!=Catapult || e.targets<2) return;
    // The existing one-in-200 draw is worth 50 basis points per step.
    const int base=int(std::clamp<int64_t>(int64_t(e.count)*50,0,10000));
    const int chance=b.measure("field_artillery",Metric::Chance,base,0,e.level);
    if (chance && b.roll(1,200)*50<=chance) {
        r.slain=1;
        label(r.note,"Critical hit! The catapult crushes an enemy.");
    }
}

void aftermath(const Book& b, const MachineDone& e, MachineDoneResult& r)
{
    if (e.machine==Catapult) r.fireball=1;
    if (e.machine==Ballista && e.skill>0 && e.speed>1) {
        r.speed=std::max(1,e.speed-e.skill);
        label(r.note,b.name(e.count==1 ? thingUnit : thingUnits,e.unit)+(e.count==1 ? " slows down!" : " slow down!"));
    }
}

int bounded(int64_t n)
{
    return int(std::clamp<int64_t>(n,0,INT_MAX));
}

// Resolve once at the start of the actual tent turn. The combat manager
// retains this exact roll through target inspection and hero spellcasting.
void treatment(const Book& b, const BattleAction& e, BattleActionResult& r)
{
    constexpr int Order=1, Turn=5, Melee=6, Cancel=1;
    if (e.actor.unit!=creature::firstAidTent || e.actor.count<=0 || e.battle.placement) return;
    const bool stocked=b.has("machine_stock");
    if (e.stage==Order && e.order==Melee && stocked) r.command=Cancel;
    if (e.stage!=Turn) return;
    const BattleAid& aid=e.aid;
    const int64_t n=e.actor.count;
    const int rank=std::clamp(aid.skill,0,3);
    int64_t fixed=0, low=0, high=0, roll=0;
    if (b.has("machine_upgrades") && aid.owned>0) {
        const int power=(rank+1)*efficiency(b,rank,aid.owned)/4;
        fixed+=power+(n-1)*power/10;
    }
    if (b.has("field_artillery") && aid.wounded) {
        const int defense=std::max(0,aid.defense);
        fixed+=n*defense;
        low+=n*(rank+1);
        high+=25*n*(rank+1);
        // Keep the distribution of ordinary groups. Sample very large
        // armies the same way regular attacks estimate their total damage.
        const int sample=int(std::min<int64_t>(n,10));
        int sum=0;
        for (int i=0;i<sample;++i) sum+=b.roll(1,25);
        roll+=n*(rank+1)*sum/sample;
    }
    if (stocked) {
        const int bonus=aid.specialist ?
            b.measure("machine_stock",Metric::Power,0,0,aid.level,0,INT_MAX-100) : 0;
        const int least=std::max(1,bounded(n*(rank+1+bonus)));
        const int most=std::max(least,bounded(n*((rank+1)*25+bonus)));
        low+=least;
        high+=most;
        roll+=b.roll(least,most);
    }
    if (!fixed && !roll) return;
    r.prepare=1;
    auto& care=r.treatment;
    care=e.treatment;
    care.power=bounded(care.power+fixed+roll);
    care.low=bounded(care.low+fixed+low);
    care.high=bounded(care.high+fixed+high);
    if (stocked) care.machines=1;
}

std::string range(int low, int high)
{
    return low==high ? to_string(low) : to_string(low)+"-"+to_string(high);
}

void healing(const Book&, const TentNote& e, TentNoteResult& r)
{
    label(r.text,"Heal "+range(e.low,e.high)+" HP. Revive "+range(e.few,e.many)+".");
}
}

void machines(Book& b)
{
    b.system("warfare",warfare,warfareOffer,warfareText,skillName);
    b.system("field_repairs",repairs,repairText);
    b.metrics("field_repairs",{Metric::Cost,Metric::Duration});
    b.system("machine_capture",capture,discard);
    b.system("opening_artillery",artilleryText);
    b.system("buy_all",recruit,recruitHint);
    // Buy equipment first. The next order sees actual deliveries and
    // remaining funds, including when a computer visits both counters.
    b.system("machine_stock",supply,inventory,order,quantities,counts);
    b.metrics("machine_stock",{Metric::Growth,Metric::Limit,Metric::Power});
    b.system("machine_upgrades",workshops,improve,note,aftermath);
    b.metrics("machine_upgrades",{Metric::Power,Metric::Health});
    b.system("field_artillery",field,weapons,fieldText,critical);
    b.metrics("field_artillery",{Metric::Cost,Metric::Chance});
    const char* profile=b.has("machine_upgrades") ? "machine_upgrades" :
                        b.has("field_artillery") ? "field_artillery" : nullptr;
    if (profile) b.add(profile,stack);
    if (!profile && b.has("machine_stock")) profile="machine_stock";
    if (profile) {
        b.add(profile,treatment);
        b.add(profile,healing);
    }
}
}
