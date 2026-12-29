// Random maps with WoG: its table of objects with the rows that the mods add to it, and the
// treasures that the generator chooses from. After RMG_CustomizeObjectProperties.era.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "objnames.h"
#include "rmg.h"
#include "rmg_random.h"
#include "era_random.h"
#include "armygrp.h"
#include "mapcell.h"
#include "creature_bank.h"
#include "era_creature_bank.h"
#include "advmgr_objects.h"
#include "creaturegenerator.h"
#include "creaturetype.h"
#include "herotraits.h"
#include "era_creatures.h"
#include "era_config_export.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "text.h"
#include "textresource.h"
#include "era.h"
#include "era_abyss.h"
#include "era_profile.h"
#include "era_rule_host.h"
#include "era_dwelling_types.h"
#include "era_generation.h"
#include "era_generation_settings.h"
#include "era_lang.h"
#include "bridge.h"
#include <algorithm>
#include <ctype.h>
#include <map>
#include <set>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strstream>

namespace Era {
namespace RuleRoster {
#include "era_rule_roster.inc"
typedef char RosterSize[sizeof(roster) / sizeof(*roster) ==
    eCreatureDracolich - eCreatureSupremeArchangel + 1 ? 1 : -1];
typedef char DwellingSize[sizeof(dwellings) / sizeof(*dwellings) ==
    ERA_CREATURE_GENERATOR_1_TYPE_COUNT - CREATURE_GENERATOR_1_TYPE_COUNT ? 1 : -1];
}

// Both editors share the CRTRAITS reader. Only the game opens a profile.
// Resource names live with the table, beyond the lifetime of the menu VM.
bool loadCreatureTable()
{
    if (!InitializeCreatureTypeTraitsTable())
        return false;
    if (!installed())
        return true;
    if (!menuRevision() && !prepareMenu())
        return false;

    if (ruleProfile()) {
        using namespace RuleRoster;
        int i;
        for (i = eCreatureSupremeArchangel; i <= eCreatureDracolich; ++i) {
            TCreatureTypeTraits& target = creatureTable[i];
            if (!target.m_name)
                continue;
            const RosterEntry& row = roster[i - eCreatureSupremeArchangel];
            target.townType = TTownType(row.town);
            target.level = row.tier;
            target.cSamplePrefix = row.sound;
            target.m_sprite_name = row.sprite;
            target.attributes = row.flags | (target.numShots > 0 ? creatureShootingArmy : 0);
        }
        for (i = CREATURE_GENERATOR_1_TYPE_COUNT; i < ERA_CREATURE_GENERATOR_1_TYPE_COUNT; ++i)
            gCreatureGenerator1Types[i] = TCreatureType(dwellings[i - CREATURE_GENERATOR_1_TYPE_COUNT]);
        return true;
    }

    GenerationRoster source = {0};
    int id;
    for (id = 0; id < kNumCreatureAndSiegeWeaponTypes; ++id)
        source.shots[id] = creatureTable[id].numShots;
    GenerationRosterResult result = {{{{0}}}};
    if (!queryMenu(source, result))
        return false;
    for (id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
        const GenerationUnit& row = result.units[id - eCreatureSupremeArchangel];
        if (!*row.sprite || strpbrk(row.sprite, "\\/: \t\r\n\v\f") ||
            strlen(row.sound) != 4 || strpbrk(row.sound, "\\/: \t\r\n\v\f")) {
            report("GenerationRoster has an invalid sprite name or sound prefix");
            return false;
        }
    }
    for (id = CREATURE_GENERATOR_1_TYPE_COUNT; id < ERA_CREATURE_GENERATOR_1_TYPE_COUNT; ++id) {
        const int unit = result.dwellings[id - CREATURE_GENERATOR_1_TYPE_COUNT];
        if (unit >= kNumCreatureTypes && unit < eCreatureSupremeArchangel) {
            report("GenerationRoster has a dwelling with a war machine");
            return false;
        }
    }

    static GenerationRosterResult roster;
    roster = result;
    for (id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
        TCreatureTypeTraits& target = creatureTable[id];
        if (!target.m_name)
            continue;
        const GenerationUnit& row = roster.units[id - eCreatureSupremeArchangel];
        target.townType = TTownType(row.town);
        target.level = row.tier;
        target.cSamplePrefix = row.sound;
        target.m_sprite_name = row.sprite;
        target.attributes = static_cast<u32>(row.attributes);
    }
    for (id = CREATURE_GENERATOR_1_TYPE_COUNT; id < ERA_CREATURE_GENERATOR_1_TYPE_COUNT; ++id)
        gCreatureGenerator1Types[id] = TCreatureType(roster.dwellings[id - CREATURE_GENERATOR_1_TYPE_COUNT]);
    return true;
}

// ---------------------------------------------------------------- the table of objects

bool generationEnabled()
{
    if (!menuRevision() && !running() && !prepareMenu())
        return false;
    return !ruleProfile() || chosenModule("world_generation") > 0;
}

static bool generationProfile(GenerationProfileResult& profile);

struct ObjectRow {
    char picture[16];
    int type;
    int subtype;
    bool property;
};

static bool readRow(const char* line, ObjectRow& row)
{
    row.property = false;
    return sscanf(line, "%15s %*s %*s %*s %*s %d %d", row.picture, &row.type, &row.subtype) == 3;
}

static int childNumber(const std::string& child)
{
    if (child.empty() || child.find_first_not_of("0123456789") != std::string::npos)
        return -1;
    int value;
    return parseModNumber(child.c_str(), value) ? value : -1;
}

static bool supportedKind(int type, int subtype)
{
    if (type < 0 || type >= ADVENTURE_OBJECT_TRAIT_COUNT || subtype < 0 || subtype > 32767)
        return false;
    switch (type) {
    case CREATURE_BANK: return bankOf(type, subtype) >= 0;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4: return dwellingCreatures(type, subtype) != NULL;
    }
    return true;
}

// RMG.objectGeneration.<type>.<subtype> can have both rules and pictures.
std::vector<TRmgKind> configuredKinds()
{
    std::vector<TRmgKind> kinds;
    const std::vector<std::string> types = modNames("RMG.objectGeneration");
    for (unsigned int i = 0; i < types.size(); ++i) {
        const int type = childNumber(types[i]);
        if (type < 0 || type >= ADVENTURE_OBJECT_TRAIT_COUNT)
            continue;
        kinds.push_back(TRmgKind(type, TRmgExtension::AnyVariant));
        const std::vector<std::string> names = modNames(placeKey(type, TRmgExtension::AnyVariant));
        for (unsigned int j = 0; j < names.size(); ++j) {
            const int subtype = childNumber(names[j]);
            if (supportedKind(type, subtype))
                kinds.push_back(TRmgKind(type, subtype));
        }
    }
    return kinds;
}

// 0x1001FA00. A malformed property must never reach the game's objects.txt
// reader. It assumes nine complete fields and exactly nine terrain bits.
static int readBits(const std::string& field, unsigned start, unsigned count)
{
    int mask = 0;
    for (unsigned i = start; i < start + count; ++i)
        mask = 2 * mask + (field[i] - '0');
    return mask;
}

static bool propertyRow(const char* line, std::string& text, bool& disable, GenerationPicture* picture = NULL)
{
    std::istrstream input(line);
    std::string fields[9], extra;
    int i;
    for (i = 0; i < 9; ++i)
        if (!(input >> fields[i]))
            return false;
    if (input >> extra)
        return false;
    if (fields[0].size() > 15 || fields[0].find_first_of("\\/:") != std::string::npos)
        return false;
    for (i = 1; i <= 4; ++i) {
        const unsigned int size = fields[i].size();
        if (fields[i].find_first_not_of("01") != std::string::npos ||
            (i < 3 ? size != 48 : (size < 9 || size > 32)))
            return false;
        if (i >= 3)
            fields[i].erase(0, size - 9);
    }
    const int category = childNumber(fields[7]), underlay = childNumber(fields[8]);
    if (!supportedKind(childNumber(fields[5]), childNumber(fields[6])) ||
        category < 0 || category >= kNumSlotCategories || underlay < 0 || underlay > 1)
        return false;
    if (picture) {
        strcpy(picture->name, fields[0].c_str());
        picture->kind = childNumber(fields[5]);
        picture->variant = childNumber(fields[6]);
        for (i = 0; i < 6; ++i) {
            picture->walk[i] = readBits(fields[1], i * 8, 8);
            picture->visit[i] = readBits(fields[2], i * 8, 8);
        }
        picture->allowed = readBits(fields[3], 0, 9);
        picture->terrain = readBits(fields[4], 0, 9);
        picture->category = category;
        picture->flat = underlay;
    }
    disable = fields[4] == "000000000";
    text = fields[0];
    for (i = 1; i < 9; ++i)
        text += " " + fields[i];
    return true;
}

// Objects inserted by scripts use zobjcts.txt. WoG Fix Lite supplies a
// replacement for the Mirror in Data/objects only when it is installed.
// The other entries in this file are terrain variants of Complete objects.
//
//    WoG  ##   Fix Lite  ..    D is the entrance
//         .D             #D
std::string mirrorTemplate()
{
    const char* path = "Mods\\WoG Fix Lite\\Data\\objects\\wogfixlite_objects.txt";
    FILE* file = fopen(path, "rt");
    const char* root = ResourceManager::ExpansionDirectory();
    if (!file && root)
        file = fopen((std::string(root) + "\\" + path).c_str(), "rt");
    std::string mirror;
    if (file) {
        char line[512];
        int count;
        if (fgets(line, sizeof(line), file) && sscanf(line, "%d", &count) == 1) {
            for (int i = 0; i < count && fgets(line, sizeof(line), file); ++i) {
                ObjectRow row;
                bool disable;
                std::string text;
                if (readRow(line, row) && row.type == PYRAMID && row.subtype == 66 &&
                    !stricmp(row.picture, "SFzerk.def") && propertyRow(line, text, disable))
                    mirror = text;
            }
        }
        fclose(file);
    }
    return mirror;
}

// 0x10020B89. A disabled picture keeps its footprint and its place in
// the list. Only the recommended grounds of every matching row change.
static void disablePicture(std::string& line)
{
    std::string::size_type at = line.find_first_not_of(" \t");
    for (int i = 0; i < 4 && at != std::string::npos; ++i)
        at = line.find_first_not_of(" \t", line.find_first_of(" \t", at));
    if (at != std::string::npos)
        line.replace(at, line.find_first_of(" \t", at) - at, "000000000");
}

static void appendBits(std::string& line, int mask, int width)
{
    while (width)
        line += (mask & (1 << --width)) ? '1' : '0';
}

// The two six-byte masks and two nine-bit terrain sets have already
// passed the query's bounds. Reject an unknown object or non-resource
// name before handing the line to the object's legacy stream reader.
static bool pictureLine(const GenerationPicture& picture, std::string& line)
{
    if (!supportedKind(picture.kind, picture.variant) || !*picture.name ||
        strpbrk(picture.name, "\\/: \t\r\n\v\f"))
        return false;
    line = picture.name;
    line += ' ';
    int i;
    for (i = 0; i < 6; ++i)
        appendBits(line, picture.walk[i], 8);
    line += ' ';
    for (i = 0; i < 6; ++i)
        appendBits(line, picture.visit[i], 8);
    line += ' ';
    appendBits(line, picture.allowed, 9);
    line += ' ';
    appendBits(line, picture.terrain, 9);
    line += " " + numberText(picture.kind) + " " + numberText(picture.variant) +
            " " + numberText(picture.category) + " " + numberText(picture.flat);
    return true;
}

// 0x10020850. Replace every row with the same picture, type and subtype.
// The generator draws among the rows of a kind, so preserve their order.
static bool addProperties(std::vector<std::string>& lines, std::vector<ObjectRow>& rows,
                          const std::string& name, int source, int count,
                          const TRmgKind* expected = NULL)
{
    for (int i = 0; ; ++i) {
        const char* line = findModText(name + ".properties." + numberText(i));
        if (!line && i >= count)
            return true;
        GenerationTemplate input = {0};
        input.source = source;
        input.kind = expected ? expected->m_type : -1;
        input.variant = expected ? expected->m_variant : -1;
        input.index = i;
        input.configured = line != NULL;
        std::string text;
        bool disable = false;
        input.valid = line && propertyRow(line, text, disable, &input.picture);
        GenerationTemplateResult result = {0};
        if (!generationEnabled()) {
            result.use = input.configured && input.valid;
            if (result.use)
                result.picture = input.picture;
        } else if (!queryMenu(input, result))
            return false;
        if (!result.use)
            continue;
        ObjectRow own;
        if (!pictureLine(result.picture, text) || !readRow(text.c_str(), own) ||
            (expected && (expected->m_type != own.type || expected->m_variant != own.subtype)))
            continue;
        disable = !result.picture.terrain;
        // The extra terrain and bank packs are optional. A missing DEF
        // must never turn into an object in a newly generated map.
        if (ruleProfile() && !disable && !ResourceManager::PointToSpriteResource(own.picture))
            continue;
        bool found = false;
        for (int k = 0; k < rows.size(); ++k)
            if (rows[k].type == own.type && rows[k].subtype == own.subtype &&
                !stricmp(rows[k].picture, own.picture)) {
                if (disable)
                    disablePicture(lines[k]);
                else
                    lines[k] = text;
                rows[k].property = true;
                found = true;
            }
        if (!found && !disable) {
            own.property = true;
            lines.push_back(text);
            rows.push_back(own);
        }
    }
}

static bool addRows(std::vector<std::string>& lines, std::vector<ObjectRow>* applied = NULL,
                    const GenerationProfileResult* profile = NULL)
{
    GenerationProfileResult current = {0};
    if (!profile) {
        if ((!menuRevision() && !prepareMenu()) || !generationProfile(current))
            return false;
        profile = &current;
    }
    std::vector<ObjectRow> rows(lines.size());
    int i;
    for (i = 0; i < lines.size(); ++i)
        if (!readRow(lines[i].c_str(), rows[i]))
            rows[i].type = rows[i].subtype = -1;
    typedef std::map<TRmgKind, int> ObjectProperties;
    ObjectProperties pictures;
    for (i = 0; i < profile->count; ++i) {
        const GenerationKey& key = profile->definitions[i];
        if (key.variant >= 0 && key.pictures)
            pictures[TRmgKind(key.kind, key.variant)] = key.pictures;
    }
    const std::vector<TRmgKind> kinds = configuredKinds();
    for (i = 0; i < kinds.size(); ++i)
        if (kinds[i].m_variant >= 0 && !pictures.count(kinds[i]) &&
                hasModText(placeKey(kinds[i].m_type, kinds[i].m_variant) + ".properties.0"))
            pictures[kinds[i]] = 0;
    for (ObjectProperties::iterator it = pictures.begin(); it != pictures.end(); ++it)
        if (!addProperties(lines, rows, placeKey(it->first.m_type, it->first.m_variant),
                           TemplateSourceObject, it->second, &it->first))
            return false;
    if (!addProperties(lines, rows, "RMG.wog", TemplateSourceSnow, profile->snow) ||
        !addProperties(lines, rows, "RMG.wog fix lite", TemplateSourceFixes, profile->fixes))
        return false;
    const std::vector<std::string> mods = modNames("RMG");
    for (i = 0; i < mods.size(); ++i)
        if (mods[i] != "wog" && mods[i] != "wog fix lite" &&
            !addProperties(lines, rows, "RMG." + mods[i], TemplateSourceCustom, 0))
            return false;
    if (applied)
        applied->swap(rows);
    return true;
}

// AdditionalProperties::LoadProperties (0x10021531) checks each distinct
// picture and its mask once, even when several properties use it.
std::string missingObjectResources()
{
    if (!installed())
        return std::string();
    std::vector<std::string> lines;
    if (!addRows(lines))
        return "Cannot read the random map object templates. See era.log for details.";
    std::set<std::string> names;
    for (unsigned int i = 0; i < lines.size(); ++i) {
        ObjectRow row;
        if (!readRow(lines[i].c_str(), row))
            continue;
        std::string file = row.picture;
        for (unsigned int j = 0; j < file.size(); ++j)
            file[j] = char(tolower(static_cast<unsigned char>(file[j])));
        names.insert(file);
        names.insert(file.substr(0, file.rfind('.')) + ".msk");
    }
    std::string missing;
    for (std::set<std::string>::const_iterator name = names.begin(); name != names.end(); ++name) {
        const char* file = name->c_str();
        if (ResourceManager::PointToSpriteResource(file) || ResourceManager::PointToBitmapResource(file) ||
            GetFileAttributesA(file) != DWORD(-1) || GetFileAttributesA(("Data\\" + *name).c_str()) != DWORD(-1))
            continue;
        if (missing.empty()) {
            const char* intro = findModText("RMG.text.missingObjectResources");
            missing = intro && *intro ? intro :
                "Files required by added objects are missing. Install these files and restart the game before generating a map:";
            missing += "\r\n";
        }
        missing += "\r\n" + *name;
    }
    return missing;
}

// zaobjts.txt stands for the game's objects.txt (h3era.exe 0x5366FB). False without WoG.
static bool readObjectRows(std::vector<std::string>& lines, const char* name = "zaobjts.txt")
{
    TSpreadsheetResource* sheet = ResourceManager::ExpansionSheet(name);
    if (!sheet)
        return false;
    for (int i = 1; i < sheet->GetNumberOfRows(); ++i)
        if (sheet->GetNumberOfColumns(i) && sheet->GetRow(i)[0][0])
            lines.push_back(sheet->GetRow(i)[0]);
    delete sheet;
    return true;
}

// The game loads its placement table at 0x50642D through the same hook
// (0x515038) as the generator. Each property changes every matching
// picture. For instance, the last of two land windmills holds the map ID
// but starts with no recommended terrain. Leaving it unchanged makes the
// first windmill add a duplicate picture when a hive becomes a mill.
static void applyPicture(NewfullMap& map, const CObjectType& picture, unsigned int ordinal)
{
    std::vector<CObjectType>& choices = map.m_objectTypeTemplates[picture.Type];
    // The snow Tree of Knowledge already has the desired row in zobjcts,
    // before the ordinary tree. Keep that order even for identical overrides.
    bool known = false;
    unsigned int i;
    for (i = 0; i < choices.size(); ++i) {
        if (choices[i].Extra != picture.Extra)
            continue;
        known = true;
        if (ordinal) {
            --ordinal;
            continue;
        }
        if (!stricmp(choices[i].ImageName.c_str(), picture.ImageName.c_str())) {
            choices[i] = picture;
            return;
        }
        break;
    }
    // The added banks and warehouses have no Complete template to
    // replace. Also register them for site creation on authored maps.
    const bool expansion = ruleProfile() && (picture.Type == CREATURE_BANK ||
        picture.Type == Warehouse || picture.Type == AbyssPlace);
    if ((known || expansion) && ResourceManager::PointToSpriteResource(picture.ImageName.c_str()))
        choices.insert(choices.begin() + i, picture);
}

// AfterLoadObjects (0x10005563) also supplies templates for linked
// dwellings and banks placed by scripts on authored maps.
void readExtraTemplates(NewfullMap& map)
{
    if (!installed())
        return;
    std::vector<std::string> lines;
    const bool haveTable = readObjectRows(lines, "zobjcts.txt");
    std::vector<ObjectRow> rows;
    if (!addRows(lines, &rows))
        return;
    for (unsigned int i = 0; i < lines.size(); ++i) {
        const ObjectRow& row = rows[i];
        if (!supportedKind(row.type, row.subtype))
            continue;
        const bool extra = (row.type == CREATURE_BANK && addedBank(row.subtype)) ||
            (row.type == CREATURE_GENERATOR_1 && row.subtype >= ERA_CREATURE_GENERATOR_1_TYPE_COUNT) ||
            (row.type == CREATURE_GENERATOR_4 && row.subtype >= CREATURE_GENERATOR_4_TYPE_COUNT);
        // readLandmarks selects the Mirror by the installed Fix Lite files.
        if (!extra && (!haveTable || !row.property ||
                       (row.type == PYRAMID && row.subtype == 66)))
            continue;
        TObjectType object;
        std::istrstream input(lines[i].c_str());
        input >> object;
        if (object.getType() != row.type || object.getExtra() != row.subtype)
            continue;
        if (extra) {
            map.m_objectTypeTemplates[row.type].push_back(CObjectType(object));
        } else {
            unsigned int ordinal = 0;
            for (unsigned int j = 0; j < i; ++j)
                if (rows[j].type == row.type && rows[j].subtype == row.subtype)
                    ++ordinal;
            applyPicture(map, CObjectType(object), ordinal);
        }
    }
}

// Preserve the loaded text rows. Serializing the parsed templates instead
// would change placement masks the game adjusts while reading a picture.
void exportMapObjects(ConfigurationExport& output)
{
    std::vector<std::string> lines;
    if (!prepareMenu() || !readObjectRows(lines))
        return;

    int limits[ADVENTURE_OBJECT_TRAIT_COUNT];
    int i;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i)
        limits[i] = -1;
    ObjectRow row;
    typedef std::pair<int, int> Key;
    typedef std::map<Key, std::vector<std::string> > Pictures;
    Pictures pictures;
    // 0x10027F69 captures the map's object limits before the RMG adds
    // its own templates. Seer huts 83/3 and 83/4 occur only in zaobjts,
    // so the export counts both as mod records. The reverse also occurs
    // for kinds which have settings but no RMG picture.
    std::vector<std::string> places;
    if (!readObjectRows(places, "zobjcts.txt"))
        places = lines;
    for (i = 0; i < places.size(); ++i)
        if (readRow(places[i].c_str(), row) && supportedKind(row.type, row.subtype)) {
            limits[row.type] = max(limits[row.type], row.subtype);
            pictures[Key(row.type, row.subtype)] = std::vector<std::string>();
        }
    if (!addRows(lines))
        return;
    for (i = 0; i < lines.size(); ++i) {
        if (!readRow(lines[i].c_str(), row) || !supportedKind(row.type, row.subtype))
            continue;
        std::vector<std::string>& rows = pictures[Key(row.type, row.subtype)];
        if (std::find(rows.begin(), rows.end(), lines[i]) == rows.end())
            rows.push_back(lines[i]);
    }
    std::map<Key, const GenerationEntry*> settings;
    const std::vector<GenerationEntry>& entries = GenerationSettings::get().entries;
    for (i = 0; i < entries.size(); ++i) {
        const GenerationEntry& entry = entries[i];
        // A Pandora, prison or scroll setting describes one possible
        // content, not the generic map picture. Key tents and guards
        // also have no individual treasure settings in this provider.
        if (entry.kind.m_variant != entry.subtype || entry.kind.m_type == PRISON ||
            entry.kind.m_type == BORDER_TENT || entry.kind.m_type == BORDER_GUARD)
            continue;
        const Key key(entry.kind.m_type, entry.subtype);
        if (!settings.count(key))
            settings[key] = &entry;
    }
    for (Pictures::const_iterator it = pictures.begin(); it != pictures.end(); ++it) {
        const int type = it->first.first;
        output.mapObject(type, it->first.second, limits[type], it->second, settings[it->first]);
    }
}

