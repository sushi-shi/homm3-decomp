#include "book.h"
#include <climits>
#include <numeric>

namespace Era::Native {
namespace {
using std::string;
using std::to_string;

// Map object numbers in the game's adventure records.
namespace place {
enum {
    dwelling = 17, conflux = 20, cursedGround = 21, garrison = 33,
    lighthouse = 42, entrance = 43, passage = 45, magicPlains = 46, mine = 53,
    garden = 55, shipyard = 87, shrine1 = 88, shrine3 = 90, town = 98,
    university = 104, wheel = 109, mill = 112, hut = 113, warehouse = 142,
    antiMagicGarrison = 219, clover = 222, fog = 224, fire = 226, holyGround = 227,
    pools = 228, clouds = 229, rocks = 231
};
}

void restock(const Book& game, const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseDay || e.weekday != 1) return;
    if (e.subject == TurnSubjectSummary) r.walk = WalkMarkets;
    if (e.subject != TurnSubjectOffer) return;
    if (!e.offer.attempt) {
        const int minor = game.measure("artifact_market",Metric::Chance,0);
        // Reduce the odds so the stock draw still uses five outcomes.
        const int step = std::gcd(minor,10000);
        r.offer = game.roll(1,10000/step)*step > 10000-minor ? OfferOrderMinor : OfferOrderTreasure;
    } else if (e.offer.price > 0)
        r.offer = OfferOrderAccept;
}

void reserves(const Book& game, const MineReserve& e, MineReserveResult& r)
{
    const int depth = std::max(1,e.width/36) + (e.underground != 0);
    r.minimum = game.measure("finite_mines",Metric::Duration,0,depth,0,1,INT_MAX/2);
    r.maximum = r.minimum * 2;
}

void oreLeft(const Book&, const MineInfo& e, MineInfoResult& r)
{
    // Quote the stock at the current rate. Production modifiers (including
    // a seven-day boost) affect the quote, never the number of working days.
    int rate = e.resource == resource::gold ? 1000 :
               e.resource == resource::wood || e.resource == resource::ore ? 2 : 1;
    r.amount = int(std::min<int64_t>(INT_MAX,int64_t(rate)*std::max(0,e.remaining)));
}

void possession(const Book&, const Scenario&, ScenarioResult& r) { r.captureSites = 1; }

void harvest(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const HarvestView& stock = e.harvest;
    if (!stock.active) return;
    const int visitor = e.offer.visit.wallet.player;
    const bool claim = game.has("harvest_sites") && stock.owner != visitor &&
                       (stock.owner < 0 || stock.defeated || !stock.allied);
    if (!claim && !stock.cached) return;
    auto& order = r.options[0];
    order.id = r.pick = 1;
    order.change.harvest.owner = claim ? HarvestOwnerClaim : HarvestOwnerKeep;
    order.change.harvest.collect = stock.cached;
    // The ordinary visit takes regular resources. A cached bar replaces
    // the packed reward entirely, even if the visitor is just an ally.
    order.proceed = !stock.cached;
    r.mode = AdventureGive;
}

void deliveries(const Book&, const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseWeekly && e.phase != TurnPhaseDefeat) return;
    if (e.subject == TurnSubjectSummary) {
        r.walk = WalkObjects;
        for (int kind : {place::garden,place::wheel,place::mill,place::warehouse}) {
            const int index = r.objects.count++;
            r.objects.rows[index] = {kind,-1,0,index != 0};
        }
    } else if (e.subject == TurnSubjectObject && e.harvest.active && e.harvest.owner >= 0) {
        if (e.harvest.defeated)
            r.harvest.owner = HarvestOwnerRelease;
        else if (e.phase == TurnPhaseWeekly && e.harvest.amount > 0)
            r.harvest.collect = 1;
    }
}

