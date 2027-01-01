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

namespace Era::Rules {
struct Node;
struct Session;
enum { Resources = 8, Skills = 28, Creatures = 197, Items = 171, MaxTerms = 64 };
// A named ability owns a subset of these numerical attributes. Their
// values have no write authority. Chance uses basis points.
enum Metric { Cost, Reward, Power, Chance, Limit, Duration, Growth, Health, Metrics };
// What an attribute is asked for. The creature and the resource count from
// one, and zero stands for none.
struct Amount {
    int creature, resource, quantity;
};
}

namespace Era::Native {
// The shared C records are the game's existing request and response types.
// Generate the type -> stage association once for the two game compilers.
template<class Request, class Response> struct Stage;
#include "native_signatures.inc"
#include "native_ids.inc"

using Metric = Rules::Metric;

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
// world's save records, never in the book.
struct Book {
    explicit Book(const Rules::Session& s) : session(s) {}
    Book(const Book&) = delete;
    Book& operator=(const Book&) = delete;

    const Rules::Session& session;
    Messages text;
    struct Attribute {
        std::vector<int> terms;
        // Key by all visible facts of this stateless rule and the
        // engine's bounds so prices and previews can share answers.
        mutable std::map<std::array<int,8>,int> amounts;
    };
    std::map<std::string,std::map<Metric,Attribute>,std::less<>> attributes;
    void attach(const std::string& feature, Metric stat, int term);
    int measure(const char* feature, Metric stat, int base, int rank=0, int level=0,
                int low=0, int high=INT_MAX, Rules::Amount amount={}) const;

    using Names = std::set<std::string, std::less<>>;
    Names enabled, tools;
    std::map<std::string,std::string,std::less<>> providers;
    // The feature supplies its initial value. Saved settings are restored
    // by the host before live play.
    std::map<std::string,int,std::less<>> options;
    std::array<std::vector<Computation>, eventCount> services;
    Draw random = nullptr;
    Name title = nullptr;
    Log report = nullptr;
    // Every read and command of a running script enters the game here.
    World::Gate world = nullptr;

    // Tables for the game to read, as text by path.
    struct Content {
        std::string text;
        std::map<std::string, Content, std::less<>> rows;
    };
    const Content* content(std::string_view path) const;

    struct Data {
        std::map<std::string, int> settings;
        std::map<int, std::array<int,3>> skillRates;
        std::map<int, std::map<std::string,int>> traits;
        std::map<int, UnitRow> roster;
        std::map<int, UnitAppearance> appearances;
        std::map<int, std::string> requiredUnits;
        WanderingPool wanderers{};
        std::map<int, TownPanorama> townScreens;
        std::vector<SiteShape> bankSites;
        std::vector<Landmark> landmarks;
        Content content;
    } data;

    bool selected(const char* feature) const { return enabled.count(feature) != 0; }
    int setting(const char* feature) const;
    void priority(const char* feature,Event stage,int order);
    int roll(int low, int high) const;
    std::string name(int kind, int id) const;
    void settings(int* values) const;
    int trait(int unit, const char* field, int fallback = 0) const;
    void read(const Rules::Session& s, const Rules::Node&, bool enabled);
    void link();

    // Only shared engine definitions and the separate editor use native
    // operations. Ordinary features subscribe through the pack.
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
