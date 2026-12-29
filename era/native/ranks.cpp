#include "ranks.h"
#include <climits>

namespace Era::Native {
namespace {
enum Banner { HealthBanner, AttackBanner, DefenseBanner, DamageBanner, SpeedBanner, TrainingBanner,
              PiercingBanner, GuardBanner, ResponseBanner, SaveOrders, RecallOrders };

void enable(const Book& game, const Scenario&, ScenarioResult& r)
{
    r.persistentRanks = 1;
    r.battleTraining = game.has("battle_training");
}

void basic(const Book&, const Scenario&, ScenarioResult& r) { r.basicRanks = 1; }
void slower(const Book&, const Scenario&, ScenarioResult& r) { r.halfSeventh = 1; }

void rates(const Book&, const TrainingRates& e, TrainingRatesResult& r)
{
    const int d = std::clamp(e.difficulty, 0, 4);
    r.rates = {(d + 1) * 100, d ? d * 25 : 10, d ? d * 100 : 50, 100};
}

void budget(const Book&, const TrainingBudget& e, TrainingBudgetResult& r)
{
    int64_t total = 0;
    for (int id = 0; id < 156; ++id) {
        if (!e.owned[id]) continue;
        const int64_t delta = int64_t(e.current[id]) - e.baseline[id] + e.rates.base;
        const int64_t gain = std::max<int64_t>(0, delta * e.rates.army / 100);
        r.army[id] = int(std::min<int64_t>(INT_MAX, gain));
        total += gain;
    }
    r.garrison = int(std::min<int64_t>(INT_MAX, total * e.rates.garrison / 100));
}

// A rank is measured per soldier. The extra reserve above rank ten
// absorbs fresh recruits without unlocking another column of abilities.
int position(const StackProfileResult& p, uint32_t points)
{
    if (points == unsigned(p.steps[11])) return 11;
    int rank = 0;
    while (rank < 10 && points >= unsigned(p.steps[rank + 1])) ++rank;
    return rank;
}

bool advanced(int id)
{
    return (id >= creature::azureDragon && id <= creature::rustDragon) ||
           (id >= creature::supremeArchangel && id <= creature::sacredPhoenix) ||
           (id >= creature::emissaryOfWar && id <= creature::emissaryOfLore) ||
           id == creature::dracolich;
}

void profile(const Book& game, const StackProfile& e, StackProfileResult& r)
{
    static constexpr int steps[] = {0, 1000, 2000, 3200, 4600, 6200, 8000, 10000, 12200, 14700, 17500};
    static constexpr int reserve[] = {12250, 21000, 26250, 28000, 26250, 21000, 12250, 14700};
    static constexpr int portion[] = {50, 45, 40, 35, 30, 25, 20, 20};
    // A Metamorph keeps the original thresholds through every form.
    const int current = advanced(e.creature) ? 8 : e.tier;
    const int tier = e.metamorphTier ? e.metamorphTier : current;
    const int limit = tier == 8 ? 147000 : tier * steps[10];
    for (int i = 0; i <= 10; ++i)
        r.steps[i] = int(int64_t(steps[i]) * limit / steps[10]);
    r.steps[11] = limit + reserve[tier - 1];
    r.rank = position(r, e.experience);
    r.single = limit * portion[tier - 1] / 100;
    r.share = 100;
    if (e.creature == creature::skeleton || e.creature == creature::skeletonWarrior)
        r.share = 50;
    else if (e.halfSeventh && current >= 7)
        r.share = game.measure("elite_training", Metric::Reward, r.share, current, 0, 0, 100);
}

void train(const Book&, const StackTraining& e, StackTrainingResult& r)
{
    const StackProfileResult& p = e.profile;
    const int limit = p.steps[11];
    const int64_t amount = e.value;
    int64_t xp = uint32_t(e.experience);
    switch (e.mode) {
    case TrainSet:
        xp = amount;
        break;
    case TrainAdd:
        xp += amount;
        break;
    case TrainRank: case TrainOffset: {
        const int rank = int(std::clamp<int64_t>(amount + (e.mode == TrainOffset ? p.rank : 0), 0, 11));
        r.changedRank = rank != p.rank;
        xp = p.steps[rank];
        break;
    }
    case TrainShift: {
        // Preserve the progress within the old rank, up to the new rank's end.
        const int rank = std::min(p.rank, 10);
        const int64_t next = rank + amount;
        if (next < 0) xp = 0;
        else if (next > 10) xp = limit;
        else xp = std::min<int64_t>(next == 10 ? limit : p.steps[next + 1] - 1,
                                    p.steps[next] + xp - p.steps[rank]);
        break;
    }
    case TrainGrant:
        if (amount > 0) xp += amount;
        break;
    case TrainHero: case TrainDrill: {
        // The AI's budget already includes its rate. Both use the same
        // creature share and battle ceiling. A banner boosts the capped award.
        const int rate = e.mode == TrainHero ? e.rate : 100;
        const int64_t gain = std::min<int64_t>(p.single, amount * rate * p.share / 10000);
        xp += gain + (e.banner == TrainingBanner ? gain / 2 : 0);
        break;
    }
    }
    r.experience = int(std::clamp<int64_t>(xp, 0, limit));
}

void lesson(const Book&, const BattleAction& e, BattleActionResult& r)
{
    enum { Measure = 11, Alive = 1, Melee = 6, Shoot = 7, Cast = 10 };
    if (e.stage == Measure && e.training && !e.battle.placement && e.actor.generation && e.actor.life == Alive)
        r.measure = e.order == Melee || e.order == Shoot || e.order == Cast;
}

void award(const Book& game, const BattleExperience& e, BattleExperienceResult& r)
{
    const StackProfileResult& p = e.profile;
    if (e.troops < 1) return;
    // Two percentages give the base award in basis points of fight value.
    // Keep the tier and banner fractions intact until the last division.
    const int tier = e.elite ? 8 : e.tier;
    const int rate = game.measure("battle_training", Metric::Reward, e.rate * p.share,
                                  tier, 0, 0, 100000000);
    // The split quotient and remainder keep even a mass kill in 64 bits.
    const int64_t factor = (e.banner == TrainingBanner ? 3LL : 2LL) * rate;
    const int64_t points = e.defeatedShares * factor + e.defeated * factor / e.troops;
    const int64_t gain = points / (2 * 10000 * tier);
    r.experience = int(std::min<int64_t>(p.steps[11], e.experience + gain));
    r.rank = position(p, r.experience);
    r.promoted = std::min(10, r.rank) > std::min(10, p.rank);
    if (r.promoted) label(r.notice, "The troops have gained a rank!");
}

void settlement(const Book&, const BattleReward& e, BattleRewardResult& r)
{
    enum { Final = 0, Survivors = 1, BothArmies = 2 };
    if (e.stage == Final && e.training)
        r.ranks = e.surrendered ? BothArmies : Survivors;
}

// A destination holds at most INT_MAX soldiers. The whole weighted
// total, even for an unsigned tavern share, fits in a 64-bit word.
struct Pool {
    uint64_t points = 0;
    int count = 0;

