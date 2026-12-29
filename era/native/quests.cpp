#include "book.h"
#include <climits>
#include <numeric>

namespace Era::Native {
namespace {
using std::string;
using std::to_string;
using resource::gold;
using resource::gems;
using resource::mithril;

enum Site {
    Venus = 2, Chamber = 15, Shrine = 22, Hydromel = 30, Berserker = 48,
    Well = 49, Workshop = 52, Cave = 57, Tower = 65, Tavern = 98
};

enum Icon { Artifact = 8, Spell = 9, Luck = 11, Morale = 14, Unit = 21, Attack = 31, Defense = 32, Mana = 35 };
enum { Arena = 6, Guards = 7, Placed = 8, Blessings = 6, Aftermath = 3 };
enum { Before = 0, Order = 1, After = 3, Round = 4, Environment = 10, Aimed = 16, Spent = 17 };
enum { HeroSpell = 1, Move = 2, Defend = 3, Melee = 6, Shoot = 7 };
enum { Activate = 1, Influence = 2, Cast = 3, Attempt = 4, Ground = 5 };
enum { SideSlots = 21, King = SideSlots };

bool claim(const Visit& e, VisitResult& r, int site)
{
    if (e.site != site) return false;
    r.reply = VisitReplyClaim;
    r.seen = 1;
    return true;
}

void hint(const AdventureQuery& e, AdventureQueryResult& r, const string& text, int value = 0)
{
    if (e.purpose == QueryPurposeValue) {
        r.value = value;
    } else if (e.purpose == QueryPurposeHint || e.purpose == QueryPurposePopup) {
        label(r.hint, string(e.hint) + "\n\n" + text);
    } else return;
    r.handled = 1;
}

void ask(VisitResult& r, int step, const string& prompt)
{
    r.action = VisitAsk;
    r.phase = step;
    label(r.prompt, prompt);
}

void next(VisitResult& r, int step, const string& notice = {})
{
    r.action = VisitAgain;
    r.phase = step;
    label(r.prompt, notice);
}

void menu(VisitResult& r, int step, const string& title)
{
    r.action = VisitMenu;
    r.phase = step;
    label(r.prompt, title);
}

void row(VisitResult& r, int i, const string& name, int id, int slot = -1)
{
    label(r.choices[i], name);
    r.keys[i] = {id + 1, slot};
}

void fight(VisitResult& r, int step, int unit, int count, int severity = 0)
{
    r.action = VisitBattle;
    r.phase = step;
    r.enemy = unit;
    r.quantity = count;
    r.severity = severity;
}

bool worn(const Visit& e, int id)
{
    return std::find(std::begin(e.worn), std::end(e.worn), id) != std::end(e.worn);
}

bool canBuy(const Visit& e, int id)
{
    return id >= 7 && id < 171 && id != item::artifactLock && id != item::highlightedSlot &&
           !e.banned[id] && e.prices[id] >= 0;
}

bool hasRoom(const Visit& e)
{
    for (const auto& gear : e.items)
        if (gear.id < 0) return true;
    return false;
}

int credit(const Visit& e, int currency, int amount)
{
    return std::min(amount, INT_MAX - std::max(0, e.wallet.resources[currency]));
}

string troopName(const Book& game, int unit, int count)
{
    return to_string(count) + " " + game.name(count == 1 ? thingUnit : thingUnits, unit);
}

void shrineName(const Book&, const Landmark& e, LandmarkResult& r)
{
    if (e.id == Shrine) label(r.name, "Forgotten Shrine");
}

void shrineHint(const Book& game, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& site = e.landmark;
    if (site.site != Shrine) return;
    const int spell = site.personal[0];
    hint(e, r, spell ? "Awaiting battle with " + game.name(thingSpell, spell) :
         "Offer your remaining movement for a blessing in the next battle.", spell ? 0 : 600);
}

void pray(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Shrine)) return;
    if (e.personal[0]) {
        label(r.prompt, "You already carry " + game.name(thingSpell, e.personal[0]) + " into your next battle.");
        return;
    }
    const int minimum = game.measure("forgotten_shrine",Metric::Cost,0,0,0,1);
    if (e.movement < minimum) {
        label(r.prompt, "You need at least " + to_string(minimum) + " movement to pray.");
        return;
    }
    static constexpr int blessings[]{27,28,29,30,31,32,33,34,36,41,43,44,46,48,49,51,53,55,56,58};
    int available[20], count = 0;
    for (int id : blessings)
        if (e.allowed[id]) available[count++] = id;
    if (!count) {
        label(r.prompt, "The shrine is silent.");
        return;
    }
    if (e.human && !e.phase) {
        r.memo[0] = e.movement;
        ask(r, 1, "Spend all " + to_string(e.movement) + " remaining movement to bless your army for its next battle?");
        return;
    }
    if (e.human && e.choice != 1) {
        r.reply = VisitReplyCancel;
        return;
    }
    if (e.human && e.memo[0] != e.movement) {
        r.reply = VisitReplyRefuse;
        return;
    }
    const int spell = available[game.roll(0, count - 1)];
    r.personal[0] = spell;
    r.movement = 0;
    r.pictures[0] = {Spell, spell};
    label(r.prompt, "Your army will receive " + game.name(thingSpell, spell) + " in its next battle.");
}

void recall(const Book& game, const PrayerRecall& e, PrayerRecallResult& r)
{
    if (e.spell) label(r.message, "Blessing for the next battle\n" + game.name(thingSpell, e.spell));
}

void blessingNotice(const Book&, const BattlePrepare& e, BattlePrepareResult& r)
{
    if (e.stage != Blessings || (!e.leftHuman && !e.rightHuman)) return;
    string notice;
    for (const auto& leader : e.leaders) {
        if (leader.id < 0 || !leader.prayer) continue;
        if (!notice.empty()) notice += "\n";
        notice += string(leader.hero) + " invokes " + leader.spellName + ".";
    }
    label(r.notice, notice);
}

// The field checks terrain, artifacts and each stack's actual immunities.
void bless(const Book& game, const Prayer& e, PrayerResult& r)
{
    if (e.spell && e.unit >= 0 && !e.inhibition &&
        (e.unit < creature::catapult || e.unit > creature::arrowTowers)) {
        r.duration = game.measure("forgotten_shrine",Metric::Duration,0,0,0,1,100);
        r.mastery = 3;
    }
}

struct Brew {
    int site;
    const char* name;
    const char* effect;
    Picture icons[3];
};

constexpr Brew flasks[] = {
    {Hydromel, "Hydromel", "+2 Attack and Defense", {{Attack,2},{Defense,2},{}}},
    {Berserker, "Berserker", "+10 Attack, Luck 3 and no spell points", {{Attack,10},{Luck,3},{Mana,0}}},
    {Venus, "Venus", "Luck and Morale 3", {{Luck,3},{Morale,3},{}}}
};

void fountainName(const Book&, const Landmark& e, LandmarkResult& r)
{
    for (const auto& brew : flasks)
        if (brew.site == e.id)
            label(r.name, e.id == Hydromel ? "Fountain of Fortune" : string("Fountain of ") + brew.name);
}

void fountainHint(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    for (const auto& brew : flasks)
        if (e.landmark.site == brew.site) {
            const int left = e.landmark.personal[0];
            hint(e, r, string(brew.name) + ". " + to_string(left) + " of 3 doses left.", left < 3 ? 900 : 0);
        }
}

void bottle(const Book&, const Visit& e, VisitResult& r)
{
    for (const auto& brew : flasks) {
        if (!claim(e, r, brew.site)) continue;
        r.personal[0] = 3;
        for (int i = 0; i < 3; ++i)
            if (brew.icons[i].kind) r.pictures[i] = brew.icons[i];
        label(r.prompt, string(e.heroName) + " fills a flask with three doses of " + brew.name +
            ".\n\nEach dose grants " + brew.effect + " for one battle.");
    }
}

void drink(const Book&, const BattlePrepare& e, BattlePrepareResult& r)
{
    if (e.stage != Blessings || unsigned(e.step) >= 6) return;
    const auto& brew = flasks[e.step / 2];
    const int side = e.step % 2;
    const auto& leader = e.leaders[side];
    r.more = e.step < 5;
    if (leader.id < 0) return;
    const int remaining = brew.site == Venus ? leader.venus :
        brew.site == Hydromel ? leader.hydromel : leader.berserker;
    if (!remaining || (!leader.human && brew.site == Berserker)) return;
    r.recipient = side;
    r.fountain = brew.site;
    if (brew.site == Hydromel) {
        r.change[0] = r.change[1] = 2;
    } else {
        r.luck = 3;
        if (brew.site == Venus) r.morale = 3;
        else {
            r.change[0] = 10;
            r.sealMana = 1;
        }
    }
    if (!leader.human) return;
    std::copy(std::begin(brew.icons), std::end(brew.icons), r.pictures);
    string prompt = string(leader.hero) + ", drink " + brew.name + " for " + brew.effect +
        " in this battle?\n\nDoses remaining   " + to_string(remaining);
    if (brew.site != Venus)
        prompt += "\nMixing Hydromel and Berserker may cost one point of Power until dawn.";
    label(r.prompt, prompt);
}

void mixture(const Book& game, const BattleResult& e, BattleResultResult& r)
{
    if (e.stage != Aftermath || e.id < 0 || e.side < 0 || !e.hydromel || !e.berserker || e.power <= 1) return;
    const int chance = game.measure("potion_fountains",Metric::Chance,0);
    // Reduce the odds so the original half chance keeps the same 0..1 draw.
    const int divisor = std::gcd(10000, chance);
    if (game.roll(0, 10000 / divisor - 1) < (10000 - chance) / divisor) return;
    r.powerLost = 1;
    if (e.human)
        label(r.notice, string(e.hero) + " loses one point of Power until dawn after mixing the two brews.");
}

