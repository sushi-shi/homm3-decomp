// ERA_JsonOverrides. The text service can change languages at any time.
// Structural settings belong to the game started with those files.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "adventureobjecttype.h"
#include "advmgr.h"
#include "advmgr_objects.h"
#include "artifact.h"
#include "cmbtmgr.h"
#include "creature_bank.h"
#include "creaturegenerator.h"
#include "creaturetype.h"
#include "era.h"
#include "era_config_export.h"
#include "era_creature_bank.h"
#include "era_object_sounds.h"
#include "era_bank_rewards.h"
#include "era_creatures.h"
#include "era_dwelling_types.h"
#include "era_generation.h"
#include "bridge.h"
#include "era_lang.h"
#include "era_language.h"
#include "era_translation.h"
#include "herotraits.h"
#include "objnames.h"
#include "sskilltraits.h"
#include "text.h"
#include "town.h"

#include <algorithm>
#include <limits.h>
#include <map>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

extern const char* gArtifactEvent[kNumArtifactTypes];
extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];
extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];
extern TSSkillTraits aSecSkillTable[kNumSecSkills];

namespace Era {
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
namespace {

struct Number {
    int initial, configured;
};

typedef std::map<std::string, Number> Changes;
typedef std::vector<const char*> Translations;

struct BankName {
    std::string initial, current;
};

// Objects_CreatureBanksExtender 0x1000C306 and 0x10006FF8 use the
// largest declared subtype. Keep only the additional rows that have data.
struct AddedBank {
    type_creature_bank_traits data;
    BankName name;

    AddedBank()
    {
        data.m_name = gQuickViewText[CREATURE_BANK] ? gQuickViewText[CREATURE_BANK] : "Creature Bank";
        for (int i = 0; i < CREATURE_BANK_LEVEL_COUNT; ++i) {
            type_creature_bank_level& row = data.m_levels[i];
            row.m_guards.Initialize();
            std::fill(row.m_resources, row.m_resources + NUM_RESOURCES, 0);
            row.m_chance = i == 0 ? 100 : 0;
            row.m_upgradeChance = 0;
            row.m_rewardCreature = eCreatureNone;
            row.m_rewardCreatures = 0;
            row.m_treasureArtifacts = row.m_minorArtifacts = row.m_majorArtifacts = row.m_relicArtifacts = 0;
        }
    }

    bool usable() const
    {
        // The last state gets any weight left by its three predecessors.
        // Every possible encounter needs the guard that the game splits.
        int left = 100;
        for (int level = 0; level < CREATURE_BANK_LEVEL_COUNT && left > 0; ++level) {
            const type_creature_bank_level& row = data.m_levels[level];
            if (row.m_chance || level == CREATURE_BANK_LEVEL_COUNT - 1) {
                if (row.m_guards.armies[0] == eCreatureNone || (row.m_rewardCreatures && row.m_rewardCreature == eCreatureNone))
                    return false;
                // The splitter assumes that the initial stacks start
                // at slot zero and that every occupied slot has troops.
                for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
                    const bool occupied = row.m_guards.armies[i] != eCreatureNone;
                    if (occupied != (row.m_guards.numTroops[i] > 0) ||
                        (occupied && i && row.m_guards.armies[i - 1] == eCreatureNone))
                        return false;
                }
            }
            left -= row.m_chance;
        }
        return !data.m_name.empty();
    }
};
typedef std::map<int, AddedBank> AddedBanks;

// Keep only the extra rows. The game's two original tables still own
// the standard populations and the 21 additional WoG dwellings.
struct ExtraDwelling {
    const char* name;
    TCreatureType creatures[GENERATOR_CREATURE_SLOTS];

    ExtraDwelling() : name(NULL)
    {
        std::fill_n(creatures, GENERATOR_CREATURE_SLOTS, eCreatureNone);
    }
};
typedef std::map<int, ExtraDwelling> Dwellings;

struct DwellingTable {
    Dwellings extra;
    std::map<int, DwellingPortrait> portraits;
};

struct Overrides {
    BankName banks[const_expanded_creature_bank_types];
    AddedBanks addedBanks;
    std::map<const char**, Translations> names;
    Changes numbers;
    DwellingTable single, multiple;
    bool enabled;