void spoils(const Book& game, const TownClaim& e, TownClaimResult& r)
{
    if (e.former.player < 0 || e.incoming.player < 0 || e.incoming.player == e.former.player ||
        e.allied || e.gift || e.recapture || e.tyrant || e.hall <= 0) return;
    int total = 0;
    for (int i = 0; i < 4; ++i) total += (i+1)*e.halls[i];
    if (total < e.hall) return;
    // Keep fractional hall weights until the last division. Rounding
    // the town's share first can lose whole units of a scarce resource.
    const int weight = e.hall*10000;
    const int seized = e.human ? game.measure("treasury_spoils",Metric::Reward,weight,e.difficulty,0,0,weight)
                               : weight;
    for (int i = 0; i < 8; ++i) {
        const int room = INT_MAX - std::max(0,e.incoming.resources[i]);
        const int64_t share = int64_t(std::max(0,e.former.resources[i])) * seized / (total*10000);
        r.transfer.amount[i] = int(std::min<int64_t>(share,room));
        if (r.transfer.amount[i]) r.transfer.enabled = 1;
    }
    if (!r.transfer.enabled) return;
    r.transfer.to = e.incoming.player;
    if (e.human && e.visible)
        label(r.message,string("Your army has captured the treasury of ") + e.name + ".");
}

void found(const Book& game, const Tyrant& e, TyrantResult& r)
{
    if (e.towns <= 0 || e.limit <= 0) return;
    r.take = r.taverns = r.mines = r.unguarded = 1;
    r.heroes = game.measure("tyrant",Metric::Limit,0,e.difficulty,0,1,e.limit);
    const int holdings = e.difficulty + e.towns;
    r.resources.wood = r.resources.ore = game.measure("tyrant",Metric::Reward,5,holdings);
    r.resources.mercury = r.resources.sulfur = r.resources.crystal = r.resources.gems =
        game.measure("tyrant",Metric::Reward,3,holdings);
    r.resources.gold = game.measure("tyrant",Metric::Reward,10000,holdings);
    label(r.message,string("The ") + e.name + " Tyrant has united the neutral towns under one banner.");
}

enum TownNoteKind { Dwellings, Hall, Growth, Castle, Income };
void gifts(const Book&, const Scenario&, ScenarioResult& r) { r.transfers = 1; }

void marketHint(const Book&, const TownNote& e, TownNoteResult& r)
{
    if (e.kind == Income) label(r.message,"Click here to send resources or view other marketplace offers.");
}

void reserveIncome(const Book&, const TownIncome& e, TownIncomeResult& r)
{
    r.total = int(std::min<int64_t>(INT_MAX,int64_t(r.total)+e.reserve));
}

void projectHint(const Book&, const TownNote& e, TownNoteResult& r)
{
    if (e.kind == Dwellings) label(r.message,"Invest in an upgraded dwelling to increase its weekly growth.");
    if (e.kind == Hall) label(r.message,"Invest in the town's gold reserve to increase daily income.");
    if (e.kind == Growth) label(r.message,"\nTown investment +" + to_string(e.number));
}

int reserveGain(const Book& game)
{
    return game.measure("town_investment",Metric::Reward,0,0,0,1,1000000);
}

int increase(const Book& game, const ProjectTier& tier)
{
    const int ordinary = std::max(0,tier.growth-tier.weekBonus);
    return game.measure("town_investment",Metric::Growth,ordinary,0,0,1,10);
}

// Computer grants have their own odds. A day's permit is used only
// when there is a completed building with room for an improvement.
void subsidy(const Book& game, const TownProject& e, TownProjectResult& r)
{
    if (e.day <= 1 || !e.computer || e.locked) return;
    const int chance = game.measure("town_investment",Metric::Chance,0);
    const int income = chance/3;
    // Use one percentile roll for both grants. Resolve finer odds in
    // smaller steps if the policy uses fractions of a percent.
    const int step = std::gcd(100,std::gcd(chance,income));
    const int roll = game.roll(1,10000/step)*step;
    if (roll > chance) return;
    if (roll <= income) {
        if (!e.hall || e.reserve >= 1000000) return;
        r.slot = -1;
        r.increase = std::min(reserveGain(game),1000000-e.reserve);
    } else {
        const int slot = game.roll(0,6);
        const auto& t = e.tiers[slot];
        if (!t.built || t.issued >= 16000) return;
        r.slot = slot;
        r.increase = std::min(increase(game,t),16000-t.issued);
    }
    r.action = ProjectActionGrant;
}

