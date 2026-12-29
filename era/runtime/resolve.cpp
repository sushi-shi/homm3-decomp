#include "internal.h"

#include <numeric>

namespace Era::Rules {
namespace {
// A scale contributes at most two base-10000 digits to the numerator
// and one to the denominator. This keeps 64 arbitrary scales exact on
// 32-bit Windows. Discard low digits only once, after every factor.
int scaled(int64_t start, const std::vector<unsigned>& factors)
{
    std::array<unsigned, 6 + 2 * MaxCalls> digits{};
    uint64_t magnitude = uint64_t(start < 0 ? -start : start);
    size_t count = 0;
    while (magnitude) {
        digits[count++] = unsigned(magnitude % 10000);
        magnitude /= 10000;
    }
    for (unsigned factor : factors) {
        if (!factor)
            return 0;
        uint64_t carry = 0;
        for (size_t i = 0; i < count; ++i) {
            const uint64_t value = uint64_t(digits[i]) * factor + carry;
            digits[i] = unsigned(value % 10000);
            carry = value / 10000;
        }
        while (carry) {
            digits[count++] = unsigned(carry % 10000);
            carry /= 10000;
        }
    }
    const size_t cut = 1 + factors.size();
    uint64_t whole = 0;
    for (size_t i = count; i > cut; --i) {
        whole = whole * 10000 + digits[i-1];
        if (whole > INT_MAX)
            return start < 0 ? INT_MIN : INT_MAX;
    }
    const bool remainder = std::any_of(digits.begin(), digits.begin() + cut, [](unsigned d) { return d != 0; });
    return start < 0 ? -int(whole) - int(remainder) : int(whole);
}

Effect effect(const Session& s, const Node& n, int index, const Grant& grant, const Facts& facts)
{
    const Operation op = Operation(lookup(operations, n.at("op").string(), "effect"));
    const int key = op == Recover ? 0 : s.id(references[op], n.at("id").string());
    Effect result{index, op, key, 1, Bearer};
    switch (op) {
    case Resource: case Pool:
        n.record({"op", "id", "delta"});
        result.amount = n.at("delta").integer();
        require(result.amount != 0, "empty delta");
        break;
    case Recruit: case Summon:
        n.record({"op", "id", "count"});
        result.amount = n.at("count").integer(1, op == Summon ? 10000 : 1000000);
        break;
    case Advance:
        n.record({"op", "id", "amount"});
        result.amount = n.at("amount").integer(1);
        break;
    case Apply: {
        n.record({"op", "id", "to"});
        const Text& recipient = n.at("to").string();
        require(recipient == "self" || recipient == "target", "unknown condition recipient");
        result.to = recipient == "self" ? Bearer : Opponent;
        break;
    }
    case Recover:
        n.record({"op", "hp"});
        result.amount = n.at("hp").integer(1);
        break;
    case Item: case Fight: case Act:
        n.record({"op", "id"});
        break;
    default: fail("unknown operation");
    }
    const bool matchingArmy = op == Recruit && grant.effects.count({Recruit, Bearer, -1}) &&
                              facts.hero && facts.party.troops[key] > 0;
    require(matchingArmy || grant.effects.count({op, result.to, key}), "ungranted " + Text(operations[op]));
    return result;
}

BranchPlan decode(const Session& session, const Trigger& t, const Grant& grant,
                  const Binding& rule, const Node& result, int index, const Facts& facts)
{
    BranchPlan plan;
    if (result.type == Node::Nil)
        return plan;
    if (t.moment == Value) {
        result.record({"op", "n"});
        Numeric op = Numeric(lookup(terms, result.at("op").string(), "term"));
        require(grant.terms.count(op), "ungranted numeric term");
        plan.term = Term{op, result.at("n").integer(), rule.name};
        return plan;
    }
    result.record({"effects", "save"});
    if (result.has("save")) {
        require(grant.save, "state is read-only");
        plan.save = rule.shape.encode(result.at("save"));
    }
    if (result.has("effects")) {
        bool fight = false, act = false;
        for (const auto& entry : result.at("effects").list(MaxEffects, 0)) {
            const auto request = effect(session, entry, index, grant, facts);
            if (request.op == Fight) {
                require(!fight, "multiple encounter requests");
                fight = true;
            }
            if (request.op == Act) {
                require(!act, "multiple follow-up actions");
                act = true;
            }
            plan.effects.push_back(request);
        }
        // A pre-battle save must return to the exact same decision.
        if (fight)
            require(!plan.save && plan.effects.size() == 1 &&
                    std::none_of(std::begin(facts.day.price), std::end(facts.day.price),
                                 [](int price) { return price != 0; }),
                    "a challenge cannot also take payment, give rewards or change state");
    }
    return plan;
}
}

int resolve(int base, int low, int high, const std::vector<Term>& contributions)
{
    require(contributions.size() <= MaxCalls, "too many terms");
    int64_t amount = base, rate = 0;
    Text minimum = "native minimum", maximum = "native maximum";
    std::vector<unsigned> factors;
    for (const auto& t : contributions) {
        switch (t.op) {
        case Add: amount += t.n; break;
        case BaseRate:
            require(t.n >= -1000000 && t.n <= 1000000, t.source + " rate out of bounds");
            rate += t.n;
            break;
        case Scale:
            require(t.n >= 0 && t.n <= 1000000, t.source + " scale out of bounds");
            factors.push_back(unsigned(t.n));
            break;
        case Floor:
            if (t.n > low) {
                minimum = t.source;
                low = t.n;
            }
            break;
        case Cap:
            if (t.n < high) {
                maximum = t.source;
                high = t.n;
            }
            break;
        default: fail("unknown number operation");
        }
    }
    require(low <= high, "incompatible bounds from " + minimum + " and " + maximum);
    // 65 signed 32-bit amounts and 64 million basis points fit int64_t.
    return std::clamp(scaled(amount * 10000 + base * rate, factors), low, high);
}

Plan Session::evaluate(const Call& call, int index, const Memory& state) const
{
    const Trigger& t = triggers.at(call.trigger);
    const Binding& b = bindings.at(t.binding);
    checkOwner(t.owner, call.owner);
    if (t.owner == Species && t.source == Visit)
        require(call.owner == unsigned(call.view.day.choice), "different subject and species");
    if (t.owner >= BattleStack)
        require(beforeBattle.has_value(), "battle record outside a battle");
    if (b.constant)
        return Plan{{BranchPlan{1, b.constant, {}, {}}}, 1};
    const auto& grant = grants.at(call.trigger);
    auto previous = state.records.find({t.binding, call.owner});
    const Text& bytes = previous == state.records.end() ? b.initial : previous->second;
    Node result = run(*this, b, &call, b.shape.decode(bytes));
    Plan plan;
    if (result.type == Node::Nil && t.moment == Use)
        return plan; // an optional command declined
    if (result.has("draw")) {
        result.record({"draw"});
        require(grant.draw, "ungranted distribution");
        for (const Node& choice : result.at("draw").list(MaxBranches)) {
            choice.record({"weight", "value"});
            BranchPlan p = decode(*this, t, grant, b, choice.get("value"), index, call.view);
            require(p.effects.empty() || p.effects.front().op != Fight,
                    "a challenge cannot be drawn, decide the encounter before offering it");
            p.weight = choice.at("weight").integer(1, INT_MAX - int(plan.total));
            plan.total += p.weight;
            plan.options.push_back(std::move(p));
        }
    } else {
        plan.options.push_back(decode(*this, t, grant, b, result, index, call.view));
        plan.total = 1;
    }
    return plan;
}
}
