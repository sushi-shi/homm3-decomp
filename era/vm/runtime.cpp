// One isolated Luau environment per enabled module. Only source in the
// checked package can be imported, and only libraries are importable.
#include "records.h"
#include "exports.h"
#include "Luau/BytecodeBuilder.h"
#include "Luau/Compiler.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#define ERA_API extern "C" __declspec(dllexport)
#else
#define ERA_API extern "C"
#endif

namespace Era {
namespace {
// Both package names can be 64 bytes. A library draw also names its module.
char drawPlace[160];
constexpr size_t mib = 1024 * 1024;
constexpr size_t maxModule = 1024 * 1024;
constexpr size_t maxPack = 24 * mib;
constexpr size_t maxFiles = 1024;
constexpr size_t maxSelectable = 512;

enum class Role { Selectable, Library, Builtin };

struct Source {
    std::string name, source, code;
    Role role;
    int setting;
    int minimum = INT_MIN;
    int maximum = INT_MAX;

    bool accepts(int value) const
    {
        return value >= minimum && value <= maximum;
    }

    void compile()
    {
        if (!code.empty())
            return;
        try {
            ModuleSyntax syntax(source);
            if (role != Role::Library) {
                for (const auto& event : syntax.subscriptions()) {
                    auto found = std::find_if(std::begin(events), std::end(events),
                                              [&](const EventType& type) { return event == type.name; });
                    if (found == std::end(events))
                        throw std::runtime_error("unknown event " + event);
                }
            }
            Luau::BytecodeBuilder builder;
            Luau::compileOrThrow(builder, syntax.tree, syntax.names);
            code = builder.getBytecode();
        } catch (const std::exception& error) {
            throw std::runtime_error(name + ": " + error.what());
        }
    }
};
using Pack = std::vector<Source>;

bool validName(const std::string& id)
{
    return !id.empty() && id.size() <= 64 && id != "contracts" &&
        (id.front() < '0' || id.front() > '9') &&
        id.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") == std::string::npos;
}

size_t findSource(const Pack& pack, View name)
{
    for (size_t i = 0; i < pack.size(); ++i)
        if (pack[i].name == name)
            return i;
    return pack.size();
}

std::ifstream openFile(const char* path, size_t limit)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() < 0 || size_t(file.tellg()) > limit)
        throw std::runtime_error(std::string("cannot read or oversized file: ") + path);
    file.seekg(0);
    return file;
}

