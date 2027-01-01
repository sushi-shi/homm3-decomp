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
#include "era_language.h"
#include "era_abyss.h"
#include "era_profile.h"
#include "era_rule_host.h"
#include "era_dwelling_types.h"
#include "era_generation.h"
#include "era_sites.h"
#include "era_generation_settings.h"
#include "era_lang.h"
#include "bridge.h"
#include <algorithm>
#include <ctype.h>
#include <limits.h>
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

// ---------------------------------------------------------------- the table of objects

bool generationEnabled()
{
    if (!menuRevision() && !running() && !prepareMenu())
        return false;
    return chosenModule("world_generation") > 0;
}

// A mod's Lang files come before the tables of the pack. Both use the same
// names, RMG.objectGeneration.<type>.<subtype>.value for instance.
static const char* generationText(const std::string& key)
{
    const char* text = findModText(key);
    return text || !generationEnabled() ? text : menuContent(key);
}

static std::vector<std::string> generationNames(const std::string& place)
{
    std::vector<std::string> names = modNames(place);
    if (generationEnabled()) {
        const std::vector<std::string> own = menuContentNames(place);
        for (unsigned int i = 0; i < own.size(); ++i)
            if (std::find(names.begin(), names.end(), own[i]) == names.end())
                names.push_back(own[i]);
    }
    return names;
}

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
    if (type < 0 || type >= ADVENTURE_OBJECT_TRAIT_COUNT || subtype < 0 || subtype > SHRT_MAX)
        return false;
    switch (type) {
    case CREATURE_BANK: return bankOf(type, subtype) >= 0;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4: return dwellingCreatures(type, subtype) != NULL;
    }
    return true;
}

// A type or a subtype can have both rules and pictures.
std::vector<TRmgKind> configuredKinds()
{
    std::vector<TRmgKind> kinds;
    const std::vector<std::string> types = generationNames("RMG.objectGeneration");
    for (unsigned int i = 0; i < types.size(); ++i) {
        const int type = childNumber(types[i]);
        if (type < 0 || type >= ADVENTURE_OBJECT_TRAIT_COUNT)
            continue;
        kinds.push_back(TRmgKind(type, TRmgExtension::AnyVariant));
        const std::vector<std::string> names = generationNames(placeKey(type, TRmgExtension::AnyVariant));
        for (unsigned int j = 0; j < names.size(); ++j) {
            const int subtype = childNumber(names[j]);
            if (supportedKind(type, subtype))
                kinds.push_back(TRmgKind(type, subtype));
        }
    }
    return kinds;
}

// The fields of a row of objects.txt. The recommended grounds and the allowed
// ones have a bit for each terrain but rock.
enum ObjectField {
    Picture, Passable, Entrances, Grounds, Recommended, Kind, Subtype, Category, Underlay,
    ObjectFields
};
enum { GroundCount = eTerrainRock };

