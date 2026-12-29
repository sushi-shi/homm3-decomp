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
using Catalog = std::map<Text, Names>;

[[noreturn]] inline void fail(const Text& message) { throw std::runtime_error(message); }
inline void require(bool test, const Text& message) { if (!test) fail(message); }

template<size_t N> void copy(char (&out)[N], const Text& name)
{
    require(name.size() < N && name.find('\0') == Text::npos, "name or label too long");
    std::copy(name.begin(), name.end(), out);
    out[name.size()] = 0;
}

// A plain, bounded tree at the two untrusted boundaries. Both a content
// declaration and a returned step lose all metatables, handles and aliases.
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

struct Shape {
    enum Type { Empty, Truth, Int, Enum, Record, Array, Map, Union } type = Empty;
    int low = 0, high = 0;
    Names names;
    std::vector<Shape> parts;

    static Shape read(const Node&, const Catalog&, int depth = 0);
    Text encode(const Node&) const;
    Node decode(const Text&) const;
};

struct Key {
    int binding;
    unsigned owner;
    bool operator<(const Key& k) const { return std::tie(binding, owner) < std::tie(k.binding, k.owner); }
};

struct Memory {
    // Counts are per real source and subject. An independent pack or another
    // player's order cannot move any existing random stream.
    using Counter = std::tuple<int, unsigned, unsigned>;
    std::map<Key, Text> records;
    std::map<Counter, uint64_t> draws;
    // Calendar windows belong to the offer at this site, independently
    // of who owns the script record or who happened to visit first.
    using VisitKey = std::pair<int, unsigned>;
    std::map<VisitKey, unsigned> visits;
    unsigned seed = 0;
    unsigned battle = 0, round = 0;
};

enum Numeric { Add, BaseRate, Scale, Floor, Cap, Numerics };
struct Term {
    Numeric op;
    int n;
    Text source;
};

struct BranchPlan {
    int weight = 1;
    std::optional<Term> term;
    std::optional<Text> save;
    std::vector<Effect> effects;
};

struct Plan {
    std::vector<BranchPlan> options;
    unsigned total = 0;
};

struct ReceiptFormat {
    Native::Pattern text;
    Names fields;
};

struct Binding {
    Text name, file, member;
    Owner owner = Stateless;
    Shape shape;
    Text initial;
    std::optional<ReceiptFormat> receipt;
    std::optional<Term> constant;
    std::set<Moment> methods;
};

struct Grant {
    unsigned interval = 0;
    bool save = false, draw = false;
    std::set<Numeric> terms;
    std::set<std::tuple<Operation, Direction, int>> effects;
};

struct File {
    Text name;
    const Text* source;
    bool feature, enabled, shared = false;
};

class Evaluation;

struct Session {
    Catalog catalog;
    struct Feature {
        Text name, header;
    };
    std::vector<Feature> features;
    Native::Book game;
    // The event VM caches module code. Each delivery starts with fresh exports.
    mutable std::shared_ptr<Evaluation> listeners;
    std::vector<Encounter> encounters;
    std::map<Text, Text> programs;
    std::vector<Binding> bindings;
    std::vector<Trigger> triggers;
    std::vector<Grant> grants;
    Memory memory;
    std::optional<Memory> beforeBattle;
    uint64_t revision = 1;
    uint64_t identity = 0;
    bool live = false;

    explicit Session(std::vector<File> files);
    int id(const Text& kind, const Text& name) const;
    Api api();
    Text serialize(const Memory& data, bool persistent) const;
    Memory restore(const Text& bytes) const;
    Plan evaluate(const Call& call, int index, const Memory& state) const;
};

inline constexpr const char* attributes[] = {
    "cost", "reward", "power", "chance", "limit", "duration", "growth", "health"
};
static_assert(std::size(attributes) == Metrics);

inline constexpr const char* methods[] = {
    "value", "use", "dawn", "dusk", "deploy", "round", "hit", "acted", "result", "gain"
};
inline constexpr const char* terms[] = {"add", "baseRate", "scale", "floor", "cap"};
inline constexpr const char* operations[] = {
    "resource", "pool", "recruit", "item", "advance", "apply", "fight", "summon", "recover", "act"
};
inline constexpr const char* references[] = {
    "Resource", "Pool", "Creature", "Item", "Track", "Condition", "Encounter", "Creature", "", "Ability"
};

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
void checkOwner(Owner scope, unsigned id);
uint64_t fingerprint(uint64_t seed, std::string_view text);
Node literal(const Text& source);
Text compile(const Text& source);
Node run(const Session&, const Binding&, const Call* call, const Node& state);
int resolve(int base, int low, int high, const std::vector<Term>& contributions);
}