// A wager spends the time, the spell and the luck bonus once. A disputed
// prize stays in the visit until the player walks away or wins the brawl.
namespace cards {
enum Step { Start, Table, CastFortune, Stake, Dispute, Decision, Brawl, Return };
constexpr int fortune = 51;

int wager(const Book& game, int players, int tier)
{
    // At most five regulars. Leave room for a doubled stake and a cash prize.
    return players * game.measure("tavern_gambling",Metric::Cost,0,tier,0,1,(INT_MAX - 5000) / 10);
}

int travel(const Book& game)
{
    return game.measure("tavern_gambling",Metric::Duration,0,0,0,1);
}

int luckBonus(const Book& game)
{
    return game.measure("tavern_gambling",Metric::Power,0,0,0,0,100);
}

int luck(const Visit& e)
{
    if (worn(e, item::hourglassOfTheEvilHour)) return 0;
    int points = e.mastery[skill::luck] + e.luck;
    for (int id = item::stillEyeOfTheDragon; id <= item::ladybirdOfLuck; ++id)
        if (worn(e, id)) ++points;
    if (worn(e, item::pendantOfCourage)) points += 3;
    return points;
}

int suspicion(const Visit& e)
{
    const int elapsed = std::max(0, e.day - e.personal[1]) / 4;
    return std::clamp(e.personal[0] - elapsed - (elapsed > 0), 0, 10);
}

int spellCost(const Visit& e)
{
    if (!e.allowed[fortune] || worn(e, item::hourglassOfTheEvilHour)) return 0;
    const int cost = e.mastery[skill::airMagic] ? 5 : 7;
    if (e.mana < cost) return 0;
    if (e.spellbook && (e.learned[fortune] || worn(e, item::tomeOfAirMagic))) return cost;
    for (const int spell : e.wornSpells)
        if (spell == fortune) return cost;
    return 0;
}

void prize(const Book& game, const Visit& e, VisitResult& r)
{
    int amount = r.memo[2], relic = r.memo[3];
    string gear;
    if (canBuy(e, relic)) {
        if (hasRoom(e)) {
            r.artifact = relic;
            r.stow = 1;
            gear = " and " + game.name(thingArtifact, relic);
        } else amount += std::min(5000, std::max(0, e.worth[relic] / 4));
    }
    r.payment.change[gold] = credit(e, gold, amount);
    next(r, Return, "You collect " + to_string(r.payment.change[gold]) + " gold" + gear + ".");
}

void play(const Book& game, const Visit& e, VisitResult& r)
{
    const int players = e.memo[0];
    const int stake = wager(game, players, e.choice == 1 ? 2 : 1);
    const int movement = travel(game);
    const int mana = e.memo[1];
    if (e.choice < 0 || stake > e.wallet.resources[gold] || e.movement < movement ||
        (mana && mana != spellCost(e)) || suspicion(e) >= 10) {
        r.reply = VisitReplyEnterTavern;
        return;
    }
    const int good = luck(e) + (mana ? std::max(1, e.mastery[skill::airMagic]) : 0);
    const int roll = game.roll(1, 100) + luckBonus(game) * good;
    r.mana = e.mana - mana;
    r.movement = e.movement - movement;
    r.luck = -e.luck;
    const int change = roll <= 30 ? -2 : roll <= 60 ? -1 : roll <= 75 ? 0 : roll <= 95 ? 1 : 2;
    r.personal[0] = std::clamp(suspicion(e) + change, 0, 10);
    r.personal[1] = e.day;
    if (change < 0) {
        const int loss = -change * stake / 2;
        r.payment.change[gold] = -loss;
        next(r, Return, "You lose " + to_string(loss) + " gold.");
    } else if (!change) {
        next(r, Return, "A draw. Everyone takes back their stake.");
    } else {
        r.memo[2] = change == 2 ? game.measure("tavern_gambling",Metric::Reward,stake,0,0,0,INT_MAX - 5000) : stake;
        r.memo[3] = -1;
        if (change == 2) {
            std::vector<int> prizes;
            for (int id = item::pendantOfDispassion; id <= item::pendantOfCourage; ++id)
                if (canBuy(e, id)) prizes.push_back(id);
            if (!prizes.empty()) r.memo[3] = prizes[game.roll(0, int(prizes.size()) - 1)];
        }
        if (roll > 100 && roll + game.roll(0, 50) > 140) {
            static constexpr int patrons[]{creature::rogue, creature::ogre, creature::orcChieftain,
                                            creature::swordsman, creature::nomad, creature::troll};
            r.memo[1] = patrons[game.roll(0, 5)];
            next(r, Dispute);
        } else prize(game, e, r);
    }
}

void visit(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Tavern)) return;
    if (!e.human || e.phase == Return) {
        r.reply = VisitReplyEnterTavern;
        return;
    }
    const int players = e.phase ? e.memo[0] : 2 + unsigned(e.seed ^ (e.hero + 13 * e.day)) % 4;
    switch (e.phase) {
    case Start: {
        const int low = wager(game, players, 1);
        const int movement = travel(game);
        if (suspicion(e) >= 10) {
            next(r, Return, "The regulars refuse to play you. Stay away from cards for four days.");
        } else if (e.movement < movement || e.wallet.resources[gold] < low) {
            r.reply = VisitReplyEnterTavern;
        } else {
            r.memo[0] = players;
            ask(r, Table, "Join " + to_string(players) + " tavern regulars at cards for " + to_string(movement) + " movement?\n"
                "Minimum wager   " + to_string(low) + " gold\nSuspicion   " + to_string(suspicion(e)) + "/10");
        }
        return;
    }
    case Table:
        if (!e.choice) {
            r.reply = VisitReplyEnterTavern;
            return;
        }
        if (const int mana = spellCost(e)) {
            ask(r, CastFortune, "Cast Fortune for " + to_string(mana) + " spell points if you place a bet?");
            r.pictures[0] = {Spell, fortune};
            return;
        }
        [[fallthrough]];
    case CastFortune: {
        r.memo[1] = e.phase == CastFortune && e.choice ? spellCost(e) : 0;
        r.action = VisitOffer;
        r.phase = Stake;
        label(r.prompt, "Choose a wager. Luck modifies your roll by " + to_string(luckBonus(game)) +
              " per point. A suspicious win can start a brawl.");
        label(r.choices[0], to_string(wager(game, players, 1)) + " gold");
        const int high = wager(game, players, 2);
        if (e.wallet.resources[gold] >= high) label(r.choices[1], to_string(high) + " gold");
        return;
    }
    case Stake:
        play(game, e, r);
        return;
    case Dispute:
        ask(r, Decision, "Accused of cheating! Fight " + troopName(game, e.memo[1], players) +
            " for " + to_string(e.memo[2]) + " gold" +
            (e.memo[3] >= 0 ? " and " + game.name(thingArtifact, e.memo[3]) : "") +
            "? Declining forfeits the prize.");
        return;
    case Decision:
        if (e.choice) fight(r, Brawl, e.memo[1], players);
        else r.reply = VisitReplyEnterTavern;
        return;
    case Brawl:
        if (e.victory) prize(game, e, r);
        return;
    }
}
}

namespace death {
void name(const Book&, const Landmark& e, LandmarkResult& r)
{
    if (e.id == Chamber) label(r.name, "Death Chamber");
}

void found(const Book& game, const SiteStart& e, SiteStartResult& r)
{
    if (e.site == Chamber) r.state[0] = game.roll(1, 4);
}

// While guarded, the clock counts weeks of growth. After victory it counts
// down the recovery in days. The original strength is never overwritten.
void day(const Book&, const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseDay || e.day <= 1) return;
    if (e.subject == TurnSubjectSummary) {
        r.walk = WalkObjects;
        r.objects.count = 1;
        r.objects.rows[0] = {63, Chamber, 0, 0};
    } else if (e.subject == TurnSubjectObject && e.guard.kind == GuardKindChamber) {
        if (e.guard.empty) {
            r.guard.timer = std::max(0, e.guard.timer - 1);
            r.guard.action = r.guard.timer ? GuardActionTimer : GuardActionRefill;
        } else if (e.weekday == 1) {
            r.guard.action = GuardActionTimer;
            r.guard.timer = std::min(e.guard.timer, 95) + 1;
        }
    }
}

void query(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& site = e.landmark;
    if (site.site != Chamber) return;
    hint(e, r, !site.seen ? "The Undead King waits here." : site.state[1] ?
        "The court returns in " + to_string(site.state[2]) + " days." : "The court has gathered.");
}

void visit(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Chamber)) return;
    if (!e.human || e.state[1]) {
        r.reply = VisitReplyRefuse;
        if (e.state[1]) label(r.prompt, "This chamber is empty. The Undead King returns in " + to_string(e.state[2]) + " days.");
        return;
    }
    const int strength = std::max(1, e.state[0]) + e.state[2];
    if (e.phase == 0) {
        r.memo[0] = strength;
        ask(r, 1, "Challenge the Undead King and his court?\n\nStrength   " + to_string(strength) +
            "\nDefeat the king to stop his curses and reinforcements.");
        r.pictures[0] = {Unit, creature::powerLich};
        return;
    }
    if (e.memo[0] != strength) {
        r.reply = VisitReplyRefuse;
        return;
    }
    if (e.phase == 1) {
        if (e.choice == 1) fight(r, 2, creature::powerLich, 1, strength);
        else r.reply = VisitReplyCancel;
        return;
    }
    if (e.phase != 2 || !e.victory) return;
    r.payment.change[gold] = credit(e, gold, game.measure("death_chamber",Metric::Reward,6000,strength));
    if (e.mithril) r.payment.change[mithril] = credit(e, mithril, 2 + 2 * strength);
    r.joiner = e.expanded ? creature::ghost : creature::wraith;
    r.joining = 10 * (strength + 1);
    r.closed = 1;
    r.state[1] = 1;
    r.state[2] = game.measure("death_chamber",Metric::Duration,0,0,0,1,1000000);
    r.pictures[0] = {gold, r.payment.change[gold]};
    r.pictures[1] = {Unit, r.joining * 65536 + r.joiner};
    if (e.mithril) r.pictures[2] = {mithril, r.payment.change[mithril]};
    label(r.prompt, "The Undead King's treasury is yours. The spirits of his fallen guard offer to join you.");
}

void deploy(const Book& game, const BattleDeploy& e, BattleDeployResult& r)
{
    if (e.site != Chamber || e.severity <= 0) return;
    const int d = e.severity;
    if (e.stage == Guards) {
        int n = 0;
        r.arrivals.radius = 5;
        for (int hex : {41,47,143,149})
            r.arrivals.stacks[n++] = {creature::dreadKnight, d + 1, hex, 0};
        for (int hex : {6,8,10,176,178,180})
            r.arrivals.stacks[n++] = {creature::wraith, 2 * d + 1, hex, 0};
        r.arrivals.stacks[n] = {creature::lich, 10 * d, 94, 0};
    } else if (e.stage == Arena) {
        r.setTerrain = 1;
        auto& arena = r.terrain;
        arena.fog = arena.noTactics = 1;
        auto& king = arena.champion;
        king.unit = creature::powerLich;
        king.slot = King;
        king.counters = 1;
        king.hp = game.measure("death_chamber",Metric::Health,400,d,0,1,1000000);
        king.speed = 50;
        king.twice = 1;
        king.flying = king.melee = d >= 3;
        king.adjacent = king.freeAttack = d >= 4;
        king.fire = d >= 6;
        king.bonus = game.measure("death_chamber",Metric::Power,0,d,0,0,1000);
        int n = 0;
        for (int hex : {59,127,89,97}) arena.walls[n++] = {65,hex};
        for (int hex : {3,5,7,9,11,13,173,175,177,179,181,183}) arena.walls[n++] = {34,hex};
        for (int hex : {21,24,26,27,30,157,160,162,163,166}) arena.walls[n++] = {62,hex};
        for (int hex : {75,79,109,113}) arena.walls[n++] = {61,hex};
    }
}

void battle(const Book& game, const BattleAction& e, BattleActionResult& r)
{
    const auto& court = e.scene;
    if (court.site != Chamber || e.battle.placement || !court.champion ||
        court.members[King].generation != court.champion || court.members[King].unit != creature::powerLich)
        return;
    auto& plan = r.scene;
    const int d = court.severity;
    if (e.stage == Environment) {
        int n = 0;
        if (e.battle.round == 0) {
            const int count = d + game.roll(1, 10);
            for (int hex : {60,128,90,98}) plan.stacks[n++] = {creature::lich, count, hex, 0};
        } else if (e.battle.round == 1) {
            const int count = game.measure("death_chamber",Metric::Growth,2,d,court.level,1,1000000);
            for (int hex : {4,12,174,182})
                plan.stacks[n++] = {court.expanded ? creature::ghost : creature::wraith, count, hex, 0};
        }
        return;
    }
    if (e.stage != After || e.order == HeroSpell || !e.actor.count || !e.actor.generation ||
        unsigned(e.actor.slot) >= SideSlots || unsigned(e.actor.side) >= 2) return;
    const int actor = e.actor.side * SideSlots + e.actor.slot;
    const auto& acted = court.members[actor];
    if (acted.generation != e.actor.generation || unsigned(acted.hex) >= 187) return;
    int n = 0;
    label(plan.title, "Undead King");
    if (actor == King) {
        for (int i = 0; i < std::min(3, d); ++i) {
            const int power = std::min(200, d + std::max(0, d - 3) + i % 2);
            plan.effects[n++] = {Cast, King, King, 0, 24, std::min(3, power), power};
        }
        if (e.battle.round >= 1)
            for (int i = 0; i < SideSlots; ++i)
                if (court.members[i].generation && court.members[i].living)
                    plan.effects[n++] = {Influence, 0, i, 0, 75, 3, 5};
    } else if (e.actor.side) {
        if (!acted.fireShield)
            plan.effects[n++] = {Attempt, King, actor, 0, 29, 1, std::min(d, 20)};
        if (!acted.counterstrike)
            plan.effects[n++] = {Attempt, King, actor, 0, 58, 1, std::min(d, 20)};
    } else if (e.order == Move || e.order == Melee || e.order == Shoot || e.order == Defend) {
        static constexpr int curses[]{52,47,45,50};
        const int curse = curses[d > 4 ? game.roll(0, 3) : d - 1];
        plan.effects[0] = {Attempt, King, actor, 0, curse, 1, std::min(d, 20)};
    }
}
}