bool signedBound(View text, int& value)
{
    const char* end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

void readMetadata(Source& src, bool library)
{
    const bool builtin = std::find(std::begin(builtinNames), std::end(builtinNames), src.name) != std::end(builtinNames);
    const auto& text = src.source;
    bool marked = false, bounded = false;
    size_t number = 0;
    for (size_t start = 0; start < text.size(); ) {
        size_t end = text.find('\n', start);
        View line = View(text).substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        ++number;
        if (number == 2 && line == "--@builtin")
            marked = true;
        else if (line.substr(0, 10) == "--@builtin" || (builtin && line.substr(0, 3) == "--@"))
            throw std::runtime_error(src.name + ": invalid builtin metadata");
        if (line.substr(0, 8) == "--@range") {
            const size_t split = line.find(' ', 9);
            if (library || bounded || line.substr(0, 9) != "--@range " || split == View::npos ||
                !signedBound(line.substr(9, split - 9), src.minimum) ||
                !signedBound(line.substr(split + 1), src.maximum) ||
                src.minimum >= src.maximum || !src.accepts(src.setting))
                throw std::runtime_error(src.name + ": invalid setting range");
            bounded = true;
        }
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    if (!library && src.name == "api")
        throw std::runtime_error("api must be a library");
    if (builtin != marked || (builtin && (!library || src.setting != 1)))
        throw std::runtime_error(src.name + ": invalid builtin registration");
    src.role = builtin ? Role::Builtin : library ? Role::Library : Role::Selectable;
}

Pack readPack(const char* path)
{
    auto input = openFile(path, maxPack);
    std::string line;
    if (!std::getline(input, line) || line != "ERA-LUAU-1 " + std::to_string(schemaId))
        throw std::runtime_error("package and runtime schema differ");
    Pack pack;
    size_t selectable = 0;
    while (std::getline(input, line)) {
        Source src{};
        std::istringstream row(line);
        std::string kind, extra;
        size_t size;
        if (!(row >> kind >> src.name >> src.setting >> size) || (row >> extra) ||
            !validName(src.name) || (kind != "lib" && kind != "mod") ||
            !size || size > maxModule)
            throw std::runtime_error("invalid package index");
        if (findSource(pack, src.name) != pack.size())
            throw std::runtime_error("duplicate package module: " + src.name);
        if (pack.size() >= maxFiles)
            throw std::runtime_error("more than 1024 files");
        src.source.resize(size);
        if (!input.read(src.source.data(), size) || src.source.find('\0') != std::string::npos ||
            (src.source.compare(0, 10, "--!strict\n") != 0 && src.source.compare(0, 11, "--!strict\r\n") != 0))
            throw std::runtime_error("missing or non-strict module: " + src.name);
        readMetadata(src, kind == "lib");
        if (src.role == Role::Selectable && ++selectable > maxSelectable)
            throw std::runtime_error("more than 512 selectable modules");
        pack.push_back(std::move(src));
    }
    if (pack.empty() || !input.eof())
        throw std::runtime_error("empty or incomplete package");
    return pack;
}

struct Instance {
    size_t index;
    int setting;
    int number = 0;
};

std::vector<Instance> readProfile(std::istream& input, Pack& pack)
{
    std::vector<Instance> active;
    std::string line;
    while (std::getline(input, line)) {
        line = line.substr(0, line.find('#'));
        std::istringstream row(line);
        std::string id, extra;
        if (!(row >> id))
            continue;
        size_t i = findSource(pack, id);
        if (i == pack.size() || pack[i].role != Role::Selectable)
            throw std::runtime_error("unknown mod: " + id);
        for (auto item : active)
            if (item.index == i)
                throw std::runtime_error("duplicate mod: " + id);
        int value = pack[i].setting;
        if ((row >> std::ws) && !row.eof() && (!(row >> value) || (row >> extra)))
            throw std::runtime_error("expected one integer setting for " + id);
        active.push_back({i, value});
    }
    if (!input.eof())
        throw std::runtime_error("could not finish reading profile");
    // Mod exclusions precede initialization, including the read-only profile
    // seen by every library. The order of lines in a hand-written cfg cannot
    // bring back handlers superseded by a total conversion.
    std::vector<bool> disabled(pack.size());
    for (auto& item : active) {
        const auto& source = pack[item.index].source;
        constexpr size_t header = 2048;
        std::istringstream comments(source.substr(0, header));
        bool numbered = false;
        while (std::getline(comments, line)) {
            // The launcher ignores incomplete directives too. A cut-off ID
            // could otherwise turn off a script with a shorter name.
            if (comments.eof() && source.size() > header)
                break;
            if (!numbered && line.compare(0, 10, "--@number ") == 0) {
                numbered = true;
                std::istringstream field(line.substr(10));
                int number;
                if (field >> number)
                    item.number = number;
            }
            if (line.compare(0, 12, "--@disables ") != 0)
                continue;
            std::istringstream ids(line.substr(12));
            std::string id;
            while (ids >> id) {
                size_t target = findSource(pack, id);
                if (target != pack.size() && target != item.index)
                    disabled[target] = true;
            }
        }
    }
    active.erase(std::remove_if(active.begin(), active.end(),
        [&](Instance item) { return disabled[item.index]; }), active.end());
    // An excluded rule keeps its previous setting in the launcher. Only
    // validate that setting when the rule actually runs again.
    for (const auto& item : active) {
        const auto& src = pack[item.index];
        if (!src.accepts(item.setting))
            throw std::runtime_error(src.name + ": expected a setting from " + std::to_string(src.minimum) +
                                     " through " + std::to_string(src.maximum));
    }
    // ERA loads the scripts by the number that starts the name of the file, the
    // highest first (Erm.pas 2899). A script whose place matters names its number;
    // the others count as 0 and keep the order of the profile.
    std::stable_sort(active.begin(), active.end(),
        [](Instance a, Instance b) { return a.number > b.number; });
    return active;
}

std::vector<Instance> activate(Pack& pack, const std::vector<Instance>& selected)
{
    std::vector<Instance> active = selected;
    for (const char* name : builtinNames) {
        size_t index = findSource(pack, name);
        if (index != pack.size())
            active.push_back({index, 1});
    }
    for (const auto& item : active)
        pack[item.index].compile();
    if (!active.empty())
        for (auto& src : pack)
            if (src.role == Role::Library)
                src.compile();
    return active;
}

enum class Activity : unsigned char { Unseen, Called, Changed };

struct TextSources {
    Translation selected = nullptr;
    Translation withCommon = nullptr;
};

struct Subscription {
    int ref = 0;
    int priority = 0;
};

struct Module {
    const Pack& pack;
    const std::vector<Instance>& selected;
    Instance mod;
    std::array<Subscription, eventCount> handlers{};
    std::array<Activity, eventCount> activity{};
    std::vector<int> imports;
    size_t used = 0;
    size_t& total;
    const Draw& draw;
    const Draw& drawApart;
    const Name& name;
    const LinePicture& picture;
    const TextSources& translation;
    int steps = 0;
    bool query = false;
    // Keep the budget alive until after lua_close has freed the VM heap.
    std::unique_ptr<lua_State, decltype(&lua_close)> vm{nullptr, &lua_close};

    Module(const Pack& pack, const std::vector<Instance>& selected, Instance instance, size_t& total,
           const Draw& draw, const Draw& drawApart, const Name& name, const LinePicture& picture,
           const TextSources& translation)
        : pack(pack), selected(selected), mod(instance), imports(pack.size()), total(total), draw(draw), drawApart(drawApart),
          name(name), picture(picture), translation(translation) {}

    const Source& source() const { return pack[mod.index]; }

    static void* allocate(void* context, void* old, size_t oldSize, size_t newSize)
    {
        auto& m = *static_cast<Module*>(context);
        const size_t before = old ? oldSize : 0;
        if (!newSize) {
            free(old);
            m.used -= before;
            m.total -= before;
            return nullptr;
        }
        if (newSize > 8 * mib - (m.used - before) || newSize > 128 * mib - (m.total - before))
            return nullptr;
        void* p = realloc(old, newSize);
        if (p) {
            m.used = m.used - before + newSize;
            m.total = m.total - before + newSize;
        }
        return p;
    }

    static Module& self(lua_State* L)
    {
        return *static_cast<Module*>(lua_callbacks(L)->userdata);
    }

    static void interrupt(lua_State* L, int gc)
    {
        if (gc < 0 && --self(L).steps <= 0)
            luaL_error(L, "%s", "script exceeded its execution budget");
    }

    template <bool Apart>
    static int drawNumber(lua_State* L)
    {
        int low = luaL_checkinteger(L, 1), high = luaL_checkinteger(L, 2);
        if (low > high)
            luaL_error(L, "empty range %d to %d for a draw", low, high);
        auto& m = self(L);
        if (m.query)
            luaL_error(L, "%s", "a query cannot draw random numbers");
        Draw source = Apart && m.drawApart ? m.drawApart : m.draw;
        if (!source)
            luaL_error(L, "%s", "no source of random numbers");
        lua_Debug ar = {};
        lua_getinfo(L, 1, "sl", &ar);
        const auto& module = m.source().name;
        if (ar.source && module != ar.source)
            std::snprintf(drawPlace, sizeof(drawPlace), "%s.luau:%d<%s.luau",
                          ar.source, ar.currentline, module.c_str());
        else
            std::snprintf(drawPlace, sizeof(drawPlace), "%s.luau:%d", module.c_str(), ar.currentline);
        int value = source(low, high);
        drawPlace[0] = 0;
        if (value < low || value > high)
            luaL_error(L, "drew %d outside %d to %d", value, low, high);
        lua_pushinteger(L, value);
        return 1;
    }

    static int nameThing(lua_State* L)
    {
        static const char* const kinds[] = {"unit", "units", "artifact", "spell", "skill", nullptr};
        int kind = luaL_checkoption(L, 1, nullptr, kinds), id = luaL_checkinteger(L, 2);
        auto& m = self(L);
        if (!m.name)
            luaL_error(L, "%s", "no source of names");
        const char* found = m.name(kind, id);
        if (!found || !*found)
            luaL_error(L, "no name for %s %d", kinds[kind], id);
        lua_pushstring(L, found);
        return 1;
    }

    // Without a game the text shows which picture belongs there.
    static int linePicture(lua_State* L)
    {
        const char* name = luaL_checkstring(L, 1);
        int group = luaL_checkinteger(L, 2), frame = luaL_checkinteger(L, 3);
        const char* style = luaL_optstring(L, 4, "");
        auto& m = self(L);
        if (!m.picture) {
            lua_pushfstring(L, "[%s:%d:%d]", name, group, frame);
            return 1;
        }
        char out[128] = "";
        m.picture(name, group, frame, style, out, sizeof(out));
        lua_pushstring(L, out);
        return 1;
    }

    static int translatedText(lua_State* L)
    {
        const char* name = luaL_checkstring(L, 1);
        const auto& m = self(L);
        const auto& sources = m.translation;
        const Translation lookup = lua_toboolean(L, 2) && sources.withCommon ? sources.withCommon : sources.selected;
        const char* found = lookup ? lookup(name) : nullptr;
        if (found) {
            lua_pushstring(L, found);
        } else {
            lua_pushnil(L);
        }
        return 1;
    }

    static void loadSource(lua_State* L, const Source& src)
    {
        if (luau_load(L, src.name.c_str(), src.code.data(), src.code.size(), 0) != LUA_OK)
            lua_error(L);
        lua_call(L, 0, 1);
        if (!lua_istable(L, -1))
            luaL_error(L, "%s must return a table", src.name.c_str());
        // The SDK exposes settings as data. Each VM owns its own immutable
        // snapshot, including modules initialized later in the profile.
        if (src.role == Role::Library && src.name == "api") {
            auto& m = self(L);
            lua_createtable(L, 0, int(m.selected.size()));
            for (const auto& entry : m.selected) {
                lua_pushinteger(L, entry.setting);
                lua_setfield(L, -2, m.pack[entry.index].name.c_str());
            }
            lua_setreadonly(L, -1, true);
            lua_setfield(L, -2, "profile");
            lua_pushcfunction(L, drawNumber<false>, "draw");
            lua_setfield(L, -2, "draw");
            lua_pushcfunction(L, drawNumber<true>, "drawApart");
            lua_setfield(L, -2, "drawApart");
            lua_pushcfunction(L, nameThing, "name");
            lua_setfield(L, -2, "name");
            lua_pushcfunction(L, linePicture, "picture");
            lua_setfield(L, -2, "picture");
            lua_pushcfunction(L, translatedText, "translated");
            lua_setfield(L, -2, "translated");
        }
        lua_setreadonly(L, -1, true);
    }

    static int importLibrary(lua_State* L)
    {
        auto& m = self(L);
        View path = text(L, 1);
        if (lua_gettop(L) != 1 || path.substr(0, 2) != "./")
            luaL_error(L, "%s", "expected a local library");
        size_t i = findSource(m.pack, path.substr(2));
        if (i == m.pack.size() || m.pack[i].role != Role::Library)
            luaL_error(L, "unknown library %s", lua_tostring(L, 1));
        int& ref = m.imports[i];
        if (ref < 0)
            luaL_error(L, "cyclic library reference to %s", m.pack[i].name.c_str());
        if (ref) {
            lua_getref(L, ref);
        } else {
            ref = -1;
            loadSource(L, m.pack[i]);
            ref = lua_ref(L, -1);
        }
        return 1;
    }

    static int initialize(lua_State* L)
    {
        auto& m = self(L);
        lua_settop(L, 0);
        for (auto open : {luaopen_base, luaopen_string, luaopen_table, luaopen_math, luaopen_bit32, luaopen_utf8}) {
            lua_pushcfunction(L, open, nullptr);
            lua_call(L, 0, 0);
        }
        // No environmental access, host clock, catchable budget errors,
        // per-VM random streams, dynamic compilation or runtime bytecode.
        for (auto name : {"getfenv", "setfenv", "newproxy", "print", "collectgarbage",
                          "gcinfo", "pcall", "xpcall", "getmetatable", "setmetatable"}) {
            lua_pushnil(L);
            lua_setglobal(L, name);
        }
        lua_getglobal(L, "math");
        for (auto name : {"random", "randomseed"}) {
            lua_pushnil(L);
            lua_setfield(L, -2, name);
        }
        lua_pop(L, 1);
        lua_pushcfunction(L, importLibrary, "require");
        lua_setglobal(L, "require");
        luaL_sandbox(L);
        loadSource(L, m.source());
        int count = 0;
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            View key = text(L, -2);
            int i = 0;
            while (i < eventCount && events[i].name != key)
                ++i;
            if (i == eventCount)
                luaL_error(L, "unknown event %s", lua_tostring(L, -2));
            auto& handler = m.handlers[i];
            if (lua_istable(L, -1)) {
                checkTable(L, 2, events[i].name);
                lua_rawgetfield(L, -1, "priority");
                double priority = lua_tonumber(L, -1);
                if (lua_type(L, -1) != LUA_TNUMBER || !std::isfinite(priority) ||
                    priority < INT_MIN || priority > INT_MAX || std::floor(priority) != priority)
                    luaL_error(L, "invalid priority for %s", events[i].name);
                handler.priority = int(priority);
                lua_pop(L, 1);
                lua_rawgetfield(L, -1, "handler");
                lua_remove(L, -2);
            }
            if (!lua_isfunction(L, -1))
                luaL_error(L, "invalid handler for %s", events[i].name);
            handler.ref = lua_ref(L, -1);
            ++count;
            lua_pop(L, 1);
        }
        if (!count)
            luaL_error(L, "%s", "no event handlers");
        return 0;
    }

    bool call(lua_CFunction entry, void* args, Error& error, bool readOnly = false)
    {
        lua_State* L = vm.get();
        steps = 250000;
        bool previous = query;
        query = readOnly;
        int status = lua_cpcall(L, entry, args);
        query = previous;
        if (status != LUA_OK) {
            explain(L, error);
            lua_settop(L, 0);
            // A failed lazy import must not look recursive on the next call.
            for (int& ref : imports)
                if (ref < 0)
                    ref = 0;
            return false;
        }
        return true;
    }

    void explain(lua_State* L, Error& error)
    {
        std::snprintf(error.text, sizeof(error.text), "%s: %s", source().name.c_str(),
                      lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "script error");
    }

    void start()
    {
        vm.reset(lua_newstate(allocate, this));
        if (!vm)
            throw std::runtime_error("Luau VM allocation failed");
        lua_callbacks(vm.get())->userdata = this;
        lua_callbacks(vm.get())->interrupt = interrupt;
        Error error{};
        if (!call(initialize, nullptr, error))
            throw std::runtime_error(error.text);
    }
};

struct Call {
    int event;
    const Bytes* input;
    Bytes* output;
};

// The outer protected call covers both the handler and full record validation.
// A failure in either step discards this listener's scratch result.
int dispatchEvent(lua_State* L)
{
    auto& m = Module::self(L);
    auto& call = *static_cast<Call*>(lua_touserdata(L, 1));
    const auto& kind = events[call.event];
    lua_settop(L, 0);
    luaL_checkstack(L, kind.stack, "event nesting");
    pushRecord(L, kind.output, call.output, false);
    lua_getref(L, m.handlers[call.event].ref);
    pushRecord(L, kind.input, call.input, true);
    lua_pushvalue(L, 1);
    lua_pushinteger(L, m.mod.setting);
    lua_call(L, 3, 0);
    readRecord(L, kind.output, call.output);
    return 0;
}

struct Runtime {
    Pack pack;
    const std::vector<Instance> selected;
    size_t used = 0;
    Draw draw = nullptr, drawApart = nullptr;
    Name name = nullptr;
    LinePicture picture = nullptr;
    TextSources translation;
    std::vector<std::unique_ptr<Module>> modules;
    std::array<std::vector<Module*>, eventCount> listeners;
    std::vector<Bytes> scratch;
    Log trace = nullptr, failed = nullptr;

    Runtime(const char* files, std::istream& profile)
        : pack(readPack(files)), selected(readProfile(profile, pack)) {
        for (const auto& active : activate(pack, selected)) {
            auto m = std::make_unique<Module>(pack, selected, active, used, draw, drawApart, name, picture, translation);
            m->start();
            for (int i = 0; i < eventCount; ++i)
                if (m->handlers[i].ref)
                    listeners[i].push_back(m.get());
            modules.push_back(std::move(m));
        }
        // Initialization already used release number and profile order.
        // Preserve both as ties independently for each event.
        for (int i = 0; i < eventCount; ++i)
            std::stable_sort(listeners[i].begin(), listeners[i].end(), [i](const Module* a, const Module* b) {
                return a->handlers[i].priority > b->handlers[i].priority;
            });
    }
};

// A callback can start a new delivery while a validated result is still
// pending. Lend each delivery exclusive storage until it unwinds, even on
// exceptions, and retain only the largest buffer for the next event.
class Results {
    std::vector<Bytes>& cache;
    std::vector<Bytes> bytes;
public:
    explicit Results(std::vector<Bytes>& cache) noexcept : cache(cache) { bytes.swap(cache); }
    Results(const Results&) = delete;
    Results& operator=(const Results&) = delete;

    ~Results()
    {
        if (bytes.size() > cache.size())
            bytes.swap(cache);
    }

    Bytes* reserve(size_t size)
    {
        if (bytes.size() < size)
            bytes.resize(size);
        return bytes.data();
    }
};

void fail(Error* error, const char* message)
{
    if (error)
        std::snprintf(error->text, sizeof(error->text), "%s", message);
}

void* openProfile(unsigned schema, const char* pack, const char* profile, unsigned size,
                  bool saved, Log log, Error* error)
{
    fail(error, "");
    if (schema != schemaId || !pack || !profile || !error) {
        if (error)
            std::snprintf(error->text, sizeof(error->text),
                          "invalid arguments or game and runtime schema differ (%s)", schemaMarker);
        return nullptr;
    }
    try {
        std::unique_ptr<Runtime> runtime;
        if (saved) {
            if (size > 64 * 1024)
                throw std::runtime_error("oversized saved profile");
            std::istringstream input(std::string(profile, size));
            runtime = std::make_unique<Runtime>(pack, input);
        } else {
            auto input = openFile(profile, 64 * 1024);
            runtime = std::make_unique<Runtime>(pack, input);
        }
        if (log)
            for (const auto& entry : runtime->selected)
                log(runtime->pack[entry.index].name.c_str());
        return runtime.release();
    } catch (const std::exception& e) {
        fail(error, e.what());
    } catch (...) {
        fail(error, "exception during initialization");
    }
    return nullptr;
}
} // namespace