void invest(const Book& game, const TownProject& e, TownProjectResult& r)
{
    if (e.step == ProjectStepDaily) {
        subsidy(game,e,r);
        return;
    }
    r.action = ProjectActionNotice;
    if (e.locked) {
        label(r.message,"This town has already completed an investment today.");
        return;
    }
    if (e.step == ProjectStepMenu) {
        for (const auto& t : e.tiers) {
            if (!t.built) continue;
            r.action = ProjectActionChoose;
            label(r.message,"Which upgraded dwelling should expand? The numbers show extra weekly production.");
            return;
        }
        label(r.message,"Build an upgraded dwelling before expanding production.");
        return;
    }
    const bool hall = e.step == ProjectStepHall;
    if (hall && !e.hall) {
        label(r.message,"Build a City Hall before investing in daily gold income.");
        return;
    }
    const auto& tier = e.tiers[hall ? 6 : e.slot];
    if (!hall && !tier.built) return;
    const int issued = hall ? e.reserve : tier.issued;
    const int room = (hall ? 1000000 : 16000)-issued;
    if (room <= 0) {
        label(r.message,"This building has reached its production limit.");
        return;
    }
    int rare = -1;
    for (int i : {resource::mercury,resource::sulfur,resource::crystal,resource::gems})
        if (tier.price[i] > 0) { rare = i; break; }
    r.slot = hall ? -1 : e.slot;
    const int gain = hall ? reserveGain(game) : increase(game,tier);
    r.increase = std::min(room,gain);
    if (hall) {
        static constexpr int defaults[] = {5,4,5,1,1,3,4,3,1};
        const int steps = game.measure("town_investment",Metric::Cost,0,issued/gain,0,1,INT_MAX/1000);
        r.cost[resource::gold] = 1000*steps;
        if (e.mithril) r.cost[resource::mithril] = steps;
        else {
            r.cost[resource::wood] = r.cost[resource::ore] = steps;
            r.cost[rare < 0 ? defaults[e.faction] : rare] = steps;
        }
    } else {
        const int multiple = 1+issued/gain;
        for (int i : {resource::wood,resource::ore})
            r.cost[i] = tier.price[i] < 5 ? 5*multiple : tier.price[i];
        // Prices read on a half-price day are already reduced.
        const int64_t factor = 5*gain;
        const int64_t gold = tier.price[resource::gold]*factor*multiple*(e.sale ? 2 : 1)/100*100;
        if (gold > INT_MAX || (rare >= 0 && tier.price[rare]*factor > INT_MAX)) {
            r.increase = 0;
            label(r.message,"This expansion exceeds the town's treasury limit.");
            return;
        }
        r.cost[resource::gold] = int(gold);
        if (rare >= 0) r.cost[rare] = int(tier.price[rare]*factor);
    }
    bool affordable = true;
    for (int i = 0; i < 8; ++i)
        if (r.cost[i] > 0 && r.cost[i] > e.wallet.resources[i]) affordable = false;
    string production = hall ? "daily gold income" : "weekly growth of " + game.name(thingUnits,tier.unit);
    string text = "Current extra " + production + " is " + to_string(issued) + ".\n\n";
    text += "This investment adds " + to_string(r.increase) + " to " + production + ".\n\n";
    text += affordable ? "Pay these resources?" : "You need more resources to invest.";
    label(r.message,text);
    if (affordable) r.action = ProjectActionBuy;
}