namespace emerald {
enum Step { Arrive, Kind, Study, Power };
enum Upgrade { Might, Armor, Damage, Life, Speed, Growth, Shots, Charges, Ability };
constexpr const char* abilities[] = {
    "Flight", "Breath attack", "Undeath", "Life", "No morale", "Two attacks", "Attack all adjacent enemies",
    "No enemy retaliation", "Immune to mind spells", "Immune to fire spells", "No melee penalty"
};
constexpr int price[]{15,15,10,10,5,25,30,20,10,10,10};

void name(const Book&, const Landmark& e, LandmarkResult& r)
{
    if (e.id != Tower) return;
    label(r.name, "Emerald Tower");
    r.monthly = 1;
}

bool used(int day, int last)
{
    return last > 0 && (last - 1) / 28 == (day - 1) / 28;
}

void query(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& tower = e.landmark;
    if (tower.site != Tower) return;
    if (used(tower.day, tower.state[0])) hint(e, r, "The wizard returns next month.");
    else hint(e, r, "Sacrifice troops and resources to improve their entire species.", 1400);
}

void title(const Book&, const SpeciesTitle& e, SpeciesTitleResult& r)
{
    static constexpr const char* titles[][4] = {
        {"Fierce","Mighty","Savage","Ruthless"}, {"Armored","Iron","Steel","Unyielding"},
        {"Vicious","Lethal","Brutal","Merciless"}, {"Stalwart","Tough","Hardy","Enduring"},
        {"Swift","Fleet","Hasty","Quick"}, {"Abundant","Legion","Numerous","Swarming"},
        {"Keen","Watchful","Vigilant","Eagle-eyed"}, {"Mystic","Arcane","Enchanted","Runic"},
        {"Winged","Soaring","Airborne","Skyborn"}, {"Scorching","Blazing","Fiery","Smoldering"},
        {"Undead","Risen","Haunted","Deathless"}, {"Reborn","Radiant","Revived","Restored"},
        {"Fearless","Stoic","Resolute","Steadfast"}, {"Relentless","Furious","Raging","Reckless"},
        {"Whirling","Ravaging","Rampaging","Sweeping"}, {"Elusive","Cunning","Agile","Nimble"},
        {"Lucid","Warded","Focused","Adamant"}, {"Ashen","Fireproof","Flameborn","Ember"},
        {"Veteran","Seasoned","Trained","Elite"}
    };
    if (e.id < 1 || e.id > 76) return;
    label(r.prefix, titles[(e.id - 1) / 4][(e.id - 1) % 4]);
    string detail;
    for (int id : e.gained) {
        if (id < 1 || id > 11) break;
        if (detail.empty()) detail = string(e.described ? "\n\n" : "") + "{Emerald Tower}\n";
        detail += string(id == 6 && e.shooter ? "Shoots twice" : abilities[id - 1]) + ". ";
    }
    label(r.details, detail);
}

bool canLearn(const Species& s, int id)
{
    using namespace creature;
    if (id < 1 || id > 11 || s.hits[id - 1] || s.acquired[id - 1]) return false;
    switch (id) {
    case 1: return s.unit != devil && s.unit != archDevil && s.unit != hellBaron;
    case 2: return !s.hits[6];
    case 3: case 4: return !s.acquired[2] && !s.acquired[3];
    case 7: return !s.hits[1] && s.unit != vampireLord && s.unit != ghost && s.unit != bloodDragon;
    case 11: return s.shooter;
    default: return true;
    }
}

int take(const Book& game, const Species& s)
{
    return game.measure("emerald_tower",Metric::Cost,s.growth,0,0,1,1000000);
}

long long supply(const Book& game, const Visit& e, int slot)
{
    const auto& s = e.species[slot];
    if (s.unit < 0 || !s.count || s.weekly || s.times > 32767 || s.growth < 0 || s.growth > INT_MAX / 2 ||
        (s.unit >= creature::emissaryOfWar && s.unit <= creature::emissaryOfLore)) return 0;
    long long count = 0, total = 0;
    for (int i = 0; i < 7; ++i) {
        const auto& troops = e.species[i];
        if (troops.unit < 0 || troops.count <= 0) continue;
        total += troops.count;
        if (troops.unit == s.unit) {
            if (i < slot) return 0;
            if (!e.troops[i].banners) count += troops.count;
        }
    }
    const int sacrifice = take(game, s);
    return count >= sacrifice && total > sacrifice ? count : 0;
}

void measure(const Species& s, SpeciesImprovement& gain)
{
    if (s.times) {
        std::copy(std::begin(s.steps), std::end(s.steps), gain.steps);
        return;
    }
    gain.steps[0] = std::max(1, s.damage / 5);
    gain.steps[1] = std::max(1, s.hp / 5);
    gain.steps[2] = std::max(1, s.speed / 4);
    gain.steps[3] = std::max(1, s.growth / 2);
    if (s.charges > 0 && s.charges <= 12) {
        const int cap = std::clamp(s.level - 2, 1, 4) * 5;
        gain.steps[4] = std::clamp(cap + 1 - s.charges, std::max(2, cap - 5), cap);
    }
}

string offer(const Visit& e, const Species& s, int option, int id)
{
    SpeciesImprovement gain{};
    measure(s, gain);
    switch (option) {
    case Might: return "+5 Attack";
    case Armor: return "+5 Defense";
    case Damage: return "+" + to_string(gain.steps[0]) + " Damage";
    case Life: return "+" + to_string(gain.steps[1]) + " Hit points";
    case Speed: return "+" + to_string(gain.steps[2]) + " Speed";
    case Growth: if (s.unit != creature::ghost) return "+" + to_string(gain.steps[3]) + " Growth";
        break;
    case Shots:
        if (s.shots < 24 && (s.archer || (s.shots > 0 && s.unit != creature::centaur &&
                                                          s.unit != creature::centaurCaptain)))
            return "Increase ammunition to 24";
        break;
    case Charges: if (e.mithril && gain.steps[4]) return "+1 spell charge";
        break;
    case Ability:
        if (!e.mithril) break;
        if (id) return canLearn(s, id) ? abilities[id - 1] : "";
        for (int i = 1; i <= 11; ++i)
            if (canLearn(s, i)) return "Teach an ability";
    }
    return {};
}

void buy(const Book& game, const Visit& e, VisitResult& r, int slot, int option, int id)
{
    const auto& s = e.species[slot];
    const string benefit = offer(e, s, option, id);
    if (benefit.empty() || (option == Ability && !id)) return;
    auto& gain = r.improve;
    measure(s, gain);
    // Dynamic prices and the fixed lesson price are confirmed as one bill.
    for (int i = 0; i < 6; ++i)
        r.payment.change[i] = -s.times * (i == resource::wood || i == resource::ore ? 20 : 10);
    switch (option) {
    case Might: gain.attack = 5; break;
    case Armor: gain.defense = 5; break;
    case Damage: gain.damage = gain.steps[0]; break;
    case Life: gain.hp = gain.steps[1]; break;
    case Speed: gain.speed = gain.steps[2]; break;
    case Growth: gain.growth = gain.steps[3]; break;
    case Shots: gain.shots = 24 - s.shots; break;
    case Charges: gain.charges = 1; r.payment.change[mithril] = -gain.steps[4]; break;
    case Ability: gain.ability = id; r.payment.change[mithril] = -price[id - 1]; break;
    }
    if (option != Growth && option != Shots) {
        const bool major = id == 1 || id == 2 || (id >= 6 && id <= 8);
        gain.value = std::min(INT_MAX - s.value, s.value / (major ? 10 : 20));
    }
    gain.title = (option == Ability ? id + 7 : option) * 4 + 1 + (s.times + s.unit + e.hero) % 4;
    gain.slot = slot;
    gain.sacrifice = take(game, s);
    r.closed = r.refreshFunds = 1;
    r.state[0] = e.day;
    label(r.prompt, "{Emerald Tower}\n\n" + benefit + " for all " + s.many + ", including enemy armies." +
          "\nSacrifice " + to_string(gain.sacrifice) + " " + (gain.sacrifice == 1 ? s.one : s.many) + ".");
}

void visit(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Tower)) return;
    if (used(e.day, e.state[0])) {
        r.reply = VisitReplyRefuse;
        label(r.prompt, "The wizard returns next month.");
        return;
    }
    if (e.phase == Arrive) {
        int n = 0, best = -1;
        long long value = 0;
        for (int i = 0; i < 7; ++i) {
            const auto& s = e.species[i];
            const auto count = supply(game, e, i);
            if (!count) continue;
            if (e.human) row(r, n++, string(s.many) + "   " + to_string(take(game, s)) + " sacrificed", s.unit, i);
            else if (count * s.value > value) {
                best = i;
                value = count * s.value;
            }
        }
        if (!e.human) {
            if (best >= 0) buy(game, e, r, best, (e.hero + e.day) % 5, 0);
            else r.reply = VisitReplyRefuse;
        } else if (n) menu(r, Kind, "Which species should the wizard improve for everyone?");
        else label(r.prompt, "Bring enough troops for the sacrifice and keep at least one survivor. Banner stacks and the creature of the week are exempt.");
        return;
    }
    const int slot = e.phase == Kind ? e.selection.slot : e.memo[0];
    if (unsigned(slot) >= 7 || !supply(game, e, slot)) return;
    const auto& s = e.species[slot];
    const int chosen = e.selection.id - 1;
    if (e.phase == Kind) {
        if (chosen != s.unit) return;
        r.memo[0] = slot;
        r.memo[1] = chosen;
        r.memo[2] = s.times;
        menu(r, Study, string("Choose an improvement for ") + s.many + ".");
        int n = 0;
        for (int i = Might; i <= Ability; ++i) {
            const auto text = offer(e, s, i, 0);
            if (!text.empty()) row(r, n++, text, i, slot);
        }
    } else if (e.selection.slot == slot && e.memo[1] == s.unit && e.memo[2] == s.times) {
        if (e.phase == Study && chosen == Ability && e.mithril) {
            int n = 0;
            for (int i = 1; i <= 11; ++i)
                if (canLearn(s, i))
                    row(r, n++, string(abilities[i - 1]) + "   " + to_string(price[i - 1]) + " Mithril", i, slot);
            if (n) menu(r, Power, "Which ability should the wizard teach?");
        } else if (e.phase == Study || e.phase == Power) {
            buy(game, e, r, slot, e.phase == Study ? chosen : Ability, e.phase == Power ? chosen : 0);
        }
    }
}
}