static bool readPrototypes(std::vector<TObjectType>& prototypes, const GenerationProfileResult& profile)
{
    std::vector<std::string> lines;
    if (!readObjectRows(lines) || !addRows(lines, NULL, &profile))
        return false;
    prototypes.clear();
    prototypes.resize(lines.size());
    for (int i = 0; i < lines.size(); ++i) {
        std::istrstream input(lines[i].c_str());
        input >> prototypes[i];
    }
    return true;
}

// ---------------------------------------------------------------- the treasures

enum { Any = TRmgExtension::AnyVariant, Same = TRmgKindRule::OfGame };

// Zero is a real limit. Reserve Same for a missing setting.
static int configuredLimit(const std::string& key, int fallback)
{
    int value;
    return parseModNumber(findModText(key), value) ? max(value, 0) : fallback;
}

static bool generationProfile(GenerationProfileResult& profile)
{
    const GenerationProfile input = { configuredLimit("RMG.objectGeneration.map", Same),
                                      configuredLimit("RMG.objectGeneration.zone", Same) };
    return !generationEnabled() || queryMenu(input, profile);
}

std::vector<int> declaredVariants(int type)
{
    std::vector<int> variants;
    GenerationProfileResult profile = {0};
    if ((menuRevision() || prepareMenu()) && generationProfile(profile))
        for (int i = 0; i < profile.count; ++i) {
            const GenerationKey& key = profile.definitions[i];
            if (key.kind == type && key.variant >= 0 && key.pictures)
                variants.push_back(key.variant);
        }
    return variants;
}

