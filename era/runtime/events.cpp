#include "events.h"
#include "lua.h"
#include "lualib.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

namespace Era::Rules {
namespace {
enum class Kind { Boolean, Integer, Text, Choice, Record, Ref };

struct Layout;
struct Field {
    const char* key;
    size_t offset, count, stride;
    Kind kind;
    int low, high;
    const char* choices;
    const Layout* record;
};

struct Layout {
    const char* name;
    size_t bytes;
    const Field* fields;
    size_t count;
};

struct Channel {
    const char* name;
    const Layout* view;
    const Layout* draft;
    bool preview;
    int estimate; // where the event says that this call is only an estimate, or -1
};

#include "event_layouts.inc"
static_assert(std::size(channels) == eventCount);

using Bytes = unsigned char;
using String = std::string_view;

String text(lua_State* L, int at)
{
    size_t size;
    require(lua_type(L, at) == LUA_TSTRING, "expected text");
    const char* bytes = lua_tolstring(L, at, &size);
    require(!std::memchr(bytes, 0, size), "text contains a zero byte");
    return {bytes, size};
}

Text key(lua_State* L, int at)
{
    const auto s = text(L, at);
    require(!s.empty() && s.size() <= 64, "invalid field name");
    return Text(s);
}

int integer(lua_State* L, int at)
{
    require(lua_type(L, at) == LUA_TNUMBER, "expected an integer");
    double n = lua_tonumber(L, at);
    require(n >= INT_MIN && n <= INT_MAX && std::floor(n) == n, "expected a signed integer");
    return int(n);
}

int optional(lua_State* L, int at, int fallback = 0)
{
    return lua_isnoneornil(L, at) ? fallback : integer(L, at);
}

void push(lua_State* L, String s)
{
    lua_pushlstring(L, s.data(), s.size());
}

String take(String& names)
{
    const auto pos = names.find(' ');
    const auto name = names.substr(0, pos);
    names.remove_prefix(pos == names.npos ? names.size() : pos + 1);
    return name;
}

// A slot is a field or one entry in a fixed-size field. A view cannot be
// reinterpreted as another event type. Only draft slots have a destination.
struct View {
    const Layout* record;
    const Field* array;
    const Bytes* read;
    Bytes* write;
};

constexpr int viewTag = 1;

void pushView(lua_State* L, View v)
{
    auto* storage = lua_newuserdatataggedwithmetatable(L, sizeof(View), viewTag);
    new(storage) View(v);
}

const View& view(lua_State* L)
{
    auto* v = static_cast<View*>(lua_touserdatatagged(L, 1, viewTag));
    require(v != nullptr, "expected an event view");
    return *v;
}

struct Slot { const Field* field; size_t offset; };

Slot resolveSlot(lua_State* L, const View& v)
{
    if (v.array) {
        const int index = integer(L, 2);
        if (unsigned(index) >= v.array->count)
            fail(Text(v.array->key) + " slot out of range: " + std::to_string(index));
        return {v.array, index * v.array->stride};
    }
    const auto name = text(L, 2);
    for (size_t i = 0; i < v.record->count; ++i) {
        const auto& f = v.record->fields[i];
        if (f.key == name) return {&f, f.offset};
    }
    fail(Text(v.record->name) + " has no field " + Text(name));
}

int length(lua_State* L)
{
    const auto& v = view(L);
    require(v.array, "only slot collections have a length");
    lua_pushinteger(L, int(v.array->count));
    return 1;
}

int index(lua_State* L)
{
    const auto& v = view(L);
    const auto [field, offset] = resolveSlot(L, v);
    const auto* src = v.read + offset;
    auto* dest = v.write ? v.write + offset : nullptr;
    if (field->count && !v.array) {
        pushView(L, {nullptr, field, src, dest});
    } else if (field->kind == Kind::Record) {
        pushView(L, {field->record, nullptr, src, dest});
    } else if (field->kind == Kind::Text) {
        const auto* end = static_cast<const Bytes*>(std::memchr(src, 0, field->stride));
        lua_pushlstring(L, reinterpret_cast<const char*>(src), end ? size_t(end - src) : field->stride);
    } else {
        int value;
        std::memcpy(&value, src, sizeof value);
        if (field->kind == Kind::Boolean) {
            lua_pushboolean(L, value != 0);
        } else if (field->kind == Kind::Ref) {
            // The layout's lower bound is the kind of the handle.
            if (value < 0)
                lua_pushnil(L);
            else
                pushHandle(L, field->low, value);
        } else if (field->kind == Kind::Choice) {
            String options(field->choices);
            for (int i = 0; i < value && !options.empty(); ++i) take(options);
            if (value < 0 || options.empty()) fail(Text("invalid choice in ") + field->key);
            push(L, take(options));
        } else {
            lua_pushinteger(L, value);
        }
    }
    return 1;
}

int assign(lua_State* L)
{
    const auto& v = view(L);
    require(v.write, "event snapshots are read-only");
    const auto [field, offset] = resolveSlot(L, v);
    require((!field->count || v.array) && field->kind != Kind::Record,
            "set a draft field or a single slot");
    auto* dest = v.write + offset;
    int value = 0;
    switch (field->kind) {
    case Kind::Boolean:
        require(lua_isboolean(L, 3), "expected true or false");
        value = lua_toboolean(L, 3);
        break;
    case Kind::Integer:
        value = integer(L, 3);
        if (value < field->low || value > field->high)
            fail(Text(field->key) + " out of range: " + std::to_string(value));
        break;
    case Kind::Choice: {
        const auto word = text(L, 3);
        String names(field->choices);
        for (;;) {
            if (names.empty()) fail(Text("invalid choice for ") + field->key + ": " + Text(word));
            if (take(names) == word) break;
            ++value;
        }
        break;
    }
    case Kind::Text: {
        const auto s = text(L, 3);
        const size_t n = std::min(field->stride - 1, s.size());
        std::memcpy(dest, s.data(), n);
        std::memset(dest + n, 0, field->stride - n);
        return 0;
    }
    case Kind::Record:
        fail("cannot replace a draft record");
    case Kind::Ref:
        fail("a handle cannot be assigned");
    }
    std::memcpy(dest, &value, sizeof value);
    return 0;
}

// Bind each phrase on demand. A pack can use named substitutions without
// a native code generator or a private table of numeric text identifiers.
template<class T>
const T& captured(lua_State* L)
{
    return *static_cast<const T*>(lua_tolightuserdata(L, lua_upvalueindex(1)));
}

template<class T>
void closure(lua_State* L, const T& object, lua_CFunction fn, const char* name)
{
    lua_pushlightuserdata(L, const_cast<T*>(&object));
    lua_pushcclosure(L, fn, name, 1);
}

int render(lua_State* L)
{
    const auto& phrase = captured<Native::Phrase>(L);
    std::vector<Text> values;
    if (phrase.arguments.empty()) {
        require(lua_gettop(L) == 0, "unexpected message argument");
    } else {
        require(lua_gettop(L) == 1 && lua_istable(L, 1), "expected named message arguments");
        size_t count = 0;
        lua_pushnil(L);
        while (lua_next(L, 1)) {
            ++count;
            lua_pop(L, 1);
        }
        require(count == phrase.arguments.size(), "wrong message arguments");
        for (const auto& arg : phrase.arguments) {
            lua_rawgetfield(L, 1, arg.name.c_str());
            if (arg.number) {
                require(lua_type(L, -1) == LUA_TNUMBER, "expected a numeric message argument");
                double n = lua_tonumber(L, -1);
                require(std::abs(n) <= 9007199254740991.0 && std::floor(n) == n, "expected an integer in message");
                values.push_back(std::to_string(int64_t(n)));
            } else {
                const auto s = text(L, -1);
                require(s.size() < 32768, "oversized message argument");
                values.emplace_back(s);
            }
            lua_pop(L, 1);
        }
    }
    const auto formatted = phrase.pattern.render(values);
    require(formatted.size() <= 65536, "oversized message");
    push(L, formatted);
    return 1;
}

int phrase(lua_State* L)
{
    const auto& group = captured<Native::Messages>(L);
    const auto name = key(L, 2);
    if (auto section = group.sections.find(name); section != group.sections.end()) {
        importMessages(L, section->second);
    } else {
        const auto it = group.phrases.find(name);
        if (it == group.phrases.end()) fail("unknown message " + name);
        closure(L, it->second, render, "message");
    }
    return 1;
}

const EventFrame& current(lua_State* L)
{
    const auto& frame = captured<EventFrame>(L);
    require(frame.executing && frame.handler, "game context requires a running event");
    return frame;
}

int owner(lua_State* L)
{
    push(L, current(L).handler->owner);
    return 1;
}

int enabled(lua_State* L)
{
    lua_pushboolean(L, current(L).session.game.selected(key(L, 1).c_str()));
    return 1;
}

int findProvider(lua_State* L)
{
    const auto& providers = current(L).session.game.providers;
    const auto it = providers.find(key(L, 1));
    if (it == providers.end())
        lua_pushnil(L);
    else
        push(L, it->second);
    return 1;
}

int setting(lua_State* L)
{
    lua_pushinteger(L, current(L).session.game.setting(key(L, 1).c_str()));
    return 1;
}

int nameOf(lua_State* L)
{
    static constexpr const char* kinds[]{"unit", "units", "artifact", "spell", "skill"};
    const auto& b = current(L).session.game;
    push(L, b.name(lookup(kinds, key(L, 1), "name kind"), integer(L, 2)));
    return 1;
}

int roll(lua_State* L)
{
    const auto& frame = current(L);
    require(!frame.preview, "a preview cannot consume the random stream");
    const int low = integer(L, 1), high = integer(L, 2);
    require(int64_t(high) - low < INT_MAX, "random range too wide");
    lua_pushinteger(L, frame.session.game.roll(low, high));
    return 1;
}

int trait(lua_State* L)
{
    const auto& b = current(L).session.game;
    lua_pushinteger(L, b.trait(integer(L, 1), key(L, 2).c_str(), optional(L, 3)));
    return 1;
}

int skillRate(lua_State* L)
{
    const auto& skills = current(L).session.game.data.skillRates;
    const auto it = skills.find(integer(L, 1));
    const auto rank = integer(L, 2);
    lua_pushinteger(L, it != skills.end() && rank >= 1 && rank <= 3 ? it->second[rank-1] : integer(L, 3));
    return 1;
}

// Plain data only, and nobody can change it any more.
void freeze(lua_State* L, int index, int depth, unsigned& budget)
{
    require(depth < 8 && budget, "a kept table is too deep or too large");
    --budget;
    const int at = lua_absindex(L, index);
    switch (lua_type(L, at)) {
    case LUA_TNIL: case LUA_TBOOLEAN: case LUA_TNUMBER: case LUA_TSTRING: return;
    case LUA_TTABLE: break;
    default: fail("only plain data can be kept");
    }
    require(!lua_getmetatable(L, at), "only plain data can be kept");
    luaL_checkstack(L, 4, "kept table");
    lua_pushnil(L);
    while (lua_next(L, at)) {
        freeze(L, -1, depth + 1, budget);
        lua_pop(L, 1);
    }
    lua_setreadonly(L, at, true);
}

// Modules start afresh with every event. A kept table outlives them, until
// a handler fails and takes the machine along. Then it is built again.
int keep(lua_State* L)
{
    current(L);
    const Text name(text(L, 1));
    require(lua_isfunction(L, 2), "expected a function that builds the table");
    auto& kept = keptTables(L);
    const auto found = kept.find(name);
    if (found != kept.end()) {
        lua_getref(L, found->second);
        return 1;
    }
    lua_settop(L, 2);
    lua_call(L, 0, 1);
    require(lua_istable(L, -1), "expected a table to keep");
    unsigned budget = 65536;
    freeze(L, -1, 0, budget);
    kept[name] = lua_ref(L, -1);
    return 1;
}

int measure(lua_State* L)
{
    const auto& frame = current(L);
    const auto stat = Metric(lookup(attributes, key(L, 1), "attribute"));
    const int base = integer(L, 2);
    Text feature = frame.handler->owner;
    int rank = 0, level = 0, low = 0, high = INT_MAX;
    Amount subject{};
    if (!lua_isnoneornil(L, 3)) {
        require(lua_istable(L, 3), "expected named measurement facts");
        lua_pushnil(L);
        while (lua_next(L, 3)) {
            auto field = text(L, -2);
            if (field == "of") feature = key(L, -1);
            else if (field == "rank") rank = integer(L, -1);
            else if (field == "level") level = integer(L, -1);
            else if (field == "low") low = integer(L, -1);
            else if (field == "high") high = integer(L, -1);
            else if (field == "quantity") subject.quantity = integer(L, -1);
            else if (field == "creature" || field == "resource") {
                int id = integer(L, -1);
                bool unit = field == "creature";
                require(id >= -1 && id < (unit ? int(Creatures) : int(Resources)), "invalid measurement id");
                (unit ? subject.creature : subject.resource) = id + 1;
            } else fail("unknown measurement field " + Text(field));
            lua_pop(L, 1);
        }
    }
    lua_pushinteger(L, frame.session.game.measure(feature.c_str(), stat, base, rank, level, low, high, subject));
    return 1;
}

}

void openEvents(lua_State* L)
{
    lua_createtable(L, 0, 3);
    lua_pushcfunction(L, index, "event field");
    lua_setfield(L, -2, "__index");
    lua_pushcfunction(L, assign, "draft field");
    lua_setfield(L, -2, "__newindex");
    lua_pushcfunction(L, length, "slots");
    lua_setfield(L, -2, "__len");
    lua_setreadonly(L, -1, true);
    lua_setuserdatametatable(L, viewTag);
}

void importMessages(lua_State* L, const Native::Messages& messages)
{
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    closure(L, messages, phrase, "messages");
    lua_setfield(L, -2, "__index");
    lua_setreadonly(L, -1, true);
    lua_setmetatable(L, -2);
    lua_setreadonly(L, -1, true);
}

void importContext(lua_State* L, EventFrame& frame)
{
    static const struct { const char* name; lua_CFunction call; } methods[] = {
        {"feature", owner}, {"provider", findProvider}, {"enabled", enabled}, {"setting", setting}, {"name", nameOf},
        {"measure", measure}, {"roll", roll}, {"trait", trait},
        {"skillRate", skillRate}, {"keep", keep},
    };
    lua_createtable(L, 0, int(std::size(methods)));
    for (const auto& method : methods) {
        closure(L, frame, method.call, method.name);
        lua_setfield(L, -2, method.name);
    }
    lua_setreadonly(L, -1, true);
}

void importCatalog(lua_State* L, const Catalog& catalog)
{
    lua_createtable(L, 0, int(catalog.size()));
    for (const auto& [kind, names] : catalog) {
        if (kind == "Encounter" || kind == "Pool")
            continue;
        lua_createtable(L, 0, int(names.size()));
        for (size_t i = 0; i < names.size(); ++i) {
            lua_pushinteger(L, int(i));
            lua_setfield(L, -2, names[i].c_str());
        }
        lua_setreadonly(L, -1, true);
        Text label = kind;
        label.front() += 'a' - 'A';
        lua_setfield(L, -2, label.c_str());
    }
    lua_setreadonly(L, -1, true);
}

void invokeHandler(lua_State* L, EventFrame& frame)
{
    const auto& h = *frame.handler;
    const auto& channel = channels[h.channel];
    require(lua_istable(L, -1), "expected an event module " + h.file);
    lua_rawgetfield(L, -1, h.member.c_str());
    require(lua_isfunction(L, -1), "missing event function " + h.file + "." + h.member);
    if (!frame.input) return; // Linking resolves exports without performing game actions.

    auto* out = static_cast<Bytes*>(frame.draft);
    pushView(L, {channel.view, nullptr, static_cast<const Bytes*>(frame.input), nullptr});
    pushView(L, {channel.draft, nullptr, out, out});
    frame.preview = channel.preview ||
        (channel.estimate >= 0 && *reinterpret_cast<const int*>(static_cast<const Bytes*>(frame.input) + channel.estimate));
    frame.executing = true;
    lua_call(L, 2, 0);
    frame.executing = false;
}

// A condition names a choice, a flag, a number or a text of the event.
Handler::Condition condition(const Layout& view, const Text& name, const Node& wanted)
{
    for (size_t i = 0; i < view.count; ++i) {
        const auto& f = view.fields[i];
        if (name != f.key || f.count)
            continue;
        if (f.kind == Kind::Boolean) {
            require(wanted.type == Node::Boolean, "expected true or false for " + name);
            return {f.offset, wanted.number, {}};
        }
        if (f.kind == Kind::Integer)
            return {f.offset, wanted.integer(f.low, f.high), {}};
        if (f.kind == Kind::Text) {
            require(!wanted.string().empty() && wanted.string().size() < f.stride, "invalid text for " + name);
            return {f.offset, 0, wanted.string()};
        }
        if (f.kind == Kind::Choice) {
            String names(f.choices);
            for (int value = 0; !names.empty(); ++value)
                if (take(names) == wanted.string())
                    return {f.offset, value, {}};
            fail("invalid choice for " + name + ": " + wanted.string());
        }
    }
    fail(Text(view.name) + " has no choice, flag, number or text " + name);
}

bool applies(const Handler& h, const void* input)
{
    for (const auto& c : h.when) {
        if (!c.text.empty()) {
            if (c.text != reinterpret_cast<const char*>(static_cast<const Bytes*>(input) + c.offset))
                return false;
            continue;
        }
        int value;
        std::memcpy(&value, static_cast<const Bytes*>(input) + c.offset, sizeof value);
        if (value != c.value)
            return false;
    }
    return true;
}

void bindEvents(const Session& session, const File& source, const Node& events, std::vector<Handler>& handlers)
{
    bool preferences = false;
    for (const Node& binding : events.list(256)) {
        binding.record({"on", "rule", "priority", "when"});
        const auto& channel = binding.at("on").string();
        auto it = std::find_if(std::begin(channels), std::end(channels),
                               [&](const auto& c) { return channel == c.name; });
        require(it != std::end(channels) && channel != "EditDialog", "unknown event " + channel);
        if (channel == "Preferences") {
            require(!source.shared && !preferences, "expected one preferences handler per feature");
            preferences = true;
        }
        const auto& path = binding.at("rule").string();
        const auto dot = path.find('.');
        require(dot != Text::npos, "expected an exported event function");
        Handler h{source.name, path.substr(0, dot), path.substr(dot + 1), Event(it - channels),
                  binding.has("priority") ? binding.at("priority").integer(-65535,65535) : 0, {}};
        if (binding.has("when"))
            for (const auto& [field, wanted] : binding.at("when").fields)
                h.when.push_back(condition(*it->view, field, wanted));
        require(identifier(h.member) && session.programs.count(h.file), "unknown event function " + path);
        require(handlers.size() < 4096, "too many listeners");
        handlers.push_back(std::move(h));
    }
}

void installEvents(Session& session, const std::vector<Handler>& handlers)
{
    std::set<std::pair<Text, Text>> resolved;
    for (const auto& h : handlers) {
        if (resolved.emplace(h.file, h.member).second)
            runEvent(session, h, nullptr, nullptr);
        if (!session.game.selected(h.owner.c_str())) continue;
        const auto& channel = channels[h.channel];
        auto& table = session.game.services[h.channel];
        table.push_back({h.owner, unsigned(channel.view->bytes), unsigned(channel.draft->bytes), h.order,
            [h](const Native::Book& book, const void* input, void* output) {
                if (applies(h, input))
                    runEvent(book.session, h, input, output);
            }});
    }
}
}