namespace forge {
enum Step { Arrive, Service, Pick, Sale };
enum ServiceKind { Improve, Exchange, Combine, Craft, Sell, NextPage = 250 };
constexpr int wornSlots[]{0,1,2,3,4,5,6,7,8,9,10,11,12,18};
struct Upgrade { int from, cost, bars = 0, to = 0; };
constexpr Upgrade upgrades[] = {
    {7,1000},{13,1000},{19,1000},{25,1000},{76,1000},{118,1000},
    {8,1500},{14,1500},{20,1500},{26,1500},{54,1500},{57,1500},{60,1500},{63,1500},{66,1500},{73,1500},{119,1500},
    {9,2000},{15,2000},{21,2000},{27,2000},{31,2000,2},{37,2000},{41,2000},{77,2000},{120,2000},
    {10,2500},{16,2500},{22,2500},{28,2500},{117,2500,0,116},{121,2500},
    {38,3000},{42,3000},{55,3000},{58,3000},{61,3000},{64,3000},{67,3000},{74,3000},{116,3000,0,115},
    {32,4000,4},{39,4000},{43,4000},{94,4000,0,96},{95,4000,0,96},
    {45,5000,1,108},{71,5000,0,123},{33,6000,6},
    {11,7500,1},{17,7500,1},{23,7500,1},{29,7500,1},{70,7500,3,98},
    {34,8000,8},{69,8000,0,99},{97,8000,0,99},{35,10000,10},{83,10000,5,126}
};
struct ExchangeGroup { int ids[4], cost, bars = 0; };
constexpr ExchangeGroup swaps[] = {
    {{46,47,48},1000}, {{49,50,51},1000}, {{52,53},1000}, {{79,80,81,82},2500,1},
    {{84,85},1500}, {{86,87,88,89},10000,10}, {{94,95},2500}, {{103,104},1000,1},
    {{109,110,111,113},2500}, {{112,114},1500}
};
struct Recipe { int pieces[6], to, cost, bars; };
constexpr Recipe recipes[] = {
    {{37,45},153,5000,5}, {{46,47,48,49,50,51},108,2500,0}, {{79,80,81,82},93,10000,10}
};

void name(const Book&, const Landmark& e, LandmarkResult& r)
{
    if (e.id != Workshop) return;
    label(r.name, "Artificer");
    label(r.hint, "A workshop for trading and creating artifacts.");
}

void query(const Book& game, const AdventureQuery& e, AdventureQueryResult& r)
{
    if (e.landmark.site == Workshop)
        hint(e, r, "Two jobs a day. The second costs double. Each takes up to " +
             to_string(game.measure("artificer",Metric::Duration,0)) + " movement.", 1200);
}

int packed(const Visit& e, int id)
{
    for (int i = 0; i < 64; ++i)
        if (e.items[i].id == id) return i;
    return -1;
}

struct Job {
    int from, slot, to, cost, bars;
    const Recipe* recipe = nullptr;
};

std::vector<Job> jobs(const Book& game, const Visit& e, int service)
{
    std::vector<Job> list;
    const bool enhanced = game.has("enhanced_artifacts");
    if (service == Sell) {
        for (int i = 0; i < 64; ++i) {
            const int id = e.items[i].id;
            if (id >= 7 && id < 171 && id != item::artifactLock && id != item::highlightedSlot && e.worth[id] > 0)
                list.push_back({id,i,id,game.measure("artificer",Metric::Reward,e.worth[id]),e.worth[id] / 4000 + 1});
        }
    } else if (service == Craft) {
        for (int id : {item::bootsOfSpeed, item::ringOfVitality})
            if (canBuy(e, id)) list.push_back({-1,-1,id,3000,0});
    } else if (service == Combine) {
        for (const Recipe& recipe : recipes) {
            if (!canBuy(e, recipe.to)) continue;
            bool available = true;
            for (int part : recipe.pieces)
                if (part && !worn(e, part) && packed(e, part) < 0) available = false;
            if (available)
                list.push_back({-1,-1,recipe.to,enhanced && recipe.to == 153 ? 7500 : recipe.cost,recipe.bars,&recipe});
        }
    } else for (int slot : wornSlots) {
        const int from = e.worn[slot];
        if (from < 7) continue;
        if (service == Improve) {
            for (const auto& upgrade : upgrades) {
                if (from != upgrade.from) continue;
                const int to = upgrade.to ? upgrade.to : from + 1;
                if (!canBuy(e, to)) continue;
                int coins = upgrade.cost;
                if (enhanced && (from == 76 || from == 77)) coins += coins / 2;
                if (game.has("artifact_boost") && (from == 57 || from == 58)) coins += 1000;
                list.push_back({from,slot,to,coins,upgrade.bars});
            }
        } else if (service == Exchange) {
            for (const auto& group : swaps) {
                if (std::find(std::begin(group.ids), std::end(group.ids), from) == std::end(group.ids)) continue;
                for (int to : group.ids)
                    if (to != from && canBuy(e, to))
                        list.push_back({from,slot,to,enhanced && group.ids[0] == 103 ? 7500 : group.cost,
                                        enhanced && group.ids[0] == 79 ? 3 : group.bars});
            }
        }
    }
    if (service != Sell && !e.mithril) {
        const int price = game.measure("artificer",Metric::Cost,0);
        for (auto& job : list) {
            // The invoice may bill a second copy of this price.
            job.cost = int(std::min<long long>(INT_MAX / 2, job.cost + 1LL * job.bars * price));
            job.bars = 0;
        }
    }
    return list;
}

string description(const Book& game, const Job& job)
{
    string text;
    if (job.from >= 7) text = game.name(thingArtifact, job.from) + " to ";
    text += game.name(thingArtifact, job.to);
    return text;
}

void order(const Book& game, const Visit& e, VisitResult& r, const Job& job)
{
    string text = "{Artificer}\n\n" + description(game, job);
    if (job.recipe) {
        text += "\n\nGive up";
        for (int part : job.recipe->pieces) {
            if (!part) break;
            text += "\n" + game.name(thingArtifact, part);
            if (worn(e, part)) {
                for (int slot : wornSlots)
                    if (e.worn[slot] == part) {
                        r.consume[slot] = 1;
                        break;
                    }
            } else r.discard[packed(e, part)] = 1;
        }
    } else if (job.slot >= 0) r.consume[job.slot] = 1;

    // A changed slot class may leave another artifact in the way. Make
    // room in the pack using the ingredients before stowing that item.
    static constexpr int classes[]{1,2,3,4,5,6,7,7,8,9,9,9,9,0,0,0,0,0,9};
    int displace = -1;
    for (int slot : wornSlots) {
        if (classes[slot] != e.places[job.to]) continue;
        const int id = e.worn[slot];
        if (id < 0 || r.consume[slot]) {
            displace = -1;
            break;
        }
        if (id >= 7 && id < 171 && id != item::artifactLock && id != item::highlightedSlot &&
            (displace < 0 || e.worth[id] < e.worth[e.worn[displace]])) displace = slot;
    }
    if (displace >= 0) text += "\nStow " + game.name(thingArtifact, e.worn[displace]) + ".";
    r.doff = displace;
    r.artifact = job.to;
    r.payment.change[gold] = -job.cost;
    r.payment.change[mithril] = -job.bars;
    r.movement = std::max(0, e.movement - game.measure("artificer",Metric::Duration,0));
    r.refreshFunds = 1;
    text += "\nSpend " + to_string(e.movement - r.movement) + " movement.";
    if (e.human) next(r, Arrive, text);
}

void display(const Book& game, const Visit& e, VisitResult& r, int service, int offset)
{
    const auto list = jobs(game, e, service);
    if (list.empty()) {
        next(r, Arrive, "You have no suitable artifacts for that service.");
        return;
    }
    if (offset < 0 || offset >= int(list.size())) offset = 0;
    r.memo[0] = service;
    r.memo[1] = offset;
    int n = 0;
    for (int i = offset; i < int(list.size()) && n < 10; ++i) {
        const auto& job = list[i];
        const string text = service == Sell ? game.name(thingArtifact, job.from) + "   #" + to_string(job.slot + 1)
                                            : description(game, job);
        row(r, n++, text, job.to, job.slot);
    }
    if (list.size() > 10) row(r, n, offset + n >= int(list.size()) ? "First page" : "Next page", NextPage);
    menu(r, Pick, service == Sell ? "Choose a backpack artifact to sell." : "Choose the work to commission.");
}

void visit(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Workshop)) return;
    if (!e.human) {
        long long value = 0;
        Job best{};
        for (int service : {Improve, Combine, Exchange}) {
            for (const Job& job : jobs(game, e, service)) {
                if (job.cost > e.wallet.resources[gold] || job.bars > e.wallet.resources[mithril]) continue;
                long long gain = e.worth[job.to];
                if (job.recipe) {
                    for (int id : job.recipe->pieces)
                        if (id) gain -= e.worth[id] / 2;
                } else gain -= e.worth[job.from];
                if (service == Exchange && job.slot >= 0 && e.worn[6] == e.worn[7] && job.from == e.worn[6])
                    gain += 2500;
                if (gain > value) {
                    best = job;
                    value = gain;
                }
            }
        }
        if (value) order(game, e, r, best);
        else r.reply = VisitReplyRefuse;
        return;
    }
    const int chosen = e.selection.id - 1;
    if (e.phase == Arrive) {
        menu(r, Service, "The Artificer takes two commissions each day. The second costs double.");
        row(r, 0, "Improve a worn artifact", Improve);
        row(r, 1, "Exchange a worn artifact", Exchange);
        row(r, 2, "Combine artifacts", Combine);
        row(r, 3, "Craft a new artifact", Craft);
        row(r, 4, "Sell a backpack artifact", Sell);
    } else if (e.phase == Service) {
        display(game, e, r, chosen, 0);
    } else if (e.phase == Pick && chosen == NextPage) {
        display(game, e, r, e.memo[0], e.memo[1] + 10);
    } else if (e.phase == Pick || e.phase == Sale) {
        const int service = e.memo[0];
        for (const auto& job : jobs(game, e, service)) {
            if (job.slot != e.selection.slot || job.to != chosen) continue;
            if (service != Sell) {
                order(game, e, r, job);
            } else if (e.phase == Pick) {
                menu(r, Sale, "Sell " + game.name(thingArtifact, job.from) + " for...");
                label(r.choices[0], to_string(job.cost) + " gold");
                if (e.mithril) label(r.choices[1], to_string(job.bars) + " Mithril");
            } else {
                const int currency = e.choice == 1 && e.mithril ? mithril : gold;
                const int amount = currency == gold ? job.cost : job.bars;
                if (amount <= 0 || amount != credit(e, currency, amount)) return;
                r.discard[job.slot] = 1;
                r.payment.change[currency] = amount;
                next(r, Arrive, "The Artificer buys your " + game.name(thingArtifact, job.from) + ".");
            }
            return;
        }
    }
}
}