static bool readHeroes(bool original, const GenerationProfileResult& profile,
                       std::bitset<kNumHeroes>& available)
{
    GenerationHeroes input = {0};
    input.original = original;
    input.campaign = profile.expansionHeroes;
    int id;
    for (id = 0; id < kNumHeroes; ++id) {
        const THeroTraits& traits = akHeroTraits[id];
        input.special[id] = traits.m_special;
        input.classic[id] = traits.m_availableInOriginal;
        input.expansion[id] = traits.m_availableInExpansion;
    }
    GenerationHeroesResult result = {0};
    if (!queryMenu(input, result))
        return false;
    for (id = 0; id < kNumHeroes; ++id)
        available[id] = result.allowed[id] != 0;
    return true;
}

bool generationHeroes(bool original, std::bitset<kNumHeroes>& available)
{
    GenerationProfileResult profile = {0};
    return (menuRevision() || prepareMenu()) && generationProfile(profile) &&
        readHeroes(original, profile, available);
}

// Preserve the distinction between absent fields, a zero limit and a
// request for automatic valuation (-1). The menu has the original raw
// WoG options, before the startup scripts adjust them for a map.
static void readOverrides(GenerationRow& row, int option)
{
    const std::string key = placeKey(row.kind, row.variant) + ".";
    int value;
    GenerationOverrides& fields = row.overrides;
    fields.enabled = parseModNumber(findModText(key + "enabled"), value) ? int(value != 0) : -1;
    fields.mapLimit = configuredLimit(key + "map", Same);
    fields.zoneLimit = configuredLimit(key + "zone", Same);
    fields.value = parseModNumber(findModText(key + "value"), value) ? max(-1, value) : -2;
    fields.hasDensity = parseModNumber(findModText(key + "density"), fields.density);
    // A linked site can participate in the generator without a native
    // feature or a legacy option number. Match its exact attachment.
    if (const Rules::Api* api = Rules::catalogue()) {
        row.optionId = -1;
        row.optionValue = 0;
        if (row.kind == PYRAMID && row.variant > 0)
            for (unsigned i = 0; i < api->triggerCount; ++i) {
                const Rules::Trigger& t = api->triggers[i];
                if (t.source == Rules::Visit && t.scatter && t.object == row.kind && t.subtype == row.variant) {
                    row.optionValue = 1;
                    break;
                }
            }
        return;
    }
    row.optionId = modNumber(key + "optionId", option);
    row.optionValue = menuOption(row.optionId);
}

