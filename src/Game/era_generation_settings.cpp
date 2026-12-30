// What may stand on a random map, how many of each kind, its value and its density, as the player
// chose it in the window "Generation Settings". After RMG_CustomizeObjectProperties.era.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "adventureobjecttype.h"
#include "advmgr.h"
#include "advmgr_objects.h"
#include "armygrp.h"
#include "creature_bank.h"
#include "creaturegenerator.h"
#include "misc.h"
#include "text.h"
#include "era.h"
#include "era_abyss.h"
#include "era_creature_bank.h"
#include "era_dwelling_types.h"
#include "era_generation.h"
#include "era_generation_settings.h"
#include "era_lang.h"
#include "era_profile.h"
#include "bridge.h"

#include <stdio.h>
#include <stdlib.h>

namespace Era {

// ---------------------------------------------------------------- the names

static int leastLevel(int variant) { return variant >> LeastLevelShift & LevelMask; }
static int mostLevel(int variant) { return variant >> MostLevelShift & LevelMask; }
static int schoolsOf(int variant) { return variant & eSchoolAll; }

BoxContent boxContent(int variant)
{
    switch (variant & ~RMG_BOX_DETAIL) {
    case RMG_BOX_CREATURES: return CreatureBox;
    case RMG_BOX_EXPERIENCE: return ExperienceBox;
    case RMG_BOX_GOLD: return GoldBox;
    }
    return SpellBox;
}

// Puts the words in the places of %s and %d of a text from the files of the mods.
static std::string formatEntry(const char* place, const std::string& first, const std::string& second,
                               const std::string& third = "", const std::string& fourth = "")
{
    const std::string* const words[] = { &first, &second, &third, &fourth };
    std::string text;
    int used = 0;
    for (const char* at = modText(place); *at; ++at)
        if (*at == '%' && (at[1] == 's' || at[1] == 'd') && used < 4) {
            text += *words[used++];
            ++at;
        } else {
            text += *at;
        }
    return text;
}

static std::string schoolNames(int schools)
{
    static const char* const places[] = {
        "RMG.text.dlg.pandora.school.air", "RMG.text.dlg.pandora.school.fire",
        "RMG.text.dlg.pandora.school.water", "RMG.text.dlg.pandora.school.earth"
    };
    std::string text;
    for (int i = 0; i < kNumSpellSchools; ++i)
        if (schools & 1 << i) {
            if (!text.empty())
                text += modText("RMG.text.dlg.pandora.school.separator");
            text += modText(places[i]);
        }
    return text.empty() ? modText("RMG.text.dlg.pandora.school.unknown") : text;
}

// 0x10030FC0
static std::string boxName(int variant)
{
    const std::string box = placeName(BLACK_BOX, 0);
    const int detail = variant & RMG_BOX_DETAIL;
    const std::string amount = format_string("%d", detail);
    switch (boxContent(variant)) {
    case GoldBox:
        return formatEntry("RMG.text.dlg.pandora.display.gold", box, amount, gResourceNames[GOLD]);
    case ExperienceBox:
        return formatEntry("RMG.text.dlg.pandora.display.experience", box, amount);
    case CreatureBox: {
        const char* creature = akCreatureTypeTraits[detail].m_plural_name;
        return creature && *creature ? formatEntry("RMG.text.dlg.pandora.display.monsters", box, creature)
                                     : formatEntry("RMG.text.dlg.pandora.display.monstersUnknown", box, amount);
    }
    default: break;
    }
    const std::string least = format_string("%d", leastLevel(variant));
    const std::string schools = schoolNames(schoolsOf(variant));
    if (leastLevel(variant) == mostLevel(variant))
        return formatEntry("RMG.text.dlg.pandora.display.magicSingle", box, least, schools);
    return formatEntry("RMG.text.dlg.pandora.display.magicRange", box, least,
                       format_string("%d", mostLevel(variant)), schools);
}

std::string GenerationEntry::name() const
{
    if (kind.m_type == BLACK_BOX)
        return boxName(kind.m_variant);
    if (kind.m_type == PRISON)
        return formatEntry("RMG.text.dlg.prison.display", placeName(PRISON, 0), format_string("%d", kind.m_variant));
    return objectName();
}

// 0x10029C1A asks for the name at 0x10034CB0 by type and subtype alone.
std::string GenerationEntry::objectName() const
{
    const int bank = bankOf(kind.m_type, subtype);
    if (bank >= 0 && !bankTraits(bank).m_name.empty())
        return bankTraits(bank).m_name;
    const char* otherwise = gQuickViewText[kind.m_type];
    if (kind.m_type == CREATURE_GENERATOR_1 || kind.m_type == CREATURE_GENERATOR_4)
        otherwise = dwellingName(kind.m_type, subtype);
    else if (kind.m_type == RESOURCE)
        otherwise = gResourceNames[subtype];
    return placeText(kind.m_type, subtype, "name", otherwise);
}

// 0x10034910, 0x10034A00 for boxes and 0x10034B40 for prisons
std::string GenerationEntry::section() const
{
    const int detail = kind.m_variant & RMG_BOX_DETAIL;
    if (kind.m_type == PRISON)
        return format_string("%d_0_prison.%d_0", PRISON, kind.m_variant);
    if (kind.m_type != BLACK_BOX)
        return format_string("%d_%d_0", kind.m_type, kind.m_variant);
    switch (boxContent(kind.m_variant)) {
    case GoldBox: return format_string("%d_0_gold.%d_0", BLACK_BOX, detail);
    case ExperienceBox: return format_string("%d_0_experience.%d_0", BLACK_BOX, detail);
    case CreatureBox: return format_string("%d_0_monsters.%d_0", BLACK_BOX, detail);
    default:
        return format_string("%d_0_magic.%d.%d.%d_0", BLACK_BOX, leastLevel(detail), mostLevel(detail),
                             schoolsOf(detail));
    }
}

// ---------------------------------------------------------------- the rules

GenerationEntry::GenerationEntry(const TRmgTreasure& treasure)
    : kind(treasure.m_kind), subtype(treasure.m_subtype), number(treasure.m_subtype),
      page(NoPage), typeLimit(treasure.m_mapLimit)
{
    standard.m_enabled = true;
    standard.m_mapLimit = treasure.m_mapLimit;
    standard.m_zoneLimit = treasure.m_zoneLimit;
    standard.m_value = treasure.m_value;
    standard.m_weight = treasure.m_weight;
    // 0x1001F430. The window shows the creature's AI value. During
    // generation ERA_DwellingsExtender uses the chosen value as the
    // basis for weekly growth in this zone (0x1000642D).
    if (kind.m_type == CREATURE_GENERATOR_1) {
        const TCreatureType* creatures = dwellingCreatures(kind.m_type, subtype);
        if (creatures && creatures[0] >= 0)
            standard.m_value = akCreatureTypeTraits[creatures[0]].AI_value;
    }
    chosen = standard;
}

PluginRandom g_generationRandom;

// Any negative number leaves the limit or the price to the game.
void generationRule(TRmgKindRule& rule)
{
    rule.m_enabled = rule.m_enabled && rule.m_mapLimit && rule.m_zoneLimit && rule.m_weight &&
        rule.m_weight >= TRmgKindRule::OfGame;
    rule.m_mapLimit = max(int(TRmgKindRule::OfGame), rule.m_mapLimit);
    rule.m_zoneLimit = max(int(TRmgKindRule::OfGame), rule.m_zoneLimit);
    rule.m_value = max(int(TRmgKindRule::OfGame), rule.m_value);
    rule.m_weight = max(int(TRmgKindRule::OfGame), min(99999, rule.m_weight));
}

TRmgKindRule GenerationEntry::limited(const TRmgKindRule& rule) const
{
    TRmgKindRule result = rule;
    result.m_mapLimit = max(0, min(max(typeLimit, 0), rule.m_mapLimit));
    result.m_zoneLimit = max(0, min(result.m_mapLimit, rule.m_zoneLimit));
    generationRule(result);
    return result;
}

// One or two words of the stream: a factor of 0 leaves the number.
static int randomAmount(int original)
{
    const int base = max(2, original), factor = g_generationRandom.next() % 15;
    if (!factor)
        return base;
    const __int64 raised = __int64(base) * factor >> g_generationRandom.next() % 5;
    return raised > INT_MAX ? INT_MAX : int(raised);
}

TRmgKindRule GenerationEntry::random() const
{
    TRmgKindRule rule = standard;
    rule.m_enabled = g_generationRandom.next() % 2 == 1;
    int word = g_generationRandom.next();
    rule.m_mapLimit = standard.m_mapLimit > 100 ? word % 100 : word % max(standard.m_mapLimit, 2);
    word = g_generationRandom.next();
    rule.m_zoneLimit = standard.m_zoneLimit > 100 ? word % 100 / 2 : word % max(standard.m_zoneLimit, 2);
    rule.m_value = randomAmount(standard.m_value);
    rule.m_weight = randomAmount(standard.m_weight);
    return limited(rule);
}

// The pages of the settings window. Landmarks depend on their subtype.
int GenerationEntry::pageOf(int type, int subtype)
{
    enum { EndOfPage = -1 };
    static const int places[] = {
        BLACK_MARKET, CARTOGRAPHER, CLOVER_FIELD, DEAD_GUY, FAERIE_RING, FOUNTAIN_OF_FORTUNE, FOUNTAIN_OF_YOUTH,
        HILL_FORT, IDOL_OF_FORTUNE, MAGIC_SPRING, MAGIC_WELL, MERC_CAMP, OASIS, OBELISK, OBSERVATORY, PILLAR_OF_FIRE,
        RALLY_FLAG, REFUGEE_CAMP, SANCTUARY, STABLES, TAVERN, TEMPLE, THIEVES_DEN, TRADING_POST, WAGON,
        WAR_MACHINE_FACTORY, WARRIOR_TOMB, WATERING_HOLE, FREELANCERS_GUILD, EndOfPage
    };
    static const int lessons[] = {
        ALTAR_OF_SACRIFICE, ARENA, DEFENSE_TOWER, GARDEN_OF_REVELATION, LIBRARY, MAGIC_SCHOOL, POWER_SCHOOL, SCHOLAR,
        SHRINE1, SHRINE2, SHRINE3, SIREN, TRAINING_GROUNDS, TREE_OF_KNOWLEDGE, UNIVERSITY, WAR_SCHOOL, WITCH_HUT,
        EndOfPage
    };
    static const int income[] = {LEAN_TO, MYSTICAL_GARDEN, WATER_WHEEL, WINDMILL, Warehouse, EndOfPage};
    static const int banks[] = {CREATURE_BANK, DERELICT_SHIP, DRAGON_CITY, SEPULCHER, SHIPWRECK, EndOfPage};
    static const int dwellings[] = {CREATURE_GENERATOR_1, CREATURE_GENERATOR_4, EndOfPage};
    static const int prisons[] = {PRISON, EndOfPage};
    static const int landmarks[] = {PYRAMID, EndOfPage};
    static const int treasure[] = {
        CAMPFIRE, FLOTSAM, RANDOM_RESOURCE, RESOURCE, SEA_CHEST, SHIPWRECK_SURVIVOR, TREASURE_CHEST, EndOfPage
    };
    static const int boxes[] = {BLACK_BOX, EndOfPage};
    static const int* const pages[] = {places, lessons, income, banks, dwellings, prisons, landmarks, treasure, boxes};
    if (type == PYRAMID && !subtype)
        return LearningPage;
    if (type == AbyssPlace)
        return subtype == Colosseum || subtype == Gazebo ? LearningPage : PlacePage;
    for (int page = 0; page < sizeof(pages) / sizeof(*pages); ++page)
        for (const int* kind = pages[page]; *kind >= 0; ++kind)
            if (*kind == type)
                return page;
    return NoPage;
}

static bool same(const TRmgKindRule& one, const TRmgKindRule& other)
{
    return one.m_enabled == other.m_enabled && one.m_mapLimit == other.m_mapLimit &&
        one.m_zoneLimit == other.m_zoneLimit && one.m_value == other.m_value &&
        one.m_weight == other.m_weight;
}

// ---------------------------------------------------------------- the list

static void addPictures(GenerationEntry& entry, const TRmgExtension& mods, int type)
{
    for (int i = 0; i < mods.m_prototypes.size(); ++i) {
        const TObjectType& object = mods.m_prototypes[i];
        if (object.getType() == type && object.getExtra() == entry.subtype)
            entry.pictures.push_back(object);
    }
}

static int findEntry(const std::vector<GenerationEntry>& entries, const TRmgKind& kind)
{
    int i = entries.size();
    while (i-- > 0 && (entries[i].kind < kind || kind < entries[i].kind))
        ;
    return i;
}

// 0x1003E2B0: every kind that the generator and the mods have, whatever the options say, if the
// table of objects has a picture for it.
GenerationSettings::GenerationSettings() : page(PlacePage), alwaysRandom(false)
{
}

void GenerationSettings::populate()
{
    m_editable.reset();
    TRmgExtension mods;
    if (!readGeneration(mods))
        return;
    const std::bitset<ADVENTURE_OBJECT_TRAIT_COUNT> blocked = mods.m_blocked;
    mods.m_blocked.reset();
    std::map<TRmgKind, TRmgKindRule> rules;
    rules.swap(mods.m_rules);
    std::vector<TRmgTreasure> treasures;
    type_random_map_generator::listTreasures(mods, treasures);
    mods.m_rules.swap(rules);
    int boxes = 0, prisons = 0, i;
    for (i = 0; i < treasures.size(); ++i) {
        GenerationEntry entry(treasures[i]);
        // The settings do not reach the seer huts.
        if (entry.kind.m_type == SEER || findEntry(entries, entry.kind) >= 0)
            continue;
        addPictures(entry, mods, entry.kind.m_type);
        // 0x1003E436 appends type 221 after all pictures of type 99,
        // even when the snowy post comes between them in zaobjts.txt.
        if (entry.kind.m_type == TRADING_POST)
            addPictures(entry, mods, TRADING_POST_2);
        if (entry.pictures.empty())
            continue;
        if (entry.kind.m_type == BLACK_BOX)
            entry.number = boxes++;
        else if (entry.kind.m_type == PRISON)
            entry.number = prisons++;
        if (const TRmgKindRule* rule = mods.findRule(entry.kind)) {
            entry.standard.m_enabled = rule->m_enabled;
            if (rule->m_mapLimit != TRmgKindRule::OfGame)
                entry.standard.m_mapLimit = rule->m_mapLimit;
            if (rule->m_zoneLimit != TRmgKindRule::OfGame)
                entry.standard.m_zoneLimit = rule->m_zoneLimit;
            if (rule->m_value != TRmgKindRule::OfGame)
                entry.standard.m_value = rule->m_value;
            if (rule->m_weight != TRmgKindRule::OfGame)
                entry.standard.m_weight = rule->m_weight;
        }
        entry.standard = entry.limited(entry.standard);
        entry.page = GenerationEntry::pageOf(entry.kind.m_type, entry.subtype);
        if (entry.page != NoPage && !blocked[entry.kind.m_type])
            m_editable.set(entry.page);
        entry.chosen = entry.standard;
        entries.push_back(entry);
    }
    if (entries.empty())
        report("random map: no template fits the smallest map, so there are no settings for its objects");
}

GenerationSettings& GenerationSettings::cached()
{
    static GenerationSettings settings;
    return settings;
}

void GenerationSettings::release()
{
    cached() = GenerationSettings();
}

GenerationSettings& GenerationSettings::get()
{
    GenerationSettings& settings = cached();
    if ((menuRevision() || prepareMenu()) && settings.entries.empty()) {
        settings.populate();
        settings.read();
    }
    return settings;
}

int GenerationSettings::openingPage() const
{
    int first = GenerationPages;
    for (unsigned i = 0; i < entries.size(); ++i) {
        const int candidate = entries[i].page;
        if (!editable(candidate))
            continue;
        if (candidate == page)
            return page;
        first = min(first,candidate);
    }
    return first < GenerationPages ? first : NoPage;
}

void GenerationSettings::apply(TRmgExtension& extension) const
{
    for (unsigned int i = 0; i < entries.size(); ++i) {
        const GenerationEntry& entry = entries[i];
        if (!same(entry.chosen, entry.standard))
            extension.m_rules[entry.kind] = entry.chosen;
    }
    if (!alwaysRandom)
        return;

    // At 0x100327FB the plugin walks the nine page lists. Each list has
    // the generator's original insertion order (0x1003E3FA), independent
    // of the sort order in the settings window.
    for (int p = 0; p < GenerationPages; ++p)
        for (unsigned int j = 0; j < entries.size(); ++j) {
            const GenerationEntry& entry = entries[j];
            if (entry.page == p)
                extension.m_rules[entry.kind] = entry.random();
        }
}

// ---------------------------------------------------------------- the file

static const char* const g_dialogSection = "DlgSettings";


// "Runtime/RMG_CustomizeObjectsProperties.ini" of the original, with the same names:
//
//     [DlgSettings]
//     lastPageId=3
//     alwaysRandom=0
//     [16_11_0]               type_variant_0, only what differs from the standard
//     zone=2
//     [6_0_magic.1.5.8_0]     a box with the spells of the levels 1 to 5 of the earth
//     enabled=0
static std::string settingsFile()
{
    return std::string(profileDirectory() ? profileDirectory() : ".") + "\\RMG_CustomizeObjectsProperties.ini";
}

static int readNumber(const std::string& path, const std::string& section, const char* key, int otherwise)
{
    char text[32];
    GetPrivateProfileStringA(section.c_str(), key, "", text, sizeof(text), path.c_str());
    return *text ? atoi(text) : otherwise;
}

void GenerationSettings::read()
{
    const std::string path = settingsFile();
    const bool found = GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
    page = found ? limit(PlacePage, readNumber(path, g_dialogSection, "lastPageId", PlacePage), GenerationPages - 1)
                 : PlacePage;
    alwaysRandom = found && readNumber(path, g_dialogSection, "alwaysRandom", false);
    for (int i = 0; i < entries.size(); ++i) {
        GenerationEntry& entry = entries[i];
        entry.chosen = entry.standard;
        if (!found)
            continue;
        const std::string section = entry.section();
        entry.chosen.m_enabled = readNumber(path, section, "enabled", entry.standard.m_enabled) != 0;
        entry.chosen.m_mapLimit = readNumber(path, section, "map", entry.standard.m_mapLimit);
        entry.chosen.m_zoneLimit = readNumber(path, section, "zone", entry.standard.m_zoneLimit);
        entry.chosen.m_value = readNumber(path, section, "value", entry.standard.m_value);
        entry.chosen.m_weight = readNumber(path, section, "density", entry.standard.m_weight);
        entry.chosen = entry.limited(entry.chosen);
    }
}

static void keep(std::string& lines, const char* key, int value, int standard)
{
    if (value != standard)
        lines += format_string("%s=%d\n", key, value);
}

// The old file stays until the new one is complete.
bool GenerationSettings::save() const
{
    const std::string path = settingsFile(), fresh = path + ".new";
    FILE* file = fopen(fresh.c_str(), "w");
    if (!file)
        return false;
    fprintf(file, "[%s]\nlastPageId=%d\nalwaysRandom=%d\n", g_dialogSection, page, int(alwaysRandom));
    for (int i = 0; i < entries.size(); ++i) {
        const GenerationEntry& entry = entries[i];
        std::string lines;
        keep(lines, "enabled", entry.chosen.m_enabled, entry.standard.m_enabled);
        keep(lines, "map", entry.chosen.m_mapLimit, entry.standard.m_mapLimit);
        keep(lines, "zone", entry.chosen.m_zoneLimit, entry.standard.m_zoneLimit);
        keep(lines, "value", entry.chosen.m_value, entry.standard.m_value);
        keep(lines, "density", entry.chosen.m_weight, entry.standard.m_weight);
        if (!lines.empty())
            fprintf(file, "[%s]\n%s", entry.section().c_str(), lines.c_str());
    }
    bool kept = !ferror(file);
    kept = !fclose(file) && kept;
    kept = kept && MoveFileExA(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!kept)
        remove(fresh.c_str());
    return kept;
}

bool GenerationSettings::savePage() const
{
    return WritePrivateProfileStringA(g_dialogSection, "lastPageId", format_string("%d", page).c_str(),
                                      settingsFile().c_str()) != 0;
}

} // namespace Era