namespace fishing {
enum Step {
    Arrive, CastLine, Draw, Oddity = 10, Trade, Beast = 20, Victory, Chest = 30, Open,
    Tunnel = 40, Dive, Count, Exit, Treasure, Reward
};

void name(const Book&, const Landmark& e, LandmarkResult& r)
{
    if (e.id == Well) label(r.name, "Fishing Well");
}

void query(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    if (e.landmark.site == Well && e.purpose != QueryPurposeValue)
        hint(e, r, e.landmark.randomMap ? "Four different catches each month, including a tunnel."
                                         : "Three different catches each month.");
}

void fill(const Book& game, const SiteStart& e, SiteStartResult& r)
{
    if (e.site != Well) return;
    std::vector<int> spells, gear;
    for (int id = 0; id < 70; ++id)
        if (e.level[id] > 0) spells.push_back(id);
    for (int id = 7; id <= 158; ++id)
        if (e.prices[id] >= 0 && id != item::artifactLock && id != item::highlightedSlot) gear.push_back(id);
    r.state[0] = game.roll(1, 7);
    r.state[1] = game.roll(0, 6);
    r.state[2] = spells.empty() ? -1 : spells[game.roll(0, int(spells.size()) - 1)];
    r.state[3] = gear.empty() ? -1 : gear[game.roll(0, int(gear.size()) - 1)];
    r.state[4] = spells.empty() ? -1 : spells[game.roll(0, int(spells.size()) - 1)];
    r.state[5] = game.roll(3, 8);
    r.state[6] = game.roll(0, 6);
    r.state[7] = game.roll(1, 3);
}

int beforeUpgrade(int unit)
{
    switch (unit) {
    case 123: return 115;
    case 125: return 113;
    case 127: return 112;
    case 129: return 114;
    case 136: return 35;
    case 137: return 19;
    case 170: case 171: return 137;
    case 168: return 111;
    case 169: return 9;
    case 173: return 29;
    default:
        if (unit >= 150 && unit <= 158) return unit == 158 ? 131 : 13 + (unit - 150) * 14;
        return unit > 0 && unit < 132 && unit % 2 && unit != 113 && unit != 115 ? unit - 1 : -1;
    }
}

bool otherTroops(const Visit& e, int slot)
{
    for (int i = 0; i < 7; ++i)
        if (i != slot && e.troops[i].unit >= 0 && e.troops[i].count > 0) return true;
    return false;
}

int bid(const Book& game, const Visit& e, int slot)
{
    const auto& t = e.troops[slot];
    if (t.unit < 0 || !t.count || t.banners || !otherTroops(e, slot) || e.costs[t.unit] <= 0) return 0;
    const int value = int(std::min<long long>(INT_MAX, 1LL * t.count * e.costs[t.unit]));
    return game.measure("fishing_well",Metric::Reward,value,0,0,0,credit(e, gold, INT_MAX));
}

void catchLine(const Book& game, const Visit& e, VisitResult& r, int slot)
{
    const int kind = game.roll(0, 30);
    const int spell = e.state[2];
    if (kind < 18) {
        static constexpr const char* finds[] = {"a soggy sandwich", "a single boot", "a rusty sword",
            "a lamb chop", "a fistful of mud", "a mossy stone", "a tiny trout", "a bucket with no bottom",
            "a mermaid's comb", "another fishing line", "a worm", "a bottle full of echoes",
            "a dragon's scale", "a sun hat", "an anchor", "an angry duck", "a lost cork", "an electric eel"};
        label(r.prompt, string("You reel in ") + finds[kind] + ".");
    } else if (kind == 18 && e.worn[15] < 0) {
        r.artifact = item::firstAidTent;
        label(r.prompt, "A waterproof First Aid Tent!");
    } else if (kind == 21) {
        const int loss = std::min(game.roll(2, 10), std::max(0, e.wallet.resources[gold]));
        r.payment.change[gold] = -loss;
        label(r.prompt, "You drop " + to_string(loss) + " gold down the well.");
    } else if (kind == 22 || kind == 19) {
        r.morale = kind == 19 ? 1 : -1;
        label(r.prompt, r.morale > 0 ? "A fine fish supper raises morale." : "A sudden storm dampens morale.");
    } else if (kind == 24 && spell >= 0 && e.allowed[spell] && !e.learned[spell] && e.spellbook) {
        r.spell = spell;
        r.pictures[0] = {Spell, spell};
        label(r.prompt, "A water spirit teaches you " + game.name(thingSpell, spell) + ".");
    } else if (kind >= 25 && kind <= 27) {
        const auto& t = e.troops[slot];
        const int amount = bid(game, e, slot);
        if (!amount) {
            label(r.prompt, "A gnome eyes your army, then disappears without making an offer.");
            return;
        }
        r.memo[0] = t.unit;
        r.memo[1] = t.count;
        r.memo[2] = amount;
        ask(r, Trade, "Sell " + troopName(game, t.unit, t.count) + " to a gnome for " + to_string(amount) + " gold?");
    } else if (kind >= 28) {
        std::vector<int> units;
        for (int unit = 0; unit <= creature::troll; ++unit)
            if (e.health[unit] > 0 && (unit < 132 || unit > 135)) units.push_back(unit);
        if (units.empty()) return;
        r.joiner = units[game.roll(0, int(units.size()) - 1)];
        r.joining = 1;
        label(r.prompt, "An unexpected passenger offers to join you.");
    } else label(r.prompt, "For a moment you think you've caught the Grail. It's a soup bowl.");
}

void open(const Book& game, const Visit& e, VisitResult& r, int slot)
{
    if (e.choice != 1) {
        r.reply = VisitReplyCancel;
        return;
    }
    const auto& t = e.troops[slot];
    const int id = e.state[3], scroll = e.state[4], amount = std::max(3, e.state[5]);
    const int kind = e.memo[0];
    if (kind == 1 && t.count > 0 && t.count < INT_MAX) {
        const int more = game.measure("fishing_well",Metric::Growth,t.count,0,0,t.count) - t.count;
        if (!more) return;
        r.stacks[slot] = {VisitUnitAdjust, t.unit, more};
        label(r.prompt, troopName(game, t.unit, more) + " join their comrades.");
    } else if (kind == 3) {
        int currency = e.state[6];
        if (currency == gold) currency = e.mithril ? mithril : gems;
        r.payment.change[currency] = credit(e, currency, amount);
        r.pictures[0] = {currency,r.payment.change[currency]};
        label(r.prompt, "You recover a cache of resources.");
    } else if (kind == 4 && canBuy(e, id) && hasRoom(e)) {
        r.artifact = id;
        r.pictures[0] = {Artifact,id};
        label(r.prompt, "You found " + game.name(thingArtifact, id) + ".");
    } else if (kind == 5 && t.count > 0 && beforeUpgrade(t.unit) >= 0) {
        const int base = beforeUpgrade(t.unit);
        for (int i = 0; i < 7; ++i)
            if (e.troops[i].unit == t.unit && !e.troops[i].banners)
                r.stacks[i] = {VisitUnitRetrain,base,e.troops[i].count};
        label(r.prompt, game.name(thingUnits, t.unit) + " without banners turn into " + game.name(thingUnits, base) + ".");
    } else if (kind == 6) {
        const int loss = std::min(t.count - !otherTroops(e, slot), std::max(1, t.count / 10) * e.state[7]);
        if (loss <= 0) {
            label(r.prompt, "A dart trap misses everyone.");
            return;
        }
        if (loss == t.count) r.stacks[slot].kind = VisitUnitDismiss;
        else r.stacks[slot] = {VisitUnitAdjust,t.unit,-loss};
        label(r.prompt, "Poisoned darts kill " + troopName(game, t.unit, loss) + ".");
    } else if (kind == 7 && scroll >= 0 && e.allowed[scroll] && hasRoom(e)) {
        r.scroll = scroll;
        r.pictures[0] = {Spell,scroll};
        label(r.prompt, "Inside is a scroll of " + game.name(thingSpell, scroll) + ".");
    } else {
        r.payment.change[gold] = credit(e, gold, amount * 100);
        label(r.prompt, "You recover " + to_string(r.payment.change[gold]) + " gold.");
    }
}

void deadEnd(const Book& game, const Visit& e, VisitResult& r)
{
    const int unit = e.expanded ? game.roll(creature::supremeArchangel, creature::sacredPhoenix) : creature::blackDragon;
    r.memo[0] = unit;
    r.memo[1] = game.roll(0, 5);
    r.memo[2] = game.roll(4, 8);
    r.memo[3] = game.roll(2000, 4000);
    ask(r, Treasure, "A " + game.name(thingUnit, unit) + " guards a hidden hoard in the tunnel. Attack?");
}

void visit(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Well)) return;
    if (!e.human) {
        r.reply = VisitReplyRefuse;
        return;
    }
    const int slot = std::clamp(e.state[1], 0, 6);
    const auto& t = e.troops[slot];
    switch (e.phase) {
    case Arrive:
        if (e.movement <= 0) label(r.prompt, "You have no movement left for fishing.");
        else ask(r, CastLine, "Spend up to 5000 movement to fish in the well?");
        break;
    case CastLine:
        if (e.choice == 1 && e.movement > 0) next(r, Draw);
        else r.reply = VisitReplyCancel;
        break;
    case Oddity: catchLine(game, e, r, slot); break;
    case Trade:
        if (e.choice != 1) r.reply = VisitReplyCancel;
        else if (t.unit == e.memo[0] && t.count == e.memo[1] &&
            e.memo[2] > 0 && bid(game, e, slot) == e.memo[2]) {
            r.stacks[slot].kind = VisitUnitDismiss;
            r.payment.change[gold] = e.memo[2];
            label(r.prompt, "The gnome pays for the troops.");
        }
        break;
    case Beast: fight(r, Victory, creature::waterElemental, 8, 1); break;
    case Chest:
        r.memo[0] = e.state[0];
        if (e.state[0] == 5 && beforeUpgrade(t.unit) < 0) r.memo[0] = 6;
        ask(r, Open, "You haul up a sealed chest. Open it despite the risk of a trap?");
        break;
    case Open: open(game, e, r, slot); break;
    case Tunnel: ask(r, Dive, "A passage opens beneath the well. Dive in?"); break;
    case Dive:
        if (e.choice == 1) {
            if (slot > 1) deadEnd(game, e, r);
            else {
                r.action = VisitFind;
                r.phase = Count;
                r.search = LookupWell;
                r.includeSelf = r.underVisitors = true;
            }
        } else r.reply = VisitReplyCancel;
        break;
    case Count:
        if (!e.hits) deadEnd(game, e, r);
        else {
            r.action = VisitFind;
            r.phase = Exit;
            r.search = LookupWell;
            r.includeSelf = r.underVisitors = true;
            r.pick = game.roll(0, e.hits - 1);
        }
        break;
    case Exit:
        // A tunnel to a covered well or back to its own mouth is a
        // dead end. Never redirect the visitor to a different exit.
        if (e.found && e.match == Well && (e.x != e.targetX || e.y != e.targetY || e.z != e.targetZ)) {
            r.action = VisitTravel;
            label(r.prompt, "The current carries you to another well.");
        } else deadEnd(game, e, r);
        break;
    case Treasure:
        if (e.choice == 1) fight(r, Reward, e.memo[0], 1);
        else r.reply = VisitReplyCancel;
        break;
    case Reward:
        if (e.victory) {
            r.payment.change[e.memo[1]] = credit(e, e.memo[1], e.memo[2]);
            r.payment.change[gold] = credit(e, gold, e.memo[3]);
            r.pictures[0] = {e.memo[1],e.memo[2]};
            r.pictures[1] = {gold,e.memo[3]};
            label(r.prompt, "The guardian's hoard is yours.");
        }
    }
}
}