ERA_API void* __cdecl EraOpenV1(unsigned schema, const char* pack, const char* profile,
                              Log log, Error* error)
{
    return openProfile(schema, pack, profile, 0, false, log, error);
}

ERA_API void* __cdecl EraOpenSavedV1(unsigned schema, const char* pack, const char* data,
                                   unsigned size, Log log, Error* error)
{
    return openProfile(schema, pack, data, size, true, log, error);
}

ERA_API void __cdecl EraCloseV1(void* handle)
{
    delete static_cast<Runtime*>(handle);
}

ERA_API void __cdecl EraTraceV1(void* handle, Log log)
{
    if (handle)
        static_cast<Runtime*>(handle)->trace = log;
}

ERA_API void __cdecl EraFailuresV1(void* handle, Log failed)
{
    if (handle)
        static_cast<Runtime*>(handle)->failed = failed;
}

ERA_API void __cdecl EraDrawV1(void* handle, Draw draw)
{
    if (handle)
        static_cast<Runtime*>(handle)->draw = draw;
}

ERA_API void __cdecl EraDrawApartV1(void* handle, Draw draw)
{
    if (handle)
        static_cast<Runtime*>(handle)->drawApart = draw;
}

ERA_API void __cdecl EraNamesV1(void* handle, Name name)
{
    if (handle)
        static_cast<Runtime*>(handle)->name = name;
}

