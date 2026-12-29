#include "internal.h"
#include "../exports.h"
#include "Luau/BytecodeBuilder.h"
#include "Luau/Compiler.h"
#include "lua.h"
#include "lualib.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace Era::Rules {
namespace {
using namespace Luau;

// No conversion of VM addresses to strings and no iteration over a hash
// table. Local mutation is harmless because we instantiate on each call.
struct CheckSyntax : AstVisitor {
    bool visit(AstExprGlobal* expr) override
    {
        static constexpr const char* globals[] = {
            "require", "ipairs", "math", "bit32", "table", "assert", "error", "type", "typeof", "select"
        };
        lookup(globals, expr->name.value, "global");
        return true;
    }

    // The VM removes these entries even when reached indirectly. Point
    // ordinary authors at the declarative alternative during linking.
    static void member(AstExpr* table, std::string_view key)
    {
        const auto* name = table->as<AstExprGlobal>();
        if (name && std::strcmp(name->name.value, "math") == 0 &&
            (key == "random" || key == "randomseed" || key == "noise"))
            fail("math." + Text(key) + " is unavailable in rules, return a weighted draw");
        if (name && std::strcmp(name->name.value, "table") == 0 && key == "foreach")
            fail("table.foreach is unavailable in rules, use ipairs on an ordered list");
    }

    bool visit(AstExprIndexName* expr) override
    {
        member(expr->expr, expr->index.value);
        return true;
    }

    bool visit(AstExprIndexExpr* expr) override
    {
        if (const auto* key = expr->index->as<AstExprConstantString>())
            member(expr->expr, {key->value.data, key->value.size});
        return true;
    }

    bool visit(AstExprInterpString*) override
    {
        fail("string interpolation is unavailable in rules");
    }

    bool visit(AstStatForIn* stmt) override
    {
        auto call = stmt->values.size == 1 ? stmt->values.data[0]->as<AstExprCall>() : nullptr;
        auto fn = call ? call->func->as<AstExprGlobal>() : nullptr;
        require(fn && fn->name == "ipairs", "use ipairs on an ordered list");
        return true;
    }

    bool visit(AstExprTable* expr) override
    {
        std::set<Text> keys;
        for (const auto& item : expr->items) {
            if (!item.key)
                continue;
            if (auto* k = item.key->as<AstExprConstantString>())
                require(keys.emplace(k->value.data, k->value.size).second, "duplicate literal key");
        }
        return true;
    }
};

Text stringAt(lua_State* L, int at)
{
    size_t size;
    require(lua_type(L, at) == LUA_TSTRING, "expected a string");
    const char* data = lua_tolstring(L, at, &size);
    require(size <= 128 && !std::memchr(data, 0, size), "invalid name or choice");
    return Text(data, size);
}

int integerAt(lua_State* L, int at)
{
    require(lua_type(L, at) == LUA_TNUMBER, "expected an integer");
    double n = lua_tonumber(L, at);
    require(n >= INT_MIN && n <= INT_MAX && std::floor(n) == n, "expected an exact signed integer");
    return int(n);
}

Node read(lua_State* L, int index, int depth, unsigned& budget)
{
    require(depth < 16 && budget, "rule result nesting or size limit");
    --budget;
    int at = lua_absindex(L, index);
    switch (lua_type(L, at)) {
    case LUA_TNIL: return Node{};
    case LUA_TBOOLEAN: return Node(Node::Boolean, lua_toboolean(L, at));
    case LUA_TNUMBER: return Node(Node::Integer, integerAt(L, at));
    case LUA_TSTRING: return Node(stringAt(L, at));
    case LUA_TTABLE: {
        Node node(Node::Table);
        unsigned length = 0;
        lua_pushnil(L);
        while (lua_next(L, at)) {
            if (lua_type(L, -2) == LUA_TNUMBER) {
                int i = integerAt(L, -2);
                require(node.fields.empty() && i > 0 && i <= MaxBranches, "invalid list key");
                if (size_t(i) > node.items.size())
                    node.items.resize(i);
                node.items[i-1] = read(L, -1, depth+1, budget);
                ++length;
            } else {
                const Text key = stringAt(L, -2);
                require(!length && identifier(key), "invalid field " + key);
                node.fields.emplace(key, read(L, -1, depth+1, budget));
            }
            lua_pop(L, 1);
        }
        require(node.items.size() == length, "list has a hole");
        return node;
    }
    default:
        fail("only plain data may leave a rule");
    }
}

void push(lua_State* L, const Node& n)
{
    switch (n.type) {
    case Node::Nil: lua_pushnil(L); break;
    case Node::Boolean: lua_pushboolean(L, n.number); break;
    case Node::Integer: lua_pushinteger(L, n.number); break;
    case Node::String: lua_pushlstring(L, n.text.data(), n.text.size()); break;
    case Node::Table:
        lua_createtable(L, int(n.items.size()), int(n.fields.size()));
        for (auto& pair : n.fields) {
            push(L, pair.second);
            lua_setfield(L, -2, pair.first.c_str());
        }
        for (size_t i = 0; i < n.items.size(); ++i) {
            push(L, n.items[i]);
            lua_rawseti(L, -2, int(i+1));
        }
        lua_setreadonly(L, -1, true);
        break;
    }
}

void number(lua_State* L, const char* key, int value)
{
    lua_pushinteger(L, value);
    lua_setfield(L, -2, key);
}

void sequence(lua_State* L, const char* key, const Names& names)
{
    lua_createtable(L, int(names.size()), 0);
    for (size_t i = 0; i < names.size(); ++i) {
        lua_pushstring(L, names[i].c_str());
        lua_rawseti(L, -2, int(i + 1));
    }
    lua_setreadonly(L, -1, true);
    lua_setfield(L, -2, key);
}

class Evaluation {
    const Session& session;
    const Binding& rule;
    const Call* call;
    const Node& prior;
    std::map<Text, int> imports;
    unsigned instructions = 50000;
    size_t allocated = 0;
    Node result;
    std::unique_ptr<lua_State, decltype(&lua_close)> vm{nullptr, &lua_close};