namespace cave {
// A cave keeps up to four independent rooms. A cleared room is empty.
// The entrance, the healed hermits and the room variants are saved too.
enum Room {
    Empty, Archers, Den, Maze, Graves, Golems, Liches, Imps, Mirror,
    Rogues, Hermit, Pool, Orb, Cache, Altar
};
enum Step {
    Door, Challenge, Entered, Explore, Passage, Battle, Won, Bargain,
    RogueVictory, Search, Survivor, Fate, Study, Worship
};
constexpr const char* rooms[] = {"Empty", "Sharpshooter ambush", "Basilisk den", "Minotaur maze",
    "Haunted graves", "Golem vault", "Lich sanctuary", "Familiar hive", "Mirror chamber",
    "Rogue hideout", "Hermit", "Enchanted pool", "Crystal orb", "Hidden cache", "Ancient altar"};
constexpr int enemies[] = {137,107,79,159,116,65,43,7};
constexpr int numbers[] = {70,84,56,210,70,77,175,7};
constexpr int coins[] = {5000,7000,8000,3000,9000,5000,4000,5000};
constexpr int goods[] = {3,1,5,4,0,1,3,2};
constexpr int booty[] = {52,53,46,47,48,49,50,51,64,63,65,112,114,111,80,82,81,79,92,93,
                         117,116,115,125,126,91,86,88,89,87};
constexpr const char* cargo[] = {"rare books", "mandrake roots", "tulip bulbs", "toys", "wine",
                                 "dog armor", "three-handed swords", "spent wands"};
constexpr const char* lessons[]{"Wealth", "Combat", "Magic", "Voodoo"};
constexpr const char* mastery[]{"Double gold from treasure chests.", "Your troops can retaliate repeatedly.",
    "Cast twice in the first round.", "Melee attacks strip flight and shooting."};
constexpr const char* favors[]{"Poison attacks", "Forked Magic Arrow", "Double level-one troops' health",
                               "Each round adds Attack, Defense and Speed"};
constexpr int spells[]{41,53,27,43}, mana[]{15,25,10,10};

void name(const Book&, const Landmark& e, LandmarkResult& r)
{
    if (e.id == Cave) label(r.name, "Adventure Cave");
}

void generate(const Book& game, int* state)
{
    state[0] = game.roll(2, 4);
    state[7] = game.roll(1, 1000000);
    // Always include a fight. Draw the remaining passages without replacement.
    std::vector<int> choices{Rogues,Hermit,Pool,Orb,Cache,Altar};
    state[1] = game.roll(Archers, Mirror);
    for (int i = Archers; i <= Mirror; ++i)
        if (i != state[1]) choices.push_back(i);
    for (int room = 2; room <= state[0]; ++room) {
        const int chosen = game.roll(0, int(choices.size()) - 1);
        state[room] = choices[chosen];
        choices.erase(choices.begin() + chosen);
    }
}

void found(const Book& game, const SiteStart& e, SiteStartResult& r)
{
    if (e.site == Cave) generate(game, r.state);
}

void query(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& cave = e.landmark;
    if (cave.site != Cave) return;
    if (!cave.state[5]) hint(e, r, "The passages are guarded by Infernal Troglodytes.");
    else {
        int n = 0;
        for (int i = 1; i <= 4; ++i) n += cave.state[i] > 0;
        hint(e, r, n ? "Passages still open   " + to_string(n) : "All the chambers are empty.");
    }
}

int priority(int item)
{
    const auto it = std::find(std::begin(booty), std::end(booty), item);
    return it == std::end(booty) ? 0 : int(it - std::begin(booty)) + 1;
}

void target(const Book&, const RogueTarget& e, RogueTargetResult& r)
{
    for (int i : forge::wornSlots) {
        const int value = priority(e.items[i]);
        if (value > r.priority) {
            r.slot = i;
            r.priority = value;
        }
    }
}

int rating(const Visit& e, int disposition)
{
    long long hp = 0;
    bool friends = false;
    for (const auto& t : e.troops) {
        if (t.unit < 0 || !t.count) continue;
        friends |= t.unit == creature::rogue;
        hp += static_cast<long long>(e.health[t.unit]) * t.count;
    }
    return disposition + friends + (hp > 2000);
}

int fee(const Book& game, const Visit& e, int service, int disposition)
{
    static constexpr int prices[]{1350,7500,4000,3000};
    int sum = prices[service];
    if (service == 3) sum *= 1 + std::max(0, priority(e.loot) - 1) / 10;
    return game.measure("adventure_cave",Metric::Cost,sum,rating(e, disposition));
}

constexpr int recruits = 15;

int recruitSlot(const Visit& e)
{
    int empty = -1;
    for (int i = 0; i < 7; ++i) {
        const auto& t = e.troops[i];
        if (t.unit == creature::rogue && t.count <= INT_MAX - recruits) return i;
        if (!t.count && empty < 0) empty = i;
    }
    return empty;
}

bool available(const Visit& e, int service)
{
    switch (service) {
    case 0: return recruitSlot(e) >= 0;
    case 1: return e.mine >= 0;
    case 2: return e.victim >= 0;
    case 3: return e.thief >= 0 && e.loot >= 7 && hasRoom(e);
    default: return false;
    }
}

void rogues(const Book& game, const Visit& e, VisitResult& r, int at, int disposition)
{
    const bool hired = e.personal[5] == e.day;
    if (e.phase == Passage) {
        const bool asleep = game.roll(0, 5) == 5;
        r.memo[1] = asleep ? 100 : 200;
        menu(r, Bargain, asleep ? "The rogues are asleep. Strike now or wake them to bargain?"
                               : "The rogues offer one contract per day.");
        row(r, 0, "Fight " + troopName(game, creature::rogue, r.memo[1]), 4);
        const string names[] = {"Recruit " + to_string(recruits) + " Rogues", "Seize a rival gold mine",
            "Ambush " + string(e.victimName) + " next turn", "Steal " + string(e.lootName) + " from " + e.thiefName};
        int n = 1;
        if (!hired)
            for (int i = 0; i < 4; ++i)
                if (available(e, i))
                    row(r, n++, names[i] + "   " + to_string(fee(game, e, i, disposition)) + " gold", i);
    } else if (e.phase == Bargain) {
        const int order = e.selection.id - 1;
        if (order == 4) {
            fight(r, RogueVictory, creature::rogue, e.memo[1], 2);
            return;
        }
        if (hired || !available(e, order)) {
            r.reply = VisitReplyRefuse;
            return;
        }
        const int amount = fee(game, e, order, disposition);
        if (e.wallet.resources[gold] < amount) {
            r.reply = VisitReplyRefuse;
            label(r.prompt, "The rogues demand payment in advance.");
            return;
        }
        r.payment.change[gold] = -amount;
        r.personal[5] = e.day;
        r.job = order;
        if (!order) {
            // These are paid recruits. Reserve the actual stack with the
            // payment so a full army cannot forfeit the contract.
            const int slot = recruitSlot(e);
            r.stacks[slot] = {e.troops[slot].count ? VisitUnitAdjust : VisitUnitRecruit,
                              creature::rogue, recruits};
        }
        label(r.prompt, "The rogues accept your gold.");
    } else if (e.phase == RogueVictory && e.victory) {
        r.state[at + 1] = Empty;
        r.payment.change[gold] = credit(e, gold, 2000 + 100 * game.roll(0, 20));
        r.payment.change[gems] = credit(e, gems, game.roll(3, 8));
        r.pictures[0] = {gold,r.payment.change[gold]};
        r.pictures[1] = {gems,r.payment.change[gems]};
        next(r, Search, "You seize the rogues' purses.");
    }
}

void survivor(const Book& game, const Visit& e, VisitResult& r, int at)
{
    if (e.phase == Search) {
        r.action = VisitFind;
        r.phase = Survivor;
        r.pick = 7 * at;
        r.wrapPick = 1;
        r.search = LookupObelisk;
    } else if (e.phase == Survivor && e.found) {
        ask(r, Fate, "A survivor offers to show you a hidden treasure if you spare him. Accept?");
    } else if (e.phase == Fate && e.found) {
        if (e.choice == 1) {
            r.job = 4;
            r.expose = 3;
            r.look = 1500;
            label(r.prompt, "Look for the treasure at this obelisk.");
        } else {
            r.morale = e.hero < 48 ? -2 : e.hero < 96 ? 2 : 0;
            label(r.prompt, "You leave the rogue to his fate.");
            if (e.hero >= 48 && game.roll(1, 4) == 1) {
                static constexpr int pockets[]{8,14,20,26,37,45,105,107,56,52};
                const int item = pockets[game.roll(0, 9)];
                if (!canBuy(e, item)) return;
                if (hasRoom(e)) {
                    r.artifact = item;
                    r.stow = 1;
                    r.pictures[0] = {Artifact,item};
                } else {
                    r.personal[7] = item;
                    label(r.prompt, "You find an artifact. Return to a cave with room in your backpack.");
                }
            }
        }
    }
}

void hermit(const Book& game, const Visit& e, VisitResult& r, int at, int subject, int need)
{
    const int known = e.personal[subject];
    if (known >= 3 || e.personal[4] == e.day) {
        label(r.prompt, known >= 3 ? "You have mastered this discipline." : "You can study again tomorrow.");
        return;
    }
    int gift = -1;
    const bool healed = e.state[6] & (1 << at);
    if (need == 1 && !healed && e.mastery[skill::firstAid] < 3) {
        for (int id : {6,94,95,96}) {
            if (gift >= 0) break;
            for (int slot = 0; slot < 19; ++slot)
                if (e.worn[slot] == id) {
                    gift = slot;
                    break;
                }
        }
        if (gift < 0) {
            label(r.prompt, "The hermit is ill. Bring Expert First Aid, a tent, a Ring of Vitality, a Ring of Life or a Vial of Lifeblood.");
            return;
        }
    } else if (need == 2) {
        for (int i = 1; i <= e.state[0]; ++i)
            if (e.state[i] > Empty && e.state[i] <= Rogues) {
                label(r.prompt, "The hermit asks you to defeat the other inhabitants of this cave first.");
                return;
            }
    } else if (need == 3) {
        bool empty = true;
        for (int slot : forge::wornSlots) empty &= e.worn[slot] < 0;
        for (const auto& item : e.items) empty &= item.id < 0;
        if (!empty) {
            label(r.prompt, "The hermit asks you to leave all artifacts behind, except your book and war machines.");
            return;
        }
    }
    if (e.phase == Passage) {
        r.memo[1] = gift;
        r.memo[2] = gift >= 0 ? e.worn[gift] : -1;
        r.memo[3] = known;
        string text = "Study " + string(lessons[subject]) + " with the hermit? Lesson " + to_string(known + 1) + " of 3.";
        if (gift >= 0) text += "\nGive the hermit your " + game.name(thingArtifact, e.worn[gift]) + ".";
        text += "\n\nAt mastery   " + string(mastery[subject]);
        ask(r, Study, text);
    } else if (e.phase == Study && e.choice == 1 && known == e.memo[3] && gift == e.memo[1] &&
               (gift < 0 || e.worn[gift] == e.memo[2])) {
        if (gift >= 0) r.consume[gift] = 1;
        if (need == 1) r.state[6] |= 1 << at;
        r.personal[subject] = known + 1;
        r.personal[4] = e.day;
        if (known == 2) {
            r.state[at + 1] = Empty;
            label(r.prompt, mastery[subject]);
        } else label(r.prompt, "The hermit will teach you more tomorrow.");
    }
}

void monsters(const Book& game, const Visit& e, VisitResult& r, int at, int room, int variant)
{
    const int index = room - 1;
    const int unit = room == Graves && !e.expanded ? creature::wraith : enemies[index];
    if (e.phase == Passage) {
        ask(r, Battle, "Challenge " + troopName(game, unit, numbers[index]) + " in the " + rooms[room] + "?");
    } else if (e.phase == Battle && e.choice == 1) {
        fight(r, Won, unit, numbers[index], index + 3 + (variant % 2 ? 10 : 0));
    } else if (e.phase == Won && e.victory) {
        r.state[at + 1] = Empty;
        if (room == Den || (room == Graves && e.expanded)) return;
        r.payment.change[gold] = credit(e, gold, coins[index]);
        r.pictures[0] = {gold,r.payment.change[gold]};
        if (index < 4) {
            const int resource = goods[index];
            r.payment.change[resource] = credit(e, resource, 5);
            r.pictures[1] = {resource,r.payment.change[resource]};
            label(r.prompt, "You claim the chamber's treasure.");
        } else {
            const int item = goods[index];
            ++r.journal.cargo[item];
            label(r.prompt, "You claim the gold and take the " + string(cargo[item]) + " to trade.");
        }
    }
}

void wonders(const Book& game, const Visit& e, VisitResult& r, int at, int room, int variant)
{
    const int flag = 1 << variant;
    if (room == Pool) {
        if (e.journal.pools & flag) label(r.prompt, "This pool has already blessed you this week.");
        else if (!e.allowed[spells[variant]]) label(r.prompt, "The pool is dormant.");
        else {
            r.journal.pools |= flag;
            label(r.prompt, "For the rest of the week your troops begin battle with " +
                  game.name(thingSpell, spells[variant]) + ".");
        }
    } else if (room == Orb) {
        static constexpr const char* visions[]{"Reveal enemy heroes", "Reveal enemy towns",
                                              "Hide your heroes", "Hide your towns"};
        r.job = 5 + variant;
        label(r.prompt, visions[variant]);
    } else if (room == Cache) {
        static constexpr int amount[]{2000,1500,1000,0};
        r.payment.change[gold] = credit(e, gold, amount[variant]);
        ++r.journal.cargo[4 + variant];
        r.state[at + 1] = Empty;
        if (amount[variant]) r.pictures[0] = {gold,r.payment.change[gold]};
        label(r.prompt, "You recover " + string(cargo[4 + variant]) + " from the cache.");
    } else if (room == Altar) {
        if (e.journal.altars & flag) label(r.prompt, "This power is already active.");
        else if (e.mana < mana[variant]) label(r.prompt, "The altar requires " + to_string(mana[variant]) + " spell points.");
        else if (e.phase == Passage)
            ask(r, Worship, string(favors[variant]) + ". Spend " + to_string(mana[variant]) +
                " spell points for this power until the end of the week?");
        else if (e.phase == Worship && e.choice == 1) {
            r.mana = e.mana - mana[variant];
            r.journal.altars |= flag;
            label(r.prompt, "The altar accepts your offering.");
        }
    }
}

void visit(const Book& game, const Visit& e, VisitResult& r)
{
    if (!claim(e, r, Cave)) return;
    r.closed = 1;
    if (!e.human) return;
    if (e.phase == Door) {
        if (e.personal[7] >= 7) {
            const int id = e.personal[7];
            if (!hasRoom(e)) {
                label(r.prompt, "Make room in your backpack to collect the rogue's artifact.");
                return;
            }
            if (canBuy(e, id)) {
                r.artifact = id;
                r.stow = 1;
                r.pictures[0] = {Artifact,id};
            }
            r.personal[7] = 0;
            next(r, Door, "You return for the rogue's treasure.");
        } else if (!e.state[0]) {
            generate(game, r.state);
            next(r, Door);
        } else if (!e.state[5]) ask(r, Challenge, "Fight 70 Infernal Troglodytes to open the cave?");
        else next(r, Explore);
        return;
    }
    if (e.phase == Challenge) {
        if (e.choice == 1) fight(r, Entered, creature::infernalTroglodyte, 70, 1);
        else r.reply = VisitReplyCancel;
        return;
    }
    if (e.phase == Entered && e.victory) {
        r.state[5] = 1;
        next(r, Explore);
        return;
    }
    if (!e.state[5]) return;
    if (e.phase == Explore) {
        int n = 0;
        for (int i = 0; i < std::min(e.state[0],4); ++i) {
            const int room = e.state[1 + i];
            if (room > Empty && room <= Altar)
                row(r, n++, "Passage " + to_string(i + 1) + "   " + rooms[room], room, i);
        }
        if (n) menu(r, Passage, "Which passage will you explore? You can return for the others.");
        else label(r.prompt, "The chambers are deserted.");
        return;
    }
    const int at = e.phase == Passage ? e.selection.slot : e.memo[0];
    if (unsigned(at) >= 4 || at >= e.state[0]) return;
    if (e.phase == Search || e.phase == Survivor || e.phase == Fate) {
        survivor(game, e, r, at);
        return;
    }
    const int room = e.state[1 + at];
    // The rogue menu replaces the passage key with its service key.
    const int selected = e.phase == Bargain || e.phase == RogueVictory ? Rogues : e.selection.id - 1;
    if (room <= Empty || room > Altar || room != selected) {
        r.reply = VisitReplyRefuse;
        return;
    }
    if ((e.phase == Battle || e.phase == Study || e.phase == Worship) && e.choice != 1) {
        r.reply = VisitReplyCancel;
        return;
    }
    r.memo[0] = at;
    const int variant = (e.state[7] >> (at * 4)) & 3;
    const int need = (e.state[7] >> (at * 4 + 2)) & 3;
    if (room <= Mirror) monsters(game, e, r, at, room, variant);
    else if (room == Rogues) rogues(game, e, r, at, variant);
    else if (room == Hermit) hermit(game, e, r, at, variant, need);
    else wonders(game, e, r, at, room, variant);
}

void enter(const Book&, const AdventureEnter& e, AdventureEnterResult& r)
{
    const auto& visit = e.visit;
    if (visit.object == 57) {
        if (visit.human) r.task = EntryTaskTrail;
        return;
    }
    struct Buyer { int object, item, price; };
    static constexpr Buyer buyers[]{
        {88,0,1000},{89,0,2000},{90,0,3000},{112,2,2000},{113,1,5000},
        {98,3,1000},{95,4,2000},{23,5,2000},{51,6,2000},{47,7,4000}
    };
    for (const auto& buyer : buyers) {
        if (buyer.object != visit.object || (visit.object == 98 && !e.market)) continue;
        const int count = e.cargo[buyer.item];
        if (count < 1 || count > (INT_MAX - std::max(0,visit.wallet.resources[gold])) / buyer.price) return;
        r.item = buyer.item;
        r.cargo = count;
        r.payment.change[gold] = count * buyer.price;
        if (visit.human) {
            r.ask = 1;
            label(r.text, "Sell your " + string(cargo[buyer.item]) + " for " + to_string(r.payment.change[gold]) + " gold?");
            label(r.found, "Your buyer hands you the gold.");
            label(r.declined, "You keep the goods.");
        }
        return;
    }
}

void trail(const Book& game, const CaveTrail& e, CaveTrailResult& r)
{
    if (!e.obelisks || !e.here) return;
    static constexpr int prizes[][10] = {{9,17,22,27,31,38,41,97,69,91},{56,57,63,65,100,107,59,66,67,92}};
    for (int at = 0; at < 4; ++at) {
        if (!(e.leads & (1 << at)) || 1 + at * 7 % e.obelisks != e.here) continue;
        r.leads &= ~(1 << at);
        if (game.roll(1, 5) == 1) label(r.prompt, "The rogue lied. There is nothing under this stone.");
        else {
            r.gold = 2500 + 500 * game.roll(0, 5);
            for (int i = 0; i < 2; ++i) r.prizes[i] = prizes[i][game.roll(0, 9)];
            label(r.prompt, "The rogue spoke the truth! You find a buried treasure.");
        }
        return;
    }
}

void notes(const Book&, const HeroNotes& e, HeroNotesResult& r)
{
    for (int i = 0; i < 4; ++i)
        if (e.lessons[i])
            label(r.lines[i], string(lessons[i]) + "   " + to_string(e.lessons[i]) + "/3   " + mastery[i]);
    for (int i = 0; i < 8; ++i)
        if (e.cargo[i]) label(r.lines[4 + i], to_string(e.cargo[i]) + " lots of " + cargo[i]);
}

void quote(const Book&, const AdventureQuote& e, AdventureQuoteResult& r)
{
    if (e.wealthy && e.goods.kind == GoodsChest)
        r.increase = std::max(0, std::min(e.goods.quantity, e.goods.limit - e.goods.quantity));
}

void morning(const Book& game, const Turn& e, TurnResult& r)
{
    const auto& plans = e.contracts;
    if (e.phase != TurnPhaseBegin || !plans.active) return;
    auto notice = [&](int step, const string& text) {
        r.prompt.kind = PromptNotice;
        label(r.prompt.text, text);
        r.step = step;
    };
    if (e.subject == TurnSubjectSummary) {
        if (e.weekday == 1 && e.step == 0) {
            r.resolve = ContractExpire;
            r.step = 1;
        } else r.walk = WalkHeroesThenSummary;
    } else if (e.subject == TurnSubjectHero && plans.buyer) {
        if (e.interactive && !e.step) {
            notice(1, string(plans.customer) + " hired rogues to ambush " + e.hero.name + "!");
            return;
        }
        r.resolve = ContractAmbush;
        r.step = 2;
        if (e.hero.placed)
            for (const auto& t : e.army)
                if (t.unit >= 0 && t.count > 0) {
                    r.hero.prize = {PrizeEncounter,creature::rogue,210};
                    break;
                }
    } else if (e.subject == TurnSubjectHero && plans.stolen) {
        if (e.interactive && e.step != 3) {
            notice(3, "Rogues stole " + game.name(thingArtifact, plans.stolen) + " from " + e.hero.name + ".");
            r.prompt.count = 1;
            r.prompt.pictures[0].kind = Artifact;
            r.prompt.pictures[0].number = plans.stolen;
        } else r.resolve = ContractTheft;
    } else if (e.subject == TurnSubjectAfterHeroes && plans.mine) {
        if (e.interactive && !e.step) notice(1, "Rogues have seized one of your gold mines!");
        else r.resolve = ContractMine;
    }
}

// Arena number 1 is the fork, 2 the rogue hideout and 3-10 the eight
// monster chambers. Positions are in party slot order on the 17x11 field.
constexpr Obstacle walls[][64] = {
    {{47,36},{47,155},{47,146},{46,92},{46,178},{45,63},{44,43},{44,103},{20,99},{79,160},
     {45,184},{80,14},{46,6},{60,51}},
    {{45,18},{46,3},{44,38},{46,171},{47,173},{40,163},{41,77},{55,167},{42,65},{40,99},
     {43,47},{37,154}},
    {{45,18},{42,29},{35,86},{35,120},{35,92},{35,126},{47,182}},
    {{0,69},{3,171},{57,105},{3,38},{3,160},{1,127},{3,96},{57,60},{0,11},{3,6}},
    {{79,14},{79,15},{79,20},{79,21},{79,22},{79,23},{79,24},{79,25},{79,26},{79,27},
     {79,28},{79,29},{79,32},{79,38},{79,49},{79,52},{79,53},{79,54},{79,55},{79,58},
     {79,59},{79,60},{79,61},{79,62},{79,63},{79,64},{79,81},{79,88},{79,89},{79,90},
     {79,91},{79,92},{79,95},{79,96},{79,97},{79,98},{79,107},{79,114},{79,115},{79,120},
     {79,121},{79,122},{79,125},{79,126},{79,127},{79,128},{79,129},{79,132},{79,148},{79,149},
     {79,154},{79,155},{79,156},{79,157},{79,158},{79,159},{79,160},{79,163},{79,166},{79,179},
     {79,180},{79,185}},
    {{64,36},{62,103},{62,138},{62,173},{61,71},{61,124},{61,24},{61,143},{67,158},{61,110},
     {61,59},{69,24},{61,78},{61,146},{62,165},{66,150},{62,132},{62,99},{61,64},{65,28}},
    {{80,8},{80,10},{79,25},{79,29},{80,42},{80,44},{79,65},{80,76},{80,78},{79,93},
     {79,97},{80,110},{80,112},{79,133},{80,144},{80,146},{79,161},{79,165},{80,178},{80,180}},
    {{57,20},{3,106},{38,159},{67,160},{23,162},{20,179},{2,171},{38,74},{20,27},{20,9},
     {68,24}},
    {{80,43},{53,56},{82,78},{53,86},{80,105},{81,113},{82,139},{79,143},{53,161},{51,18},
     {81,183},{80,171},{80,30}},
    {{75,22},{75,23},{75,24},{75,25},{75,26},{75,38},{75,45},{75,46},{75,47},{75,48},
     {75,49},{75,55},{75,56},{75,57},{75,58},{75,59},{75,66},{75,71},{75,78},{75,79},
     {75,80},{75,81},{75,82},{75,88},{75,89},{75,90},{75,91},{75,92},{75,99},{75,104},
     {75,111},{75,112},{75,113},{75,114},{75,115},{75,121},{75,122},{75,123},{75,124},{75,125},
     {75,132},{75,137},{75,144},{75,145},{75,146},{75,147},{75,148},{75,154},{75,155},{75,156},
     {75,157},{75,158}},
};
constexpr int positions[][14] = {
    {57,59,90,77,125,111,127,3,133,30,137,70,164,174},
    {36,53,69,86,103,121,138,41,58,75,93,109,127,144},
    {96,92,88,86,90,94,98,140,39,142,41,144,43,146},
    {21,53,56,89,121,124,157,31,48,65,82,116,133,150},
    {1,35,69,86,103,137,171,80,31,147,47,131,48,164},
    {89,57,125,93,61,129,97,42,162,131,56,160,63,123},
    {1,35,69,86,103,137,171,94,26,162,96,28,164,95},
    {35,52,69,86,103,120,137,31,167,99,66,134,64,132},
    {74,76,91,93,95,108,110,57,59,61,90,97,125,129},
    {39,72,105,138,130,97,64,42,75,108,141,128,95,62},
};
constexpr GuardHex arrivals[][12] = {
    {{70,10,4,0}, {70,10,31,0}, {70,10,48,0}, {70,10,173,0}, {70,10,165,0}},
    {{143,10,60,0}, {143,10,95,0}, {143,10,129,0}, {143,10,110,0}, {143,10,80,0}, {143,10,47,0}, {143,10,133,0}, {143,10,148,0}},
    {},
    {},
    {},
    {},
    {{116,10,27,0}, {116,10,163,0}, {35,90,99,0}},
    {},
    {{43,25,58,0}, {43,25,60,0}, {43,25,73,0}, {43,25,78,0}, {43,25,107,0}, {43,25,112,0}, {43,25,126,0}, {43,25,127,0}, {43,25,128,0}, {45,30,38,0}, {45,30,45,0}, {45,30,164,0}},
    {},
};
constexpr int mines[] = {40,42,82,83,116,117,141,143,145,57,58,59,60,124,125,126,127,128,129};
constexpr int sand[] = {76,77,93,94,95,110,111};

void formation(const BattleDeploy& e, BattleDeployResult& r, int layout)
{
    // Slots are the rear hexes. The other half faces the opposing edge.
    // Left  [rear][+] --->       <--- [-][rear]  Right
    // Keep every legal home before finding space for displaced troops.
    bool used[187]{};
    int plan[14]{};
    auto free = [&](int hex) {
        return hex > 0 && hex < 186 && hex % 17 != 0 && hex % 17 != 16 && !used[hex] && !e.blocked[hex];
    };
    for (int pass = 0; pass <= 1; ++pass) {
        for (int i = 0; i < 14; ++i) {
            if (e.slots[i].unit < 0 || plan[i]) continue;
            const int step = e.slots[i].wide ? (i < 7 ? 1 : -1) : 0;
            const int home = positions[layout - 1][i];
            int pos = 0;
            if (free(home) && free(home + step)) pos = home;
            else if (!pass) continue;
            else {
                int best = INT_MAX;
                for (int hex = 1; hex < 186; ++hex) {
                    if (!free(hex) || !free(hex + step)) continue;
                    const int dx = 2 * (hex % 17 - home % 17) + home / 17 % 2 - hex / 17 % 2;
                    const int dy = hex / 17 - home / 17;
                    const int distance = dx * dx + 3 * dy * dy;
                    if (distance < best) {
                        best = distance;
                        pos = hex;
                    }
                }
            }
            if (!pos) return;
            plan[i] = pos;
            used[pos] = used[pos + step] = true;
        }
    }
    std::copy(std::begin(plan), std::end(plan), r.positions);
}

void deploy(const Book&, const BattleDeploy& e, BattleDeployResult& r)
{
    if (e.site != Cave || e.severity <= 0) return;
    const int layout = 1 + (e.severity - 1) % 10;
    if (e.stage == Arena) {
        auto& terrain = r.terrain;
        r.setTerrain = terrain.cavern = terrain.noTactics = terrain.noMachines = 1;
        const auto& obstacles = walls[layout - 1];
        std::copy(std::begin(obstacles), std::end(obstacles), terrain.walls);
        for (int i = 0; i < 7; ++i)
            terrain.guards[i] = layout == 10 ? std::max(1, e.slots[i].count) :
                std::max(1, e.enemies / 7 + (i < e.enemies % 7));
    } else if (e.stage == Placed) {
        const auto& extra = arrivals[layout - 1];
        if (extra[0].count) {
            r.arrivals.radius = 19;
            std::copy(std::begin(extra), std::end(extra), r.arrivals.stacks);
        }
        if (layout == 3) std::copy(std::begin(mines), std::end(mines), r.arrivals.mines);
        if (layout == 8) std::copy(std::begin(sand), std::end(sand), r.arrivals.sand);
    } else if (!e.stage) formation(e, r, layout);
}

void hazards(const BattleAction& e, ScenePlan& plan)
{
    const auto& scene = e.scene;
    const int layout = 1 + (scene.severity - 1) % 10;
    const int round = e.battle.round;
    auto last = [&](int unit) {
        for (int i = 41; i >= SideSlots; --i)
            if (scene.members[i].generation && scene.members[i].unit == unit) return i;
        return -1;
    };
    int n = 0;
    if (layout == 3 && scene.severity > 10 && round > 0) {
        const int archer = last(creature::sharpshooter);
        if (archer < 0) return;
        for (int hex : {63,148}) plan.effects[n++] = {Ground,archer,0,hex,13,1,1};
    } else if (layout == 4 && round == 1) {
        const int basilisk = last(creature::greaterBasilisk);
        if (basilisk < 0) return;
        plan.effects[n++] = {Activate,0,basilisk,0,0,0,0};
        for (int i = 0; i < SideSlots; ++i)
            if (scene.members[i].generation)
                plan.effects[n++] = {Influence,0,i,0,70,0,3};
        plan.focus = basilisk;
        plan.redraw = 1;
        label(plan.cue.sound, "PARALYZE.wav");
    } else if (layout == 7) {
        const int mage = last(creature::archMage);
        if (round == 0) {
            if (mage >= 0) plan.effects[0] = {Influence,0,mage,0,34,3,3};
            return;
        }
        if (round == 1) {
            const int sapper = mage >= 0 ? mage : last(creature::goldGolem);
            if (sapper >= 0)
                for (int hex : {25,93,161}) plan.effects[n++] = {Ground,sapper,0,hex,64,3,3};
        }
        if (mage >= 0)
            for (int i = 0; i < SideSlots; ++i)
                if (scene.members[i].generation && scene.members[i].hex >= 0)
                    plan.effects[n++] = {Cast,mage,i,0,15,1,1};
    } else if (layout == 8 && scene.severity > 10 && round == 1) {
        for (int i = 0; i < SideSlots; ++i)
            if (scene.members[i].generation && scene.members[i].living)
                plan.effects[n++] = {Influence,0,i,0,71,3,4};
        if (n) label(plan.message, "Poison seeps from the walls.");
    }
}

enum Flags { Counter = 1, Steal = 2, Venom = 4, ForkedArrow = 8, ExtraSpell = 16 };

void powers(const BattleAction& e, BattleActionResult& r)
{
    const int round = e.battle.round;
    for (int side = 0; side < 2; ++side) {
        const auto& study = e.scene.study[side];
        int flags = 0;
        if (study.lessons[1] >= 3) flags |= Counter;
        if (study.lessons[3] >= 3) flags |= Steal;
        if (study.altars & 1) flags |= Venom;
        if (study.altars & 2) flags |= ForkedArrow;
        if (!round && study.lessons[2] >= 3) flags |= ExtraSpell;
        if (flags != (side ? e.right[0] : e.left[0]))
            (side ? r.right[0] : r.left[0]) = {1, flags};

        const bool vitality = !round && (study.altars & 4);
        const bool gain = round > 0 && round <= 20 && (study.altars & 8);
        if (!vitality && !gain && (round || !study.pools)) continue;
        auto& group = r.scene.groups[side];
        if (gain) group.attack = group.defense = group.speed = 2;
        if (!round)
            for (int i = 0; i < 4; ++i)
                if (study.pools & (1 << i)) group.spells[i] = {spells[i],3,255};
        for (int slot = 0; slot < SideSlots; ++slot) {
            const auto& member = e.scene.members[side * SideSlots + slot];
            if (!member.generation) continue;
            group.units[slot] = 1;
            if (vitality && !member.tier && member.health > 0 && member.health <= INT_MAX / 2)
                group.health[slot] = 2 * member.health;
        }
    }
}

void strike(const Book&, const BattleStrike& e, BattleStrikeResult& r)
{
    if (e.stage != 2 || !e.acting || e.battle.placement) return;
    const auto& source = e.impact.source;
    const auto& target = e.impact.target;
    if (target.hp <= 0 || unsigned(source.stack.side) >= 2 || unsigned(target.stack.side) >= 2) return;
    const int attack = source.stack.side ? e.right[0] : e.left[0];
    const int defense = target.stack.side ? e.right[0] : e.left[0];
    if ((attack & Steal) && (target.flying || target.shooting)) {
        r.target.ground = target.flying;
        r.target.disarm = target.shooting;
        label(r.target.cue.message, string("Voodoo strips ") + target.name + " of special abilities.");
        label(r.target.cue.sound, "SACRIF1.wav");
        r.target.cue.effect = 51;
        r.target.cue.delay = 100;
    }
    const int unit = target.stack.unit;
    if ((defense & Counter) && target.retaliations < 5000 && unit != 124 &&
        (unit < creature::catapult || unit > creature::arrowTowers))
        r.target.restoreAnswer = 1;
}

void battle(const Book&, const BattleAction& e, BattleActionResult& r)
{
    if (e.battle.placement) return;
    if (e.stage == Round) {
        powers(e, r);
        return;
    }
    if (e.stage == Environment) {
        if (e.scene.site == Cave && e.scene.severity > 0) hazards(e, r.scene);
        return;
    }
    const int side = e.battle.controller;
    if (unsigned(side) >= 2) return;
    const int flags = side ? e.right[0] : e.left[0];
    if (e.stage == Spent && e.scene.spent && (flags & ExtraSpell)) {
        (side ? r.right[0] : r.left[0]) = {1,flags & ~ExtraSpell};
        r.scene.refresh = 1;
    } else if (e.stage == Aimed && e.spell == 15 && (flags & ForkedArrow)) {
        if (unsigned(e.battle.hex) >= 187) return;
        for (int i = 0; i < SideSlots; ++i) {
            const auto& member = e.scene.members[(1 - side) * SideSlots + i];
            if (!member.generation || member.generation == e.target.generation ||
                unsigned(member.hex) >= 187 || member.hex == e.battle.hex) continue;
            r.scene.echo[i] = 1;
            r.scene.loan = std::clamp(SHRT_MAX - e.scene.mana, 0, 100);
        }
    } else if (e.stage == Before && (flags & Venom) && (e.order == Melee || e.order == Shoot) &&
               e.target.generation && unsigned(e.target.side) < 2 && unsigned(e.target.slot) < SideSlots) {
        const int slot = e.target.side * SideSlots + e.target.slot;
        if (e.scene.members[slot].generation == e.target.generation && e.scene.members[slot].living)
            r.scene.effects[0] = {Influence,0,slot,0,71,1,3};
    }
}
}
}