    Overrides() : enabled(false) {}
};

Overrides& overrides()
{
    static Overrides saved;
    return saved;
}

DwellingTable& dwellingTable(int type)
{
    return type == CREATURE_GENERATOR_1 ? overrides().single : overrides().multiple;
}

int baseDwellings(int type)
{
    return type == CREATURE_GENERATOR_1 ? ERA_CREATURE_GENERATOR_1_TYPE_COUNT : CREATURE_GENERATOR_4_TYPE_COUNT;
}

const ExtraDwelling* extraDwelling(int type, int subtype)
{
    if (!overrides().enabled)
        return NULL;
    const Dwellings& rows = dwellingTable(type).extra;
    const Dwellings::const_iterator at = rows.find(subtype);
    if (at == rows.end() || at->second.creatures[0] == eCreatureNone)
        return NULL;
    return &at->second;
}

// The original consults a second spelling for creature descriptions and
// town dwellings. A spelling in the selected language wins over common text.
const char* lookup(const std::string& key, const std::string& alternate)
{
    if (alternate.empty())
        return findModText(key);
    const char* value = translatedText(key);
    if (!value)
        value = translatedText(alternate);
    if (!value)
        value = findModText(key);
    return value ? value : findModText(alternate);
}

// The export must read today's values, including changes by a script. Walk
// the same slots as the loader, with the same spelling and array indices.
class Tables {
public:
    enum Action { Start, ChangeLanguage, Disable, Export };

    Tables(Action action, ConfigurationExport* output)
        : m_action(action), m_saved(overrides()), m_output(output), m_row(NULL)
    {
        m_changeData = action == Start || (action != Export && m_saved.enabled != (action != Disable));
    }

    void visit()
    {
        artifacts();
        creatures();
        objects();
        banks();
        towns();
        heroes();
        spells();
        skills();
        if (m_action != Export)
            m_saved.enabled = m_action != Disable;
    }

private:
    Action m_action;
    Overrides& m_saved;
    ConfigurationExport* m_output;
    ExportRecord* m_row;
    std::string m_prefix;
    bool m_changeData;

    void row(int category, int id, const std::string& prefix, int objectType = -1)
    {
        if (m_output)
            m_row = &m_output->record(category, id, objectType);
        m_prefix = prefix;
    }

    void text(const std::string& field, const char*& slot, const std::string& alternate = "",
              bool resource = false)
    {
        const std::string key = m_prefix + field;
        if (m_output) {
            m_row->text(key, slot, resource);
            return;
        }
        if (resource && !m_changeData)
            return;

        // A temporary script name belongs to its script. Exchange only the
        // original pointer and translations installed here.
        Translations& ours = m_saved.names[&slot];
        if (ours.empty())
            ours.push_back(slot);
        if (std::find(ours.begin(), ours.end(), slot) == ours.end())
            return;
        const char* value = NULL;
        if (m_action != Disable) {
            if (resource && m_action != Start)
                value = ours.back();
            else
                value = lookup(key, alternate);
        }
        if (value && std::find(ours.begin(), ours.end(), value) == ours.end())
            ours.push_back(value);
        slot = value ? value : ours.front();
    }

    void descriptions(const char** slots, int count)
    {
        if (m_output)
            m_row->descriptions(m_prefix + "description", slots, count);
        else
            for (int i = 0; i < count; ++i)
                text("description." + numberText(i), slots[i]);
    }

    // Only the startup pass reads structural settings. Keep the two values
    // of each changed field so a network game can restore the stock tables.
    int value(const std::string& field, int current, int low, int high)
    {
        const std::string key = m_prefix + field;
        if (m_action == Start) {
            const char* raw = findModText(key);
            if (!raw)
                return current;
            // SpellHandler writes the no-animation sentinel as a DWORD.
            if (field == "animationIndex" && !strcmp(raw, "4294967295"))
                raw = "-1";
            int configured;
            if (!parseModNumber(raw, configured) || configured < low || configured > high) {
                report(("Invalid number for " + key + ": " + raw).c_str());
                return current;
            }
            if (current != configured) {
                Number& change = m_saved.numbers[key];
                change.initial = current;
                change.configured = configured;
            }
            return configured;
        }
        const Changes::const_iterator at = m_saved.numbers.find(key);
        if (at == m_saved.numbers.end())
            return current;
        const Number& change = at->second;
        if (current != change.initial && current != change.configured)
            return current;
        return m_action == Disable ? change.initial : change.configured;
    }

    template<class T>
    void number(const std::string& field, T& slot, int low, int high)
    {
        if (m_output)
            m_row->number(m_prefix + field, int(slot));
        else if (m_changeData)
            slot = static_cast<T>(value(field, int(slot), low, high));
    }

    void flag(const char* field, bool& slot)
    {
        if (m_output)
            m_row->number(m_prefix + field, slot ? 1 : 0);
        else if (m_changeData)
            slot = value(field, slot ? 1 : 0, 0, 1) != 0;
    }