    static void* allocate(void* context, void* old, size_t was, size_t size)
    {
        auto& self = *static_cast<Evaluation*>(context);
        const size_t used = self.allocated - (old ? was : 0);
        if (!size) {
            self.allocated = used;
            std::free(old);
            return nullptr;
        }
        if (size > 4 * 1024 * 1024 - used)
            return nullptr;
        void* p = std::realloc(old, size);
        if (p)
            self.allocated = used + size;
        return p;
    }

    static Evaluation& get(lua_State* L)
    {
        return *static_cast<Evaluation*>(lua_callbacks(L)->userdata);
    }

    static void interrupt(lua_State* L, int gc)
    {
        if (gc < 0 && --get(L).instructions == 0)
            luaL_error(L, "%s", "execution budget exhausted");
    }

    void import(lua_State* L, const Text& name)
    {
        int& cached = imports[name];
        require(cached >= 0, "cyclic rule import " + name);
        if (cached) {
            lua_getref(L, cached);
            return;
        }
        cached = -1;
        if (name == "../api/game" || name == "../api/ids") {
            lua_createtable(L, 0, 2);
            if (name == "../api/ids") {
                sequence(L, "skills", session.catalog.at("Skill"));
                sequence(L, "creatures", session.catalog.at("Creature"));
            }
            lua_setreadonly(L, -1, true);
        } else {
            require(name.compare(0, 2, "./") == 0, "expected a local rule import");
            auto it = session.programs.find(name.substr(2));
            require(it != session.programs.end(), "unknown behavior " + name);
            const auto& code = it->second;
            if (luau_load(L, name.c_str(), code.data(), code.size(), 0) != LUA_OK)
                lua_error(L);
            lua_call(L, 0, 1);
            require(lua_istable(L, -1) || lua_isfunction(L, -1), "expected a table or helper function");
        }
        cached = lua_ref(L, -1);
    }

    static int load(lua_State* L)
    {
        require(lua_gettop(L) == 1, "require takes one argument");
        get(L).import(L, stringAt(L, 1));
        return 1;
    }

    void amounts(lua_State* L, const char* key, const char* kind, const int* counts, size_t enabled = 0)
    {
        const auto& names = session.catalog.at(kind);
        lua_createtable(L, 0, 8);
        for (size_t i = 0; i < names.size(); ++i) {
            require(counts[i] >= 0, "negative snapshot amount");
            if (counts[i] || i < enabled)
                number(L, names[i].c_str(), counts[i]);
        }
        lua_setreadonly(L, -1, true);
        lua_setfield(L, -2, key);
    }

