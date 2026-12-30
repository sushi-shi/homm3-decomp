#include "events.h"
#include "era_world.h"
#include "lua.h"
#include "lualib.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

// A handle names something in the game by kind and number. Reading a field,
// assigning one or calling a method becomes one call through the game's gate,
// which checks it against the live world. The VM holds no game pointers.
namespace Era::Rules {
namespace {
enum class MemberKind { Get, Set, Query, Command };

struct Member {
    World::Kind kind;
    const char* name;
    World::Op op;
    MemberKind what;
    const char* args;   // one letter per argument, see era/world.py
    char result;
    int target;         // the kind of a handle result
    int refs[8];        // the kind each handle argument must have
};

#include "world_members.inc"
static_assert(std::size(kindNames) == World::KindCount);
static_assert(std::size(members) == World::OpCount);

struct Handle { int kind, id; };
constexpr int handleTag = 2;

const Member* find(int kind, std::string_view name, bool setter)
{
    for (const auto& m : members)
        if (m.kind == kind && (m.what == MemberKind::Set) == setter && name == m.name)
            return &m;
    return nullptr;
}

const Handle& handle(lua_State* L, int at)
{
    auto* h = static_cast<Handle*>(lua_touserdatatagged(L, at, handleTag));
    require(h != nullptr, "expected something from the game");
    return *h;
}

int integer(lua_State* L, int at)
{
    require(lua_type(L, at) == LUA_TNUMBER, "expected a whole number");
    const double n = lua_tonumber(L, at);
    require(n >= INT_MIN && n <= INT_MAX && std::floor(n) == n, "expected a whole number");
    return int(n);
}

Text line(lua_State* L, int at)
{
    require(lua_type(L, at) == LUA_TSTRING, "expected text");
    size_t size;
    const char* bytes = lua_tolstring(L, at, &size);
    require(!std::memchr(bytes, 0, size) && size < 65536, "text is too long or contains a zero byte");
    return Text(bytes, size);
}

// The game answers Done or Refused. A fault is the script's mistake, such
// as a stale handle or an id out of range, and ends the handler.
int perform(lua_State* L, const Member& m, int subject, int first)
{
    const EventFrame& frame = runningFrame(L);
    const auto gate = frame.session.game.world;
    require(gate != nullptr, "the game is not attached");
    if (m.what == MemberKind::Command || m.what == MemberKind::Set)
        require(!frame.preview, Text(m.name) + " would change the game during a hint or an estimate");

    // The room for results is large. Clear only what comes before it.
    World::Call call;
    std::memset(static_cast<void*>(&call), 0, offsetof(World::Call, out));
    call.op = m.op;
    call.id = subject;
    call.feature = frame.handler->owner.c_str();
    call.preview = frame.preview;
    Text words, more;
    for (const char* shape = m.args; *shape; ++shape) {
        const int at = first + int(shape - m.args);
        const int slot = call.argc;
        switch (*shape) {
        case 'i': call.args[call.argc++] = integer(L, at); break;
        case 'b':
            require(lua_isboolean(L, at) || (m.what != MemberKind::Set && lua_isnoneornil(L, at)),
                    "expected true or false");
            call.args[call.argc++] = lua_toboolean(L, at);
            break;
        case 'r':
            if (lua_isnoneornil(L, at)) {
                call.args[call.argc++] = -1;
            } else {
                const Handle& other = handle(L, at);
                require(other.kind == m.refs[slot], Text("expected a ") + kindNames[m.refs[slot]]);
                call.args[call.argc++] = other.id;
            }
            break;
        case 'l':
            // Up to 64 whole numbers. A missing list is empty.
            ++call.argc;
            if (lua_isnoneornil(L, at))
                break;
            require(lua_istable(L, at) && !call.listc, "expected a list of numbers");
            for (int n = lua_objlen(L, at), i = 1; i <= n; ++i) {
                require(call.listc < int(std::size(call.list)), "the list is too long");
                lua_rawgeti(L, at, i);
                call.list[call.listc++] = integer(L, -1);
                lua_pop(L, 1);
            }
            break;
        case 't': case 'T': {
            // The first text and at most one more. A list may be left out.
            if (*shape == 'T' && lua_isnoneornil(L, at)) {
                ++call.argc;
                break;
            }
            Text& kept = call.text ? more : words;
            require(!call.more, "too many texts in one call");
            if (*shape == 't') {
                kept = line(L, at);
            } else {
                // The rows of a list travel as one text, parted by the record
                // separator, so that a row may hold line breaks of its own.
                require(lua_istable(L, at), "expected a list of texts");
                for (int n = lua_objlen(L, at), i = 1; i <= n; ++i) {
                    lua_rawgeti(L, at, i);
                    const Text row = line(L, -1);
                    lua_pop(L, 1);
                    require(row.find('\x1e') == Text::npos, "a row cannot hold a record separator");
                    kept += i > 1 ? "\x1e" + row : row;
                }
                require(kept.size() < 65536, "the list is too long");
            }
            (call.text ? call.more : call.text) = kept.c_str();
            ++call.argc;
            break;
        }
        default: fail("unknown argument shape");
        }
    }

    const int answer = gate(&call);
    call.reply[sizeof call.reply - 1] = 0;
    if (answer == World::Fault)
        fail(Text(kindNames[m.kind]) + "." + m.name + ": " + (call.reply[0] ? call.reply : "rejected"));
    const bool done = answer == World::Done;
    if (m.result == 'v') {
        lua_pushboolean(L, done);
        return 1;
    }
    if (!done) {
        lua_pushnil(L);
        return 1;
    }
    require(call.outc >= 0 && call.outc <= int(std::size(call.out)), "the game returned too much");
    switch (m.result) {
    case 'i':
        lua_pushinteger(L, call.out[0]);
        break;
    case 'b':
        lua_pushboolean(L, call.out[0] != 0);
        break;
    case 't':
        lua_pushstring(L, call.reply);
        break;
    case 'r':
        if (call.out[0] < 0)
            lua_pushnil(L);
        else
            pushHandle(L, m.target, call.out[0]);
        break;
    case 'l':
    case 'L':
        lua_createtable(L, call.outc, 0);
        for (int i = 0; i < call.outc; ++i) {
            if (m.result == 'L')
                pushHandle(L, m.target, call.out[i]);
            else
                lua_pushinteger(L, call.out[i]);
            lua_rawseti(L, -2, i + 1);
        }
        lua_setreadonly(L, -1, true);
        break;
    default: fail("unknown result shape");
    }
    return 1;
}

int method(lua_State* L)
{
    const auto& m = *static_cast<const Member*>(lua_tolightuserdata(L, lua_upvalueindex(1)));
    const Handle& self = handle(L, 1);
    require(self.kind == m.kind, Text("call ") + m.name + " with a colon on a " + kindNames[m.kind]);
    return perform(L, m, self.id, 2);
}

int index(lua_State* L)
{
    const Handle& self = handle(L, 1);
    require(lua_type(L, 2) == LUA_TSTRING, "expected a field name");
    const std::string_view name = lua_tostring(L, 2);
    const Member* m = find(self.kind, name, false);
    if (!m)
        fail(Text(kindNames[self.kind]) + " has no field " + Text(name));
    if (m->what == MemberKind::Get)
        return perform(L, *m, self.id, 3);
    lua_pushlightuserdata(L, const_cast<Member*>(m));
    lua_pushcclosure(L, method, m->name, 1);
    return 1;
}

int assign(lua_State* L)
{
    const Handle& self = handle(L, 1);
    require(lua_type(L, 2) == LUA_TSTRING, "expected a field name");
    const std::string_view name = lua_tostring(L, 2);
    const Member* m = find(self.kind, name, true);
    if (!m)
        fail(Text(kindNames[self.kind]) + "." + Text(name) + " cannot be assigned");
    perform(L, *m, self.id, 3);
    // An assignment has no result to test. A refused value is a mistake.
    require(lua_toboolean(L, -1), Text(kindNames[self.kind]) + "." + Text(name) + ": the game refused the value");
    return 0;
}

int same(lua_State* L)
{
    const auto* a = static_cast<Handle*>(lua_touserdatatagged(L, 1, handleTag));
    const auto* b = static_cast<Handle*>(lua_touserdatatagged(L, 2, handleTag));
    lua_pushboolean(L, a && b && a->kind == b->kind && a->id == b->id);
    return 1;
}
}

void pushHandle(lua_State* L, int kind, int id)
{
    require(unsigned(kind) < World::KindCount, "unknown kind of game object");
    auto* storage = lua_newuserdatataggedwithmetatable(L, sizeof(Handle), handleTag);
    new(storage) Handle{kind, id};
}

void openWorld(lua_State* L)
{
    lua_createtable(L, 0, 3);
    lua_pushcfunction(L, index, "game field");
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, assign, "game field");
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, same, "same game object");
    lua_setfield(L, -2, "__eq");
    lua_setreadonly(L, -1, true);
    lua_setuserdatametatable(L, handleTag);
}

void importWorld(lua_State* L)
{
    lua_createtable(L, 0, 2);
    pushHandle(L, World::KindGame, 0);
    lua_setfield(L, -2, "game");
    pushHandle(L, World::KindUI, 0);
    lua_setfield(L, -2, "ui");
    lua_setreadonly(L, -1, true);
}
}