// The prototype table can contain several pictures of the same subtype.
// Keep only native table references here. Eligibility and valuation belong
// to the profile, including the four creature slots of a Golem Factory.
static void readCreatures(TRmgExtension& extension, const TRmgKind& kind, GenerationRow& row)
{
    if (kind.m_variant < 0)
        return;
    if (kind.m_type == CREATURE_BANK) {
        row.extended = row.pictured && addedBank(kind.m_variant);
        return;
    }
    if (kind.m_type != CREATURE_GENERATOR_1 && kind.m_type != CREATURE_GENERATOR_4)
        return;
    const TCreatureType* units = dwellingCreatures(kind.m_type, kind.m_variant);
    if (!units)
        return;
    const bool single = kind.m_type == CREATURE_GENERATOR_1;
    const int count = single ? 1 : GENERATOR_CREATURE_SLOTS;
    for (int i = 0; i < count; ++i)
        if (units[i] != eCreatureNone)
            row.creatureValues[i] = akCreatureTypeTraits[units[i]].AI_value;
    const int limit = single ? int(ERA_CREATURE_GENERATOR_1_TYPE_COUNT) : int(CREATURE_GENERATOR_4_TYPE_COUNT);
    if (row.pictured && kind.m_variant >= limit) {
        extension.m_extraDwellings[kind] = units;
        row.extended = true;
    }
}

