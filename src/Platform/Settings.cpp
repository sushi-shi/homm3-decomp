#include "Platform/Settings.h"

#include "Files.h"
#include "Host.h"
#include "Session.h"

#define TOML_EXCEPTIONS 0
#include <toml++/toml.hpp>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <locale>
#include <map>
#include <sstream>
#include <string_view>
#include <utility>

namespace platform {

// Settings use lowercase ASCII names. Allow one insertion, deletion,
// substitution or swap of adjacent letters when suggesting a correction.
static bool closeSpelling(std::string_view input, std::string_view name)
{
    if (input.size() < name.size())
        std::swap(input, name);
    if (input.size() - name.size() > 1)
        return false;
    while (!name.empty() && input.front() == name.front()) {
        input.remove_prefix(1);
        name.remove_prefix(1);
    }
    if (name.empty())
        return true;
    if (input.size() != name.size())
        return input.substr(1) == name;
    return input.substr(1) == name.substr(1)
        || (input.size() >= 2 && input[0] == name[1] && input[1] == name[0] && input.substr(2) == name.substr(2));
}

// toml++ writes 0.2 as 0.20000000000000001 without the relaxed precision,
// which has six digits.
static constexpr auto shortDecimals = toml::format_flags::allow_unicode_strings
    | toml::format_flags::relaxed_float_precision;

struct Settings::Data {
    std::string path;
    toml::table tables;
    std::map<std::string, std::string> templateSections;
    // Only a parsed profile needs these while its fields are initialized.
    // An empty section allows arbitrary filenames. A field may have bounds.
    struct Input {
        std::map<std::string, std::map<std::string, std::string>> declared;
        std::multimap<unsigned, std::string> warnings;
    };
    std::unique_ptr<Input> loading;
    bool writable = true;

    void logWarning(unsigned line, const std::string& message) const
    {
        host::log("%s:%u: warning: %s", path.c_str(), line, message.c_str());
    }

    void warning(const toml::source_region& source, std::string message) const
    {
        // A quoted TOML key can contain escaped newlines and other controls.
        for (char& ch : message)
            if (static_cast<unsigned char>(ch) < 32)
                ch = '?';
        if (loading)
            loading->warnings.emplace(source.begin.line, std::move(message));
        else
            logWarning(source.begin.line, message);
    }

    void unknown(const toml::key& key, const std::string& section, bool isSection = false) const
    {
        const std::string name(key.str());
        std::string lower = name;
        for (char& ch : lower)
            if (ch >= 'A' && ch <= 'Z')
                ch += 'a' - 'A';

        // Prefer an exact name in the wrong table over a spelling guess.
        // Never guess between equally good corrections.
        std::string match;
        int best = 2;
        auto consider = [&](const std::string& group, const std::string& candidate) {
            const int distance = lower == candidate ? 0 : 1;
            if (distance && ((!section.empty() && section != group) || !closeSpelling(lower, candidate)))
                return;
            if (distance < best) {
                best = distance;
                match = group.empty() ? candidate : group + "." + candidate;
            } else if (distance == best) {
                match.clear();
            }
        };
        for (const auto& [group, names] : loading->declared) {
            if (isSection)
                consider("", group);
            else
                for (const auto& entry : names)
                    consider(group, entry.first);
        }

        std::string message = isSection ? "Unknown section '" : "Unknown setting '";
        message += (section.empty() ? name : section + "." + name) + "'.";
        if (!match.empty())
            message += " Did you mean '" + match + "'?";
        warning(key.source(), message);
    }

    template<class T>
    void invalid(const toml::node& input, const std::string& key, const std::string& bounds, const T& fallback) const
    {
        if (const auto* items = input.as_array(); items && std::is_same_v<T, toml::array>) {
            for (const auto& item : *items)
                if (!item.is_string())
                    warning(item.source(), key + " requires strings. Ignoring this entry.");
            return;
        }

        std::ostringstream text;
        text << key << " must be ";
        if constexpr (std::is_same_v<T, i32>) {
            if (bounds.empty())
                text << "a 32-bit integer";
            else
                text << "an integer from " << bounds;
        } else if constexpr (std::is_same_v<T, double>) {
            text << "a number";
            if (!bounds.empty())
                text << " from " << bounds;
        } else if constexpr (std::is_same_v<T, bool>) {
            text << "true or false";
        } else if constexpr (std::is_same_v<T, std::string>) {
            text << "a string";
        } else {
            text << "an array of strings";
        }
        text << ", got ";
        if (input.is_number() || input.is_boolean())
            text << toml::toml_formatter(input, shortDecimals);
        else
            text << (input.is_array() ? "an " : "a ") << input.type();
        if constexpr (std::is_same_v<T, toml::array>)
            text << ". Using an empty list.";
        else if constexpr (std::is_same_v<T, double>)
            text << ". Using " << fallback << ".";
        else
            text << ". Using " << toml::value{fallback} << ".";
        warning(input.source(), text.str());
    }