void quests(Book& b)
{
    b.system("forgotten_shrine",shrineName,shrineHint,pray,recall,blessingNotice,bless);
    b.metrics("forgotten_shrine",{Metric::Cost,Metric::Duration});
    b.system("potion_fountains",fountainName,fountainHint,bottle,drink,mixture);
    b.metrics("potion_fountains",{Metric::Chance});
    b.system("tavern_gambling",cards::visit);
    b.metrics("tavern_gambling",{Metric::Cost,Metric::Duration,Metric::Power,Metric::Reward});
    b.system("death_chamber",death::name,death::found,death::day,death::query,death::visit,death::deploy,death::battle);
    b.metrics("death_chamber",{Metric::Reward,Metric::Duration,Metric::Health,Metric::Power,Metric::Growth});
    b.system("emerald_tower",emerald::name,emerald::query,emerald::visit,emerald::title);
    b.metrics("emerald_tower",{Metric::Cost});
    b.system("artificer",forge::name,forge::query,forge::visit);
    b.metrics("artificer",{Metric::Reward,Metric::Cost,Metric::Duration});
    b.system("fishing_well",fishing::name,fishing::query,fishing::fill,fishing::visit);
    b.metrics("fishing_well",{Metric::Reward,Metric::Growth});
    b.system("adventure_cave",cave::name,cave::found,cave::query,cave::visit,cave::target,cave::enter,cave::trail,
             cave::morning,cave::notes,cave::quote,cave::deploy,cave::battle,cave::strike);
    b.metrics("adventure_cave",{Metric::Cost});
    b.priority("potion_fountains",onBattlePrepare,446);
    b.priority("forgotten_shrine",onBattlePrepare,448);
    b.priority("potion_fountains",onBattleResult,470);
    b.priority("death_chamber",onBattleAction,899);
    b.priority("death_chamber",onBattleDeploy,295);
    b.priority("adventure_cave",onAdventureEnter,480);
    b.priority("adventure_cave",onAdventureQuote,480);
    b.priority("adventure_cave",onTurn,2700);
    b.priority("adventure_cave",onBattleDeploy,300);
    b.priority("adventure_cave",onBattleAction,900);
    b.priority("adventure_cave",onBattleStrike,930);
}
}