    void add(const StackPortion& in, int n)
    {
        points += uint64_t(uint32_t(in.experience)) * n;
        count += n;
    }

    int share(int size, bool nearest = false) const
    {
        if (size <= 0) return 0;
        const uint64_t rounded = points + (nearest ? size / 2 : 0);
        return int(std::min<uint64_t>(UINT32_MAX, rounded / size));
    }
};

// The first contributing standard sets the mode. A partial donor keeps
// its equipment. A voluntary merge may never discard a fifth banner.
bool carry(StackAward& out, const StackPortion& in)
{
    if (in.banners <= 0) return true;
    if (!out.banners) {
        out.banner = in.banner;
        out.banners = in.banners;
        return true;
    }
    const int n = out.banners + in.banners;
    out.banners = std::min(4, n);
    return n <= 4;
}

void split(const StackChange& e, StackChangeResult& r)
{
    const int from = e.count[0] < e.before[0].count ? 0 : 1;
    const int to = 1 - from;
    const StackPortion& donor = e.before[from];
    const StackPortion& resident = e.before[to];
    if (e.count[from]) {
        r.after[from].experience = donor.experience;
        carry(r.after[from], donor);
    }
    Pool pool;
    pool.add(donor, donor.count - e.count[from]);
    pool.add(resident, resident.count);
    StackAward& destination = r.after[to];
    destination.experience = pool.share(pool.count);
    if (e.kind == MoveStackCombine)
        carry(destination, donor);
    if (!carry(destination, resident) ||
        (e.kind == MoveStackSplit && !e.count[from] && !carry(destination, donor)))
        r.refuse = 1;
}

void merge(const StackChange& e, StackChangeResult& r)
{
    for (int slot = 0; slot < 7; ++slot) {
        Pool pool;
        StackAward& out = r.after[slot];
        // Incoming standards lead in a whole-army merge. A bulk purchase
        // has only resident contributors and dilutes them with recruits.
        for (int i = 0; i < e.slots; ++i) {
            const int j = e.kind == MoveStackMerge ? (i + 7) % 14 : i;
            if (!(e.sources[slot] & (1 << j))) continue;
            const StackPortion& part = e.before[j];
            pool.add(part, part.count);
            if (!carry(out, part)) {
                r.refuse = 1;
                return;
            }
        }
        out.experience = pool.share(e.count[slot]);
    }
}

void redistribute(const StackChange& e, StackChangeResult& r)
{
    int retained[14], available[14];
    for (int i = 0; i < e.slots; ++i) {
        const StackPortion& part = e.before[i];
        retained[i] = e.unit[i] == part.unit ? std::min(part.count, e.count[i]) : 0;
        available[i] = part.count - retained[i];
    }
    for (int i = 0; i < e.slots; ++i) {
        if (!e.count[i]) continue;
        Pool pool;
        StackAward& out = r.after[i];
        if (retained[i]) {
            pool.add(e.before[i], retained[i]);
            carry(out, e.before[i]);
        }
        for (int j = 0; j < e.slots && pool.count < e.count[i]; ++j) {
            const StackPortion& part = e.before[j];
            if (!available[j] || part.unit != e.unit[i]) continue;
            const int n = std::min(available[j], e.count[i] - pool.count);
            pool.add(part, n);
            available[j] -= n;
            if (!retained[j] && !available[j]) carry(out, part);
        }
        // A computer trade can include a town purchase. Only existing
        // troops contribute points, but the recruits share them too.
        const bool trade = e.kind == MoveStackTrade && pool.count == e.count[i];
        out.experience = pool.share(e.count[i], trade);
    }
}

void movement(const Book&, const StackChange& e, StackChangeResult& r)
{
    for (auto& out : r.after) out = {0, -1, 0};
    r.refuse = 0;
    switch (e.kind) {
    case MoveStackSplit: case MoveStackCombine: return split(e, r);
    case MoveStackMerge: case MoveStackPurchase: return merge(e, r);
    case MoveStackTrade: case MoveStackCamp: return redistribute(e, r);
    }
    for (int i = 0; i < e.slots; ++i) {
        const StackPortion& in = e.before[i];
        const int size = e.count[i];
        if (!in.count || !size || (e.kind == MoveStackRecruit && e.unit[i] != in.unit)) continue;
        StackAward& out = r.after[i];
        // A surrendered hero returns from the tavern with the same army.
        // A different creature in the slot cannot claim its equipment.
        if (e.kind != MoveStackArrival || e.unit[i] == in.unit) carry(out, in);
        if (e.kind == MoveStackReform && e.unit[i] != in.unit && e.unit[i] != creature::werewolf)
            continue;
        Pool pool;
        switch (e.kind) {
        case MoveStackArrival:
            pool.add(in, in.count);
            out.experience = pool.share(size, true);
            break;
        case MoveStackUpgrade:
            pool.add(in, 3);
            out.experience = pool.share(4);
            break;
        case MoveStackRecruit: case MoveStackReform:
            pool.add(in, std::min(size, in.count));
            out.experience = pool.share(size);
            break;
        default:
            out.experience = in.experience;
            break;
        }
    }
}

// The imported sheet uses a byte for each kind and operator. Keep only
// the stat entries for basic progression. Class summons are handled by
// their own combat rules, so the sheet must not cast them again.
void abilities(const Book&, const CreatureRanks& e, CreatureRanksResult& r)
{
    constexpr int firstElemental = 66, lastElemental = 69;
    int kept = 0;
    for (auto& row : r.rows) {
        if (!row.kind) continue;
        if (e.basic) {
            if (std::strchr("ADHmMS", row.kind)) r.rows[kept++] = row;
        } else if (e.classes && std::strchr("Jacjps", row.kind) &&
                   row.detail >= firstElemental && row.detail <= lastElemental) {
            row = {};
        }
    }
    if (e.basic)
        while (kept < 14) r.rows[kept++] = {};
    // These are intrinsic features of enhanced monsters, at every rank.
    if (!e.penetration && !e.slowImmune) return;
    for (auto& row : r.rows) {
        if (row.kind) continue;
        row.kind = e.penetration ? 'b' : 'w';
        row.detail = e.penetration ? '=' : 'S';
        for (auto& value : row.level) value = e.penetration ? e.penetration : 1;
        break;
    }
}

int increase(int base, int op, int amount, int flat)
{
    const int multiplier = flat ? 2 : 1;
    int64_t gain = 0;
    switch (op) {
    case '+': gain = amount * multiplier; break;
    case '-': gain = -amount * multiplier; break;
    case '%': gain = (int64_t(base) * (100 + amount * multiplier) + 50) / 100 - base; break;
    // An absolute target already includes the creature's original stat.
    case '=': gain = (int64_t(amount) - base) * multiplier; break;
    }
    return int(std::clamp<int64_t>(gain + flat, INT_MIN, INT_MAX));
}

void ordinary(const StackBonuses& e, const StackStats& flat, StackStats& out)
{
    static constexpr int maxima[][4] = {
        {3,3,2,2}, {4,4,4,3}, {5,5,5,5}, {8,8,5,4}, {8,8,7,7}, {9,9,9,8}, {10,10,10,10}
    };
    const int* gains = maxima[e.tier - 1];
    out.hp = increase(e.base.hp, '%', e.rank * 5, flat.hp);
    out.attack = increase(0, '+', e.rank * gains[0] / 10, flat.attack);
    out.defense = increase(0, '+', e.rank * gains[1] / 10, flat.defense);
    out.high = increase(0, '+', e.rank * gains[2] / 10, flat.high);
    out.low = increase(0, '+', e.rank * gains[3] / 10, flat.low);
}

// Report the whole bonus from the original stats. The battle applies
// only its change, preserving spent shots, casts and retaliations.
void bonuses(const Book&, const StackBonuses& e, StackBonusesResult& r)
{
    // The flat part belongs to the standard even if this creature has
    // no corresponding rank row. An existing row also doubles its gain.
    StackStats flat{};
    switch (e.banner) {
    case HealthBanner: flat.hp = 2; break;
    case AttackBanner: flat.attack = 2; break;
    case DefenseBanner: flat.defense = 2; break;
    case DamageBanner: flat.low = flat.high = 1; break;
    case SpeedBanner: flat.speed = 1; break;
    }
    StackStats& out = r.gain;
    out = flat;
    if (!e.sheet) {
        ordinary(e, flat, out);
    } else {
        const StackStats& base = e.base;
        for (int i = 0; i < 14; ++i) {
            const RankRow& row = e.rows[i];
            const int op = row.detail, n = row.level[e.rank];
            if (e.meleeOnly && (row.kind == 'O' || (row.kind == 'f' && (op == 'S' || op == 'E'))))
                continue;
            switch (row.kind) {
            case 'H': out.hp = increase(base.hp, op, n, flat.hp); break;
            case 'A': out.attack = increase(base.attack, op, n, flat.attack); break;
            case 'D': out.defense = increase(base.defense, op, n, flat.defense); break;
            case 'm': out.low = increase(base.low, op, n, flat.low); break;
            case 'M': out.high = increase(base.high, op, n, flat.high); break;
            case 'S': out.speed = increase(base.speed, op, n, flat.speed); break;
            case 'O': out.shots = increase(base.shots, op, n, 0); break;
            case 'P': out.spells = increase(base.spells, op, n, 0); break;
            case 'R': out.responses = increase(1, op, n, 0); break;
            case 'f':
                if (e.previous >= 0 && row.level[e.previous] == n) break;
                if (n == 1) r.traits[i] = 1;
                else if (n != 2 && !e.keepAbilities) r.traits[i] = -1;
                break;
            }
        }
    }
    if (e.banner == ResponseBanner) out.responses += 2;
}

void menu(const Book&, const BannerMenu& e, BannerMenuResult& r)
{
    static constexpr const char* labels[] = {
        "Health +2 and double the rank bonus", "Attack +2 and double the rank bonus",
        "Defense +2 and double the rank bonus", "Damage +1 and double both rank bonuses",
        "Speed +1 and double the rank bonus", "Earn 50% more experience",
        "Ignore a quarter of enemy Defense", "25% chance to block half the damage",
        "Two extra retaliations", "Save current banner orders by army slot",
        "Restore orders for saved slots", "Cancel"
    };
    const std::string hero = e.hero;
    label(r.title, e.equipped ? "{Warlord's Banners}\n\nGive an order to all of " + hero + "'s equipped banners."
                              : hero + " has no equipped banners.");
    for (int i = 0; i < 12; ++i) label(r.options[i], labels[i]);
}

void orders(const Book&, const BannerOrders& e, BannerOrdersResult& r)
{
    r.remember = e.action == SaveOrders;
    for (int i = 0; i < 7; ++i) {
        r.options[i] = e.equipped[i];
        if (e.equipped[i] < 0 || r.remember) continue;
        if (e.action == RecallOrders) {
            if (unsigned(e.saved[i]) < SaveOrders) r.options[i] = e.saved[i];
        } else r.options[i] = e.action;
    }
}

void fortune(const Book& game, const LuckyRanks& e, LuckyRanksResult& r)
{
    int slots[7], count = 0;
    for (int i = 0; i < 7; ++i)
        if (e.unit[i] >= 0) slots[count++] = i;
    if (!count || e.luck < 1) return;
    const int draws = game.measure("lucky_troops", Metric::Limit, count, e.luck, 0, 0, count);
    const int chance = game.measure("lucky_troops", Metric::Chance, 0, e.luck);
    // Preserve the game's original die for whole percentages.
    const int step = chance % 100 ? 1 : 100;
    for (int i = 0; i < draws; ++i) {
        const int pick = game.roll(0, count - 1);
        const int slot = slots[pick];
        slots[pick] = slots[--count];
        if (game.roll(1, 10000 / step) <= chance / step) r.fortune[slot] = 1;
    }
}
}

void ranks(Book& b)
{
    b.system("stack_experience");
    b.system("battle_training", lesson, settlement);
    b.system("basic_ranks", basic);
    b.system("elite_training", slower);
    b.system("banner_orders", menu, orders);
    b.system("lucky_troops", fortune);
    b.metrics("battle_training", {Metric::Reward});
    b.metrics("elite_training", {Metric::Reward});
    b.metrics("lucky_troops", {Metric::Limit, Metric::Chance});

    const bool persistent = persistentRanks(b);
    if (persistent) {
        b.add("stack_experience", enable);
        b.add("stack_experience", rates);
        b.add("stack_experience", budget);
        b.add("stack_experience", movement);
        b.add("stack_experience", train);
        b.add("stack_experience", award);
    }
    if (persistent || b.has("neutral_training") || b.has("guard_talents") || b.has("veteran_guards")) {
        b.add("ranks", profile);
        b.add("ranks", abilities);
        b.add("ranks", bonuses);
    }
}
}