enum TeamPage { Start, Count, Team };
enum TeamAsk { Done, Pair, One, Some, Confirm };
void alliances(const Book&, const Alliances& e, AlliancesResult& r)
{
    static const char* const colors[] = {"Red","Blue","Tan","Green","Orange","Purple","Teal","Pink"};
    int free = 0;
    for (int i = 0; i < 8; ++i) {
        r.teams[i] = e.active[i] ? e.teams[i] : -1;
        if (e.active[i] && r.teams[i] < 0) ++free;
    }
    if (e.step == Start) {
        if (free < 2) return;
        r.ask = One;
        label(r.title,"How should the starting alliances be arranged?");
        label(r.options[0],"Keep the map's alliances");
        label(r.options[1],"Free for all");
        for (int i = 2; i < free; ++i)
            label(r.options[i],"Form " + to_string(i) + " teams");
        return;
    }
    if (e.step != Team || !e.answer) return;
    if (!e.round) {
        r.total = r.left = e.answer == 1 ? free : e.answer;
    } else {
        r.total = e.total;
        r.left = e.left;
        int marked = 0;
        for (int i = 0; i < 8; ++i)
            if (e.active[i] && r.teams[i] < 0 && (e.answer & (1 << i))) ++marked;
        if (marked && free-marked >= r.left-1) {
            for (int i = 0; i < 8; ++i)
                if (e.active[i] && r.teams[i] < 0 && (e.answer & (1 << i)))
                    r.teams[i] = r.total-r.left;
            free -= marked;
            --r.left;
        }
    }
    // Always leave a player for every remaining team. The last team
    // and a set of singleton teams have no choices left to make.
    if (r.left > 1 && free > r.left) {
        r.ask = Some;
        r.round = r.total-r.left+1;
        label(r.title,"Choose 1 to " + to_string(free-r.left+1) + " players for team " +
              to_string(r.round) + ". Leave all unchecked to keep the map's teams.");
        for (int i = 0; i < 8; ++i)
            if (e.active[i] && r.teams[i] < 0)
                label(r.options[i],string(colors[i]) + (e.human[i] ? " (human)" : " (computer)"));
        return;
    }
    int next = r.total-r.left;
    for (int i = 0; i < 8; ++i)
        if (e.active[i] && r.teams[i] < 0) {
            r.teams[i] = next;
            if (r.left > 1) ++next;
        }
    string summary;
    for (int team = 0; team < r.total; ++team) {
        summary += "Team " + to_string(team+1);
        bool first = true;
        for (int i = 0; i < 8; ++i) {
            if (r.teams[i] != team) continue;
            summary += first ? "   " : ", ";
            summary += colors[i];
            if (e.human[i]) summary += " (human)";
            first = false;
        }
        summary += "\n";
    }
    r.ask = Confirm;
    label(r.title,summary + "\nStart with these teams?");
}

void transfer(const Book&, const Transfer& e, TransferResult& r)
{
    if (e.owner != e.player) return;
    switch (e.object) {
    case place::garden: case place::mill: case place::wheel: case place::warehouse:
        if (!e.capture) return;
        break;
    case place::town: case place::mine: case place::lighthouse:
    case place::garrison: case place::antiMagicGarrison: case place::dwelling: case place::conflux:
        break;
    default: return;
    }
    r.allow = r.neutral = 1;
    label(r.neutralName,"Release to neutral");
    label(r.prompt,"Who should control this holding?");
    for (int i = 0; i < 8; ++i) r.recipient[i] = i != e.player && e.active[i];
    if (e.object != place::town) return;
    label(r.full,"The recipient has no room for this town or its visiting hero.");
    if (e.resident[0] || e.visitor[0]) {
        string warning = "Releasing this town dismisses these heroes and their troops.";
        if (e.resident[0]) warning += string("\nGarrison   ") + e.resident;
        if (e.visitor[0]) warning += string("\nVisitor   ") + e.visitor;
        label(r.dismiss,warning + "\n\nGive up the town?");
    }
}

void chooseDensity(const Book&, const GarrisonPlan& e, GarrisonPlanResult& r)
{
    auto& box = r.box;
    box.kind = BoxRadio;
    box.count = 4;
    box.start = std::clamp(e.last,0,3);
    label(box.text,"How often should garrisons block narrow passes?");
    label(box.rows[0],"No additional garrisons");
    label(box.rows[1],"A few passes");
    label(box.rows[2],"Several passes");
    label(box.rows[3],"Every suitable pass");
}