// A type is visited first (-1), then the variants in draw order. A script
// may customize an ordinary game object even when it has no Lang file.
static bool readSettings(TRmgExtension& extension, bool listing, const GenerationProfileResult& profile)
{
    CreatureDefaultsResult roster = {{0}};
    if (!creatureDefaults(roster, true, false))
        return false;
    std::copy(roster.tiers, roster.tiers + kNumCreatureTypes, extension.m_tiers);
    if (!readHeroes(false, profile, extension.m_heroPool))
        return false;
    for (int id = 0; id < ADVENTURE_OBJECT_TRAIT_COUNT; ++id)
        extension.m_blocked[id] = profile.blocked[id] != 0;
    extension.m_treasures.clear();
    extension.m_rules.clear();
    extension.m_typeLimits.clear();
    extension.m_extraDwellings.clear();

    typedef std::map<TRmgKind, int> Candidates;
    Candidates options;
    std::set<TRmgKind> pictures;
    for (int type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        options[TRmgKind(type, Any)] = 0;
    const std::vector<TRmgKind> configured = configuredKinds();
    unsigned i;
    for (i = 0; i < configured.size(); ++i)
        options[configured[i]] = 0;
    for (i = 0; i < extension.m_prototypes.size(); ++i) {
        const TObjectType& object = extension.m_prototypes[i];
        const TRmgKind kind(object.getType(), object.getExtra());
        if (supportedKind(kind.m_type, kind.m_variant)) {
            pictures.insert(kind);
            options[kind] = 0;
        }
    }
    for (int index = 0; index < profile.count; ++index) {
        const GenerationKey& key = profile.definitions[index];
        if (key.variant == Any || supportedKind(key.kind, key.variant))
            options[TRmgKind(key.kind, key.variant)] = key.option;
    }

    std::vector<TRmgKind> last;
    const GenerationValues standard = { true, Same, Same, Same, Same };
    GenerationValues inherited = standard;
    for (Candidates::const_iterator at = options.begin(); at != options.end(); ++at) {
        const TRmgKind& kind = at->first;
        if (kind.m_variant == Any)
            inherited = standard;
        GenerationRow row = {0};
        row.kind = kind.m_type;
        row.variant = kind.m_variant;
        row.pictured = pictures.count(kind) != 0;
        row.listing = listing;
        row.commonMap = profile.mapLimit;
        row.commonZone = profile.zoneLimit;
        row.inherited = inherited;
        readCreatures(extension, kind, row);
        readOverrides(row, at->second);

        GenerationRowResult result = {0};
        if (!queryMenu(row, result))
            return false;
        if (row.variant >= 0) {
            if (result.order == GenerationOrderExtra)
                extension.m_treasures.push_back(kind);
            else if (result.order == GenerationOrderLast)
                last.push_back(kind);
        }
        if (!result.install)
            continue;
        const GenerationValues& values = result.values;
        TRmgKindRule rule = { values.enabled != 0, values.mapLimit, values.zoneLimit,
                              values.value, values.density };
        if (!generationRule(kind, rule))
            return false;
        if (kind.m_variant == Any) {
            inherited = values;
            if (rule.m_mapLimit != Same || rule.m_zoneLimit != Same) {
                const TRmgExtension::TypeLimit limit = { TAdventureObjectType(kind.m_type),
                    rule.m_mapLimit, rule.m_zoneLimit, result.perKind != 0 };
                extension.m_typeLimits.push_back(limit);
            }
        }
        extension.m_rules[kind] = rule;
    }
    extension.m_treasures.insert(extension.m_treasures.end(), last.begin(), last.end());
    return true;
}

static void priceDwelling(const TRmgKind& kind, int value, const TCreatureType* row,
                          const type_random_map_generator& generator, int* prices)
{
    GenerationOffer input = {0};
    input.kind = kind.m_type;
    input.variant = kind.m_variant;
    input.value = value;
    input.towns = generator.get_castle_count();
    int i;
    for (i = 0; i < kNumTownTypes; ++i)
        input.counts[i] = generator.m_primaryTownZoneCountsByAlignment[i];
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
        GenerationResident& unit = input.units[i];
        unit.id = eCreatureNone;
        if (i && kind.m_type == CREATURE_GENERATOR_1)
            continue;
        if (unsigned(row[i]) >= kNumCreatureAndSiegeWeaponTypes)
            continue;
        const TCreatureTypeTraits& creature = akCreatureTypeTraits[row[i]];
        unit.id = row[i];
        unit.town = creature.townType;
        unit.growth = creature.growthRate;
        unit.value = creature.AI_value;
    }
    GenerationOfferResult result = {0};
    if (queryMenu(input, result))
        std::copy(result.prices, result.prices + kNumTownTypes + 1, prices);
}

