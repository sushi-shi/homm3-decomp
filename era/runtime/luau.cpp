#include "events.h"
#include "syntax.h"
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
// table.
struct CheckSyntax : AstVisitor {
    bool visit(AstExprGlobal* expr) override
    {
        static constexpr const char* globals[] = {
            "require", "ipairs", "math", "bit32", "table", "assert", "error", "type", "typeof",
            "select", "string", "tonumber", "tostring"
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
        static constexpr std::string_view patterns[] = {"format", "match", "gmatch", "gsub", "pack", "unpack", "packsize"};
        if (name && std::strcmp(name->name.value, "string") == 0 &&
            std::find(std::begin(patterns), std::end(patterns), key) != std::end(patterns))
            fail("string." + Text(key) + " is unavailable in rules, use the messages of the feature");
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

// A module is made once and serves every event after that, so what it holds
// may not change. This finds the writes that can be seen in the source. The
// tables themselves are frozen as well, see `seal`.
//
//     local seen = 0                              local rows = {{cost = 5}}
//     function f() seen += 1 end     refused      function f() rows[1].cost = 6 end
//     function f() W.game.mana = 1   the game's   function f() table.insert(rows, x) end
struct CheckModule : AstVisitor {
    // What the game owns: `require("../api/world")` and what is read from it.
    std::set<const AstLocal*> engine;
    // Locals of functions that name a part of what the module holds.
    std::set<const AstLocal*> parts;
    std::set<const AstLocal*> assigned;
    // A function that only the module itself calls while it is made may fill
    // a table of the module. `shared` are those that others can reach.
    std::set<const AstLocal*> shared;
    std::set<const AstExpr*> direct;
    bool collecting = true;
    int depth = 0;

    static const AstExpr* bare(const AstExpr* e)
    {
        for (;;) {
            if (const auto* group = e->as<AstExprGroup>()) e = group->expr;
            else if (const auto* cast = e->as<AstExprTypeAssertion>()) e = cast->expr;
            else return e;
        }
    }

    // The variable that a chain such as `rows[1].cost` starts with.
    static const AstLocal* root(const AstExpr* e)
    {
        for (;;) {
            e = bare(e);
            if (const auto* name = e->as<AstExprIndexName>()) e = name->expr;
            else if (const auto* item = e->as<AstExprIndexExpr>()) e = item->expr;
            else break;
        }
        const auto* local = e->as<AstExprLocal>();
        return local ? local->local : nullptr;
    }

    static bool calls(const AstExprCall& call, const char* library, const char* name)
    {
        const auto* member = call.func->as<AstExprIndexName>();
        const auto* from = member ? member->expr->as<AstExprGlobal>() : nullptr;
        return from && from->name == library && member->index == name;
    }

    bool owned(const AstLocal* local) const
    {
        return local && (local->functionDepth == 0 ? !engine.count(local) : parts.count(local) && !assigned.count(local));
    }

    void refuse(const AstLocal* local, const Location& at) const
    {
        if (!collecting && depth > 0 && owned(local))
            fail("line " + std::to_string(at.begin.line + 1) + ": a function changes " + local->name.value +
                 ", which belongs to the module. A module keeps nothing: save a number with State, build a "
                 "large table with G.keep, or make the table inside the function");
    }

    void target(const AstExpr* e)
    {
        const AstLocal* local = root(e);
        const auto* whole = bare(e)->as<AstExprLocal>();
        if (whole) {
            assigned.insert(local);
            if (local->functionDepth > 0) return;
        }
        refuse(local, e->location);
    }

    void declare(const AstLocal* local, const AstExpr* value)
    {
        value = bare(value);
        if (const auto* call = value->as<AstExprCall>()) {
            const auto* name = call->func->as<AstExprGlobal>();
            const auto* path = name && name->name == "require" && call->args.size == 1 ?
                call->args.data[0]->as<AstExprConstantString>() : nullptr;
            if (path && std::string_view(path->value.data, path->value.size) == "../api/world")
                engine.insert(local);
            return;
        }
        const AstLocal* from = root(value);
        if (!from) return;
        if (engine.count(from)) engine.insert(local);
        else if (local->functionDepth > 0 && (from->functionDepth == 0 || parts.count(from))) parts.insert(local);
    }

    bool visit(AstExprFunction* e) override
    {
        ++depth;
        e->body->visit(this);
        --depth;
        return false;
    }

    bool visit(AstStatLocal* s) override
    {
        for (size_t i = 0; i < s->vars.size && i < s->values.size; ++i) declare(s->vars.data[i], s->values.data[i]);
        return true;
    }

    bool visit(AstStatForIn* s) override
    {
        const auto* call = s->values.size == 1 ? s->values.data[0]->as<AstExprCall>() : nullptr;
        const AstLocal* from = call && call->args.size == 1 ? root(call->args.data[0]) : nullptr;
        if (from && s->vars.size == 2 && !engine.count(from) && (from->functionDepth == 0 || parts.count(from)))
            parts.insert(s->vars.data[1]);
        return true;
    }

    bool visit(AstStatAssign* s) override
    {
        for (auto* e : s->vars) target(e);
        return true;
    }

    bool visit(AstStatCompoundAssign* s) override
    {
        target(s->var);
        return true;
    }

    bool visit(AstStatFunction* s) override
    {
        target(s->name);
        return true;
    }

    bool visit(AstStatLocalFunction* s) override
    {
        return collecting || depth > 0 || shared.count(s->name);
    }

    bool visit(AstExprLocal* e) override
    {
        if (!direct.count(e)) shared.insert(e->local);
        return true;
    }

    bool visit(AstExprCall* e) override
    {
        if (depth == 0) direct.insert(bare(e->func));
        for (const char* name : {"insert", "remove", "clear", "sort"})
            if (e->args.size && calls(*e, "table", name)) refuse(root(e->args.data[0]), e->location);
        if (e->args.size == 5 && calls(*e, "table", "move")) refuse(root(e->args.data[4]), e->location);
        return true;
    }
};

Text stringAt(lua_State* L, int at, size_t limit = 128)
{
    size_t size;
    require(lua_type(L, at) == LUA_TSTRING, "expected a string");
    const char* data = lua_tolstring(L, at, &size);
    require(size <= limit && !std::memchr(data, 0, size), "invalid name or choice");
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
        lua_pushnil(L);
        while (lua_next(L, at)) {
            const Text key = stringAt(L, -2);
            require(identifier(key), "invalid field " + key);
            node.fields.emplace(key, read(L, -1, depth+1, budget));
            lua_pop(L, 1);
        }
        return node;
    }
    default:
        fail("only plain data may leave a rule");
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

// Only scalar values have a stable textual representation. Neither a
// closure nor a host view can expose its address through a log or an order.
int scalarText(lua_State* L)
{
    switch (lua_type(L, 1)) {
    case LUA_TNUMBER: case LUA_TSTRING:
        lua_settop(L, 1);
        lua_tostring(L, 1);
        break;
    case LUA_TBOOLEAN:
        lua_pushstring(L, lua_toboolean(L, 1) ? "true" : "false");
        break;
    case LUA_TNIL:
        lua_pushliteral(L, "nil");
        break;
    default:
        fail("only scalar values can be printed");
    }
    return 1;
}
}

class Evaluation {
    const Session& session;
    const Names creatures = session.words("Creature"), resources = session.words("Resource");
    const Binding* rule = nullptr;
    const TermView* view = nullptr;
    EventFrame frame;
    std::map<Text, int> imports, sdk, kept;
    std::set<const void*> sealed;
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
        // The numbers are for a 32-bit program. Pointers fill most of a VM.
        const size_t limit = (self.rule ? 4u : 32u) * 1024 * 1024 * (sizeof(void*) / 4);
        if (used > limit || size > limit - used)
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

    // Nobody can change a table that a module holds: neither the ones it
    // exports nor those that its functions refer to.
    void seal(lua_State* L, int index)
    {
        const int at = lua_absindex(L, index);
        const int type = lua_type(L, at);
        if ((type != LUA_TTABLE && type != LUA_TFUNCTION) || !sealed.insert(lua_topointer(L, at)).second)
            return;
        luaL_checkstack(L, 8, "nested module data");
        if (type == LUA_TFUNCTION) {
            if (lua_iscfunction(L, at)) return;
            for (int n = 1; lua_getupvalue(L, at, n); ++n) {
                seal(L, -1);
                lua_pop(L, 1);
            }
            return;
        }
        lua_pushnil(L);
        while (lua_next(L, at)) {
            seal(L, -1);
            lua_pop(L, 1);
        }
        lua_setreadonly(L, at, true);
    }

    void import(lua_State* L, const Text& name, bool api = false)
    {
        int& cached = (api ? sdk : imports)[name];
        require(cached >= 0, "cyclic rule import " + name);
        if (cached) {
            lua_getref(L, cached);
            return;
        }
        cached = -1;
        if (api) {
            if (name == "game") {
                importContext(L, frame);
            } else if (name == "world") {
                importWorld(L);
            } else if (name == "text") {
                importMessages(L, session.game.text);
            } else if (name == "events" || name == "ids") {
                lua_createtable(L, 0, 2);
                if (name == "ids") {
                    sequence(L, "skills", session.words("Skill"));
                    sequence(L, "creatures", session.words("Creature"));
                }
                lua_setreadonly(L, -1, true);
            } else fail("unknown SDK module " + name);
        } else {
            auto it = session.programs.find(name);
            require(it != session.programs.end(), "unknown behavior " + name);
            // Each chunk gets a frozen require bound to its own location.
            // A helper imported later from a callback still resolves its
            // siblings in the add-on that defined it.
            const int env = lua_gettop(L) + 1;
            lua_createtable(L, 0, 1);
            lua_pushlstring(L, name.data(), name.size());
            lua_pushcclosure(L, load, "require", 1);
            lua_setfield(L, env, "require");
            lua_createtable(L, 0, 1);
            lua_pushvalue(L, LUA_GLOBALSINDEX);
            lua_setfield(L, -2, "__index");
            lua_setreadonly(L, -1, true);
            lua_setmetatable(L, env);
            lua_setreadonly(L, env, true);
            const auto& code = it->second;
            if (luau_load(L, name.c_str(), code.data(), code.size(), env) != LUA_OK)
                lua_error(L);
            lua_remove(L, env);
            // A module cannot ask the game while it is made, so it is the same
            // for every event. Making it anew each time cost more than the
            // rules themselves: a computer's day took a minute.
            const bool executing = frame.executing;
            frame.executing = false;
            lua_call(L, 0, 1);
            frame.executing = executing;
            require(lua_istable(L, -1) || lua_isfunction(L, -1), "expected a table or helper function");
            seal(L, -1);
        }
        cached = lua_ref(L, -1);
    }

    static int load(lua_State* L)
    {
        require(lua_gettop(L) == 1, "require takes one argument");
        const Text caller = lua_tostring(L, lua_upvalueindex(1));
        const auto path = stringAt(L, 1, 132);
        Text name;
        if (path.compare(0, 7, "../api/") == 0)
            name = "sdk/" + path.substr(3);
        else if (path.compare(0, 2, "./") == 0)
            name = caller.substr(0, caller.rfind('/') + 1) + path.substr(2);
        else if (path.compare(0, 3, "../") == 0)
            name = caller.substr(0, caller.find('/') + 1) + path.substr(3);
        else
            fail("expected a relative rule import");
        auto& self = get(L);
        if (name.compare(0, 8, "sdk/api/") == 0 && !self.session.programs.count(name))
            self.import(L, name.substr(8), true);
        else
            self.import(L, name);
        return 1;
    }

    void snapshot(lua_State* L, const TermView& v)
    {
        lua_createtable(L, 0, 6);
        number(L, "base", v.base);
        number(L, "quantity", v.amount.quantity);
        if (v.amount.creature) {
            lua_pushstring(L, creatures.at(v.amount.creature-1).c_str());
            lua_setfield(L, -2, "creature");
        }
        if (v.amount.resource) {
            lua_pushstring(L, resources.at(v.amount.resource-1).c_str());
            lua_setfield(L, -2, "resource");
        }
        number(L, "level", v.level);
        number(L, "rank", v.rank);
        lua_setreadonly(L, -1, true);
    }

    static int initialize(lua_State* L)
    {
        lua_settop(L, 0);
        luaL_checkstack(L, 96, "nested rule data");
        for (auto open : {luaopen_base, luaopen_table, luaopen_math, luaopen_bit32, luaopen_string}) {
            lua_pushcfunction(L, open, nullptr);
            lua_call(L, 0, 0);
        }
        lua_getglobal(L, "table");
        lua_pushnil(L);
        lua_setfield(L, -2, "foreach");
        lua_pop(L, 1);
        lua_getglobal(L, "string");
        for (auto key : {"format", "match", "gmatch", "gsub", "pack", "unpack", "packsize"}) {
            lua_pushnil(L);
            lua_setfield(L, -2, key);
        }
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
        lua_pushcfunction(L, scalarText, "tostring");
        lua_setglobal(L, "tostring");
        openEvents(L);
        openWorld(L);
        luaL_sandbox(L);
        // Use the globals installed above even for bytecode that Luau
        // normally accelerates by calling the stock library directly.
        lua_setsafeenv(L, LUA_GLOBALSINDEX, false);
        return 0;
    }

    static int invoke(lua_State* L)
    {
        auto& e = get(L);
        lua_settop(L, 0);
        luaL_checkstack(L, 96, "nested rule data");
        if (e.frame.handler) {
            e.import(L, e.frame.handler->file);
            invokeHandler(L, e.frame);
            return 0;
        }
        e.import(L, e.rule->file);
        if (!e.rule->member.empty()) {
            require(lua_istable(L, -1), "expected a rule collection");
            lua_rawgetfield(L, -1, e.rule->member.c_str());
        }
        require(lua_istable(L, -1), "expected a Rule");
        lua_rawgetfield(L, -1, "value");
        require(lua_isfunction(L, -1), e.rule->name + " needs a function called value");
        if (!e.view)
            return 0;
        e.snapshot(L, *e.view);
        lua_call(L, 1, 1);
        unsigned budget = 16;
        e.result = read(L, -1, 0, budget);
        return 0;
    }

    void protectedCall(lua_CFunction entry)
    {
        lua_State* L = vm.get();
        if (lua_cpcall(L, entry, nullptr) != LUA_OK) {
            const char* reason = lua_tostring(L, -1);
            const auto context = rule ? rule->name : frame.handler->file + "." + frame.handler->member;
            fail(context + " " + (reason ? reason : "rule execution failed"));
        }
    }

    void evaluate()
    {
        // Loops and calls, to end a rule that never stops, after about a second.
        // The largest map has 127,008 squares, and a handler may ask each of
        // them for a dozen things.
        instructions = rule ? 50000 : 20000000;
        if (!vm) {
            vm.reset(lua_newstate(allocate, this));
            require(vm != nullptr, "cannot allocate rule VM");
            lua_callbacks(vm.get())->userdata = this;
            lua_callbacks(vm.get())->interrupt = interrupt;
            protectedCall(initialize);
        }
        protectedCall(invoke);
    }

public:
    explicit Evaluation(const Session& s) : session(s), frame{s} {}

    Node term(const Binding& binding, const TermView* request)
    {
        rule = &binding;
        view = request;
        evaluate();
        return std::move(result);
    }

    // A handler that asks the game for a dialog or a battle stays on the
    // stack while the game dispatches other events. Each call has its own
    // budget. The outer one resumes unchanged.
    void dispatch(const Handler& h, const void* input, void* draft)
    {
        require(depth < 16, "script dispatch nested too deeply");
        const EventFrame outer = {session, frame.handler, frame.input, frame.draft, frame.executing, frame.preview};
        const unsigned outerBudget = instructions;
        struct Restore {
            Evaluation& self;
            const EventFrame& outer;
            unsigned outerBudget;
            ~Restore()
            {
                self.frame.handler = outer.handler;
                self.frame.input = outer.input;
                self.frame.draft = outer.draft;
                self.frame.executing = outer.executing;
                self.frame.preview = outer.preview;
                self.instructions = outerBudget;
                --self.depth;
            }
        } restore{*this, outer, outerBudget};
        ++depth;
        frame.handler = &h;
        frame.input = input;
        frame.draft = draft;
        frame.executing = false;
        frame.preview = false;
        evaluate();
    }

    unsigned depth = 0;
    friend const EventFrame& runningFrame(lua_State* L);
    friend std::map<Text, int>& keptTables(lua_State* L);
};

const EventFrame& runningFrame(lua_State* L)
{
    const auto& frame = Evaluation::get(L).frame;
    require(frame.executing && frame.handler, "the game is available only to a running event handler");
    return frame;
}

std::map<Text, int>& keptTables(lua_State* L) { return Evaluation::get(L).kept; }

void runEvent(const Session& s, const Handler& h, const void* input, void* draft)
{
    if (!s.listeners) s.listeners = std::make_shared<Evaluation>(s);
    const auto machine = s.listeners;
    try {
        machine->dispatch(h, input, draft);
    } catch (...) {
        // A failed call may still own Lua references to its temporary views.
        // Destroy that VM before another listener receives the event.
        s.listeners.reset();
        throw;
    }
}

Text compile(const Text& source)
{
    ModuleSyntax syntax(source);
    CheckSyntax check;
    syntax.tree.root->visit(&check);
    CheckModule module;
    syntax.tree.root->visit(&module);
    module.collecting = false;
    syntax.tree.root->visit(&module);
    Luau::BytecodeBuilder builder;
    Luau::compileOrThrow(builder, syntax.tree, syntax.names);
    return builder.getBytecode();
}

Node run(const Session& s, const Binding& b, const TermView* view)
{
    if (!s.numbers) s.numbers = std::make_shared<Evaluation>(s);
    const auto machine = s.numbers;
    try {
        return machine->term(b, view);
    } catch (...) {
        s.numbers.reset();
        throw;
    }
}
}
