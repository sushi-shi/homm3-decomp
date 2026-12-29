// One isolated Luau environment per enabled module. Only source in the
// checked package can be imported, and only libraries are importable.
#include "records.h"
#include "luacode.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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
constexpr size_t mib = 1024 * 1024;
constexpr size_t maxModule = 1024 * 1024;
constexpr size_t maxPack = 24 * mib;
constexpr size_t maxScripts = 512;

struct Source {
    std::string name, source, code;
    bool library;
    int setting;

    void compile()
    {
        if (!code.empty())
            return;
        size_t length = 0;
        std::unique_ptr<char, decltype(&free)> bytes(
            luau_compile(source.data(), source.size(), nullptr, &length), &free);
        if (!bytes || length == 0)
            throw std::runtime_error(name + " failed to compile");
        code.assign(bytes.get(), length);
    }
};
using Pack = std::vector<Source>;

bool validName(const std::string& id)
{
    return !id.empty() && id.size() <= 64 &&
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

Pack readPack(const char* path)
{
    auto input = openFile(path, maxPack);
    std::string line;
    if (!std::getline(input, line) || line != "ERA-LUAU-1 " + std::to_string(schemaId))
        throw std::runtime_error("package and runtime schema differ");
    Pack pack;
    while (std::getline(input, line)) {
        Source src{};
        std::istringstream row(line);
        std::string kind, extra;
        size_t size;
        if (!(row >> kind >> src.name >> src.setting >> size) || (row >> extra) ||
            !validName(src.name) || (kind != "lib" && kind != "mod") ||
            !size || size > maxModule || findSource(pack, src.name) != pack.size() ||
            pack.size() >= maxScripts)
            throw std::runtime_error("invalid package index");
        src.source.resize(size);
        if (!input.read(src.source.data(), size) || src.source.compare(0, 9, "--!strict") != 0)
            throw std::runtime_error("missing or non-strict module: " + src.name);
        src.library = kind == "lib";
        pack.push_back(std::move(src));
    }
    if (pack.empty() || !input.eof())
        throw std::runtime_error("empty or incomplete package");
    return pack;
}

struct Instance {
    size_t index;
    int setting;
};

std::vector<Instance> readProfile(const char* path, Pack& pack)
{
    auto input = openFile(path, 64 * 1024);
    std::vector<Instance> active;
    std::string line;
    while (std::getline(input, line)) {
        line = line.substr(0, line.find('#'));
        std::istringstream row(line);
        std::string id, extra;
        if (!(row >> id))
            continue;
        size_t i = findSource(pack, id);
        if (i == pack.size() || pack[i].library)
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
    for (auto item : active) {
        std::istringstream comments(pack[item.index].source.substr(0, 2048));
        while (std::getline(comments, line)) {
            if (line.compare(0, 12, "--@disables ") != 0)
                continue;
            std::istringstream ids(line.substr(12));
            std::string id;
            while (ids >> id) {
                size_t target = findSource(pack, id);
                if (target != pack.size())
                    disabled[target] = true;
            }
        }
    }
    active.erase(std::remove_if(active.begin(), active.end(),
        [&](Instance item) { return disabled[item.index]; }), active.end());
    for (auto item : active)
        pack[item.index].compile();
    if (!active.empty())
        for (auto& src : pack)
            if (src.library)
                src.compile();
    return active;
}

enum class Activity : unsigned char { Unseen, Called, Changed };

struct Module {
    const Pack& pack;
    const std::vector<Instance>& selected;
    Instance mod;
    std::array<int, eventCount> handlers{};
    std::array<Activity, eventCount> activity{};
    std::vector<int> imports;
    size_t used = 0;
    size_t& total;
    int steps = 0;
    // Keep the budget alive until after lua_close has freed the VM heap.
    std::unique_ptr<lua_State, decltype(&lua_close)> vm{nullptr, &lua_close};

    Module(const Pack& pack, const std::vector<Instance>& selected, Instance instance, size_t& total)
        : pack(pack), selected(selected), mod(instance), imports(pack.size()), total(total) {}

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

    static void loadSource(lua_State* L, const Source& src)
    {
        if (luau_load(L, src.name.c_str(), src.code.data(), src.code.size(), 0) != LUA_OK)
            lua_error(L);
        lua_call(L, 0, 1);
        if (!lua_istable(L, -1))
            luaL_error(L, "%s must return a table", src.name.c_str());
        // The SDK exposes settings as data. Each VM owns its own immutable
        // snapshot, including modules initialized later in the profile.
        if (src.library && src.name == "api") {
            auto& m = self(L);
            lua_createtable(L, 0, int(m.selected.size()));
            for (const auto& entry : m.selected) {
                lua_pushinteger(L, entry.setting);
                lua_setfield(L, -2, m.pack[entry.index].name.c_str());
            }
            lua_setreadonly(L, -1, true);
            lua_setfield(L, -2, "profile");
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
        if (i == m.pack.size() || !m.pack[i].library)
            luaL_error(L, "%s", "unknown library");
        int& ref = m.imports[i];
        if (ref < 0)
            luaL_error(L, "%s", "cyclic library reference");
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
            if (i == eventCount || !lua_isfunction(L, -1))
                luaL_error(L, "%s", "unknown or invalid event handler");
            m.handlers[i] = lua_ref(L, -1);
            ++count;
            lua_pop(L, 1);
        }
        if (!count)
            luaL_error(L, "%s", "no event handlers");
        return 0;
    }

    bool call(lua_CFunction entry, void* args, Error& error)
    {
        lua_State* L = vm.get();
        steps = 250000;
        int status = lua_cpcall(L, entry, args);
        if (status != LUA_OK) {
            std::snprintf(error.text, sizeof(error.text), "%s: %s", source().name.c_str(),
                          lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "script error");
            lua_settop(L, 0);
            return false;
        }
        return true;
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

int dispatchEvent(lua_State* L)
{
    auto& m = Module::self(L);
    auto& call = *static_cast<Call*>(lua_touserdata(L, 1));
    const auto& kind = events[call.event];
    lua_settop(L, 0);
    pushRecord(L, kind.output, call.output, false);
    lua_getref(L, m.handlers[call.event]);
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
    std::vector<std::unique_ptr<Module>> modules;
    std::array<std::vector<Module*>, eventCount> listeners;
    Log trace = nullptr;

    Runtime(const char* files, const char* profile)
        : pack(readPack(files)), selected(readProfile(profile, pack)) {
        for (auto active : selected) {
            auto m = std::make_unique<Module>(pack, selected, active, used);
            m->start();
            for (int i = 0; i < eventCount; ++i)
                if (m->handlers[i])
                    listeners[i].push_back(m.get());
            modules.push_back(std::move(m));
        }
    }
};

void fail(Error* error, const char* message)
{
    if (error)
        std::snprintf(error->text, sizeof(error->text), "%s", message);
}
} // namespace

ERA_API void* __cdecl EraOpenV1(unsigned schema, const char* pack, const char* profile,
                              Log log, Error* error)
{
    fail(error, "");
    if (schema != schemaId || !pack || !profile || !error) {
        if (error)
            std::snprintf(error->text, sizeof(error->text),
                          "invalid arguments or game and runtime schema differ (%s)", schemaMarker);
        return nullptr;
    }
    try {
        auto runtime = std::make_unique<Runtime>(pack, profile);
        if (log)
            for (const auto& m : runtime->modules)
                log(m->source().name.c_str());
        return runtime.release();
    } catch (const std::exception& e) {
        fail(error, e.what());
    } catch (...) {
        fail(error, "exception during initialization");
    }
    return nullptr;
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

ERA_API int __cdecl EraHandlesV1(void* handle, int event)
{
    return handle && event >= 0 && event < eventCount &&
        !static_cast<Runtime*>(handle)->listeners[event].empty();
}

ERA_API int __cdecl EraEmitV1(void* handle, int event, const void* input, unsigned inputSize,
                            void* output, unsigned outputSize, Error* error)
{
    fail(error, "");
    if (!handle || !error || !input || !output || event < 0 || event >= eventCount ||
        inputSize != events[event].input.size || outputSize != events[event].output.size) {
        fail(error, "invalid event or record layout");
        return 0;
    }
    try {
        auto& runtime = *static_cast<Runtime*>(handle);
        auto& listeners = runtime.listeners[event];
        if (listeners.empty())
            return 1;
        std::vector<Bytes> pending(outputSize);
        std::memcpy(pending.data(), output, outputSize);
        Call call{event, static_cast<const Bytes*>(input), pending.data()};
        // Compare each listener with its own input. Report coverage only
        // after the whole event succeeds, including later listeners.
        std::vector<Bytes> before;
        std::vector<std::pair<Module*, Activity>> changes;
        for (auto* m : listeners) {
            bool watch = runtime.trace && m->activity[event] != Activity::Changed;
            if (watch)
                before = pending;
            if (!m->call(dispatchEvent, &call, *error))
                return 0;
            if (watch) {
                Activity seen = before == pending ? Activity::Called : Activity::Changed;
                if (seen != m->activity[event])
                    changes.emplace_back(m, seen);
            }
        }
        for (auto [m, seen] : changes) {
            m->activity[event] = seen;
            char line[256];
            std::snprintf(line, sizeof(line), "%s %s %s",
                seen == Activity::Changed ? "changed" : "called",
                events[event].name, m->source().name.c_str());
            runtime.trace(line);
        }
        std::memcpy(output, pending.data(), outputSize);
        return 1;
    } catch (...) {
        fail(error, "exception during event");
        return 0;
    }
}
} // namespace Era
