#include "internal.h"
#include "era_schema.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string_view>

#ifdef _WIN32
#define ERA_API extern "C" __declspec(dllexport)
#else
#define ERA_API extern "C"
#endif

namespace Era::Rules {
namespace {
template<class F> int protect(Error* error, int failure, F operation) noexcept
{
    if (!error)
        return failure;
    error->text[0] = 0;
    try {
        return operation();
    } catch (const std::exception& e) {
        std::snprintf(error->text, sizeof error->text, "%s", e.what());
    } catch (...) {
        std::snprintf(error->text, sizeof error->text, "exception in rule runtime");
    }
    return failure;
}

bool pathPart(std::string_view part)
{
    return !part.empty() && part.size() <= 64 && part.front() >= 'a' && part.front() <= 'z' &&
           part.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") == std::string_view::npos;
}

bool recordName(const Text& kind, std::string_view name)
{
    if (kind == "mod")
        return pathPart(name) && name != "contracts";
    if (kind != "lib")
        return false;
    if (name.substr(0, 8) == "_shared_")
        return name.size() <= 64 && pathPart(name.substr(8)) && name.substr(8) != "contracts";
    // Scripts live at add-on/area/file. Nothing here is resolved on disk.
    for (int i = 0; i < 2; ++i) {
        const auto slash = name.find('/');
        if (slash == std::string_view::npos || !pathPart(name.substr(0, slash)) ||
            (!i && name.substr(0, slash) == "contracts"))
            return false;
        name.remove_prefix(slash + 1);
    }
    return pathPart(name);
}

std::unique_ptr<Session> open(const char* path, const Text& selection)
{
    require(selection.find('\0') == Text::npos, "invalid profile");
    std::istringstream profile(selection);
    std::set<Text> selected;
    Text line;
    while (std::getline(profile, line)) {
        std::istringstream row(line.substr(0, line.find('#')));
        Text name, setting, extra;
        if (!(row >> name))
            continue;
        require(!(row >> setting) || (setting == "1" && !(row >> extra)), "expected an enabled feature " + name);
        require(selected.insert(name).second, "duplicate feature " + name);
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    require(input && input.tellg() >= 0 && input.tellg() <= 24 * 1024 * 1024, "cannot read rule pack or pack too large");
    input.seekg(0);
    require(std::getline(input, line) && line == "ERA-LUAU-2 " + std::to_string(schemaId),
            "expected an ERA-LUAU-2 pack matching this game");
    std::map<Text, Text> sources;
    std::vector<File> files;
    size_t count = 0;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        Text id, kind, value, extra;
        unsigned size;
        require(line.size() <= 224 && (row >> kind >> id >> value >> size) && !(row >> extra) &&
                recordName(kind, id) && value == "1" &&
                files.size() < 1024 && size && size <= 1024 * 1024, "invalid pack index");
        const auto inserted = sources.emplace(kind + ":" + id, Text{});
        require(inserted.second, "duplicate name " + id);
        auto& source = inserted.first->second;
        source.resize(size);
        require(input.read(source.data(), size) && source.find('\0') == Text::npos &&
                (source.compare(0, 10, "--!strict\n") == 0 || source.compare(0, 11, "--!strict\r\n") == 0),
                "missing or non-strict source " + id);
        const bool feature = kind == "mod";
        if (feature)
            ++count;
        files.push_back({id, &source, feature, feature && selected.erase(id) == 1});
    }
    if (!selected.empty())
        fail("unknown feature " + *selected.begin());
    require(count && count <= 512 && input.eof(), "empty or incomplete rule pack");
    return std::make_unique<Session>(std::move(files));
}

void __cdecl close(void* handle) { delete static_cast<Session*>(handle); }

int __cdecl setting(void* handle, const char* name)
{
    return static_cast<Session*>(handle)->game.setting(name);
}

void __cdecl mark(void* handle, unsigned* words)
{
    const uint64_t identity = static_cast<Session*>(handle)->identity;
    words[0] = unsigned(identity);
    words[1] = unsigned(identity >> 32);
}
}

Api Session::api()
{
    return {this, close, setting, mark, Native::interface()};
}

ERA_API int __cdecl EraOpenRulesV2(unsigned version, unsigned size, const char* path,
                                  const char* profile, unsigned length, Api* api, Error* error)
{
    return protect(error, 0, [&] {
        require(version == schemaId && size == sizeof(Api) && api && path && profile && length <= 65536,
                Text("game or rule interface mismatch ") + schemaMarker);
        auto session = open(path, Text(profile, length));
        *api = session->api();
        session.release();
        return 1;
    });
}
}
