// Configuration export of ERA 2.306. The tables and the map providers share
// categories, selections and file names through ERA_RuntimeServices.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "adventureobjecttype.h"
#include "era.h"
#include "era_none.h"
#include "era_config_export.h"
#include "era_creature_bank.h"
#include "era_dwelling_types.h"
#include "creaturegenerator.h"
#include "era_generation_settings.h"
#include "era_lang.h"
#include "secondaryskill.h"
#include "era_profile.h"

namespace Era {
namespace {

struct Category {
    const char* name;
    const char* file;
    const char* limit;
    int maximum;
};

// The bank and dwelling providers register before ERA_JsonOverrides
// (0x1000560C). Keep the first occurrence of each category in that order.
const Category g_categories[ExportCategories] = {
    { "creatureBanks", "CreatureBank", "creatureBanks", 20 },
    { "dwellings", "Dwelling", "dwellings1", 100 },
    { "creatures", "Creatures", "creatures", 196 },
    { "artifacts", "Artifact", "artifacts", 170 },
    { "objects", "Object", "mapObjects", 231 },
    { "towns", "Town", "towns", 10 },
    { "heroes", "Hero", "heroes", 155 },
    { "spells", "Spell", "spells", 80 },
    { "secondarySkills", "SecondarySkill", "secondarySkills", 27 }
};

int originalLimit(const std::string& name, int maximum)
{
    return modNumber("era.configExport.maximumId." + name, modNumber("era.locale.dlg.maximumId." + name, maximum));
}

// A backslash can be the second byte of a letter. Escape only after
// converting from the code page the game used to display the value.
std::string quoted(const char* text)
{
    std::string result = "\"";
    const int count = MultiByteToWideChar(modCodePage(), 0, text, -1, NULL, 0);
    if (count > 1) {
        std::vector<wchar_t> wide(count);
        MultiByteToWideChar(modCodePage(), 0, text, -1, &wide[0], count);
        std::vector<char> bytes(3 * count);
        WideCharToMultiByte(CP_UTF8, 0, &wide[0], count, &bytes[0], bytes.size(), NULL, NULL);
        static const char digits[] = "0123456789abcdef";
        for (int i = 0; bytes[i]; ++i) {
            const unsigned char c = bytes[i];
            switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (c < ' ') {
                    result += "\\u00";
                    result += digits[c >> 4];
                    result += digits[c & 15];
                } else
                    result += bytes[i];
            }
        }
    }
    return result + "\"";
}

typedef ExportRecord::Fields Fields;
typedef Fields::const_iterator Field;

void addFields(Fields& result, const Fields& fields)
{
    for (Field at = fields.begin(); at != fields.end(); ++at)
        result.insert(*at);
}

// ERA_RuntimeServices jsonExport::At, 0x1001e368. A numeric segment is
// still an object key unless a provider explicitly started an array.
void writeObject(std::string& json, Field& at, Field end, const std::string& prefix, const std::string& indent)
{
    json += "{\n";
    bool first = true;
    while (at != end && !at->first.compare(0, prefix.size(), prefix)) {
        if (!first)
            json += ",\n";
        first = false;
        const std::string::size_type dot = at->first.find('.', prefix.size());
        const std::string part = at->first.substr(prefix.size(), dot - prefix.size());
        json += indent + "  " + quoted(part.c_str()) + ": ";
        if (dot == std::string::npos) {
            json += at->second;
            ++at;
        } else
            writeObject(json, at, end, prefix + part + ".", indent + "  ");
    }
    json += "\n" + indent + "}";
}

void appendFile(std::vector<ExportFile>& files, const std::string& name, const Fields& fields)
{
    if (fields.empty())
        return;
    ExportFile file;
    file.name = name;
    Field at = fields.begin();
    writeObject(file.json, at, fields.end(), "", "");
    file.json += '\n';
    files.push_back(file);
}

bool directory(const std::string& name)
{
    if (CreateDirectoryA(name.c_str(), NULL))
        return true;
    const DWORD attributes = GetFileAttributesA(name.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::string runtimeDirectory()
{
    return profileDirectory() ? std::string(profileDirectory()) + "\\Runtime" : "Runtime";
}

}

const char* exportCaption(const std::string& key)
{
    const char* caption = findModText("era.configExport." + key);
    return caption ? caption : modText("era.locale.dlg.export." + key);
}

const char* exportCategory(int category) { return g_categories[category].name; }

ExportOptions::ExportOptions(bool translations) : merge(false), ignoreDefaults(true)
{
    for (int i = 0; i < ExportCategories; ++i)
        for (int col = 0; col < ExportColumns; ++col)
            selected[i][col] = col != ExportData || !translations;
}

void ExportRecord::text(const std::string& key, const char* value, bool resource)
{
    if (value)
        (resource ? data : words)[key] = quoted(value);
}

void ExportRecord::objectText(const std::string& prefix)
{
    static const char* const fields[] = {
        "name", "description", "text.info", "text.hint", "text.visit", "text.visited",
        "text.cannotVisit", "text.victory", "text.plundered", "text.level"
    };
    for (int i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        const std::string field = prefix + fields[i];
        if (!words.count(field))
            text(field, findModText(field));
    }
}

void ExportRecord::descriptions(const std::string& key, const char* const* values, int count)
{
    std::string list = "[";
    for (int i = 0; i < count; ++i) {
        if (i)
            list += ", ";
        list += values[i] ? quoted(values[i]) : "null";
    }
    words[key] = list + "]";
}

void ExportRecord::number(const std::string& key, int value, bool standard)
{
    (standard ? defaults : data)[key] = numberText(value);
}

void ExportRecord::numbers(const std::string& key, const int* values, int count)
{
    std::string list = "[";
    for (int i = 0; i < count; ++i) {
        if (i)
            list += ", ";
        list += numberText(values[i]);
    }
    data[key] = list + "]";
}

ConfigurationExport::ConfigurationExport()
{
    for (int i = 0; i < ExportCategories; ++i)
        m_limits[i] = originalLimit(g_categories[i].limit, g_categories[i].maximum);
    m_fourLimit = originalLimit("dwellings4", 100);
}

ExportRecord& ConfigurationExport::record(int category, int id, int objectType)
{
    const std::pair<int, int> key(objectType, id);
    Records::iterator found = m_rows[category].find(key);
    if (found != m_rows[category].end())
        return found->second;
    ExportRecord& row = m_rows[category][key];
    const int maximum = category == ExportDwellings && objectType == CREATURE_GENERATOR_4 ? m_fourLimit : m_limits[category];
    row.original = (category == ExportObjects && objectType >= 0 ? objectType : id) <= maximum;
    return row;
}

// The RMG provider (0x1001c3e7) captures the last subtype in the original
// sheet before mods add their DEF rows. Multiple pictures still describe
// one subtype. A separate setting controls each category's ID boundary.
void ConfigurationExport::mapObject(int type, int subtype, int lastOriginal,
                                    const std::vector<std::string>& properties, const GenerationEntry* entry)
{
    const bool dwelling = type == CREATURE_GENERATOR_1 || type == CREATURE_GENERATOR_4;
    const int bank = bankOf(type, subtype);
    const int category = dwelling ? ExportDwellings : bank >= 0 ? ExportBanks : ExportObjects;
    ExportRecord& row = record(category, bank >= 0 ? bank : subtype, bank >= 0 ? CREATURE_BANK : type);
    if (category == ExportObjects)
        row.original = subtype <= originalLimit("objectSubtypes." + numberText(type), lastOriginal);

    const std::string parent = placeKey(type, TRmgExtension::AnyVariant) + ".";
    const std::string prefix = placeKey(type, subtype) + ".";
    row.objectText(prefix);
    int i;

    if (!properties.empty()) {
        std::string list = "[";
        for (i = 0; i < properties.size(); ++i) {
            if (i)
                list += ", ";
            list += quoted(properties[i].c_str());
        }
        row.data[prefix + "properties"] = list + "]";
    }
    row.text(parent + "sound.loop", findModText(parent + "sound.loop"), true);
    row.text(prefix + "sound.loop", findModText(prefix + "sound.loop"), true);
    if (dwelling) {
        const DwellingPortrait portrait = dwellingPortrait(type, subtype);
        const std::string count = "RMG.settings.dwellings.frames." + numberText(type);
        const int standard = type == CREATURE_GENERATOR_1 ? ERA_CREATURE_GENERATOR_1_TYPE_COUNT
                                                         : CREATURE_GENERATOR_4_TYPE_COUNT;
        // The portrait fields belong to the dwelling definition. Both
        // exports keep them when default generation rules are omitted.
        row.number(count, modNumber(count, standard));
        row.number(prefix + "frame", portrait.frame);
        row.text(prefix + "image", portrait.image, true);
        if (portrait.image)
            row.number(prefix + "imageFrame", portrait.imageFrame);
    }
    if (type == SEER)
        return;
    if (type == UNIVERSITY) {
        for (i = 0; i < kNumSecSkills; ++i) {
            const std::string key = prefix + "skills.allowed." + numberText(i);
            if (hasModText(key))
                row.number(key, modNumber(key, NotSet));
        }
    }

    // PutRmgOverrides (0x1001ae30) emits configured changes at their
    // original scope. The full view also writes inherited values.
    static const char* const fields[] = { "enabled", "map", "zone", "value", "density" };
    enum { MapLimit = 1, ZoneLimit, Value };
    // The limits of the last generated map may already include the
    // player's changes. Compare a type override to the original rule.
    int map, zone;
    TRmgObjectLimit::defaults(type, map, zone);
    const TRmgKindRule fallback = { true, map, zone, TRmgKindRule::OfGame,
                                    type == CREATURE_GENERATOR_1 ? 40 : TRmgKindRule::OfGame };
    const TRmgKindRule& chosen = entry ? entry->chosen : fallback;
    const TRmgKindRule& standard = entry ? entry->standard : fallback;
    const int current[] = { chosen.m_enabled, chosen.m_mapLimit, chosen.m_zoneLimit, chosen.m_value, chosen.m_weight };
    const int defaults[] = { standard.m_enabled, standard.m_mapLimit, standard.m_zoneLimit, standard.m_value, standard.m_weight };
    for (i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        const std::string global = std::string("RMG.objectGeneration.") + fields[i];
        const std::string typeKey = parent + fields[i];
        const std::string key = prefix + fields[i];
        if (hasModText(global))
            row.number(global, modNumber(global, NotSet));
        // GetExportOverrides at 0x10034358 omits inherited limits.
        if (hasModText(typeKey)) {
            const int limit = modNumber(typeKey, NotSet);
            if ((i != MapLimit && i != ZoneLimit) || limit != modNumber(global, i == MapLimit ? map : zone))
                row.number(typeKey, limit);
        }
        const bool configured = hasModText(key);
        int value = entry ? current[i] : modNumber(key, modNumber(typeKey, modNumber(global, current[i])));
        bool changed = configured || current[i] != defaults[i];
        if (i == MapLimit)
            map = value;
        if (i == ZoneLimit && map >= 0 && value > map)
            value = map;
        if (dwelling && i == Value) {
            // 0x1001bbb7. A computed AI value is not a fixed price.
            value = modNumber(key, modNumber(typeKey, NotSet));
            changed = configured;
        }
        row.number(key, value, !changed);
    }
}

// Counts, 0x1001e4a4. Each pair of columns depends on the other pair's
// selection. A record with both kinds of content counts just once in its range.
ExportCounts ConfigurationExport::counts(int category, const ExportOptions& options) const
{
    ExportCounts result = {{0}};
    const bool* selected = options.selected[category];
    const Records& rows = m_rows[category];
    for (Records::const_iterator at = rows.begin(); at != rows.end(); ++at) {
        const ExportRecord& row = at->second;
        const int range = row.original ? ExportOriginal : ExportMods;
        const bool words = !row.words.empty();
        const bool data = !row.data.empty() || (!options.ignoreDefaults && !row.defaults.empty());
        if ((selected[ExportText] && words) || (selected[ExportData] && data))
            ++result.count[range];
        if (selected[range]) {
            if (words)
                ++result.count[ExportText];
            if (data)
                ++result.count[ExportData];
        }
    }
    return result;
}

// Outputs, 0x1001e696. An empty selection never creates or replaces a file.
std::vector<ExportFile> ConfigurationExport::files(const ExportOptions& options) const
{
    std::vector<ExportFile> result;
    for (int i = 0; i < ExportCategories; ++i) {
        const bool* selected = options.selected[i];
        Fields words, data;
        const Records& rows = m_rows[i];
        for (Records::const_iterator at = rows.begin(); at != rows.end(); ++at) {
            const ExportRecord& row = at->second;
            if (!selected[row.original ? ExportOriginal : ExportMods])
                continue;
            if (selected[ExportText])
                addFields(words, row.words);
            if (selected[ExportData]) {
                addFields(data, row.data);
                if (!options.ignoreDefaults)
                    addFields(data, row.defaults);
            }
        }
        const std::string stem = g_categories[i].file;
        if (options.merge) {
            addFields(words, data);
            appendFile(result, "Combined\\" + modLanguage() + "\\" + stem + ".json", words);
        } else {
            appendFile(result, modLanguage() + "\\" + stem + "Text.json", words);
            appendFile(result, "Data\\" + stem + "Data.json", data);
        }
    }
    return result;
}

std::string exportDirectory() { return runtimeDirectory() + "\\Exports"; }

bool saveExports(const std::vector<ExportFile>& files, std::string& failed)
{
    if (!installed() || files.empty())
        return false;
    const std::string root = exportDirectory();
    failed = root;
    if (!directory(runtimeDirectory()) || !directory(root))
        return false;
    for (int i = 0; i < files.size(); ++i) {
        failed = root + "\\" + files[i].name;
        for (std::string::size_type slash = failed.find('\\', root.size() + 1);
             slash != std::string::npos; slash = failed.find('\\', slash + 1))
            if (!directory(failed.substr(0, slash)))
                return false;
        if (!replaceFile(failed.c_str(), files[i].json))
            return false;
    }
    failed = "";
    return true;
}
}