// The game's pictures inside a line of text.
ERA_API void __cdecl EraPictureV1(void* handle, LinePicture picture)
{
    if (handle)
        static_cast<Runtime*>(handle)->picture = picture;
}

// The texts of the player's language. The scripts have the English ones themselves.
ERA_API void __cdecl EraTranslateV2(void* handle, Translation selected, Translation withCommon)
{
    if (handle)
        static_cast<Runtime*>(handle)->translation = {selected, withCommon};
}

ERA_API void __cdecl EraTranslateV1(void* handle, Translation translation)
{
    EraTranslateV2(handle, translation, nullptr);
}

// The setting of a module, -1 for one that does not run.
ERA_API int __cdecl EraSettingV1(void* handle, const char* module)
{
    if (handle && module)
        for (const auto& m : static_cast<Runtime*>(handle)->modules)
            if (m->source().role == Role::Selectable && m->source().name == module)
                return m->mod.setting;
    return -1;
}

// What a window of the game changes. The snapshot in api.profile keeps the
// setting of the start.
ERA_API void __cdecl EraChangeSettingV1(void* handle, const char* module, int value)
{
    if (handle && module)
        for (auto& m : static_cast<Runtime*>(handle)->modules)
            if (m->source().role == Role::Selectable && m->source().name == module && m->source().accepts(value))
                m->mod.setting = value;
}