    void numbers(const std::string& field, int* slots, int count, int low, int high)
    {
        if (m_output)
            m_row->numbers(m_prefix + field, slots, count);
        else if (m_changeData)
            for (int i = 0; i < count; ++i)
                slots[i] = value(field + "." + numberText(i), slots[i], low, high);
    }

    void artifacts()
    {
        for (int i = 0; i < kNumArtifactTypes; ++i) {
            row(ExportArtifacts, i, "era.artifacts." + numberText(i) + ".");
            TArtifactTraits& artifact = artifactTable[i];
            text("name", artifact.m_name);
            text("description", artifact.m_description);
            text("event", gArtifactEvent[i]);
            number("cost", artifact.m_cost, 0, INT_MAX);
            number("position", artifact.m_allowableSlotMask, 0, kNumArtifactSlotClasses - 1);
            number("type", artifact.m_class, 0, 31);
            number("comboArtifactId", artifact.m_comboType, -1, kNumCombinationArtifacts - 1);
            number("partOfComboArtifactId", artifact.m_targetCombo, -1, kNumCombinationArtifacts - 1);
            // The port protects empty artifact slots from allocation.
            // Their menu records have the usual zero disabled flag until
            // an override or scenario actually disables them.
            if (m_output && !plugins() && i >= kNumArtifacts && !hasModText(m_prefix + "disabled"))
                m_row->number(m_prefix + "disabled", 0);
            else
                flag("disabled", artifact.m_disabled);
            flag("hasSpell", artifact.m_givesSpells);
        }
    }

    void creatures()
    {
        for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
            TCreatureTypeTraits& creature = creatureTable[i];
            // Adding a name to an absent creature would make it available.
            if (!creature.m_name)
                continue;
            const std::string key = "era.monsters." + numberText(i) + ".";
            row(ExportCreatures, i, key);
            text("name.singular", creature.m_name);
            text("name.plural", creature.m_plural_name);
            text("description", creature.special_ability, key + "name.description");
        }
    }

    TCreatureType unit(const std::string& field, TCreatureType original, int type,
                       bool allowEmpty, bool allowEquipment = false)
    {
        if (m_action != Start || type == original || unitAvailable(type) ||
            (allowEmpty && type == eCreatureNone) ||
            (allowEquipment && (type == eCreatureBallista || type == eCreatureFirstAidTent)))
            return static_cast<TCreatureType>(type);
        const std::string key = m_prefix + field;
        report(("Unavailable creature for " + key).c_str());
        m_saved.numbers.erase(key);
        return original;
    }

    // The DLL exports a full list even for a single creature. Empty
    // defender slots are represented by eCreatureNone, in their own place.
    // 0x10005AC2 accepts -1 to clear a dwelling slot. Keep a first unit
    // for the weekly growth and town bonus routines that require one.
    void units(const std::string& field, TCreatureType* slots, int count, bool needFirst)
    {
        if (!m_output && !m_changeData)
            return;
        std::vector<int> types(count);
        int i;
        for (i = 0; i < count; ++i)
            types[i] = slots[i];
        numbers(field, &types[0], count, eCreatureNone, kNumCreatureAndSiegeWeaponTypes - 1);
        if (!m_changeData)
            return;
        for (i = 0; i < count; ++i)
            slots[i] = unit(field + "." + numberText(i), slots[i], types[i], !needFirst || i != 0);
    }

