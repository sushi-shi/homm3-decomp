#pragma once

#include "../bridge.h"
#include "../rule_api.h"
#include "../native/book.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace Era::Rules {
using Text = std::string;
using Names = std::vector<Text>;
// The names of numbers, `C.spell.decay`. The first of a number is the usual one.
// The ends are the first, the last and the count of a list.
struct NamedNumbers {
    std::vector<std::pair<Text, int>> names, ends;
};
using Catalog = std::map<Text, NamedNumbers>;

[[noreturn]] inline void fail(const Text& message) { throw std::runtime_error(message); }
inline void require(bool test, const Text& message) { if (!test) fail(message); }

template<size_t N> void copy(char (&out)[N], const Text& name)
{
    require(name.size() < N && name.find('\0') == Text::npos, "name or label too long");
    std::copy(name.begin(), name.end(), out);
    out[name.size()] = 0;
}

// A plain, bounded tree at the two untrusted boundaries. Both a content
// declaration and a returned term lose all metatables, handles and aliases.
struct Node {
    enum Type { Nil, Boolean, Integer, String, Table } type = Nil;
    int number = 0;
    Text text;
    std::map<Text, Node> fields;
    std::vector<Node> items;

    Node() = default;
    explicit Node(Type type, int n = 0) : type(type), number(n) {}
    explicit Node(Text s) : type(String), text(std::move(s)) {}
    bool has(const Text& name) const { return fields.count(name) != 0; }
    const Node& get(const Text& name) const;
    const Node& at(const Text& name) const;
    const Text& string() const;
    int integer(int low = INT_MIN, int high = INT_MAX) const;
    bool flag() const;
    void record(std::initializer_list<std::string_view> allowed) const;
    const std::vector<Node>& list(size_t maximum, size_t minimum = 1) const;
};

enum Numeric { Add, BaseRate, Scale, Floor, Cap, Numerics };
struct Term {
    Numeric op;
    int n;
    Text source;
};

// What a term can read.
struct TermView {
    int base, rank, level;
    Amount amount;
};

// One place where a feature adjusts an attribute, with a fixed term or a
// function of a rule file.
struct Binding {
    Text name, file, member;
    std::optional<Term> constant;
    std::set<Numeric> granted;
};

struct File {
    Text name;
    const Text* source;
    bool feature, enabled, shared = false;
};

class Evaluation;

struct Session {
    Catalog catalog;
    int creatureCount = Creatures;
    struct Feature {
        Text name, header;
    };
    std::vector<Feature> features;
    Native::Book game;
    // One machine for the handlers and one for the terms. A module is made
    // once in each and cannot change after that.
    mutable std::shared_ptr<Evaluation> listeners, numbers;
    std::map<Text, Text> programs;
    std::vector<Binding> bindings;
    uint64_t identity = 0;

    explicit Session(std::vector<File> files);
    int id(const Text& kind, const Text& name) const;
    // The usual names of a kind, by number from 0.
    Names words(const Text& kind) const;
    Api api();
    std::optional<Term> evaluate(const Binding& binding, const TermView& view) const;
};

inline constexpr const char* attributes[] = {
    "cost", "reward", "power", "chance", "limit", "duration", "growth", "health"
};
static_assert(std::size(attributes) == Metrics);

inline constexpr const char* terms[] = {"add", "baseRate", "scale", "floor", "cap"};

template<size_t N>
int lookup(const char* const (&names)[N], const Text& key, const char* what)
{
    auto it = std::find(std::begin(names), std::end(names), key);
    if (it == std::end(names))
        fail("unknown " + Text(what) + " " + key);
    return int(it - std::begin(names));
}

// Every listener is linked to exactly one channel and one exported function.
struct Handler {
    Text owner, file, member;
    Event channel;
    int order;
    // "when" in the definition: the listener is asked only while each of
    // these fields of the event has its value.
    struct Condition { size_t offset; int value; Text text; };
    std::vector<Condition> when;
};

void bindEvents(const Session& session, const File& source, const Node& events,
                std::vector<Handler>& handlers);
void installEvents(Session& session, const std::vector<Handler>& handlers);

bool identifier(const Text& name);
uint64_t fingerprint(uint64_t seed, std::string_view text);
Node literal(const Text& source);
Text compile(const Text& source);
// Without a view it only looks at what the file exports.
Node run(const Session&, const Binding&, const TermView* view);
int resolve(int base, int low, int high, const std::vector<Term>& contributions);
}