// Optional, for checks: the script line that draws, or "" outside a draw.
ERA_API const char* __cdecl EraDrawPlaceV1()
{
    return drawPlace;
}

// Optional coverage query. Names belong to this runtime until close.
// A module can register a listener only in the presence of another rule.
ERA_API const char* __cdecl EraListenerV2(void* handle, int event, unsigned index, int* priority)
{
    if (!handle || event < 0 || event >= eventCount)
        return nullptr;
    const auto& listeners = static_cast<Runtime*>(handle)->listeners[event];
    if (index >= listeners.size())
        return nullptr;
    if (priority)
        *priority = listeners[index]->handlers[event].priority;
    return listeners[index]->source().name.c_str();
}

ERA_API const char* __cdecl EraListenerV1(void* handle, int event, unsigned index)
{
    return EraListenerV2(handle, event, index, nullptr);
}

ERA_API int __cdecl EraHandlesV1(void* handle, int event)
{
    return handle && event >= 0 && event < eventCount &&
        !static_cast<Runtime*>(handle)->listeners[event].empty();
}

static int deliver(void* handle, int event, const unsigned* index, const void* input,
                   unsigned inputSize, void* output, unsigned outputSize, Error* error)
{
    fail(error, "");
    if (!handle || !error)
        return 0;
    auto& runtime = *static_cast<Runtime*>(handle);
    auto tell = [&](const char* message) {
        if (!error->text[0])
            fail(error, message);
        if (runtime.failed)
            runtime.failed(message);
    };
    if (!input || !output || event < 0 || event >= eventCount ||
        inputSize != events[event].input.size || outputSize != events[event].output.size) {
        tell("invalid event or record layout");
        return 0;
    }
    try {
        const auto& listeners = runtime.listeners[event];
        if (index && *index >= listeners.size()) {
            tell("invalid listener index");
            return 0;
        }
        if (!index && events[event].delivery == Delivery::Action) {
            tell("action proposals require individual delivery");
            return 0;
        }
        if (listeners.empty())
            return 1;
        const size_t first = index ? *index : 0;
        const size_t limit = index ? first + 1 : listeners.size();
        // One private proposal suffices for individual delivery. Keep a second
        // slot for a stable aggregate or a byte-for-byte trace comparison.
        const bool keepPrevious = limit - first > 1 || runtime.trace;
        Results results(runtime.scratch);
        Bytes* proposal = results.reserve(size_t(outputSize) * (keepPrevious ? 2 : 1));
        Bytes* record = static_cast<Bytes*>(output);
        if (keepPrevious) {
            record = proposal + outputSize;
            std::memcpy(record, output, outputSize);
        }
        bool delivered = false;
        for (size_t i = first; i < limit; ++i) {
            Module* m = listeners[i];
            std::memcpy(proposal, record, outputSize);
            Call call{event, static_cast<const Bytes*>(input), proposal};
            Error invalid{};
            if (!m->call(dispatchEvent, &call, invalid, events[event].delivery == Delivery::Query)) {
                // "module: error" becomes "module onEvent: error".
                const std::string& name = m->source().name;
                tell((name + " " + events[event].name + (invalid.text + name.size())).c_str());
                continue;
            }
            std::swap(record, proposal);
            delivered = true;
            if (!runtime.trace || m->activity[event] == Activity::Changed)
                continue;
            // Compare each listener with its own input.
            Activity seen = std::memcmp(proposal, record, outputSize) ? Activity::Changed : Activity::Called;
            if (seen == m->activity[event])
                continue;
            m->activity[event] = seen;
            char line[256];
            std::snprintf(line, sizeof(line), "%s %s %s",
                seen == Activity::Changed ? "changed" : "called",
                events[event].name, m->source().name.c_str());
            runtime.trace(line);
        }
        if (delivered)
            std::memcpy(output, record, outputSize);
        return delivered;
    } catch (...) {
        tell("exception during event");
        return 0;
    }
}

ERA_API int __cdecl EraEmitV1(void* handle, int event, const void* input, unsigned inputSize,
                            void* output, unsigned outputSize, Error* error)
{
    return deliver(handle, event, nullptr, input, inputSize, output, outputSize, error);
}

ERA_API int __cdecl EraEmitOneV1(void* handle, int event, unsigned index, const void* input,
                               unsigned inputSize, void* output, unsigned outputSize, Error* error)
{
    return deliver(handle, event, &index, input, inputSize, output, outputSize, error);
}
} // namespace Era