// Two flank companies and five centre stacks. Draw only from the
// current terrain's roster, so expanding another terrain has no effect.
void garrison(const Book& game, const Garrison& e, GarrisonResult& r)
{
    using namespace creature;
    static const std::vector<GarrisonResult> byTerrain[] = {
        {{powerLich,1,lich,2},{wraith,6,lich,2},{vampireLord,2,lich,2},
         {powerLich,1,skeletonWarrior,13},{ghost,13,mummy,6}},
        {{enchanter,1,sorceress,1},{enchanter,1,nomad,8},{sorceress,1,hellSteed,1}},
        {{marksman,4,archer,9},{zealot,1,monk,3},{grandElf,3,woodElf,6},
         {sharpshooter,3,sharpshooter,5},{warZealot,1,warZealot,1},{silverPegasus,3,woodElf,6},
         {royalGriffin,3,archer,9},{zealot,3,crusader,3},{sylvanCentaur,3,centaurCaptain,12}},
        {{santaGremlin,5,masterGremlin,6},{archMage,2,mage,3},{arcticSharpshooter,2,arcticSharpshooter,2},
         {stormElemental,3,iceElemental,5},{obsidianGargoyle,12,archMage,1},
         {naga,1,masterGremlin,6},{masterGenie,1,masterGremlin,6}},
        {{lizardWarrior,5,lizardman,8},{dragonFly,6,lizardWarrior,5},
         {wyvern,1,lizardman,7},{lizardWarrior,6,mightyGorgon,1}},
        {{orcChieftain,4,orc,6},{-1,0,cyclopsKing,1},{orcChieftain,4,cyclops,1},
         {roc,1,orcChieftain,5},{orc,7,ogreMage,1}},
        {{evilEye,3,beholder,5},{medusaQueen,2,medusa,3},{medusaQueen,2,evilEye,3},
         {harpyHag,5,evilEye,3},{medusa,3,minotaur,1},{evilEye,3,infernalTroglodyte,14}},
        {{magog,4,gog,6},{lavaSharpshooter,2,lavaSharpshooter,2},
         {efreetSultan,1,magog,3},{hornedDemon,5,gog,7}}
    };
    if (unsigned(e.terrain) >= 8) return;
    const auto& groups = byTerrain[e.terrain];
    r = groups[game.roll(0,int(groups.size())-1)];
}

void reinforce(const Book& game, const GarrisonWeek& e, GarrisonWeekResult& r)
{
    for (int i = 0; i < 7; ++i)
        if (e.count[i] > 0) r.add[i] = game.measure("pass_garrisons",Metric::Growth,e.count[i],0,0,1);
}

void passField(const Book&, const GarrisonField& e, GarrisonFieldResult& r)
{
    static constexpr int rock[] = {84,75,21,75,66,75,84,79};
    static constexpr int posts[] = {10,13,30,44,47,61,64,78,81,95,112,115,129,132,146,149,166,180,183};
    if (unsigned(e.terrain) >= 8) return;
    for (int i = 0; i < 19; ++i) r.rocks[i] = {rock[e.terrain],posts[i]};
}

void defend(const Book&, const GarrisonFight& e, GarrisonFightResult& r)
{
    if (!e.round) {
        for (int i = 0; i < 11; ++i) {
            r.mines[2*i] = i*17+14;
            r.mines[2*i+1] = i*17+15;
        }
        return;
    }
    r.forget = 1;
    if (e.terrain == 1 || e.terrain == 4) {
        r.sand = 32;
        return;
    }
    if (e.round % 2 == 0) return;
    static constexpr HexSpell flame[] = {{45,3},{46,3},{79,1},{97,3},{98,1},{113,1},{147,3},
                                         {148,3},{181,1},{182,1}};
    static constexpr HexSpell frost[] = {{29,3},{79,3},{131,1},{181,1}};
    static constexpr int barrier[] = {43,27,9,179,163,145,114,98,80};
    if (e.terrain == 7) std::copy_n(flame,10,r.walls);
    else if (e.terrain == 3) std::copy_n(frost,4,r.cold);
    else std::copy_n(barrier,9,r.fields);
}