    void hero(lua_State* L, const Facts& v, bool full)
    {
        if (!v.hero)
            return;
        const Party& h = v.party;
        lua_createtable(L, 0, 7);
        number(L, "level", h.level);
        number(L, "power", h.power);
        number(L, "mana", h.mana);
        number(L, "maxMana", h.maxMana);
        amounts(L, "skills", "Skill", h.skills);
        amounts(L, "worn", "Item", h.worn);
        if (full) {
            number(L, "movement", h.movement);
            number(L, "experience", h.experience);
            if (unsigned(h.specialty) < Skills) {
                lua_pushstring(L, session.catalog.at("Skill")[h.specialty].c_str());
                lua_setfield(L, -2, "specialty");
            }
            if (h.inTown) {
                lua_createtable(L, 0, 3);
                lua_pushboolean(L, h.garrison);
                lua_setfield(L, -2, "garrison");
                number(L, "guild", h.guild);
                number(L, "schools", h.schools);
                lua_setreadonly(L, -1, true);
                lua_setfield(L, -2, "town");
            }
            amounts(L, "troops", "Creature", h.troops);
        }
        lua_setreadonly(L, -1, true);
        lua_setfield(L, -2, "hero");
    }

    void snapshot(lua_State* L, const Trigger& binding, const Facts& v)
    {
        lua_createtable(L, 0, 7);
        switch (binding.moment) {
        case Value:
            number(L, "base", v.base);
            number(L, "quantity", v.amount.quantity);
            if (v.amount.creature) {
                lua_pushstring(L, session.catalog.at("Creature").at(v.amount.creature-1).c_str());
                lua_setfield(L, -2, "creature");
            }
            if (v.amount.resource) {
                lua_pushstring(L, session.catalog.at("Resource").at(v.amount.resource-1).c_str());
                lua_setfield(L, -2, "resource");
            }
            number(L, "level", v.party.level);
            number(L, "rank", v.rank);
            hero(L, v, false);
            break;
        case Use:
            require(v.day.quantity >= binding.low && v.day.quantity <= binding.high &&
                    unsigned(v.day.choice) < unsigned(binding.troopRate ? Creatures : std::max(1, binding.choiceCount)),
                    "unavailable choice or quantity");
            if (binding.troopRate) {
                require(v.hero && v.party.troops[v.day.choice] >= v.day.quantity, "unavailable troops");
                lua_pushstring(L, session.catalog.at("Creature")[v.day.choice].c_str());
                lua_setfield(L, -2, "choice");
            } else if (binding.choiceCount) {
                lua_pushstring(L, binding.choices[v.day.choice]);
                lua_setfield(L, -2, "choice");
            }
            number(L, "quantity", v.day.quantity);
            amounts(L, "price", "Resource", v.day.price);
            [[fallthrough]];
        case Dawn: case Dusk:
            require(v.day.day > 0, "invalid day");
            number(L, "day", v.day.day);
            number(L, "players", v.day.players);
            number(L, "levelLimit", v.day.levelLimit);
            amounts(L, "funds", "Resource", v.day.funds, v.day.mithril ? Resources : Resources-1);
            amounts(L, "income", "Resource", v.day.income);
            hero(L, v, true);
            break;
        case Deploy: case Round:
            require(binding.moment == Deploy ? v.round == 0 : v.round > 0, "invalid battle round");
            number(L, "round", v.round);
            number(L, "rank", v.rank);
            break;
        case Hit:
            require(v.sourceHP >= 0 && v.targetHP >= 0 && v.lostHP >= 0, "invalid contact");
            number(L, "sourceHP", v.sourceHP);
            number(L, "targetHP", v.targetHP);
            number(L, "lostHP", v.lostHP);
            break;
        case Acted:
            require(v.kills >= 0 && v.distance >= 0, "invalid action");
            number(L, "kills", v.kills);
            number(L, "distance", v.distance);
            break;
        case Result: {
            static const char* outcomes[] = {"win", "loss", "retreat", "surrender", "peace"};
            require(unsigned(v.outcome) < Outcomes && v.day.day > 0 && v.worth >= 0, "invalid encounter settlement");
            number(L, "day", v.day.day);
            number(L, "worth", v.worth);
            number(L, "experience", v.experience);
            number(L, "difficulty", v.difficulty);
            amounts(L, "troops", "Creature", v.opposition);
            hero(L, v, false);
            lua_pushstring(L, outcomes[v.outcome]);
            lua_setfield(L, -2, "outcome");
            break;
        }
        case Gain:
            require(v.before >= 0 && v.after > v.before, "expected a positive earned interval");
            number(L, "before", v.before);
            number(L, "after", v.after);
            break;
        default: fail("unknown method");
        }
        lua_setreadonly(L, -1, true);
    }