// 0x1001FA00. A malformed property must never reach the game's objects.txt
// reader. It assumes nine complete fields and exactly nine terrain bits.
static bool propertyRow(const char* line, std::string& text, bool& disable)
{
    std::istrstream input(line);
    std::string fields[ObjectFields], extra;
    int i;
    for (i = 0; i < ObjectFields; ++i)
        if (!(input >> fields[i]))
            return false;
    if (input >> extra)
        return false;
    if (fields[Picture].size() > 15 || fields[Picture].find_first_of("\\/:") != std::string::npos)
        return false;
    for (i = Passable; i <= Recommended; ++i) {
        const unsigned int size = fields[i].size();
        if (fields[i].find_first_not_of("01") != std::string::npos ||
            (i < Grounds ? size != OBJECT_MASK_CELLS : (size < GroundCount || size > 32)))
            return false;
        if (i >= Grounds)
            fields[i].erase(0, size - GroundCount);
    }
    const int category = childNumber(fields[Category]), underlay = childNumber(fields[Underlay]);
    if (!supportedKind(childNumber(fields[Kind]), childNumber(fields[Subtype])) ||
        category < 0 || category >= kNumSlotCategories || underlay < 0 || underlay > 1)
        return false;
    disable = fields[Recommended] == "000000000";
    text = fields[Picture];
    for (i = Passable; i < ObjectFields; ++i)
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
                if (readRow(line, row) && row.type == PYRAMID && row.subtype == CatalogLandmarkMirror &&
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
    for (int i = 0; i < Recommended && at != std::string::npos; ++i)
        at = line.find_first_not_of(" \t", line.find_first_of(" \t", at));
    if (at != std::string::npos)
        line.replace(at, line.find_first_of(" \t", at) - at, "000000000");
}

// 0x10020850. Replace every row with the same picture, type and subtype.
// The generator draws among the rows of a kind, so preserve their order.
static void addProperties(std::vector<std::string>& lines, std::vector<ObjectRow>& rows,
                          const std::string& name, const TRmgKind* expected = NULL)
{
    const char* line;
    for (int i = 0; (line = generationText(name + ".properties." + numberText(i))) != NULL; ++i) {
        std::string text;
        bool disable;
        ObjectRow own;
        if (!propertyRow(line, text, disable) || !readRow(text.c_str(), own) ||
            (expected && (expected->m_type != own.type || expected->m_variant != own.subtype)))
            continue;
        // The extra terrain and bank packs are optional. A missing DEF
        // must never turn into an object in a newly generated map.
        if (!disable && !ResourceManager::PointToSpriteResource(own.picture))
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

static bool hasPictures(const TRmgKind& kind)
{
    return kind.m_variant >= 0 && generationText(placeKey(kind.m_type, kind.m_variant) + ".properties.0") != NULL;
}

static bool addRows(std::vector<std::string>& lines, std::vector<ObjectRow>* applied = NULL)
{
    if (!menuRevision() && !prepareMenu())
        return false;
    std::vector<ObjectRow> rows(lines.size());
    int i;
    for (i = 0; i < lines.size(); ++i)
        if (!readRow(lines[i].c_str(), rows[i]))
            rows[i].type = rows[i].subtype = -1;
    const std::vector<TRmgKind> kinds = configuredKinds();
    std::set<TRmgKind> pictured;
    for (i = 0; i < kinds.size(); ++i)
        if (hasPictures(kinds[i]))
            pictured.insert(kinds[i]);
    for (std::set<TRmgKind>::const_iterator it = pictured.begin(); it != pictured.end(); ++it)
        addProperties(lines, rows, placeKey(it->m_type, it->m_variant), &*it);
    addProperties(lines, rows, "RMG.wog");
    addProperties(lines, rows, "RMG.wog fix lite");
    const std::vector<std::string> mods = modNames("RMG");
    for (i = 0; i < mods.size(); ++i)
        if (mods[i] != "wog" && mods[i] != "wog fix lite")
            addProperties(lines, rows, "RMG." + mods[i]);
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
            GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES ||
            GetFileAttributesA(("Data\\" + *name).c_str()) != INVALID_FILE_ATTRIBUTES)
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
    const bool expansion = picture.Type == CREATURE_BANK ||
        picture.Type == Warehouse || picture.Type == AbyssPlace;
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
                       (row.type == PYRAMID && row.subtype == CatalogLandmarkMirror)))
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

static bool readPrototypes(std::vector<TObjectType>& prototypes)
{
    std::vector<std::string> lines;
    if (!readObjectRows(lines) || !addRows(lines))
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

std::vector<int> declaredVariants(int type)
{
    std::vector<int> variants;
    if ((menuRevision() || prepareMenu()) && generationEnabled()) {
        const std::vector<std::string> names = menuContentNames(placeKey(type, Any));
        for (unsigned int i = 0; i < names.size(); ++i) {
            const int variant = childNumber(names[i]);
            if (variant >= 0 && menuContent(placeKey(type, variant) + ".properties"))
                variants.push_back(variant);
        }
        std::sort(variants.begin(), variants.end());
    }
    return variants;
}

// Campaign and other special heroes appear only when all heroes may.
static void readHeroes(bool original, std::bitset<kNumHeroes>& available)
{
    const bool special = chosenModule("extension_heroes") > 0 || chosenModule("advanced_classes") > 0;
    for (int id = 0; id < kNumHeroes; ++id) {
        const THeroTraits& hero = akHeroTraits[id];
        available[id] = original ? hero.m_availableInOriginal && (special || !hero.m_special) :
                                   special || (hero.m_availableInExpansion && !hero.m_special);
    }
}

bool generationHeroes(bool original, std::bitset<kNumHeroes>& available)
{
    if ((!menuRevision() && !prepareMenu()) || !generationEnabled())
        return false;
    readHeroes(original, available);
    return true;
}

// What a mod or the pack says about a type or a subtype. Same stands for a
// missing limit, as zero is a real one. A value of -1 asks the generator.
struct KindSettings {
    int enabled, mapLimit, zoneLimit, value, density;
    bool hasValue, hasDensity;
    bool any() const
    {
        return enabled != Same || mapLimit != Same || zoneLimit != Same || hasValue || hasDensity;
    }
};

static KindSettings readKind(const std::string& place, const char* (*text)(const std::string&))
{
    KindSettings s = { Same, Same, Same, 0, 0, false, false };
    int value;
    if (parseModNumber(text(place + ".enabled"), value))
        s.enabled = value != 0;
    if (parseModNumber(text(place + ".map"), value))
        s.mapLimit = max(value, 0);
    if (parseModNumber(text(place + ".zone"), value))
        s.zoneLimit = max(value, 0);
    s.hasValue = parseModNumber(text(place + ".value"), value);
    if (s.hasValue)
        s.value = max(int(Same), value);
    s.hasDensity = parseModNumber(text(place + ".density"), s.density);
    return s;
}

static void applyKind(const KindSettings& s, TRmgKindRule& rule)
{
    if (s.enabled != Same)
        rule.m_enabled = s.enabled != 0;
    if (s.mapLimit != Same)
        rule.m_mapLimit = s.mapLimit;
    if (s.zoneLimit != Same)
        rule.m_zoneLimit = s.zoneLimit;
    if (s.hasValue)
        rule.m_value = s.value;
    if (s.hasDensity)
        rule.m_weight = s.density;
}

static bool dwellingEnabled(int variant)
{
    return !addedDwelling(variant) ||
        chosenModule(eighthLevelDwelling(variant) ? "elite_dwellings" : "wild_dwellings") > 0;
}

// The prototype table can contain several pictures of the same subtype.
// `value` is what the creatures of a dwelling are worth together.
static bool extendedKind(TRmgExtension& extension, const TRmgKind& kind, bool pictured, int& value)
{
    value = 0;
    if (kind.m_variant < 0)
        return false;
    if (kind.m_type == CREATURE_BANK)
        return pictured && addedBank(kind.m_variant);
    if (kind.m_type != CREATURE_GENERATOR_1 && kind.m_type != CREATURE_GENERATOR_4)
        return false;
    const TCreatureType* units = dwellingCreatures(kind.m_type, kind.m_variant);
    if (!units)
        return false;
    const bool single = kind.m_type == CREATURE_GENERATOR_1;
    const int count = single ? 1 : GENERATOR_CREATURE_SLOTS;
    for (int i = 0; i < count; ++i)
        if (units[i] != eCreatureNone)
            value = min(INT_MAX - akCreatureTypeTraits[units[i]].AI_value, value) + akCreatureTypeTraits[units[i]].AI_value;
    const int limit = single ? int(ERA_CREATURE_GENERATOR_1_TYPE_COUNT) : int(CREATURE_GENERATOR_4_TYPE_COUNT);
    if (!pictured || kind.m_variant < limit)
        return false;
    extension.m_extraDwellings[kind] = units;
    return true;
}

// The game draws its own kinds. "Extra" ones get a draw of their own, and
// the scroll of level six comes after all others.
enum DrawOrder { DrawnByGame, DrawnExtra, DrawnLast };

static DrawOrder drawOrder(const TRmgKind& kind, bool pictured, bool extended, const TRmgKindRule& rule)
{
    const std::string place = placeKey(kind.m_type, kind.m_variant);
    if (kind.m_type == CREATURE_GENERATOR_1 && !dwellingEnabled(kind.m_variant))
        return DrawnByGame;
    if (kind.m_type == SPELL_SCROLL && kind.m_variant == TRmgExtension::SpellPool::MaxScrollLevel)
        return DrawnLast;
    if (kind.m_variant < 0 || !pictured)
        return DrawnByGame;
    if (kind.m_type == PYRAMID && kind.m_variant > 0) {
        const char* feature = menuContent(place + ".feature");
        return feature && chosenModule(feature) > 0 ? DrawnExtra : DrawnByGame;
    }
    if (kind.m_type == CREATURE_BANK && wogBank(kind.m_variant))
        return chosenModule("wild_banks") > 0 ? DrawnExtra : DrawnByGame;
    const bool listed = menuContent(place) != NULL &&
        (kind.m_type == CREATURE_BANK || kind.m_type == CREATURE_GENERATOR_4 || kind.m_type == Warehouse ||
         kind.m_type == AbyssPlace || kind.m_type == FREELANCERS_GUILD);
    return listed || (extended && (rule.m_value > 0 || rule.m_weight > 0)) ? DrawnExtra : DrawnByGame;
}

// The settings of a type hold for its subtypes, then come the rows of the
// pack and of the mods for the subtype itself. False to leave the kind to
// the game.
static bool settleKind(const TRmgKind& kind, bool extended, int value, int mapLimit, int zoneLimit,
                       TRmgKindRule& rule, bool& perKind)
{
    const std::string place = placeKey(kind.m_type, kind.m_variant);
    const KindSettings own = readKind(place, findModText);
    const bool configured = kind.m_type != SEER && own.any();
    bool install = configured || extended ||
        (kind.m_variant == Any && (mapLimit != Same || zoneLimit != Same));
    if (menuContent(place)) {
        KindSettings pack = readKind(place, menuContent);
        // A row may only say that the kind exists.
        if (pack.enabled)
            pack.enabled = Same;
        applyKind(pack, rule);
        install = true;
    }
    if (configured)
        applyKind(own, rule);
    perKind = rule.m_zoneLimit >= 0;
    if (rule.m_mapLimit < 0)
        rule.m_mapLimit = mapLimit;
    if (rule.m_zoneLimit < 0)
        rule.m_zoneLimit = zoneLimit;
    if (kind.m_type == CREATURE_GENERATOR_4 && kind.m_variant >= 0 && rule.m_value < 0)
        rule.m_value = value;
    // The game's own dwellings have one draw each, including 80 to 100.
    if (kind.m_type == CREATURE_GENERATOR_1 && !dwellingEnabled(kind.m_variant)) {
        rule.m_enabled = false;
        install = true;
    }
    return install;
}

// A type is visited first (-1), then the variants in draw order. Even an
// ordinary game object may have settings.
static void readSettings(TRmgExtension& extension)
{
    int id;
    for (id = 0; id < kNumCreatureTypes; ++id) {
        const char* tier = menuContent("creatures." + numberText(id) + ".tier");
        extension.m_tiers[id] = tier ? atoi(tier) : akCreatureTypeTraits[id].level;
    }
    readHeroes(false, extension.m_heroPool);
    // RMG_CustomizeObjectProperties.era 2.7.0 puts the list of the generator
    // together again and leaves every prison out (0x10032A6C), whatever its
    // window says about them.
    for (id = 0; id < ADVENTURE_OBJECT_TRAIT_COUNT; ++id)
        extension.m_blocked[id] = id == PRISON;
    extension.m_treasures.clear();
    extension.m_rules.clear();
    extension.m_typeLimits.clear();
    extension.m_extraDwellings.clear();

    std::set<TRmgKind> candidates, pictures;
    for (int type = 0; type < ADVENTURE_OBJECT_TRAIT_COUNT; ++type)
        candidates.insert(TRmgKind(type, Any));
    const std::vector<TRmgKind> configured = configuredKinds();
    unsigned i;
    for (i = 0; i < configured.size(); ++i)
        candidates.insert(configured[i]);
    for (i = 0; i < extension.m_prototypes.size(); ++i) {
        const TObjectType& object = extension.m_prototypes[i];
        const TRmgKind kind(object.getType(), object.getExtra());
        if (supportedKind(kind.m_type, kind.m_variant)) {
            pictures.insert(kind);
            candidates.insert(kind);
        }
    }

    const KindSettings common = readKind("RMG.objectGeneration", findModText);
    std::vector<TRmgKind> last;
    const TRmgKindRule standard = { true, Same, Same, Same, Same };
    TRmgKindRule inherited = standard;
    for (std::set<TRmgKind>::const_iterator at = candidates.begin(); at != candidates.end(); ++at) {
        const TRmgKind& kind = *at;
        if (kind.m_variant == Any)
            inherited = standard;
        const bool pictured = pictures.count(kind) != 0;
        int value;
        const bool extended = extendedKind(extension, kind, pictured, value);
        TRmgKindRule rule = inherited;
        bool perKind;
        const bool install = settleKind(kind, extended, value, common.mapLimit, common.zoneLimit, rule, perKind);
        const DrawOrder order = drawOrder(kind, pictured, extended, rule);
        if (order == DrawnExtra)
            extension.m_treasures.push_back(kind);
        else if (order == DrawnLast)
            last.push_back(kind);
        if (!install)
            continue;
        if (kind.m_variant == Any)
            inherited = rule;
        generationRule(rule);
        if (kind.m_variant == Any && (rule.m_mapLimit != Same || rule.m_zoneLimit != Same)) {
            const TRmgExtension::TypeLimit limit = { TAdventureObjectType(kind.m_type),
                rule.m_mapLimit, rule.m_zoneLimit, perKind };
            extension.m_typeLimits.push_back(limit);
        }
        extension.m_rules[kind] = rule;
    }
    extension.m_treasures.insert(extension.m_treasures.end(), last.begin(), last.end());
}

enum { NotOffered = -1 };   // RMG_TREASURE_NOT_OFFERED of the generator

// The price of a dwelling once all main towns stand. The Conflux and the
// Golem Factory use the mean weekly value over all four slots. The first
// resident decides which zone can take it.
static void priceDwelling(const TRmgKind& kind, int value, const TCreatureType* row,
                          const type_random_map_generator& generator, int* prices)
{
    int i;
    for (i = 0; i <= kNumTownTypes; ++i)
        prices[i] = NotOffered;
    const bool single = kind.m_type == CREATURE_GENERATOR_1;
    if (unsigned(row[0]) >= kNumCreatureAndSiegeWeaponTypes || (single && !dwellingEnabled(kind.m_variant)))
        return;
    const int slots = single ? 1 : GENERATOR_CREATURE_SLOTS;
    const int towns = generator.get_castle_count();
    __int64 total = 0;
    for (i = 0; i < slots; ++i) {
        if (unsigned(row[i]) >= kNumCreatureAndSiegeWeaponTypes)
            continue;
        const TCreatureTypeTraits& unit = akCreatureTypeTraits[row[i]];
        const __int64 price = single && value >= 0 ? value : unit.AI_value;
        __int64 weekly = price * unit.growthRate;
        if (weekly > INT_MAX)
            weekly = INT_MAX;
        total += weekly;
        if (unit.townType >= 0 && towns > 0) {
            const int matching = generator.m_primaryTownZoneCountsByAlignment[unit.townType];
            total += weekly * matching / towns + price * (single ? matching : towns) / 2;
        }
    }
    total /= slots;
    prices[akCreatureTypeTraits[row[0]].townType + 1] = total > INT_MAX ? INT_MAX : int(total);
}

enum { NeverDrawn = TRmgExtension::SpellPool::MaxScrollLevel + 1 };

// Travel spells get a scroll draw of their own, the sixth. Water travel is
// left out of landlocked maps, also from boxes with spells of a school.
static void readSpells(TRmgExtension& extension)
{
    const bool everywhere = !menuContent("spells.only") || menuContent("spells.only.scrolls");
    for (int water = 0; water < 2; ++water) {
        TRmgExtension::SpellPool& pool = extension.m_spells[water];
        int id;
        for (id = 0; id <= TRmgExtension::SpellPool::MaxScrollLevel; ++id)
            pool.scrolls[id].clear();
        for (id = 0; id < kNumSpells; ++id) {
            const TSpellTraits& spell = akSpellTraits[id];
            int level = spell.m_level;
            if (!water && (id == eSpellSummonBoat || id == eSpellSkuttleBoat || id == eSpellWaterWalk))
                level = NeverDrawn;
            else if (id == eSpellFlight || id == eSpellWaterWalk || id == eSpellDimensionWalk || id == eSpellPortal)
                level = TRmgExtension::SpellPool::MaxScrollLevel;
            const bool available = level >= 1 && !(spell.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) &&
                !(everywhere && menuContent("spells.ban." + numberText(id)));
            pool.levels[id] = level;
            pool.boxes[id] = available && level <= MAX_SPELL_LEVEL;
            if (available && spell.m_school != const_invalid_school &&
                level <= TRmgExtension::SpellPool::MaxScrollLevel)
                pool.scrolls[level].push_back(static_cast<SpellID>(id));
        }
    }
}

bool readGeneration(TRmgExtension& extension)
{
    if (!menuRevision() && !prepareMenu())
        return false;
    if (!readPrototypes(extension.m_prototypes)) {
        report("random map: WoG's table of objects could not be loaded");
        return false;
    }
    extension.m_priceDwelling = priceDwelling;
    readSpells(extension);
    readSettings(extension);
    return true;
}

// Keep the generator and the dialog on the same profile. The settings
// file survives a change of scenario, but none of the object pointers do.
static TRmgExtension* s_tables;
static TRmgCatalog s_catalog;

static bool higherCreatureId(const TRmgCreature& a, const TRmgCreature& b)
{
    return a.id > b.id;
}

// Generation precedes Configuring. Only the static declarations are
// available here. Do not apply scenario rules or change the global table.
static bool offerRoster(const Rules::Api& api)
{
    const WanderingPool* pool = api.game->wanderers(api.session);
    if (!pool || std::find(pool->generate, pool->generate + pool->count, true) == pool->generate + pool->count)
        return true;
    if (!pool->replace)
        for (int id = 0; id < kNumCreatureTypes; ++id) {
            TRmgCreature unit = TRmgCreature::original(id);
            if (g_rmgExtension)
                unit.level = g_rmgExtension->m_tiers[id];
            if (unsigned(unit.level) < kNumCreatureLevels && unit.value > 0)
                s_catalog.roster.creatures.push_back(unit);
        }
    for (int i = 0; i < pool->count; ++i) {
        if (!pool->generate[i])
            continue;
        const int id = pool->units[i];
        if (const UnitRow* row = api.game->unit(api.session, id)) {
            TObjectType picture;
            if (!monsterPicture(*row, id, picture))
                return false;
            s_catalog.roster.pictures.push_back(picture);
            TRmgCreature unit = { TCreatureType(id), TTownType(row->faction), row->tier - 1,
                row->value, (row->bandLow + row->bandHigh) / 2 };
            s_catalog.roster.creatures.push_back(unit);
        } else {
            if (!ordinaryUnit(id) || unsigned(akCreatureTypeTraits[id].level) >= kNumCreatureLevels ||
                akCreatureTypeTraits[id].AI_value <= 0) {
                report(("Cannot generate wandering creature " + numberText(id)).c_str());
                return false;
            }
            s_catalog.roster.creatures.push_back(TRmgCreature::original(id));
        }
    }
    std::sort(s_catalog.roster.creatures.begin(), s_catalog.roster.creatures.end(), higherCreatureId);
    return true;
}

static bool offerSite(TAdventureObjectType type, const SiteShape& shape)
{
    if (!shape.weight)
        return true;
    TRmgSite site;
    if (!sitePicture(type, shape, site.picture)) {
        report(("Cannot generate a site with " + std::string(shape.sprite) + ". Check its footprint and mask.").c_str());
        return false;
    }
    const TTerrainMask allowed(shape.terrains);
    site.picture.setTerrainMask(allowed).setRecommendedTerrainMask(allowed);
    site.value = shape.value;
    site.weight = shape.weight;
    site.mapLimit = shape.mapLimit;
    site.zoneLimit = shape.zoneLimit;
    return s_catalog.sites.insert(std::make_pair(TRmgKind(type, shape.id), site)).second;
}

static bool offerCatalog()
{
    s_catalog.clear();
    const Rules::Api* api = Rules::catalogue();
    if (!api)
        return true;
    if (const char* mask = api->game->content(api->session, "randomTowns"))
        s_catalog.towns = atoi(mask);
    if (!offerRoster(*api))
        return false;
    for (unsigned i = 0; ; ++i) {
        const Landmark* place = api->game->landmark(api->session, i);
        if (!place) break;
        if (!offerSite(PYRAMID, place->site))
            return false;
    }
    for (unsigned k = 0; ; ++k) {
        const SiteShape* bank = api->game->bankSite(api->session, k);
        if (!bank) break;
        if (!offerSite(CREATURE_BANK, *bank))
            return false;
    }
    if (s_catalog.towns || !s_catalog.sites.empty() || !s_catalog.roster.creatures.empty())
        g_rmgCatalog = &s_catalog;
    return true;
}

void releaseGeneration()
{
    g_rmgCatalog = NULL;
    s_catalog.clear();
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
    g_rmgCatalog = NULL;
    g_rmgExtension = NULL;
    if (!installed()) {
        releaseGeneration();
        return true;
    }
    if (!prepareMenu())
        return false;
    if (!generationEnabled()) {
        releaseGeneration();
        return offerCatalog();
    }
    g_rmgOfPlugins = true;
    g_rmgNames = &names;
    g_rmgDraw = mapRoll;
    g_rmgSeed = seedMap;
    if (!s_tables)
        s_tables = new TRmgExtension;
    if (!readGeneration(*s_tables))
        return false;
    GenerationSettings::get().apply(*s_tables);
    g_rmgExtension = s_tables;
    return offerCatalog();
}

} // namespace Era