void garrisonLoot(const Book& game, const GarrisonLoot&, GarrisonLootResult& r)
{
    static constexpr int treasure[] = {
        item::centaurAxe,item::blackshardOfTheDeadKnight,item::shieldOfTheDwarvenLords,
        item::shieldOfTheYawningDead,item::helmOfTheAlabasterUnicorn,item::skullHelmet,
        item::breastplateOfPetrifiedWood,item::ribCage,item::deadMansBoots,item::bowOfElvenCherrywood,
        item::bowstringOfTheUnicornsMane,item::stoicWatchman,item::badgeOfCourage,
        item::ringOfTheWayfarer,item::ringOfVitality,item::ringOfLife
    };
    const auto bundle = [&](int& kind,int& amount,int low,int high) {
        kind = game.roll(0,game.has("mithril") ? 6 : 5);
        if (kind == resource::gold) kind = resource::mithril;
        amount = kind == resource::wood || kind == resource::ore ? game.roll(low,high) : game.roll(2,4);
    };
    bundle(r.first,r.firstCount,5,8);
    const int gold = game.measure("pass_garrisons",Metric::Reward,0,0,0,1,INT_MAX/4);
    r.gold = game.roll(gold,gold*2);
    switch (game.roll(1,5)) {
    case 1: r.firstCount *= 2; break;
    case 2: r.gold *= 2; break;
    case 3: bundle(r.second,r.secondCount,3,7); break;
    case 4: r.artifact = treasure[game.roll(0,15)]; break;
    }
    label(r.message,"The pass is clear. Your army recovers the defenders' supplies.");
}

enum StockSite { Pile, Campfire, Garden, Mill, Wheel, IncomeMine };
enum Improvement { Skip, BoostMine, UpgradeDwelling, SetTerrain, ChangeSpell, ChangeSkill,
                   AdvancedStudy, ImproveMill, RevealExits, BuildLight, Refuse };

void bars(const Book&, const Scenario&, ScenarioResult& r)
{
    r.mithril = 1;
    r.mithrilValue = 500;
}

void findBars(const Book& game, const MithrilFind& e, MithrilFindResult& r)
{
    switch (e.site) {
    case IncomeMine:
        r.doubled = e.bonus > 0 && !e.locked;
        break;
    case Pile: case Campfire:
        if (e.interval > 0) {
            r.interval = e.interval-1;
            return;
        }
        if (e.amount <= 0 || e.guarded || e.resource == resource::mithril) return;
        if (e.site == Pile && (e.amount < 2 || e.amount > 9)) return;
        r.bars = e.amount;
        if (e.site == Pile && (e.resource == resource::gold || e.resource == resource::ore ||
                               e.resource == resource::wood)) {
            // A resource pile stores its quantity in nineteen bits.
            r.bars = game.measure("mithril",Metric::Reward,e.amount,0,0,1,(1<<19)-1);
        }
        r.interval = game.roll(0,35);
        break;
    case Garden: case Mill: case Wheel:
        if (e.site != Wheel && game.roll(1,12) == 12)
            r.bars = e.site == Garden ? game.measure("mithril",Metric::Growth,0,0,0,1) : e.amount;
        r.doubled = e.bonus > 0 && e.site != Garden;
        if (r.doubled) r.bars *= 2;
        break;
    }
}