static bool readSpells(TRmgExtension& extension)
{
    GenerationSpells input = {0};
    int id;
    for (id = 0; id < kNumSpells; ++id) {
        const TSpellTraits& spell = akSpellTraits[id];
        input.levels[id] = spell.m_level;
        input.disabled[id] = (spell.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0;
        input.hasSchool[id] = spell.m_school != const_invalid_school;
    }
    for (int water = 0; water < 2; ++water) {
        input.water = water;
        GenerationSpellsResult result = {{0}};
        if (!queryMenu(input, result))
            return false;
        TRmgExtension::SpellPool& pool = extension.m_spells[water];
        for (int i = 0; i <= TRmgExtension::SpellPool::MaxScrollLevel; ++i)
            pool.scrolls[i].clear();
        for (id = 0; id < kNumSpells; ++id) {
            const int level = result.levels[id];
            pool.levels[id] = level;
            pool.boxes[id] = result.boxes[id] != 0;
            if (result.scrolls[id] && level <= TRmgExtension::SpellPool::MaxScrollLevel)
                pool.scrolls[level].push_back(static_cast<SpellID>(id));
        }
    }
    return true;
}

bool readGeneration(TRmgExtension& extension, bool everything)
{
    GenerationProfileResult profile = {0};
    if ((!menuRevision() && !prepareMenu()) || !generationProfile(profile))
        return false;
    if (!readPrototypes(extension.m_prototypes, profile)) {
        report("random map: WoG's table of objects could not be loaded");
        return false;
    }
    extension.m_priceDwelling = priceDwelling;
    return readSpells(extension) && readSettings(extension, everything, profile);
}

// Keep the generator and the dialog on the same profile. The settings
// file survives a change of scenario, but none of the object pointers do.
static TRmgExtension* s_tables;

void releaseGeneration()
{
    g_rmgExtension = NULL;
    g_rmgOfPlugins = false;
    g_rmgNames = NULL;
    g_rmgDraw = rand;
    g_rmgSeed = srand;
    delete s_tables;
    s_tables = NULL;
    GenerationSettings::release();
}

bool extendGenerator()
{
    static const TRmgNames names = { gColors, gTownTypeNames, modText };
    g_rmgExtension = NULL;
    if (!installed()) {
        releaseGeneration();
        return true;
    }
    if (!prepareMenu())
        return false;
    if (!generationEnabled()) {
        releaseGeneration();
        return true;
    }
    g_rmgOfPlugins = true;
    g_rmgNames = &names;
    g_rmgDraw = mapRoll;
    g_rmgSeed = seedMap;
    if (!s_tables)
        s_tables = new TRmgExtension;
    if (!readGeneration(*s_tables, false))
        return false;
    GenerationSettings::get().apply(*s_tables);
    g_rmgExtension = s_tables;
    return true;
}

} // namespace Era
