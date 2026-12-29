// Objects_CreatureBanksExtender.era keeps the additional rewards of each bank
// alongside the game's list. Its state number alone cannot recover a random
// spell after loading, or the prize if a mod has meanwhile changed its files.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "text.h"
#include "kb.h"
#include "events.h"
#include "creature_bank.h"
#include "seerhut.h"
#include "era.h"
#include "era_lang.h"
#include "era_plugin_random.h"
#include "era_dialog.h"
#include "era_skills.h"
#include "era_creature_bank.h"
#include "era_creatures.h"
#include "era_options.h"
#include "bridge.h"
#include "era_bank_rewards.h"
#include "era_config_export.h"
#include "state.h"

#include <algorithm>
#include <limits.h>
#include <map>
#include <stdlib.h>
#include <string.h>

extern const TTextResource* AdventureEventText;

namespace Era {
namespace {

enum { Slots = 4, BankCount = 4096 };
struct SpellChoice {
    int id, schools, levels, flags;
    bool random;
};
struct Prizes {
    const char* picture;
    int artifacts[Slots];
    int bars, experience, points, luck, morale, radius;
    int primary[kNumPrimarySkills];
    SpellChoice spells[Slots];
    bool present;
};
typedef std::map<int, Prizes> PrizeTable;
static PrizeTable g_prizes;

static int amount(const std::string& key, int low = 0, int high = INT_MAX, int fallback = 0)
{
    int n;
    return parseModNumber(findModText(key), n) ? min(high, max(low, n)) : fallback;
}

// 0x10006AE0 takes each spell at most once. A stated ID takes precedence
// over any masks and need not be available in the map's spell pool.
static int drawSpell(const SpellChoice& choice, const int* selected, int count)
{
    if (!choice.random)
        return std::find(selected, selected + count, choice.id) == selected + count ? choice.id : -1;
    int candidates[kNumSpells], total = 0;
    for (int i = 0; i < kNumSpells; ++i) {
        const TSpellTraits& spell = akSpellTraits[i];
        if (!gpGame->m_spellDisabledInfo[i] && !optionBan(i) && (spell.m_school & choice.schools) &&
            unsigned(spell.m_level) < 32 && ((1u << spell.m_level) & choice.levels) &&
            (spell.m_flags & choice.flags) &&
            std::find(selected, selected + count, i) == selected + count)
            candidates[total++] = i;
    }
    if (!total)
        return -1;
    static PluginRandom lottery;
    return candidates[lottery.choose(total)];
}

// 0x1000C610 stores the state, bonuses and four chosen spells by bank index.
// Zero means absent in an ERA save, so both state and spell IDs start at one.
enum PrizeField {
    Chosen, Bars, Experience, Points, Fortune, Spirit, Radius,
    Primary, Spells = Primary + kNumPrimarySkills, Fields = Spells + Slots
};

static int prize(int index, int field)
{
    return unsigned(index) < BankCount && unsigned(field) < Fields ?
        read(BankRewardState, index * 16 + field) : 0;
}

static void keep(int index, int field, int value)
{
    if (unsigned(index) < BankCount && unsigned(field) < Fields)
        store(BankRewardState, index * 16 + field, value);
}

static const Prizes* chosen(const NewmapCell& cell)
{
    const int kind = bankOf(cell.type, cell.objectIndex);
    if (kind < 0)
        return NULL;
    const int row = prize(cell.creature_bank_info.index, Chosen);
    if (row <= 0 || (row - 1) / CREATURE_BANK_LEVEL_COUNT != kind)
        return NULL;
    const PrizeTable::const_iterator at = g_prizes.find(row - 1);
    return at == g_prizes.end() ? NULL : &at->second;
}
}

// 0x100061A0. These keys always begin with 16 and the bank table index,
// including the four banks whose regular data is under its own map type.
void loadBankPrizes(int kind, int state)
{
    if (unsigned(kind) > SHRT_MAX || unsigned(state) >= CREATURE_BANK_LEVEL_COUNT)
        return;
    const std::string key = placeKey(CREATURE_BANK, kind) + ".states." + numberText(state) + ".";
    Prizes& p = g_prizes[kind * CREATURE_BANK_LEVEL_COUNT + state];
    p.picture = findModText(key + "customDef");
    if (p.picture && (!*p.picture || strlen(p.picture) >= 100 || strpbrk(p.picture, ":/\\")))
        p.picture = NULL;
    p.bars = amount(key + "resources.7");
    p.experience = amount(key + "experience");
    p.points = amount(key + "spellPoints", 0, REWARD_MANA_CAP);
    p.luck = amount(key + "luck", -3, 3);
    p.morale = amount(key + "morale", -3, 3);
    p.radius = amount(key + "revealRadius");
    p.present = p.picture || p.bars || p.experience || p.points || p.luck || p.morale || p.radius;
    for (int i = 0; i < Slots; ++i) {
        const std::string at = numberText(i);
        p.artifacts[i] = amount(key + "artifactIds." + at, -1, kNumArtifactTypes - 1, -1);
        p.primary[i] = amount(key + "skills.primary." + at, 0, 255);
        const std::string prefix = key + "spells." + at + ".";
        SpellChoice& spell = p.spells[i];
        spell.id = -1;
        spell.random = false;
        if (parseModNumber(findModText(prefix + "id"), spell.id)) {
            if (unsigned(spell.id) >= kNumSpells)
                spell.id = -1;
        } else {
            const int schools = amount(prefix + "bits.schools", INT_MIN);
            const int levels = amount(prefix + "bits.levels", INT_MIN);
            const int flags = amount(prefix + "bits.flags", INT_MIN);
            spell.random = schools || levels || flags;
            spell.schools = schools ? schools & 15 : 15;
            spell.levels = levels ? levels & 62 : 62;
            spell.flags = flags ? flags : -1;
        }
        if (p.artifacts[i] >= 0 || p.primary[i] || spell.id >= 0 || spell.random)
            p.present = true;
    }
}

static void copyNumber(ExportRecord& row, const std::string& field)
{
    int value;
    if (parseModNumber(findModText(field), value))
        row.number(field, value);
}

// 0x10003D86 copies just the fields the mod supplied, before applying
// gameplay limits. Ordinary banks already have a seven-element array.
// Special banks put their ordinary resources under their own object type.
void exportBankPrizes(ExportRecord& row, int kind, int state, const int* resources)
{
    const std::string key = placeKey(CREATURE_BANK, kind) + ".states." + numberText(state) + ".";
    row.text(key + "customDef", findModText(key + "customDef"), true);
    copyNumber(row, key + "experience");
    copyNumber(row, key + "spellPoints");
    copyNumber(row, key + "luck");
    copyNumber(row, key + "morale");
    copyNumber(row, key + "revealRadius");
    int amounts[NUM_RESOURCES + 1];
    if (parseModNumber(findModText(key + "resources.7"), amounts[NUM_RESOURCES])) {
        if (bankObject(kind) == CREATURE_BANK) {
            std::copy(resources, resources + NUM_RESOURCES, amounts);
            row.numbers(key + "resources", amounts, NUM_RESOURCES + 1);
        } else
            row.number(key + "resources.7", amounts[NUM_RESOURCES]);
    }
    for (int i = 0; i < Slots; ++i) {
        const std::string at = numberText(i);
        copyNumber(row, key + "artifactIds." + at);
        copyNumber(row, key + "skills.primary." + at);
        const std::string spell = key + "spells." + at + ".";
        copyNumber(row, spell + "id");
        copyNumber(row, spell + "bits.schools");
        copyNumber(row, spell + "bits.levels");
        copyNumber(row, spell + "bits.flags");
    }
}

// A bank keeps its rolled state even when a listener replaces the guards
// or scales the treasure. Validate the whole proposal before changing it.
static bool validStock(const BankStockResult& r)
{
    int total = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const Gift& stack = r.guards[i];
        if (stack.unit == eCreatureNone && !stack.count)
            continue;
        if (!unitAvailable(stack.unit) || stack.count <= 0 || total > INT_MAX - stack.count)
            return false;
        total += stack.count;
    }
    return total > 0;
}

