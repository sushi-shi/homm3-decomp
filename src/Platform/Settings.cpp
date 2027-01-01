#include "Platform/Settings.h"

#include "Files.h"
#include "Host.h"
#include "Session.h"

#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>

#include <cerrno>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>

namespace platform {

struct Settings::Data {
    std::string path;
    toml::table tables;
    bool changed = false;
    bool writable = true;

    template<class T>
    void set(const char* section, const std::string& name, T value)
    {
        if (tables[section][name] == value)
            return;
        auto* table = tables[section].as_table();
        if (!table)
            table = tables.insert_or_assign(section, toml::table{}).first->second.as_table();
        table->insert_or_assign(name, std::move(value));
        changed = true;
    }
};

Settings::Settings(const char* fileName) : data(std::make_unique<Data>())
{
    data->path = host::userRoot() + "/" + fileName;
    session::noteRead(data->path);
    std::ifstream file(data->path, std::ios::binary);
    if (!file) {
        if (errno != ENOENT) {
            data->writable = false;
            host::report("settings", "cannot read %s: %s", data->path.c_str(), std::strerror(errno));
        }
        return;
    }

    auto parsed = toml::parse(file, data->path);
    if (!parsed) {
        // Leave the player's file available for repair, even on a first run
        // that would ordinarily save all the defaults.
        data->writable = false;
        std::ostringstream message;
        message << parsed.error();
        host::report("settings", "%s", message.str().c_str());
        return;
    }
    data->tables = std::move(parsed).table();
}

Settings::~Settings() = default;

bool Settings::empty() const
{
    return data->tables.empty();
}

std::optional<i32> Settings::number(const char* section, const std::string& name) const
{
    auto entry = data->tables[section][name];
    return entry.is_integer() ? entry.value<i32>() : std::nullopt;
}

bool Settings::flag(const char* section, const char* name, bool fallback) const
{
    return data->tables[section][name].value_exact<bool>().value_or(fallback);
}

std::string Settings::text(const char* section, const char* name, const std::string& fallback) const
{
    auto value = data->tables[section][name].value_exact<std::string>();
    return value && value->find('\0') == std::string::npos ? *value : fallback;
}

std::vector<std::string> Settings::strings(const char* section, const char* name) const
{
    std::vector<std::string> values;
    if (const auto* array = data->tables[section][name].as_array()) {
        for (const auto& entry : *array) {
            auto value = entry.value_exact<std::string>();
            if (value && value->find('\0') == std::string::npos)
                values.push_back(std::move(*value));
        }
    }
    return values;
}

void Settings::setNumber(const char* section, const std::string& name, i32 value)
{
    data->set(section, name, value);
}

void Settings::setFlag(const char* section, const char* name, bool value)
{
    data->set(section, name, value);
}

void Settings::setText(const char* section, const char* name, const std::string& value)
{
    data->set(section, name, value);
}

void Settings::setStrings(const char* section, const char* name, const std::vector<std::string>& values)
{
    toml::array array;
    array.insert(array.end(), values.begin(), values.end());
    data->set(section, name, std::move(array));
}

bool Settings::save()
{
    if (!data->writable)
        return false;
    if (!data->changed)
        return true;
    std::ostringstream file;
    file << toml::toml_formatter(data->tables, toml::format_flags::allow_unicode_strings) << '\n';
    if (!files::replaceFile(data->path, file.str()))
        return false;
    session::noteWritten(data->path);
    data->changed = false;
    return true;
}

Settings& gameSettings()
{
    static Settings settings("settings.toml");
    return settings;
}

Settings& mapEditorSettings()
{
    static Settings settings("map-editor.toml");
    return settings;
}

Settings& campaignEditorSettings()
{
    static Settings settings("campaign-editor.toml");
    return settings;
}

}