void terrain(const Enhance& e, EnhanceResult& r)
{
    if (!e.owned) return;
    if (e.noTerrain) {
        r.action = Refuse;
        label(r.prompt,"The map's magic terrain rules prevent this change.");
        return;
    }
    static const struct { int kind; const char* text; } grounds[] = {
        {place::holyGround,"Holy Ground"},{place::clover,"Clover Field"},{place::fog,"Evil Fog"},
        {place::fire,"Fiery Fields"},{place::pools,"Lucid Pools"},{place::clouds,"Magic Clouds"},
        {place::rocks,"Rocklands"},{place::magicPlains,"Magic Plains"},{place::cursedGround,"Cursed Ground"}
    };
    const int count = e.balance >= 3 ? 9 : 7;
    r.action = SetTerrain;
    if (e.choice < 0) {
        label(r.prompt,string("Choose magical terrain for ") + e.name + " and its approaches?");
        label(r.title,"Choose the terrain and pay in Mithril");
        for (int i = 0; i < count; ++i)
            label(r.choices[i],string(grounds[i].text) + (i < 7 ? " (1 bar)" : " (3 bars)"));
        label(r.choices[count],"Keep the current terrain");
    } else if (e.choice < count) {
        r.price = e.choice < 7 ? 1 : 3;
        r.value = grounds[e.choice].kind;
    } else {
        r.action = Skip;
    }
}

// A site and its purchase counter give a stable offer. Checking the site
// several times or declining a purchase cannot reroll the next reward.
int localChoice(int roll, int count)
{
    uint32_t v = uint32_t(roll);
    v ^= v >> 16;
    v *= 0x7feb352dU;
    v ^= v >> 15;
    v *= 0x846ca68bU;
    v ^= v >> 16;
    return int((uint64_t(v)*count) >> 32);
}

int dwellingPrice(const Book& game, int level, bool evolved)
{
    return game.measure("mithril",Metric::Cost,0,evolved ? 1 : 0,level,1);
}

void enhance(const Book& game, const Enhance& e, EnhanceResult& r)
{
    if (e.balance < 1) return;
    const auto quote = [&](int action, int price, const string& project) {
        if (price > e.balance) return;
        r.action = action;
        r.price = price;
        label(r.prompt,project + " for " + to_string(price) + (price == 1 ? " Mithril bar?" : " Mithril bars?") +
              "\n\nYou have " + to_string(e.balance) + ".");
    };
    switch (e.object) {
    case place::town:
        terrain(e,r);
        return;
    case place::mine: {
        static constexpr int prices[] = {1,3,1,3,3,3,5};
        if (e.existing || !e.allied || unsigned(e.current) >= 7) return;
        r.value = 7;
        if (e.changing)
            quote(BoostMine,prices[e.current],"Protect this mine against changes of resource");
        else
            quote(BoostMine,e.current == resource::gold ? 7 : 4,"Double this mine's production for seven days");
        return;
    }
    case place::dwelling: case place::conflux: {
        if (!e.allied || !e.options) return;
        if (e.object == place::conflux) {
            if (!e.subtype && e.current == creature::airElemental)
                quote(UpgradeDwelling,4,"Upgrade all four elemental dwellings");
        } else {
            const int cost = dwellingPrice(game,e.level+1,e.evolved != 0);
            quote(UpgradeDwelling,cost,"Replace " + game.name(thingUnits,e.current) + " with " +
                  game.name(thingUnits,e.target) + " in this dwelling");
        }
        return;
    }
    case place::shipyard:
        if (e.owned && !e.existing) quote(BuildLight,3,"Build a lighthouse beside this shipyard");
        return;
    }
    if (!e.nearHero) return;
    switch (e.object) {
    case place::mill: case place::wheel:
        if (!e.existing) quote(ImproveMill,5,"Permanently double this site's weekly yield");
        break;
    case place::university:
        if (!e.existing) quote(AdvancedStudy,4,"Add advanced lessons to this university");
        break;
    case place::entrance: case place::passage:
        quote(RevealExits,1,"Reveal the exits of this monolith");
        break;
    case place::hut:
        if (e.visited && e.options && e.current >= 0) {
            r.value = localChoice(e.roll,e.options);
            quote(ChangeSkill,2,"Replace " + game.name(thingSkill,e.current) + " with a different skill");
        }
        break;
    default:
        if (e.object < place::shrine1 || e.object > place::shrine3 || !e.visited ||
            e.level < 1 || e.level > 3) return;
        int other[70], count = 0;
        for (int i = 0; i < 70; ++i)
            if (i != 57 && i != e.current && e.allowed[i]) other[count++] = i;
        if (!count) return;
        r.value = other[localChoice(e.roll,count)];
        quote(ChangeSpell,e.level,"Teach a different level " + to_string(e.level) + " spell at this shrine");
    }
}