static void stockBank(type_creature_bank& bank, int kind, int state)
{
    Listener who;
    if (!firstListener(onBankStock,who))
        return;
    BankStock e = {kind,bankObject(kind),state};
    int i;
    for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i)
        e.available[i] = unitAvailable(i);
    do {
        BankStockResult r = {0};
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            r.guards[i].unit = bank.guards.armies[i];
            r.guards[i].count = bank.guards.numTroops[i];
        }
        std::copy(bank.resources,bank.resources + NUM_RESOURCES,r.resources);
        if (!emitOne(who,e,r) || !r.replace)
            continue;
        if (!validStock(r)) {
            rejectRequest(who,"bank stock requires a valid defending army");
            continue;
        }
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            bank.guards.armies[i] = TCreatureType(r.guards[i].unit);
            bank.guards.numTroops[i] = r.guards[i].count;
        }
        std::copy(r.resources,r.resources + NUM_RESOURCES,bank.resources);
    } while (nextListener(who));
}

void rollBankPrizes(type_creature_bank& bank, int kind, int state, int index)
{
    if (unsigned(kind) > SHRT_MAX || unsigned(state) >= CREATURE_BANK_LEVEL_COUNT ||
        bankOf(CREATURE_BANK, kind) < 0)
        return;
    stockBank(bank,kind,state);
    if (unsigned(index) >= BankCount)
        return;
    const int row = kind * CREATURE_BANK_LEVEL_COUNT + state;
    const PrizeTable::const_iterator at = g_prizes.find(row);
    if (at == g_prizes.end() || !at->second.present) {
        if (prize(index, Chosen))
            for (int field = 0; field < Fields; ++field)
                keep(index, field, 0);
        return;
    }
    if (!installed())
        return;
    const Prizes& p = at->second;
    keep(index, Chosen, 1 + row);
    keep(index, Bars, p.bars);
    keep(index, Experience, p.experience);
    keep(index, Points, p.points);
    keep(index, Fortune, p.luck);
    keep(index, Spirit, p.morale);
    keep(index, Radius, p.radius);
    int selected[Slots], count = 0;
    for (int i = 0; i < Slots; ++i) {
        // 0x1000B490 adds these before the ordinary draws by artifact class.
        if (p.artifacts[i] >= 0)
            bank.artifacts.push_back(TArtifact(p.artifacts[i]));
        keep(index, Primary + i, p.primary[i]);
        const int id = drawSpell(p.spells[i], selected, count);
        if (id >= 0)
            selected[count++] = id;
    }
    for (int slot = 0; slot < Slots; ++slot)
        keep(index, Spells + slot, slot < count ? 1 + selected[slot] : 0);
}