    void formation(BankFormation& places)
    {
        if (!m_output && !m_changeData)
            return;
        flag("troopPlacement.isBank", places.isBank);
        const BankFormation original = places;
        bool occupied[COMBAT_GRID_CELLS] = {false};
        bool valid = true;
        int side;
        for (side = 0; side < 2; ++side) {
            const std::string key = side ? "troopPlacement.defenders." : "troopPlacement.attackers.";
            for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
                int& hex = side ? places.defenders[i] : places.attackers[i];
                number(key + numberText(i), hex, 0, COMBAT_GRID_CELLS - 1);
                const int column = hex % COMBAT_GRID_ROW_STRIDE;
                if (occupied[hex] || column < COMBAT_GRID_FIRST_PLAYABLE_COLUMN || column > COMBAT_GRID_LAST_PLAYABLE_COLUMN)
                    valid = false;
                occupied[hex] = true;
            }
        }
        // The board has 15 visible columns. The two outside columns and
        // a hex already occupied by either army cannot hold another stack.
        if (m_action == Start && !valid) {
            places = original;
            report(("Invalid army placement for " + m_prefix + "troopPlacement").c_str());
            for (side = 0; side < 2; ++side) {
                const std::string key = side ? "troopPlacement.defenders." : "troopPlacement.attackers.";
                for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
                    m_saved.numbers.erase(m_prefix + key + numberText(i));
            }
        }
    }

    // Objects_CreatureBanksExtender 0x1000368b. Each of the four states
    // contains the guard stacks before the game splits them for combat.
    void state(type_creature_bank_level& level)
    {
        const TCreatureType original = level.m_rewardCreature;
        number("creatureRewardType", level.m_rewardCreature, eCreatureNone, kNumCreatureAndSiegeWeaponTypes - 1);
        if (m_changeData)
            level.m_rewardCreature = unit("creatureRewardType", original, level.m_rewardCreature, true);
        number("creatureRewardCount", level.m_rewardCreatures, 0, SCHAR_MAX);
        number("chance", level.m_chance, 0, 100);
        number("upgrade", level.m_upgradeChance, 0, 100);
        int artifacts[] = { level.m_treasureArtifacts, level.m_minorArtifacts, level.m_majorArtifacts, level.m_relicArtifacts };
        numbers("artifactTypeCounts", artifacts, 4, 0, SCHAR_MAX);
        if (m_changeData) {
            level.m_treasureArtifacts = static_cast<signed char>(artifacts[0]);
            level.m_minorArtifacts = static_cast<signed char>(artifacts[1]);
            level.m_majorArtifacts = static_cast<signed char>(artifacts[2]);
            level.m_relicArtifacts = static_cast<signed char>(artifacts[3]);
        }
        units("guardians.type", level.m_guards.armies, armyGroup::ARMY_GROUP_SLOT_COUNT, false);
        numbers("guardians.count", level.m_guards.numTroops, armyGroup::ARMY_GROUP_SLOT_COUNT, 0, INT_MAX);
        numbers("resources", level.m_resources, NUM_RESOURCES, 0, INT_MAX);
    }

    // A translated name never reruns a generation script. Keep the final
    // edit in the same restoration table as a number from the Lang files.
    // If both edited a slot, the original is still the pre-Lang value.
    void remember(const std::string& field, int before, int after)
    {
        if (before == after)
            return;
        const std::string key = m_prefix + field;
        Changes::iterator found = m_saved.numbers.find(key);
        if (found != m_saved.numbers.end())
            before = found->second.initial;
        if (before == after)
            m_saved.numbers.erase(key);
        else {
            const Number change = { before, after };
            m_saved.numbers[key] = change;
        }
    }

    void rememberState(const type_creature_bank_level& before, const type_creature_bank_level& after)
    {
        remember("creatureRewardType", before.m_rewardCreature, after.m_rewardCreature);
        remember("creatureRewardCount", before.m_rewardCreatures, after.m_rewardCreatures);
        remember("chance", before.m_chance, after.m_chance);
        remember("upgrade", before.m_upgradeChance, after.m_upgradeChance);
        remember("artifactTypeCounts.0", before.m_treasureArtifacts, after.m_treasureArtifacts);
        remember("artifactTypeCounts.1", before.m_minorArtifacts, after.m_minorArtifacts);
        remember("artifactTypeCounts.2", before.m_majorArtifacts, after.m_majorArtifacts);
        remember("artifactTypeCounts.3", before.m_relicArtifacts, after.m_relicArtifacts);
        int i;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            remember("guardians.type." + numberText(i), before.m_guards.armies[i], after.m_guards.armies[i]);
            remember("guardians.count." + numberText(i), before.m_guards.numTroops[i], after.m_guards.numTroops[i]);
        }
        for (i = 0; i < NUM_RESOURCES; ++i)
            remember("resources." + numberText(i), before.m_resources[i], after.m_resources[i]);
    }

    void visitBank(int i, type_creature_bank_traits& bank, BankName& name)
    {
        const int type = bankObject(i);
        const std::string key = placeKey(type, type == CREATURE_BANK ? i : 0) + ".";
        row(ExportBanks, i, key, CREATURE_BANK);
        if (m_output) {
            const char* title = bank.m_name.empty() ? gQuickViewText[CREATURE_BANK] : bank.m_name.c_str();
            m_row->text(key + "name", title ? title : "");
            m_row->objectText(key);
        } else {
            // A bank owns a string, unlike the text pointers in the
            // other tables. Keep its original and last translation.
            if (name.initial.empty() && name.current.empty())
                name.initial = bank.m_name;
            if (bank.m_name == name.initial || bank.m_name == name.current) {
                const char* text = m_action == Disable ? NULL : findModText(key + "name");
                name.current = text ? std::string(text) : name.initial;
                bank.m_name = name.current;
            }
        }
        if (!m_output && !m_changeData)
            return;
        formation(bankFormation(i));
        for (int level = 0; level < CREATURE_BANK_LEVEL_COUNT; ++level) {
            if (m_action == Start)
                loadBankPrizes(i, level);
            m_prefix = key + "states." + numberText(level) + ".";
            if (m_output && bank.m_name.empty()) {
                // The two unused rows have one certain empty outcome.
                type_creature_bank_level blank = bank.m_levels[level];
                blank.m_chance = level == 0 ? 100 : 0;
                blank.m_rewardCreature = eCreatureNone;
                state(blank);
            } else
                state(bank.m_levels[level]);
            if (m_output)
                exportBankPrizes(*m_row, i, level, bank.m_levels[level].m_resources);
        }
        if (m_action == Start) {
            const type_creature_bank_traits prior = bank;
            if (generationBank(i, bank, true))
                for (int j = 0; j < CREATURE_BANK_LEVEL_COUNT; ++j) {
                    m_prefix = key + "states." + numberText(j) + ".";
                    rememberState(prior.m_levels[j], bank.m_levels[j]);
                }
        }
    }

    void banks()
    {
        AddedBanks& extra = m_saved.addedBanks;
        if (m_action == Start) {
            extra.clear();
            const std::vector<std::string> ids = modNames(placeKey(CREATURE_BANK, -1));
            for (unsigned int j = 0; j < ids.size(); ++j) {
                const std::string& id = ids[j];
                if (id.empty() || id.size() > 5 || id.find_first_not_of("0123456789") != std::string::npos)
                    continue;
                const int kind = atoi(id.c_str());
                if (kind > SHRT_MAX || (kind < const_expanded_creature_bank_types && kind != 22 && kind != 23))
                    continue;
                if (!modNames(placeKey(CREATURE_BANK, kind) + ".states").empty())
                    extra.insert(AddedBanks::value_type(kind, AddedBank()));
            }
            const std::vector<int> declared = declaredVariants(CREATURE_BANK);
            for (unsigned index = 0; index < declared.size(); ++index) {
                const int id = declared[index];
                if (id >= const_expanded_creature_bank_types || id == 22 || id == 23)
                    extra.insert(AddedBanks::value_type(id, AddedBank()));
            }
        }
        int count = const_expanded_creature_bank_types;
        // GetExportInfo at 0x10009980 includes the two blank records of
        // the released table unless a mod supplies its own banks there.
        while (m_output && count && bankTraits(count - 1).m_name.empty() && m_saved.banks[count - 1].initial.empty())
            --count;
        for (int i = 0; i < count; ++i) {
            if (extra.count(i))
                continue;
            type_creature_bank_traits& bank = bankTraits(i);
            if (m_output || !bank.m_name.empty() || !m_saved.banks[i].initial.empty())
                visitBank(i, bank, m_saved.banks[i]);
        }
        for (AddedBanks::iterator it = extra.begin(); it != extra.end(); ++it) {
            AddedBank& bank = it->second;
            if (!m_output || (m_saved.enabled && bank.usable()))
                visitBank(it->first, bank.data, bank.name);
        }
    }

    // Structural configuration applies once, after the language files.
    // The chosen portrait and units survive subsequent text changes.
    void configureDwelling(int type, int id, int limit, int frames, TCreatureType* slots, int count)
    {
        m_prefix = placeKey(type, id) + ".";
        GenerationDwelling site = {0};
        site.kind = type;
        site.variant = id;
        site.standard = baseDwellings(type);
        site.limit = limit;
        site.frames = frames;
        site.frame = modNumber(m_prefix + "frame", id);
        site.imageFrame = modNumber(m_prefix + "imageFrame", 0);
        int i;
        for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i)
            site.creatures[i] = i < count ? slots[i] : eCreatureNone;
        GenerationDwellingResult result = {{0}};
        if (!queryMenu(site, result))
            return;
        if (result.frame >= limit) {
            report(("Unavailable portrait for " + m_prefix + "frame").c_str());
            return;
        }
        for (i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
            const int creature = result.creatures[i];
            if (creature == site.creatures[i])
                continue;
            const bool clear = i && creature == eCreatureNone;
            if (i >= count || (!clear && !unitAvailable(creature))) {
                report(("Unavailable creature for " + m_prefix + "creatures." + numberText(i)).c_str());
                return;
            }
        }
        for (i = 0; i < count; ++i) {
            remember("creatures." + numberText(i), slots[i], result.creatures[i]);
            slots[i] = static_cast<TCreatureType>(result.creatures[i]);
        }
        DwellingPortrait& face = dwellingTable(type).portraits[id];
        face.frame = result.frame;
        face.image = findModText(m_prefix + "image");
        face.imageFrame = result.imageFrame;
    }

    // ERA_DwellingsExtender 0x100054F0 and 0x10005750. Object rows
    // above the standard count get their own subtype and creature array.
    // The highest valid subtype is 32767. Avoid allocating the holes.
    void dwellings(int type)
    {
        const int standard = baseDwellings(type);
        const bool single = type == CREATURE_GENERATOR_1;
        const int count = single ? 1 : GENERATOR_CREATURE_SLOTS;
        const std::string alias = single ? "era.dwellings1." : "era.dwellings4.";
        for (int i = 0; i < standard; ++i) {
            row(ExportDwellings, i, placeKey(type, i) + ".", type);
            const char** names = single ? gCreatureGenerator1Names : gCreatureGenerator4Names;
            text("name", names[i], alias + numberText(i));
            units("creatures", single ? &gCreatureGenerator1Types[i] : gCreatureGenerator4Types[i], count, true);
        }
        Dwellings& rows = dwellingTable(type).extra;
        if (m_action == Start) {
            const std::vector<std::string> ids = modNames(placeKey(type, -1));
            for (unsigned int j = 0; j < ids.size(); ++j) {
                const std::string& id = ids[j];
                if (id.empty() || id.size() > 5 || id.find_first_not_of("0123456789") != std::string::npos)
                    continue;
                const int subtype = atoi(id.c_str());
                if (subtype >= standard && subtype <= SHRT_MAX &&
                    hasModText(placeKey(type, subtype) + ".creatures.0"))
                    rows.insert(Dwellings::value_type(subtype, ExtraDwelling()));
            }
            const std::vector<int> declared = declaredVariants(type);
            for (unsigned key = 0; key < declared.size(); ++key)
                if (declared[key] >= standard)
                    rows.insert(Dwellings::value_type(declared[key], ExtraDwelling()));
        }
        for (Dwellings::iterator at = rows.begin(); at != rows.end(); ++at) {
            ExtraDwelling& home = at->second;
            if (m_output && home.creatures[0] == eCreatureNone)
                continue;
            const int id = at->first;
            row(ExportDwellings, id, placeKey(type, id) + ".", type);
            text("name", home.name, alias + numberText(id));
            units("creatures", home.creatures, count, true);
        }
        if (m_action == Start) {
            const int limit = rows.empty() ? standard : rows.rbegin()->first + 1;
            const int frames = modNumber("RMG.settings.dwellings.frames." + numberText(type), standard);
            for (int index = 0; index < standard; ++index)
                configureDwelling(type, index, limit, frames,
                                  single ? &gCreatureGenerator1Types[index] : gCreatureGenerator4Types[index], count);
            for (Dwellings::iterator entry = rows.begin(); entry != rows.end(); ++entry)
                configureDwelling(type, entry->first, limit, frames, entry->second.creatures, count);
        }
    }

    void objects()
    {
        int i;
        for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i) {
            row(ExportObjects, i, "era.objects." + numberText(i));
            text("", gQuickViewText[i]);
            if (!m_output)
                text("", objectNameSlot(i));
        }
        dwellings(CREATURE_GENERATOR_1);
        dwellings(CREATURE_GENERATOR_4);
    }

    // TownHandler::OverrideTownText, 0x1000f0e0. The silo is the last
    // special text row. The blacksmith is in the neutral spreadsheet.
    void towns()
    {
        row(ExportTowns, -1, "era.towns.buildings.");
        int slot;
        for (slot = 0; slot < SPECIAL_BUILDING_ID; ++slot) {
            const std::string key = numberText(slot);
            text(key + ".name", gNeutralBuildingNames[slot]);
            text(key + ".description", cBuildingInfoNeutral[slot]);
        }
        // Neutral comes first in ARRAYTXT and last in BLDGSPEC and
        // DWELLING. Its exported town number is -1. It has no list of
        // town names or blacksmith row.
        for (int i = 0; i <= kNumTownTypes; ++i) {
            const int town = i == kNumTownTypes ? -1 : i;
            const std::string key = "era.towns." + numberText(town) + ".";
            row(ExportTowns, i, key);
            text("name", gTownTypeNames[town + 1]);
            if (i < kNumTownTypes) {
                for (slot = 0; slot < TOWN_NAMES_PER_FACTION; ++slot)
                    text("names." + numberText(slot), gTownNames[i][slot]);
                text("buildings." + numberText(BLACKSMITH_ID) + ".description",
                     cBuildingInfoNeutral[NEUTRAL_BUILDING_NAME_COUNT + i]);
            }
            for (slot = 0; slot < SPECIAL_BUILDING_TEXT_ROWS; ++slot) {
                const int building = slot == SILO_TEXT_ROW ? MARKETPLACE_SILO_ID : SPECIAL_BUILDING_ID + slot;
                const std::string place = "buildings." + numberText(building);
                text(place + ".name", gSpecialBuildingNames[i][slot]);
                text(place + ".description", gBuildingInfoSpecial[i][slot]);
            }
            for (slot = 0; slot < TOWN_DWELLING_SLOTS; ++slot) {
                const std::string place = "buildings." + numberText(DWELLING_0_ID + slot);
                const std::string old = key + "dwellings." + numberText(slot);
                text(place + ".name", gDwellingNames[i][slot], old + ".name");
                text(place + ".description", gDwellingInfo[i][slot], old + ".description");
            }
        }
    }

    void stack(int index, int& low, int& high)
    {
        const std::string key = "creatureAmount." + numberText(index);
        const int beforeLow = low, beforeHigh = high;
        number(key + ".lowAmount", low, 0, INT_MAX);
        number(key + ".highAmount", high, 0, INT_MAX);
        if (m_action == Start && low > high && (beforeLow != low || beforeHigh != high)) {
            report(("Inverted starting army range for " + m_prefix + key).c_str());
            m_saved.numbers.erase(m_prefix + key + ".lowAmount");
            m_saved.numbers.erase(m_prefix + key + ".highAmount");
            low = beforeLow;
            high = beforeHigh;
        }
    }

    void skillRank(const std::string& field, int hero, int index, TSkillMastery& rank)
    {
        if (m_output && !plugins())
            m_row->number(m_prefix + field, pluginSkillRank(hero, index, rank));
        else
            number(field, rank, eMasteryNone, eMasteryExpert);
    }

    void heroes()
    {
        for (int i = 0; i < kNumHeroes; ++i) {
            THeroTraits& traits = g_heroTraitsStorage[i];
            THeroSpecificAbility& specialty = g_heroSpecificAbilitiesImp[i];
            row(ExportHeroes, i, "era.heroes." + numberText(i) + ".");
            text("name", traits.m_name);
            text("specialty.short", specialty.m_shortText);
            text("specialty.full", specialty.m_mediumText);
            text("specialty.description", specialty.m_longText);
            text("biography", gHeroBio[i]);
            text("smallPortrait", traits.m_small_portrait_name, "", true);
            text("largePortrait", traits.m_large_portrait_name, "", true);
            number("isFemale", traits.m_sex, eSexMale, eSexFemale);
            number("race", traits.m_race, eRaceDemon, eRaceVampire);
            number("heroClass", traits.m_class, 0, kNumHeroClasses - 1);
            number("sskills.0.type", traits.m_1stSkill, eSecSkillNone, kNumSecSkills - 1);
            skillRank("sskills.0.level", i, 0, traits.m_1stSkillLevel);
            number("sskills.1.type", traits.m_2ndSkill, eSecSkillNone, kNumSecSkills - 1);
            skillRank("sskills.1.level", i, 1, traits.m_2ndSkillLevel);
            flag("hasSpellbook", traits.m_startsWithSpellbook);
            number("startingSpell", traits.m_startingSpell, eSpellNone, kNumSpells - 1);
            int types[] = { traits.m_1stStack, traits.m_2ndStack, traits.m_3rdStack };
            numbers("armyType", types, 3, eCreatureNone, kNumCreatureAndSiegeWeaponTypes - 1);
            if (m_changeData) {
                // SetRandomHeroArmies always fills the first stack and turns
                // a ballista or first aid tent in the second into equipment.
                traits.m_1stStack = unit("armyType.0", traits.m_1stStack, types[0], false);
                traits.m_2ndStack = unit("armyType.1", traits.m_2ndStack, types[1], true, true);
                traits.m_3rdStack = unit("armyType.2", traits.m_3rdStack, types[2], true);
            }
            stack(0, traits.m_1stStackLow, traits.m_1stStackHigh);
            stack(1, traits.m_2ndStackLow, traits.m_2ndStackHigh);
            stack(2, traits.m_3rdStackLow, traits.m_3rdStackHigh);
            flag("roeHero", traits.m_availableInOriginal);
            flag("expansionHero", traits.m_availableInExpansion);
            flag("campaignHero", traits.m_special);
        }
    }

    void spells()
    {
        for (int i = 0; i < kNumSpellsAndCreatureEffects; ++i) {
            TSpellTraits& spell = g_spellTraitsImp[i];
            row(ExportSpells, i, "era.spells." + numberText(i) + ".");
            text("name", spell.m_name);
            text("shortName", spell.m_abbreviated_name);
            descriptions(spell.m_description, kNumMasteries + 1);
            text("soundName", spell.m_sample, "", true);
            number("type", spell.m_karma, -1, 1);
            if (m_output && spell.m_effect == eSpellEffectNone)
                m_row->data[m_prefix + "animationIndex"] = "4294967295";
            else
                number("animationIndex", spell.m_effect, -1, kNumSpellEffects - 1);
            if (m_output && !plugins())
                m_row->number(m_prefix + "flags", pluginSpellFlags(i, spell.m_flags));
            else
                number("flags", spell.m_flags, 0, INT_MAX);
            number("level", spell.m_level, 0, 5);
            number("school", spell.m_school, 0, eSchoolAll);
            number("spEffect", spell.m_power_factor, INT_MIN, INT_MAX);
            numbers("manaCost", spell.m_manaCost, kNumMasteries + 1, 0, INT_MAX);
            numbers("baseValue", spell.m_mastery_bonus, kNumMasteries + 1, INT_MIN, INT_MAX);
            numbers("chanceToGet", spell.m_townGetsItChance, kNumTownTypes, 0, 100);
            numbers("aiValue", spell.m_AI_value, kNumMasteries + 1, INT_MIN, INT_MAX);
        }
    }

    void skills()
    {
        for (int i = 0; i < kNumSecSkills; ++i) {
            row(ExportSkills, i, "era.secondarySkills." + numberText(i) + ".");
            text("name", aSecSkillTable[i].m_name);
            descriptions(aSecSkillTable[i].m_levelDescriptions, kNumMasteries);
        }
    }
};

}

