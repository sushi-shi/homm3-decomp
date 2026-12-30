#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "netgame.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "spells.h"
#include "spelldefs.h"
#include "dialogbox.h"
#include "kb.h"
#include "message.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_calendar.h"
#include "era_gear.h"
#include "era_arcana.h"
#include "era_creatures.h"
#include "era_skills.h"
#include "era_magic.h"
#include "soundmgr.h"
#include "era_cells.h"
#include "mapcell.h"
#include "text.h"
#include "army.h"
#include "cmbtmgr.h"
#include "expansion.h"
#include "textresource.h"
#include "bridge.h"
#include "era_hooks.h"
#include "advmgr.h"
#include "state.h"
#include <limits.h>

#include <string.h>
#include <string>
#include <vector>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];
extern const char* cRandomTavernText[RANDOM_TAVERN_RUMOUR_COUNT];

namespace Era {
bool spellVisible(const hero& who, int spell, bool adventure)
{
    return unsigned(spell)<kNumSpells && who.SpellIsAvailable(spell) &&
           (adventure || spellPermitted(&who,spell));
}

// Spellbook, quick casts and the pending order use the same live cost. The
// underlying price includes both the caster's army and the opposing Pegasi.
SpellQuote spellQuote(const hero& who, int spell, const armyGroup* enemy, int terrain, bool adventure)
{
    SpellQuote quote={0};
    if (unsigned(spell)>=kNumSpells)
        return quote;
    quote.available=spellVisible(who,spell,adventure);
    const int cost=who.GetManaCost(SpellID(spell),enemy,TSpecialTerrainType(terrain));
    quote.cost=cost;
    quote.affordable=who.mana>=cost;
    if (!adventure)
        return quote;
    quote.cost=spellCost(who,spell,cost);
    quote.affordable=who.mana>=quote.cost;
    return quote;
}

static std::string s_scrolls[kNumSpells];
static SpellLimits s_limits[kNumSpellsAndCreatureEffects];
static TSpellTraits* g_spells;

// The game's own restrictions. Creature effects have their own rows even
// when they cannot appear in a hero's spellbook.
static const SpellLimits& ordinaryLimits(int spell)
{
    static const SpellLimits ordinary = {eArtifactNone, SpellRecipientAny, SpellTrapOrdinary, false, false, false, false, true};
    static const SpellLimits mind = {eArtifactBadgeOfCourage, SpellRecipientAny, SpellTrapOrdinary, false, false, false, false, true};
    static const SpellLimits mine = {eArtifactNone, SpellRecipientAny, SpellTrapHidden, false, false, false, false, true};
    if (spell == eSpellLandMine)
        return mine;
    return unsigned(spell)<kNumSpellsAndCreatureEffects && IsMindSpell(spell) ? mind : ordinary;
}

const SpellLimits& spellLimits(int spell)
{
    return g_spells && unsigned(spell)<kNumSpellsAndCreatureEffects
        ? s_limits[spell] : ordinaryLimits(spell);
}

SpellLimits* changeLimits(int spell)
{
    return beingConfigured() && g_spells && unsigned(spell)<kNumSpellsAndCreatureEffects ? &s_limits[spell] : NULL;
}

bool canLayTrap(int spell,bool enemyNative)
{
    return !enemyNative || spellLimits(spell).trap!=SpellTrapHidden;
}

bool acceptsSpellTarget(int spell,unsigned attributes)
{
    switch (spellLimits(spell).recipient) {
    case SpellRecipientLiving:    return (attributes & creatureAlive)!=0;
    case SpellRecipientUndead:    return (attributes & creatureUndead)!=0;
    case SpellRecipientNonliving: return (attributes & creatureAlive)==0;
    default:                      return true;
    }
}

bool spellWard(int spell,const hero* defender)
{
    const int artifact=spellLimits(spell).ward;
    return defender && unsigned(artifact)<kNumArtifactTypes &&
           defender->IsWieldingArtifact(TArtifact(artifact));
}

bool recast(const hero* who,int spell)
{
    return who && unsigned(spell)<kNumSpells && spellLimits(spell).renews &&
           (akSpellTraits[spell].m_flags & SPELL_FLAG_DURATION);
}

const char* scrollNote(int spell)
{
    return unsigned(spell) < kNumSpells ? s_scrolls[spell].c_str() : "";
}

void writeScroll(int spell, const char* text)
{
    if (unsigned(spell) < kNumSpells)
        s_scrolls[spell] = text;
}

// The table points into these texts until the scenario is over.
static std::vector<TSpreadsheetResource*> g_spellTexts;
static const char* g_rumours[RANDOM_TAVERN_RUMOUR_COUNT];
static TSpreadsheetResource* g_rumourText;

// A mounted resource has a single leaf name and the expected format.
static bool resourceName(const char* name,const char* extension)
{
    const size_t n = strspn(name,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
    return n && !stricmp(name+n,extension);
}

enum { RumourColumn = 0 };

bool readRumours(const char* sheet)
{
    if (g_rumourText || !resourceName(sheet, ".txt"))
        return false;
    g_rumourText = ResourceManager::ClassTable(sheet);
    if (!g_rumourText)
        return false;
    memcpy(g_rumours, cRandomTavernText, sizeof(g_rumours));
    for (int i = 0; i < RANDOM_TAVERN_RUMOUR_COUNT && i < g_rumourText->GetNumberOfRows(); ++i)
        if (g_rumourText->GetNumberOfColumns(i))
            cRandomTavernText[i] = g_rumourText->GetSpreadsheet(i, RumourColumn);
    return true;
}

// Table row by spell. The sheet has titles above each part.
//
//     0..9 on the map: 5     10..69 in battles: 8     70..80 of creatures: 11
enum { MapSpellsRow = 5, BattleSpellsRow = 8, EffectsRow = 11 };
// The descriptions for the four ranks are the last of the columns.
enum { NameColumn, ShortNameColumn, TextColumn = 29, SpellColumns = TextColumn + kNumMasteries + 1 };

bool readSpells(const char* name, bool classes, int last)
{
    if (!resourceName(name, ".txt"))
        return false;
    TSpreadsheetResource* sheet = classes ? ResourceManager::ClassTable(name) : ResourceManager::EraScriptsSheet(name);
    if (!sheet)
        return false;
    g_spellTexts.push_back(sheet);
    for (int id = 0; id <= last && id < kNumSpellsAndCreatureEffects; ++id) {
        const int row = id + (id < kNumAdventureSpells ? MapSpellsRow : id < kNumSpells ? BattleSpellsRow : EffectsRow);
        if (row >= sheet->GetNumberOfRows() || sheet->GetNumberOfColumns(row) < SpellColumns)
            continue;
        TSpellTraits& t = g_spellTraitsImp[id];
        t.m_name = sheet->GetSpreadsheet(row, NameColumn);
        t.m_abbreviated_name = sheet->GetSpreadsheet(row, ShortNameColumn);
        for (int i = 0; i < kNumMasteries + 1; ++i)
            t.m_description[i] = sheet->GetSpreadsheet(row, TextColumn + i);
    }
    return true;
}

void restoreSpells()
{
    for (int spell = 0; spell < kNumSpells; ++spell)
        s_scrolls[spell].erase();
    if (g_rumourText) {
        memcpy(cRandomTavernText, g_rumours, sizeof(g_rumours));
        delete g_rumourText;
        g_rumourText = NULL;
    }
    if (g_spells) {
        memcpy(g_spellTraitsImp, g_spells, sizeof(g_spellTraitsImp));
        delete[] g_spells;
        g_spells = NULL;
    }
    for (unsigned i = 0; i < g_spellTexts.size(); ++i)
        delete g_spellTexts[i];
    g_spellTexts.clear();
}

void keepSpellTable()
{
    g_spells = new TSpellTraits[kNumSpellsAndCreatureEffects];
    memcpy(g_spells, g_spellTraitsImp, sizeof(g_spellTraitsImp));
    for (int spell = 0; spell < kNumSpellsAndCreatureEffects; ++spell)
        s_limits[spell] = ordinaryLimits(spell);
}

bool reflectsSpell(const army* target, int spell, int side)
{
    return target && target->IsActive() && !target->Is(creatureDead) &&
        target->get_owning_side() != side && spell != eSpellDispel;
}

static Cast* g_cast;

Cast::Cast(const hero* who, int spell) : m_who(who), m_spell(spell), m_previous(g_cast)
{
    g_cast = this;
}

Cast::~Cast()
{
    g_cast = m_previous;
}

bool Cast::active(int spell)
{
    return g_cast && g_cast->m_spell == spell;
}

const hero* Cast::source()
{
    return g_cast ? g_cast->m_who : NULL;
}

int Cast::present()
{
    return g_cast ? g_cast->m_spell : eSpellNone;
}

int elemental(const hero* who, int spell, int power, int level, int& creature, const combatManager* battle)
{
    if (unsigned(level) > eMasteryExpert || spell < eSpellSummonFireElemental || spell > eSpellSummonAirElemental)
        return 0;
    // Only a hero's own cast counts as an order, not that of an artifact.
    const bool ordered = !battle || battle->giNextAction == COMBAT_ACTION_CAST_SPELL;
    const int chosen = spellExtent(SpellNumberCreature, who, spell, creature, creature, power, level, ordered);
    if (unitAvailable(chosen))
        creature = chosen;
    const int usual = akSpellTraits[spell].m_mastery_bonus[level] * power;
    const int asked = spellExtent(SpellNumberQuantity, who, spell, usual, creature, power, level, ordered);
    return asked > 0 ? asked : usual;
}

}