const char* bankPicture(const NewmapCell& cell)
{
    const Prizes* p = chosen(cell);
    return p && p->picture && installed() ? p->picture : NULL;
}

// 0x1000B940 asks ConvertObject for a private copy of the object type.
// Another bank using the same map template can have rolled a different state.
void updateBankPicture(NewmapCell& cell)
{
    const char* picture = bankPicture(cell);
    const int object = cell.object_type_index;
    if (!picture || !cell.is_trigger || unsigned(object) >= gpGame->worldMap.Objects.size())
        return;
    const unsigned id = gpGame->worldMap.Objects[object].TypeID;
    if (id < gpGame->worldMap.ObjectTypes.size() &&
        gpGame->worldMap.ObjectTypes[id].ImageName != picture &&
        ResourceManager::PointToSpriteResource(picture))
        gpGame->ConvertObject(&cell);
}

// 0x1000AA30. The award after a won combat uses the hero's Learning and
// Wisdom as they stood before the primary skill bonuses.
BankPrizes::BankPrizes(hero& who, const NewmapCell& cell, const type_point& point)
    : m_bars(0), m_experience(0), m_points(0), m_luck(0), m_morale(0), m_count(0)
{
    memset(m_primary, 0, sizeof(m_primary));
    if (cell.creature_bank_info.empty || !chosen(cell) || !installed())
        return;
    const int index = cell.creature_bank_info.index;
    // Objects_CreatureBanksExtender 0x1000AAC9 checks EnableMithrill
    // (UN:B0 at wog-erm.cpp 2081), which any of 36, 149, 170 or 171 sets.
    if (hasMithril())
        m_bars = max(0, prize(index, Bars));
    const int reward = prize(index, Experience);
    if (reward > 0) {
        const float earned = reward * who.GetExperienceBonusFactor();
        m_experience = earned >= float(INT_MAX) ? INT_MAX : int(earned);
        who.GiveExperience(m_experience, DEFER_LEVEL_CHECK);
    }
    if (unsigned(who.mana) < REWARD_MANA_CAP) {
        m_points = min(REWARD_MANA_CAP - who.mana, max(0, prize(index, Points)));
        who.mana += m_points;
    }
    m_luck = max(-3, min(3, prize(index, Fortune)));
    m_morale = max(-3, min(3, prize(index, Spirit)));
    who.moraleBonus += m_morale;
    who.luckBonus += m_luck;
    if (who.IsWieldingArtifact(eArtifactSpellbook)) {
        const int level = who.SSLevel[eSecSkillWisdom] + MAX_SPELL_LEVEL_WITHOUT_WISDOM;
        for (int i = 0; i < Slots; ++i) {
            const int id = prize(index, Spells + i);
            if (id > 0 && id <= kNumSpells && !who.is_in_spellbook(SpellID(id - 1)) &&
                akSpellTraits[id - 1].m_level <= level) {
                who.AddSpell(id - 1);
                m_learned[m_count++] = id - 1;
            }
        }
    }
    for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
        m_primary[skill] = max(0, min(255, prize(index, Primary + skill)));
        const int old = unsigned(who.GetStoredPrimarySkill(skill)) & 255;
        who.SetPrimarySkill(skill, min(252, old + m_primary[skill]));
    }
    const int radius = prize(index, Radius);
    if (radius > 0)
        gpGame->SetVisibility(point.x, point.y, point.z, who.playerOwner, min(radius, MAP_WIDTH + MAP_HEIGHT), false);
}

