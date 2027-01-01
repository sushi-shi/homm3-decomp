// Settings.h over a file in the player's folder, registry.reg, in the text
// format of REGEDIT4:
//
//     REGEDIT4
//
//     [HKEY_LOCAL_MACHINE\Software\New World Computing\...\1.0]
//     "Music Volume"=dword:00000005
//     "AppPath"="C:\\HEROES3\\"
//     "Unique System ID"=hex:41,42,43,00
//
// Key and value names compare without regard to ASCII case, as in the
// registry. What a program writes reaches the file when it closes the settings,
// all at once, and only if something changed. The file is read again before it:
// the game and the editors keep their settings in the same one and can run at
// the same time.
#include "Platform/Settings.h"

#include "Host.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <system_error>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

const char kRoot[] = "HKEY_LOCAL_MACHINE\\";

// The registry's types of value. The game writes texts and numbers; an
// edited file may hold others, which are kept.
enum : std::uint32_t { REG_NONE = 0, REG_SZ = 1, REG_BINARY = 3, REG_DWORD = 4 };

struct Value {
    std::uint32_t type = REG_NONE;
    std::vector<u8> data;

    bool operator==(const Value& other) const { return type == other.type && data == other.data; }
};

std::string folded(const std::string& text)
{
    std::string result = text;
    for (char& value : result) {
        if (value >= 'A' && value <= 'Z')
            value = static_cast<char>(value - 'A' + 'a');
    }
    return result;
}

// Value name folded -> (spelling, value).
using Values = std::map<std::string, std::pair<std::string, Value>>;

struct Key {
    std::string name;
    Values values;
};

using Keys = std::map<std::string, Key>;

}

struct platform::SettingsKey {
    std::string path;
    // Written since it was opened, and not in the file yet.
    Values written;
};

namespace {

std::string filePath()
{
    return platform::host::userRoot() + "/registry.reg";
}

std::string quoted(const std::string& text)
{
    std::string result = "\"";
    for (char value : text) {
        if (value == '\\' || value == '"')
            result += '\\';
        result += value;
    }
    return result + "\"";
}

bool unquote(const std::string& line, std::string::size_type& at, std::string& out)
{
    if (at >= line.size() || line[at] != '"')
        return false;
    out.clear();
    for (++at; at < line.size(); ++at) {
        if (line[at] == '\\' && at + 1 < line.size()) {
            out += line[++at];
            continue;
        }
        if (line[at] == '"') {
            ++at;
            return true;
        }
        out += line[at];
    }
    return false;
}

void save(const Keys& keys)
{
    // Written beside the old file and renamed over it, so that a run that
    // ends here leaves the settings it had.
    const std::string next = filePath() + ".new";
    std::ofstream file(next, std::ios::binary | std::ios::trunc);
    file << "REGEDIT4\r\n";
    for (const auto& entry : keys) {
        const Key& key = entry.second;
        file << "\r\n[" << key.name << "]\r\n";
        for (const auto& item : key.values) {
            const std::string& name = item.second.first;
            const Value& value = item.second.second;
            file << quoted(name) << "=";
            if (value.type == REG_SZ) {
                std::string text(value.data.begin(), value.data.end());
                std::string::size_type end = text.find('\0');
                file << quoted(text.substr(0, end));
            } else if (value.type == REG_DWORD && value.data.size() == 4) {
                char hex[16];
                std::uint32_t number = value.data[0] | (value.data[1] << 8) | (value.data[2] << 16)
                    | (static_cast<std::uint32_t>(value.data[3]) << 24);
                std::snprintf(hex, sizeof(hex), "dword:%08x", static_cast<u32>(number));
                file << hex;
            } else {
                file << "hex";
                if (value.type != REG_BINARY)
                    file << "(" << value.type << ")";
                file << ":";
                for (std::size_t i = 0; i < value.data.size(); ++i) {
                    char hex[4];
                    std::snprintf(hex, sizeof(hex), "%02x", value.data[i]);
                    file << (i ? "," : "") << hex;
                }
            }
            file << "\r\n";
        }
    }
    file.close();
    // Not std::rename, which replaces no file on Windows.
    std::error_code error;
    if (!file)
        error = std::make_error_code(std::errc::io_error);
    else
        std::filesystem::rename(next, filePath(), error);
    if (error)
        platform::host::report("settings", "cannot write %s: %s", filePath().c_str(), error.message().c_str());
}

// A number of the file in hexadecimal; false when text is not one.
bool number(const std::string& text, u32& result)
{
    char* end = nullptr;
    result = std::strtoul(text.c_str(), &end, 16);
    return !text.empty() && *end == '\0';
}

// The value after the "=" of a line; false when it is none of the forms
// save writes.
bool parse(const std::string& text, Value& value)
{
    u32 parsed;
    if (text[0] == '"') {
        std::string string;
        std::string::size_type at = 0;
        if (!unquote(text, at, string) || at != text.size())
            return false;
        value.type = REG_SZ;
        value.data.assign(string.begin(), string.end());
        value.data.push_back(0);
        return true;
    }
    if (text.compare(0, 6, "dword:") == 0) {
        if (!number(text.substr(6), parsed))
            return false;
        value.type = REG_DWORD;
        for (i32 i = 0; i < 4; ++i)
            value.data.push_back(static_cast<u8>(parsed >> (8 * i)));
        return true;
    }
    std::string::size_type colon = text.find(':');
    if (text.compare(0, 3, "hex") != 0 || colon == std::string::npos)
        return false;
    value.type = REG_BINARY;
    if (colon != 3) {
        if (text[3] != '(' || text[colon - 1] != ')'
            || !number(text.substr(4, colon - 5), parsed))
            return false;
        value.type = static_cast<std::uint32_t>(parsed);
    }
    std::istringstream bytes(text.substr(colon + 1));
    std::string byte;
    while (std::getline(bytes, byte, ',')) {
        if (!number(byte, parsed) || parsed > 0xff)
            return false;
        value.data.push_back(static_cast<u8>(parsed));
    }
    return true;
}

// A line that cannot be read is reported and lost at the next change; no
// file yet means a player who starts for the first time.
Keys load()
{
    Keys keys;
    std::ifstream file(filePath(), std::ios::binary);
    if (!file) {
        if (errno != ENOENT)
            platform::host::report("settings", "cannot read %s: %s", filePath().c_str(),
                                std::strerror(errno));
        return keys;
    }
    std::string line;
    Key* key = nullptr;
    for (i32 count = 1; std::getline(file, line); ++count) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line == "REGEDIT4")
            continue;
        if (line.size() > 2 && line[0] == '[' && line.back() == ']') {
            std::string name = line.substr(1, line.size() - 2);
            key = &keys[folded(name)];
            key->name = name;
            continue;
        }
        std::string::size_type at = 0;
        std::string name;
        Value value;
        if (key && unquote(line, at, name) && at + 1 < line.size() && line[at] == '='
            && parse(line.substr(at + 1), value))
            key->values[folded(name)] = std::make_pair(name, value);
        else
            platform::host::report("settings", "%s line %d is not a setting: %s", filePath().c_str(),
                                count, line.c_str());
    }
    return keys;
}