bool extraBanksLoaded()
{
    return overrides().enabled && !overrides().addedBanks.empty();
}

type_creature_bank_traits* addedBank(int kind)
{
    if (!extraBanksLoaded())
        return NULL;
    AddedBanks& extra = overrides().addedBanks;
    AddedBanks::iterator at = extra.find(kind);
    return at != extra.end() && at->second.usable() ? &at->second.data : NULL;
}

DwellingPortrait dwellingPortrait(int type, int subtype)
{
    if (overrides().enabled) {
        const DwellingTable& table = dwellingTable(type);
        std::map<int, DwellingPortrait>::const_iterator at = table.portraits.find(subtype);
        if (at != table.portraits.end())
            return at->second;
    }
    DwellingPortrait native;
    if (unsigned(subtype) < unsigned(baseDwellings(type)))
        native.frame = subtype;
    return native;
}

int dwellingLimit(int type)
{
    const Dwellings& rows = dwellingTable(type).extra;
    if (!overrides().enabled || rows.empty())
        return baseDwellings(type);
    return rows.rbegin()->first + 1;
}

const TCreatureType* dwellingCreatures(int type, int subtype)
{
    if (type != CREATURE_GENERATOR_1 && type != CREATURE_GENERATOR_4)
        return NULL;
    if (unsigned(subtype) < unsigned(baseDwellings(type)))
        return type == CREATURE_GENERATOR_1 ? &gCreatureGenerator1Types[subtype] : gCreatureGenerator4Types[subtype];
    const ExtraDwelling* extra = extraDwelling(type, subtype);
    return extra ? extra->creatures : NULL;
}

const char* dwellingName(int type, int subtype)
{
    if (type != CREATURE_GENERATOR_1 && type != CREATURE_GENERATOR_4)
        return "";
    if (unsigned(subtype) < unsigned(baseDwellings(type))) {
        const char* name = type == CREATURE_GENERATOR_1 ? gCreatureGenerator1Names[subtype] : gCreatureGenerator4Names[subtype];
        return name ? name : "";
    }
    const ExtraDwelling* extra = extraDwelling(type, subtype);
    if (extra && extra->name)
        return extra->name;
    return gQuickViewText[type] ? gQuickViewText[type] : "";
}

void loadTableOverrides()
{
    if (installed()) {
        Tables(Tables::Start, NULL).visit();
        loadObjectLoops();
    }
}

void translateNames()
{
    if (installed())
        Tables(Tables::ChangeLanguage, NULL).visit();
    else if (overrides().enabled)
        Tables(Tables::Disable, NULL).visit();
}

void exportTables(ConfigurationExport& output)
{
    if (installed())
        Tables(Tables::Export, &output).visit();
}
}
