// Temporary: the registry calls of misc.cpp over a file in the player's
// folder, registry.reg, in the text format of REGEDIT4:
//
//     REGEDIT4
//
//     [HKEY_LOCAL_MACHINE\Software\New World Computing\...\1.0]
//     "Music Volume"=dword:00000005
//     "AppPath"="C:\\HEROES3\\"
//     "Unique System ID"=hex:41,42,43,00
//
// Key and value names compare without regard to ASCII case, as in the
// registry. The file is rewritten after every change.
#define NOMINMAX
#include <windows.h>

#include "../Host.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

struct HKEY__ {
    std::string path;
};

namespace {

struct Value {
    DWORD type = REG_NONE;
    std::vector<BYTE> data;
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

struct Key {
    std::string name;
    // Value name folded -> (spelling, value), in the order they were set.
    std::map<std::string, std::pair<std::string, Value>> values;
};

std::map<std::string, Key> g_keys;
bool g_loaded = false;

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

void save()
{
    // Written beside the old file and renamed over it, so that a run that
    // ends here leaves the settings it had.
    const std::string next = filePath() + ".new";
    std::ofstream file(next, std::ios::binary | std::ios::trunc);
    file << "REGEDIT4\r\n";
    for (const auto& entry : g_keys) {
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
                DWORD number = value.data[0] | (value.data[1] << 8) | (value.data[2] << 16)
                    | (static_cast<DWORD>(value.data[3]) << 24);
                std::snprintf(hex, sizeof(hex), "dword:%08lx", static_cast<unsigned long>(number));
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
    if (!file || std::rename(next.c_str(), filePath().c_str()) != 0)
        platform::host::report("settings", "cannot write %s", filePath().c_str());
}

void load()
{
    if (g_loaded)
        return;
    g_loaded = true;
    std::ifstream file(filePath(), std::ios::binary);
    std::string line;
    Key* key = nullptr;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.size() > 2 && line[0] == '[' && line.back() == ']') {
            std::string name = line.substr(1, line.size() - 2);
            key = &g_keys[folded(name)];
            key->name = name;
            continue;
        }
        std::string::size_type at = 0;
        std::string name;
        if (!key || !unquote(line, at, name) || at >= line.size() || line[at] != '=')
            continue;
        ++at;
        Value value;
        std::string rest = line.substr(at);
        if (!rest.empty() && rest[0] == '"') {
            std::string text;
            std::string::size_type textAt = 0;
            if (!unquote(rest, textAt, text))
                continue;
            value.type = REG_SZ;
            value.data.assign(text.begin(), text.end());
            value.data.push_back(0);
        } else if (rest.compare(0, 6, "dword:") == 0) {
            unsigned long number = std::stoul(rest.substr(6), nullptr, 16);
            value.type = REG_DWORD;
            for (int i = 0; i < 4; ++i)
                value.data.push_back(static_cast<BYTE>(number >> (8 * i)));
        } else if (rest.compare(0, 3, "hex") == 0) {
            std::string::size_type colon = rest.find(':');
            if (colon == std::string::npos)
                continue;
            value.type = REG_BINARY;
            if (rest[3] == '(')
                value.type = std::stoul(rest.substr(4));
            std::istringstream bytes(rest.substr(colon + 1));
            std::string byte;
            while (std::getline(bytes, byte, ','))
                if (!byte.empty())
                    value.data.push_back(static_cast<BYTE>(std::stoul(byte, nullptr, 16)));
        } else {
            platform::host::report("settings", "cannot read the line %s", line.c_str());
            continue;
        }
        key->values[folded(name)] = std::make_pair(name, value);
    }
}

std::string rootName(HKEY key)
{
    if (key == HKEY_LOCAL_MACHINE)
        return "HKEY_LOCAL_MACHINE";
    if (key == HKEY_CURRENT_USER)
        return "HKEY_CURRENT_USER";
    if (key == HKEY_CLASSES_ROOT)
        return "HKEY_CLASSES_ROOT";
    return key ? key->path : "";
}

HKEY openKey(HKEY parent, LPCSTR subKey, bool create)
{
    load();
    std::string path = rootName(parent);
    if (subKey && *subKey)
        path += std::string("\\") + subKey;
    std::map<std::string, Key>::iterator found = g_keys.find(folded(path));
    if (found == g_keys.end()) {
        if (!create)
            return nullptr;
        Key& key = g_keys[folded(path)];
        key.name = path;
        save();
    }
    HKEY handle = new HKEY__;
    handle->path = path;
    return handle;
}

}

LONG RegOpenKeyExA(HKEY key, LPCSTR subKey, DWORD, REGSAM, PHKEY result)
{
    *result = openKey(key, subKey, false);
    return *result ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
}

LONG RegCreateKeyA(HKEY key, LPCSTR subKey, PHKEY result)
{
    *result = openKey(key, subKey, true);
    return ERROR_SUCCESS;
}

LONG RegCloseKey(HKEY key)
{
    delete key;
    return ERROR_SUCCESS;
}

// Too small a buffer gets nothing, as ERROR_MORE_DATA leaves it.
LONG RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD, LPDWORD type, LPBYTE data, LPDWORD size)
{
    load();
    std::map<std::string, Key>::iterator found = g_keys.find(folded(key->path));
    if (found == g_keys.end())
        return ERROR_FILE_NOT_FOUND;
    auto value = found->second.values.find(folded(name ? name : ""));
    if (value == found->second.values.end())
        return ERROR_FILE_NOT_FOUND;
    const Value& stored = value->second.second;
    if (type)
        *type = stored.type;
    if (!size)
        return ERROR_SUCCESS;
    DWORD needed = static_cast<DWORD>(stored.data.size());
    if (data && *size < needed) {
        *size = needed;
        return 234;
    }
    if (data)
        memcpy(data, stored.data.data(), needed);
    *size = needed;
    return ERROR_SUCCESS;
}

LONG RegSetValueExA(HKEY key, LPCSTR name, DWORD, DWORD type, const BYTE* data, DWORD size)
{
    load();
    Key& stored = g_keys[folded(key->path)];
    stored.name = key->path;
    Value value;
    value.type = type;
    value.data.assign(data, data + size);
    // A string's size often leaves out its terminator; the registry adds one.
    if (type == REG_SZ && (value.data.empty() || value.data.back() != 0))
        value.data.push_back(0);
    std::string valueName = name ? name : "";
    stored.values[folded(valueName)] = std::make_pair(valueName, value);
    save();
    return ERROR_SUCCESS;
}