void study(const Book& game, const University& e, UniversityResult& r)
{
    for (int id : e.offered) {
        if (unsigned(id) >= 28 || e.skill[id] != 1 || id == r.first) continue;
        if (r.first < 0) r.first = id;
        else { r.second = id; break; }
    }
    if (r.first < 0) return;
    r.price = 3000;
    label(r.prompt,e.gold < r.price ? "An advanced lesson costs 3000 gold." : "Pay 3000 gold for an advanced lesson?");
    label(r.lesson[0],"You learned Advanced " + game.name(thingSkill,r.first) + ".");
    if (r.second >= 0) {
        label(r.choice,"Which skill would you like to study?");
        label(r.lesson[1],"You learned Advanced " + game.name(thingSkill,r.second) + ".");
    }
}

void balance(const Book& game, const MithrilInfo& e, MithrilInfoResult& r)
{
    label(r.notice,"You have " + to_string(e.balance) + (e.balance == 1 ? " Mithril bar." : " Mithril bars.") +
          "\n\nSee improvement prices?");
    string first, further;
    for (int level = 1; level <= 7; ++level) {
        first += " " + to_string(dwellingPrice(game,level,false));
        further += " " + to_string(dwellingPrice(game,level,true));
    }
    label(r.prices,"Right-click an entrance or Ctrl-click a site.\n\n"
          "Mine production for seven days   4 bars, 7 for gold\n"
          "Protect a changing mine   1 to 5 bars\n"
          "Town terrain   1 or 3 bars\n"
          "Dwelling by tier (1 to 7)  " + first + " bars\n"
          "Further upgrade  " + further + " bars\n"
          "Elemental Conflux   4 bars\nShipyard lighthouse   3 bars\n\n"
          "Keep a hero nearby for these improvements.\n"
          "Double windmill or wheel production   5 bars\nUniversity   4 bars\n"
          "Reveal monolith exits   1 bar\nChange Witch Hut skill   2 bars\n"
          "Change shrine spell   1 bar per spell level");
}

void improvementHint(const Book&, const AdventureLook& e, AdventureLookResult& r)
{
    if (e.phase != LookPrefix || !e.improved) return;
    if (e.object == place::mine && !e.popup)
        label(r.prefix,e.locked ? "Protected " : "Double yield ");
    else if (e.object == place::university)
        label(r.prefix,"Advanced ");
    else if (e.object == place::mill || e.object == place::wheel)
        label(r.prefix,"Double yield ");
}

}

void towns(Book& b)
{
    b.system("artifact_market",restock);
    b.metrics("artifact_market",{Metric::Chance});
    b.system("finite_mines",reserves,oreLeft);
    b.metrics("finite_mines",{Metric::Duration});
    b.system("harvest_sites",possession,harvest,deliveries);
    b.system("treasury_spoils",spoils);
    b.metrics("treasury_spoils",{Metric::Reward});
    b.system("tyrant",found);
    b.metrics("tyrant",{Metric::Limit,Metric::Reward});
    b.system("market_gifts",gifts,marketHint);
    b.system("town_investment",invest,reserveIncome,projectHint);
    b.metrics("town_investment",{Metric::Reward,Metric::Growth,Metric::Cost,Metric::Chance});
    b.system("custom_alliances",alliances);
    b.system("pass_garrisons",chooseDensity,garrison,reinforce,passField,defend,garrisonLoot);
    b.metrics("pass_garrisons",{Metric::Growth,Metric::Reward});
    b.system("mithril",bars,findBars,enhance,study,balance,improvementHint);
    b.metrics("mithril",{Metric::Cost,Metric::Reward,Metric::Growth});
    if (b.has("mithril") && !b.has("harvest_sites")) b.add("mithril",harvest);
    b.system("transfer_owner",transfer);
}
}