    template<class T>
    void set(const char* section, const std::string& name, T value)
    {
        const auto input = tables[section][name];
        // During loading only missing or invalid values are written.
        if (input && loading)
            invalid(*input.node(), std::string(section) + "." + name, loading->declared.at(section).at(name), value);
        auto* table = tables[section].as_table();
        if (!table)
            table = tables.insert_or_assign(section, toml::table{}).first->second.as_table();
        table->insert_or_assign(name, std::move(value));
    }
};

Settings::Settings(utf8::View fileName) : data(std::make_unique<Data>())
{
    if (!fileName)
        return;
    data->path = host::userRoot() + "/" + fileName.c_str();
    session::noteRead(data->path);
    std::ifstream file(data->path, std::ios::binary);
    if (!file) {
        std::error_code error;
        if (std::filesystem::exists(data->path, error) || error) {
            data->writable = false;
            host::report("settings", "cannot read %s", data->path.c_str());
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
    data->loading = std::make_unique<Data::Input>();
}

Settings::~Settings() = default;

bool Settings::isTemplate() const
{
    return data->path.empty();
}

void Settings::declare(const char* section, const char* name, const char* bounds)
{
    if (!data->loading)
        return;
    auto [it, first] = data->loading->declared.try_emplace(section);
    const auto table = data->tables[section];
    if (first && table && !table.is_table())
        data->warning(table.node()->source(), std::string(section) + " must be a table. Using defaults.");
    if (name)
        it->second.emplace(name, bounds ? bounds : "");
}

void Settings::checkUnknown()
{
    if (!data->loading)
        return;
    const auto& declared = data->loading->declared;
    for (const auto& [section, contents] : data->tables) {
        const std::string group(section.str());
        const auto known = declared.find(group);
        if (known == declared.end()) {
            data->unknown(section, "", contents.is_table() || contents.is_array_of_tables());
            continue;
        }
        const auto& names = known->second;
        if (names.empty() || !contents.is_table())
            continue;
        for (const auto& [key, value] : *contents.as_table())
            if (!names.count(std::string(key.str())))
                data->unknown(key, group);
    }

    // Report in file order regardless of the order of field declarations.
    for (const auto& [line, message] : data->loading->warnings)
        data->logWarning(line, message);
    data->loading.reset();
}

void Settings::warn(const char* section, const char* name, const std::string& reason) const
{
    const auto entry = data->tables[section][name];
    if (entry && entry.node()->source().begin.line)
        data->warning(entry.node()->source(), std::string(section) + "." + name + " " + reason);
}

Settings::Decimal Settings::range(const char* section, const char* name, float min, float max, float initial)
{
    std::ostringstream help;
    help << min << " to " << max;
    // A NaN fails both comparisons.
    return field<float>(section, name, initial, help.str().c_str(),
                        [min, max](const float& value) { return value >= min && value <= max; });
}

Settings::OptionalNumber Settings::optionalNumber(const char* section, const char* name, i32 example)
{
    declare(section, name);
    if (data->tables[section][name] && !number(section, name))
        warn(section, name, "must be a 32-bit integer. Ignoring this value.");
    describe(section, name, nullptr, example);
    return OptionalNumber(*this, section, name, std::nullopt);
}

Settings::NumberTable Settings::numberTable(const char* section, const char* exampleName, i32 exampleValue,
                                            bool (*valid)(i32))
{
    NumberTable entries(*this, section, valid);
    declare(section, nullptr);
    if (const auto* table = data->tables[section].as_table()) {
        for (const auto& [key, value] : *table) {
            const std::string name(key.str());
            if (entries.get(utf8::View::parse(name.c_str())))
                continue;
            const std::string field = std::string(section) + ".\"" + name + "\"";
            if (value.is_table())
                data->warning(key.source(), field + " is a table. Quote the full filename including the extension.");
            else if (auto n = number(section, name))
                data->warning(key.source(), field + " has unsupported value " + std::to_string(*n)
                              + ". Ignoring this entry.");
            else
                data->warning(key.source(), field + " must be a 32-bit integer. Ignoring this entry.");
        }
    }
    describe(section, exampleName, nullptr, exampleValue);
    return entries;
}

std::optional<i32> Settings::NumberTable::get(utf8::View name) const
{
    const auto value = owner.number(section, name.c_str());
    if (value && valid && !valid(*value))
        return std::nullopt;
    return value;
}

void Settings::NumberTable::set(utf8::View name, i32 value)
{
    owner.data->set(section, name.c_str(), value);
}

std::optional<i32> Settings::number(const char* section, const std::string& name) const
{
    auto entry = data->tables[section][name];
    return entry.is_integer() ? entry.value<i32>() : std::nullopt;
}

bool Settings::read(const char* section, const char* name, i32& value) const
{
    const auto input = number(section, name);
    if (input)
        value = *input;
    return input.has_value();
}

void Settings::read(const char* section, const char* name, std::optional<i32>& value) const
{
    value = number(section, name);
}

// A whole number needs no decimal point.
bool Settings::read(const char* section, const char* name, float& value) const
{
    const auto entry = data->tables[section][name];
    const auto input = entry.is_number() ? entry.value<double>() : std::nullopt;
    if (input)
        value = static_cast<float>(*input);
    return input.has_value();
}

bool Settings::read(const char* section, const char* name, bool& value) const
{
    const auto input = data->tables[section][name].value_exact<bool>();
    if (input)
        value = *input;
    return input.has_value();
}

bool Settings::read(const char* section, const char* name, utf8::Text& value) const
{
    auto input = data->tables[section][name].value_exact<std::string>();
    if (input)
        value = utf8::Text::fromBytes(std::move(*input));
    return input.has_value();
}

bool Settings::read(const char* section, const char* name, std::vector<utf8::Text>& values) const
{
    const auto* array = data->tables[section][name].as_array();
    if (!array)
        return false;
    values.clear();
    for (const auto& entry : *array)
        if (auto value = entry.value_exact<std::string>())
            values.push_back(utf8::Text::fromBytes(std::move(*value)));
    return values.size() == array->size();
}

void Settings::write(const char* section, const char* name, std::optional<i32> value)
{
    if (value) {
        data->set(section, name, *value);
    } else if (auto* table = data->tables[section].as_table()) {
        table->erase(name);
    }
}

void Settings::write(const char* section, const char* name, i32 value)
{
    data->set(section, name, value);
}

// Converted to a double, 0.2f is 0.20000000298. Store the double that is
// nearest to the float's first six digits instead.
void Settings::write(const char* section, const char* name, float value)
{
    std::stringstream digits;
    digits.imbue(std::locale::classic());
    digits << value;
    double decimal = value;
    digits >> decimal;
    data->set(section, name, decimal);
}

void Settings::write(const char* section, const char* name, bool value)
{
    data->set(section, name, value);
}

void Settings::write(const char* section, const char* name, const utf8::Text& value)
{
    data->set(section, name, value.bytes());
}

void Settings::write(const char* section, const char* name, const std::vector<utf8::Text>& values)
{
    toml::array array;
    for (const auto& value : values)
        array.push_back(value.bytes());
    data->set(section, name, std::move(array));
}

// Let toml++ quote both the keys and the values, including literal map
// names with dots. Only examples and explanations need comment markers.
void Settings::describe(const char* section, const char* name, const char* help, std::optional<i32> example)
{
    if (!isTemplate())
        return;
    toml::table line;
    if (example)
        line.insert(name, *example);
    else
        line.insert(name, data->tables[section][name]);
    std::ostringstream text;
    if (example)
        text << "# ";
    text << toml::toml_formatter(line, shortDecimals);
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
        file << toml::toml_formatter(data->tables, shortDecimals) << '\n';
        // An unknown setting can have more digits. Keep them all.
        const auto written = toml::parse(file.str());
        if (!written || written.table() != data->tables) {
            file.str({});
            file << toml::toml_formatter(data->tables, toml::format_flags::allow_unicode_strings) << '\n';
        }
    }
    return file.str();
}

bool Settings::save()
{
    if (isTemplate() || !data->writable)
        return false;
    if (!files::replaceFile(data->path, toToml()))
        return false;
    session::noteWritten(data->path);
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
