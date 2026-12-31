#include "internal.h"

#include <numeric>

namespace Era::Rules {
namespace {
// A scale contributes at most two base-10000 digits to the numerator
// and one to the denominator. This keeps 64 arbitrary scales exact on
// 32-bit Windows. Discard low digits only once, after every factor.
int scaled(int64_t start, const std::vector<unsigned>& factors)
{
    std::array<unsigned, 6 + 2 * MaxTerms> digits{};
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
}

int resolve(int base, int low, int high, const std::vector<Term>& contributions)
{
    require(contributions.size() <= MaxTerms, "too many terms");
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

std::optional<Term> Session::evaluate(const Binding& binding, const TermView& view) const
{
    if (binding.constant)
        return binding.constant;
    const Node result = run(*this, binding, &view);
    if (result.type == Node::Nil)
        return {};
    result.record({"op", "n"});
    const Numeric op = Numeric(lookup(terms, result.at("op").string(), "term"));
    require(binding.granted.count(op), "ungranted numeric term");
    return Term{op, result.at("n").integer(), binding.name};
}
}