// The player's settings, read when the game first asks for one.
Keys& stored()
{
    static Keys keys = load();
    return keys;
}

// The same, about to be changed, with what other programs wrote meanwhile.
Keys& storedNow()
{
    Keys& keys = stored();
    std::error_code error;
    if (std::filesystem::exists(filePath(), error))
        keys = load();
    return keys;
}

// The value of that name, or null.
const Value* find(platform::Settings settings, const char* name)
{
    const Values::const_iterator written = settings->written.find(folded(name));
    if (written != settings->written.end())
        return &written->second.second;
    const Keys& keys = stored();
    Keys::const_iterator key = keys.find(folded(settings->path));
    if (key == keys.end())
        return nullptr;
    auto value = key->second.values.find(folded(name));
    return value == key->second.values.end() ? nullptr : &value->second.second;
}

void store(platform::Settings settings, const char* name, const Value& value)
{
    settings->written[folded(name)] = std::make_pair(std::string(name), value);
}

// Puts what was written into the file, if that changes it.
void saveWritten(const platform::SettingsKey& settings)
{
    if (settings.written.empty())
        return;
    Keys& keys = storedNow();
    Key& key = keys[folded(settings.path)];
    key.name = settings.path;
    std::error_code error;
    bool changed = !std::filesystem::exists(filePath(), error);
    for (const auto& item : settings.written) {
        const auto old = key.values.find(item.first);
        if (old != key.values.end() && old->second.second == item.second.second)
            continue;
        key.values[item.first] = item.second;
        changed = true;
    }
    if (changed)
        save(keys);
}

}

namespace platform {

bool openSettings(const char* path, Settings* settings)
{
    std::string full = std::string(kRoot) + path;
    if (stored().count(folded(full)) == 0)
        return false;
    *settings = new SettingsKey { full, {} };
    return true;
}

bool openSettingsToRead(const char* path, Settings* settings)
{
    return openSettings(path, settings);
}

bool createSettings(const char* path, Settings* settings)
{
    if (openSettings(path, settings))
        return true;
    std::string full = std::string(kRoot) + path;
    Keys& keys = storedNow();
    keys[folded(full)].name = full;
    save(keys);
    *settings = new SettingsKey { full, {} };
    return true;
}

void closeSettings(Settings settings)
{
    saveWritten(*settings);
    delete settings;
}

bool readSetting(Settings settings, const char* name, void* data, u32* size)
{
    const Value* value = find(settings, name);
    if (!value)
        return false;
    u32 room = *size;
    *size = static_cast<u32>(value->data.size());
    if (room < *size) {
        host::report("settings", "\"%s\" has %u bytes where the game reads %u", name, *size, room);
        return false;
    }
    std::memcpy(data, value->data.data(), *size);
    return true;
}

bool settingIsText(Settings settings, const char* name)
{
    const Value* value = find(settings, name);
    return value && value->type == REG_SZ;
}

void writeNumber(Settings settings, const char* name, const void* number)
{
    const u8* bytes = static_cast<const u8*>(number);
    Value value;
    value.type = REG_DWORD;
    value.data.assign(bytes, bytes + 4);
    store(settings, name, value);
}

// The size often leaves out the terminator; the registry adds one. What is
// behind it in a fixed buffer is not in the file either.
void writeText(Settings settings, const char* name, const char* text, u32 size)
{
    Value value;
    value.type = REG_SZ;
    value.data.assign(text, std::find(text, text + size, '\0'));
    value.data.push_back(0);
    store(settings, name, value);
}

}
