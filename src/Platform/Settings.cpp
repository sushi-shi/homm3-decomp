#include "Platform/Settings.h"

#include "Files.h"
#include "Host.h"
#include "Session.h"

#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>

namespace platform {

struct Settings::Data {
    std::string path;
    toml::table tables;
    std::map<std::string, std::string> templateSections;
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
    if (!fileName)
        return;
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

bool Settings::isTemplate() const
{
    return data->path.empty();
}

Settings::OptionalNumber Settings::optionalNumber(const char* section, const char* name, i32 example)
{
    if (isTemplate())
        describe(section, name, nullptr, example);
    return OptionalNumber(*this, section, name, std::nullopt);
}

Settings::NumberTable Settings::numberTable(const char* section, const char* exampleName, i32 exampleValue)
{
    if (isTemplate())
        describe(section, exampleName, nullptr, exampleValue);
    return NumberTable(*this, section);
}

std::optional<i32> Settings::NumberTable::get(const std::string& name) const
{
    return owner.number(section, name);
}

void Settings::NumberTable::set(const std::string& name, i32 value)
{
    owner.data->set(section, name, value);
}

std::optional<i32> Settings::number(const char* section, const std::string& name) const
{
    auto entry = data->tables[section][name];
    return entry.is_integer() ? entry.value<i32>() : std::nullopt;
}

i32 Settings::read(const char* section, const char* name, i32 fallback) const
{
    return number(section, name).value_or(fallback);
}

std::optional<i32> Settings::read(const char* section, const char* name, std::optional<i32>) const
{
    return number(section, name);
}

bool Settings::read(const char* section, const char* name, bool fallback) const
{
    return data->tables[section][name].value_exact<bool>().value_or(fallback);
}

std::string Settings::read(const char* section, const char* name, const std::string& fallback) const
{
    auto value = data->tables[section][name].value_exact<std::string>();
    return value && value->find('\0') == std::string::npos ? *value : fallback;
}

std::vector<std::string> Settings::read(const char* section, const char* name,
                                        const std::vector<std::string>& fallback) const
{
    const auto* array = data->tables[section][name].as_array();
    if (!array)
        return fallback;
    std::vector<std::string> values;
    for (const auto& entry : *array) {
        auto value = entry.value_exact<std::string>();
        if (value && value->find('\0') == std::string::npos)
            values.push_back(std::move(*value));
    }
    return values;
}

void Settings::write(const char* section, const char* name, std::optional<i32> value)
{
    if (value) {
        data->set(section, name, *value);
    } else if (auto* table = data->tables[section].as_table()) {
        if (table->erase(name))
            data->changed = true;
    }
}

void Settings::write(const char* section, const char* name, i32 value)
{
    data->set(section, name, value);
}

void Settings::write(const char* section, const char* name, bool value)
{
    data->set(section, name, value);
}

void Settings::write(const char* section, const char* name, const std::string& value)
{
    data->set(section, name, value);
}

void Settings::write(const char* section, const char* name, const std::vector<std::string>& values)
{
    toml::array array;
    array.insert(array.end(), values.begin(), values.end());
    data->set(section, name, std::move(array));
}

// Let toml++ quote both the keys and the values, including literal map
// names with dots. Only examples and explanations need comment markers.
void Settings::describe(const char* section, const char* name, const char* help, std::optional<i32> example)
{
    toml::table line;
    if (example)
        line.insert(name, *example);
    else
        line.insert(name, data->tables[section][name]);
    std::ostringstream text;
    if (example)
        text << "# ";
    text << toml::toml_formatter(line, toml::format_flags::allow_unicode_strings);
    if (help)
        text << "  # " << help;
    data->templateSections[section] += text.str() + '\n';
}

std::string Settings::toToml() const
{
    std::ostringstream file;
    if (isTemplate()) {
        for (const auto& [section, text] : data->templateSections) {
            if (file.tellp() > 0)
                file << '\n';
            toml::table header;
            header.insert(section, toml::table{});
            file << toml::toml_formatter(header, toml::format_flags::allow_unicode_strings) << '\n' << text;
        }
    } else {
        file << toml::toml_formatter(data->tables, toml::format_flags::allow_unicode_strings) << '\n';
    }
    return file.str();
}

bool Settings::save()
{
    if (isTemplate() || !data->writable)
        return false;
    if (!data->changed)
        return true;
    if (!files::replaceFile(data->path, toToml()))
        return false;
    session::noteWritten(data->path);
    data->changed = false;
    return true;
}

std::optional<i32> host::settingsCommand(i32 argc, char** argv, std::string (*defaults)())
{
    if (argc < 2 || std::strcmp(argv[1], "--write-default-settings") != 0)
        return std::nullopt;
    if (argc > 3) {
        log("usage: %s --write-default-settings [FILE]", argv[0]);
        return 2;
    }

    const std::string text = defaults();
    // Exclusive creation protects an existing profile, even a broken one.
    std::FILE* out = argc == 3 ? std::fopen(argv[2], "wbx") : stdout;
    if (!out) {
        log("cannot create %s: %s", argv[2], std::strerror(errno));
        return 1;
    }
    const auto written = std::fwrite(text.data(), 1, text.size(), out);
    const int result = argc == 3 ? std::fclose(out) : std::fflush(out);
    if (written != text.size() || result != 0) {
        if (argc == 3)
            std::remove(argv[2]);
        log("could not write default settings");
        return 1;
    }
    return 0;
}

}
