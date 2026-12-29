#pragma once

#include "../bridge.h"
#include "../rule_api.h"
#include "messages.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <climits>
#include <cstdio>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace Era::Rules { struct Node; struct Session; }

namespace Era::Native {
// The shared C records are the game's existing request and response types.
// Generate the type -> stage association once for the two game compilers.
template<class Request, class Response> struct Stage;
#include "native_signatures.inc"
#include "native_ids.inc"

using Metric = Rules::Metric;

using Rules::unitsOf;
using Rules::priceOf;

struct Book;
struct Computation {
    std::string owner;
    unsigned input, output;
    int order;
    std::function<void(const Book&, const void*, void*)> run;
};

template<size_t N> void label(char (&buffer)[N], const std::string& value)
{
    size_t n = std::min(N-1, value.size());
    std::memcpy(buffer, value.data(), n);
    buffer[n] = 0;
}

// A fresh book is linked per menu or scenario. Its immutable tables are
// shared by preview, AI and real orders. Persistent facts live in the
// world's save records and the V2 state store, never in the book.
struct Book {
    explicit Book(const Rules::Session& s) : session(s) {}
    Book(const Book&) = delete;
    Book& operator=(const Book&) = delete;

    const Rules::Session& session;
    Messages text;
    struct Attribute {
        std::vector<int> rules;
        // Key by all visible facts of this stateless rule and the
        // engine's bounds so prices and previews can share answers.
        mutable std::map<std::array<int,8>,int> amounts;
    };
    std::map<std::string,std::map<Metric,Attribute>,std::less<>> attributes;
    void metrics(const char* feature, std::initializer_list<Metric> names);
    void attach(const std::string& feature, Metric stat, int trigger);
    int measure(const char* feature, Metric stat, int base, int rank=0, int level=0,
                int low=0, int high=INT_MAX, Rules::Amount amount={}) const;

    using Names = std::set<std::string, std::less<>>;
    Names installed, available, enabled;
    // Values reflect game-owned, saved options. Only compiled services
    // with an explicit default can receive updates from a game dialog.
    std::map<std::string,int,std::less<>> options;
    std::array<std::vector<Computation>, eventCount> services;
    Draw random = nullptr;
    Name title = nullptr;
    Log report = nullptr;

    struct Data {
        std::map<std::string, int> limits;
        std::map<int, std::array<int,3>> skillRates;
        std::map<int, int> upgrades, fort;
        std::map<int, std::map<std::string,int>> traits;
        std::array<int,7> endowment{};
    } data;

    bool has(const char* feature) const { return installed.count(feature) != 0; }
    bool selected(const char* feature) const { return enabled.count(feature) != 0; }
    void configure(const char* feature,int initial);
    int setting(const char* feature) const;
    void priority(const char* feature,Event stage,int order);
    int roll(int low, int high) const;
    std::string name(int kind, int id) const;
    int limit(const char* field, int fallback = 0) const;
    int trait(int unit, const char* field, int fallback = 0) const;
    void read(const Rules::Session& s, const Rules::Node&, bool enabled);
    void link();

    // A built-in is executable game code. It can only be selected by
    // name. A pack cannot install a computation or change its order.
    template<class... Operations> void system(const char* name, Operations... operations)
    {
        available.insert(name);
        if (has(name))
            (add(name,operations), ...);
    }
    template<class In, class Out> void add(const char* name, void (*operation)(const Book&,const In&,Out&))
    {
        auto& table = services[Stage<In, Out>::key];
        for (const auto& entry : table)
            if (entry.owner == name)
                throw std::logic_error(std::string("two native resolvers for ") + name);
        table.push_back({name, sizeof(In), sizeof(Out), 0,
            [operation](const Book& b, const void* input, void* output) {
                operation(b, *static_cast<const In*>(input), *static_cast<Out*>(output));
            }});
    }
};

const NativeGame* interface();
}