    static int invoke(lua_State* L)
    {
        auto& e = get(L);
        lua_settop(L, 0);
        luaL_checkstack(L, 96, "nested rule data");
        for (auto open : {luaopen_base, luaopen_table, luaopen_math, luaopen_bit32}) {
            lua_pushcfunction(L, open, nullptr);
            lua_call(L, 0, 0);
        }
        lua_getglobal(L, "table");
        lua_pushnil(L);
        lua_setfield(L, -2, "foreach");
        lua_pop(L, 1);
        lua_getglobal(L, "math");
        for (auto key : {"random", "randomseed", "noise"}) {
            lua_pushnil(L);
            lua_setfield(L, -2, key);
        }
        lua_pop(L, 1);
        for (auto name : {"_G", "getfenv", "setfenv", "newproxy", "print", "gcinfo", "collectgarbage", "tostring",
                          "pcall", "xpcall", "getmetatable", "setmetatable", "rawset", "next", "pairs"}) {
            lua_pushnil(L);
            lua_setglobal(L, name);
        }
        lua_pushcfunction(L, load, "require");
        lua_setglobal(L, "require");
        luaL_sandbox(L);
        e.import(L, "./" + e.rule.file);
        if (!e.rule.member.empty()) {
            require(lua_istable(L, -1), "expected a rule collection");
            lua_rawgetfield(L, -1, e.rule.member.c_str());
        }
        require(lua_istable(L, -1), "expected a Rule");
        unsigned budget = 65536;
        if (!e.call) {
            std::set<Moment> found;
            lua_pushnil(L);
            while (lua_next(L, -2)) {
                Text key = stringAt(L, -2);
                if (key != "initial") {
                    Moment m = Moment(lookup(methods, key, "method"));
                    require(lua_isfunction(L, -1), "expected a rule function");
                    found.insert(m);
                }
                lua_pop(L, 1);
            }
            require(found == e.rule.methods, e.rule.name + " method declarations differ from its exports");
            lua_rawgetfield(L, -1, "initial");
        } else {
            const Trigger& t = e.session.triggers.at(e.call->trigger);
            lua_rawgetfield(L, -1, methods[t.moment]);
            e.snapshot(L, t, e.call->view);
            push(L, e.prior);
            lua_call(L, 2, 1);
        }
        e.result = read(L, -1, 0, budget);
        return 0;
    }

public:
    Evaluation(const Session& s, const Binding& r, const Call* c, const Node& prior)
        : session(s), rule(r), call(c), prior(prior) {}

    Node execute()
    {
        vm.reset(lua_newstate(allocate, this));
        if (!vm)
            fail("cannot allocate rule VM");
        lua_State* L = vm.get();
        lua_callbacks(L)->userdata = this;
        lua_callbacks(L)->interrupt = interrupt;
        if (lua_cpcall(L, invoke, nullptr) != LUA_OK) {
            const char* reason = lua_tostring(L, -1);
            fail(rule.name + " " + (reason ? reason : "rule execution failed"));
        }
        return std::move(result);
    }
};
}

Text compile(const Text& source)
{
    ModuleSyntax syntax(source);
    CheckSyntax check;
    syntax.tree.root->visit(&check);
    Luau::BytecodeBuilder builder;
    Luau::compileOrThrow(builder, syntax.tree, syntax.names);
    return builder.getBytecode();
}

Node run(const Session& s, const Binding& b, const Call* call, const Node& state)
{
    return Evaluation(s, b, call, state).execute();
}
}