void BankPrizes::giveBars(int player) const
{
    if (m_bars > 0 && unsigned(player) < kNumPlayers) {
        const int held = read(Mithril, player);
        store(Mithril, player, min(held, INT_MAX - m_bars) + m_bars);
    }
}

// 0x1000AD60 borrows the game's Pandora's Box messages. The spell picture
// list contains only the spells the hero actually managed to learn.
void BankPrizes::describe(const hero& who, std::string& message, std::vector<type_dialog_resource>& pictures) const
{
    std::string note;
    if (m_experience)
        addPicture(pictures, RES_EXPERIENCE, m_experience);
    bool gained = m_experience != 0;
    for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
        if (m_primary[skill]) {
            gained = true;
            addPicture(pictures, RES_PRIMARY_SKILL_ATTACK + skill, (signed char)m_primary[skill]);
        }
    }
    if (gained)
        note += " " + fillText((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_REWARD_FORMAT], who.name);
    if (m_points) {
        addPicture(pictures, RES_MANA, m_points);
        note += " " + fillText((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT], who.name);
    }
    if (m_luck) {
        addPicture(pictures, m_luck < 0 ? RES_BAD_LUCK : RES_GOOD_LUCK, abs(m_luck));
        note += " " + fillText((*AdventureEventText)[m_luck < 0 ?
            ADV_EVENT_TEXT_BLACK_BOX_LOSE_LUCK_FORMAT : ADV_EVENT_TEXT_BLACK_BOX_GAIN_LUCK_FORMAT], who.name);
    }
    if (m_morale) {
        addPicture(pictures, m_morale < 0 ? RES_BAD_MORALE : RES_GOOD_MORALE, abs(m_morale));
        note += " " + fillText((*AdventureEventText)[m_morale < 0 ?
            ADV_EVENT_TEXT_BLACK_BOX_LOSE_MORALE_FORMAT : ADV_EVENT_TEXT_BLACK_BOX_GAIN_MORALE_FORMAT], who.name);
    }
    if (m_count) {
        for (int i = 0; i < m_count; ++i)
            addPicture(pictures, RES_SPELL, m_learned[i]);
        note += " " + fillText((*AdventureEventText)[m_count > 1 ?
            ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELLS_FORMAT : ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELL_FORMAT], who.name);
    }
    if (!note.empty() && !message.empty())
        message += "\n" + note;
}
}
