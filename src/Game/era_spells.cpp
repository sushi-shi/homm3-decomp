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
#include "era_field_training.h"
#include "era_creatures.h"
#include "era_career.h"
#include "era_skills.h"
#include "era_magic.h"
#include "era_damage.h"
#include "era_strikes.h"
#include "era_rounds.h"
#include "era_landmarks.h"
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
#include "era_setup.h"
#include "advmgr.h"
#include "state.h"
#include "era_options.h"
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
    static const SpellLimits ordinary = {-1, SpellRecipientAny, SpellTrapOrdinary, false, false, false, false, true};
    static const SpellLimits mind = {eArtifactBadgeOfCourage, SpellRecipientAny, SpellTrapOrdinary, false, false, false, false, true};
    static const SpellLimits mine = {-1, SpellRecipientAny, SpellTrapHidden, false, false, false, false, true};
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
            cRandomTavernText[i] = g_rumourText->GetSpreadsheet(i, 0);
    return true;
}

// Table row by spell. The sheet has titles above each part.
//
//     0..9 on the map: 5     10..69 in battles: 8     70..80 of creatures: 11
bool readSpells(const char* name, bool classes, int last)
{
    if (!resourceName(name, ".txt"))
        return false;
    TSpreadsheetResource* sheet = classes ? ResourceManager::ClassTable(name) : ResourceManager::EraScriptsSheet(name);
    if (!sheet)
        return false;
    g_spellTexts.push_back(sheet);
    for (int id = 0; id <= last && id < kNumSpellsAndCreatureEffects; ++id) {
        const int row = id + (id < kNumAdventureSpells ? 5 : id < kNumSpells ? 8 : 11);
        if (row >= sheet->GetNumberOfRows() || sheet->GetNumberOfColumns(row) < 33)
            continue;
        TSpellTraits& t = g_spellTraitsImp[id];
        t.m_name = sheet->GetSpreadsheet(row, 0);
        t.m_abbreviated_name = sheet->GetSpreadsheet(row, 1);
        for (int i = 0; i < 4; ++i)
            t.m_description[i] = sheet->GetSpreadsheet(row, 29 + i);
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

static bool activeTarget(const army& stack)
{
    return stack.IsActive() && stack.armyType != eCreatureArrowTower &&
           combatManager::ValidHex(stack.gridIndex);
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

void snapshotCast(CastContext& cast, const hero* caster, int spell, int power, int mastery)
{
    cast.spell = spell;
    cast.hero = cast.spellSpecialty = cast.elemental = -1;
    cast.power = power;
    cast.mastery = mastery;
    const TSpellTraits& traits = akSpellTraits[spell];
    cast.factor = traits.m_power_factor;
    cast.tier = traits.m_level;
    for (int i = 0; i < 4; ++i)
        cast.effect[i] = traits.m_mastery_bonus[i];
    if (!caster || unsigned(caster->id) >= kNumHeroes)
        return;
    cast.hero = caster->id;
    cast.level = caster->Level;
    cast.mana = caster->mana;
    const THeroSpecificAbility& ability = akHeroSpecificAbilities[caster->id];
    if (ability.m_type == eHeroAbilitySpell && unsigned(ability.m_subject) < kNumSpells)
        cast.spellSpecialty = ability.m_subject;
    for (int k = 0; k < 4; ++k)
        cast.schools[k] = caster->SSLevel[eSecSkillSchoolOfFireMagic + k];
}

struct CastPacket {
    BattleCast input;
    BattleCastResult result, next;
};

CastDelivery::CastDelivery(CastStep step, const combatManager& battle)
    : m_packet(new CastPacket), input(m_packet->input), result(m_packet->result)
{
    memset(m_packet, 0, sizeof *m_packet);
    input.step = step;
    snapshotBattle(input.battle, battle);
    input.hex = input.battle.hex;
    snapshotStack(input.subject, NULL);
    result.creature = -1;
    result.target = -1;
    if (step==CastSetup || step==CastStart || step==CastOpening ||
        step==CastRemember || step==CastRecall)
        for (int side=0; side<2; ++side)
            for (int i=0; i<21; ++i) {
                CastTarget& target = input.targets[side*21+i];
                target.unit = -1;
                if (i >= battle.numArmies[side])
                    continue;
                const army& a = battle.Armies[side][i];
                if (a.armyType==eCreatureNone)
                    continue;
                target.unit = a.armyType;
                target.count = max(0,a.numTroops);
                target.active = activeTarget(a);
                target.speed = a.sMonInfo.speed;
            }
}

CastDelivery::~CastDelivery()
{
    delete m_packet;
}

static bool validMemory(const BattleCast& e,const CastMemory& m)
{
    static const CastMemory empty = {0};
    if (!memcmp(&m,&empty,sizeof empty))
        return true;
    if (e.step==CastRemember) {
        if (!m.maxRounds || m.turns || m.sound[0])
            return false;
    } else if (e.step==CastRecall) {
        if (!m.turns || m.maxRounds || (m.slots & ~e.savedSlots) || !validSample(m.sound,sizeof m.sound))
            return false;
    } else
        return false;
    for (int i=0; i<20; ++i) {
        const int id=m.spells[i];
        if (!id)
            continue;
        // Some enchantments end on a stack action instead of counting
        // down a duration based on the caster's spell power.
        if (id<eSpellFirstCombatSpell ||
            !(akSpellTraits[id].m_flags & (SPELL_FLAG_DURATION|SPELL_FLAG_AI_ENCHANTMENT)))
            return false;
        for (int j=0; j<i; ++j)
            if (m.spells[j]==id)
                return false;
    }
    return true;
}

static bool validTarget(const BattleCast& e,const BattleCastResult& r)
{
    const BattleSpell& strike=r.strike;
    if (r.target<0)
        return !strike.spell && !strike.rank && !strike.power;
    if (e.step!=CastOpening || strike.spell<eSpellFirstCombatSpell || !e.learned[strike.spell])
        return false;
    const int flags=akSpellTraits[strike.spell].m_flags;
    const CastTarget& target=e.targets[(1-e.order.side)*21+r.target];
    return target.active && target.count>0 && (flags & SPELL_FLAG_COMBAT) &&
        (flags & SPELL_FLAG_DAMAGE) && (flags & (SPELL_TARGET_ALWAYS_SINGLE|SPELL_TARGET_AREA));
}

static bool validCastReply(const BattleCast& e, const BattleCastResult& r)
{
    const int step = e.step;
    if (!validTarget(e,r) || !validMemory(e,r.memory))
        return false;
    if (step != CastOffer && (r.charge || r.prompt[0]))
        return false;
    if (step != CastQuantity && step != CastSummon && (r.quantity || r.creature != -1))
        return false;
    if (step != CastObservation && (r.learn || r.lessonPower))
        return false;
    if (step != CastObservation && step != CastSummon && step != CastOffer && step != CastStart && r.notice[0])
        return false;
    if (step != CastSummon && (r.locations || r.summonSound[0]))
        return false;
    if (r.summonSound[0] && (!r.quantity || !validSample(r.summonSound,sizeof r.summonSound)))
        return false;
    const CastBonus& b = r.bonus;
    if (step != CastBoost && (b.attack || b.defense || b.speed || b.morale || b.health || b.damage))
        return false;
    static const CastForce noForce = {0};
    static const SpellGift noGift = {0};
    if (step != CastVisible && memcmp(&r.gift, &noGift, sizeof noGift))
        return false;
    if (step != CastSetup && (r.opening || r.openingRounds || r.openingMastery))
        return false;
    for (int slot=0; slot<21; ++slot)
        if (r.openingTargets[slot] && (!r.opening || !e.targets[e.order.side*21+slot].count))
            return false;
    if (step != CastSetup && step != CastRound && step != CastTurn && memcmp(&r.force, &noForce, sizeof noForce))
        return false;
    if (step == CastSetup || step == CastRound || step == CastTurn) {
        const int school = r.force.weekSchool;
        if (school & (school - 1))
            return false;
        if (r.opening && (!r.openingRounds || e.cast.hero < 0 || r.opening < eSpellFirstCombatSpell ||
            !(akSpellTraits[r.opening].m_flags & SPELL_FLAG_DURATION)))
            return false;
        if (!r.opening && (r.openingRounds || r.openingMastery))
            return false;
    }
    static const SpellPractice noPractice = {{{{0}}}};
    static const CastChange noChange = {0};
    static const CastFinish noFinish = {0};
    if (step != CastStart && step != CastResolve && memcmp(&r.practice, &noPractice, sizeof noPractice))
        return false;
    if (step != CastStart && memcmp(&r.change, &noChange, sizeof noChange))
        return false;
    if (step != CastResolve && memcmp(&r.finish, &noFinish, sizeof noFinish))
        return false;
    if (step == CastOffer)
        return (!r.prompt[0] ? !r.charge : !r.notice[0] && r.charge <= e.cast.mana);
    if (step == CastStart) {
        const CastChange& change = r.change;
        if ((change.originalSprite[0] || change.sprite[0]) &&
            (!resourceName(change.originalSprite,".def") || !resourceName(change.sprite,".def")))
            return false;
        for (int i=0; i<42; ++i)
            if (change.speed[i] && !e.targets[i].count)
                return false;
        return !change.mirror || e.cast.spell == eSpellBacklash;
    }
    if (step == CastResolve) {
        if ((r.finish.arrowWins && !e.order.arrow) || (r.finish.recast && !e.order.spent))
            return false;
        for (int i = 0; i < 4; ++i) {
            BattleCue cue = {{0}};
            strcpy(cue.sound, r.finish.messages[i].sound);
            if (!validCue(cue))
                return false;
        }
    }
    return true;
}

bool CastDelivery::send(const Listener& who)
{
    BattleCastResult& next = m_packet->next;
    next = result;
    if (!emitOne(who, input, next))
        return false;
    if (!validCastReply(input, next)) {
        rejectRequest(who, "invalid response for this casting stage");
        return false;
    }
    result = next;
    return true;
}

bool CastDelivery::collect()
{
    Listener who;
    bool heard = false;
    for (bool more = firstListener(onBattleCast, who); more; more = nextListener(who))
        if (send(who))
            heard = true;
    return heard;
}

bool validQuantity(int spell, int amount, int creature, bool summon)
{
    if (summon)
        return amount > 0 && unitAvailable(creature);
    if (creature != -1)
        return false;
    if (spell == eSpellQuicksand)
        return amount <= COMBAT_GRID_CELLS;
    if (spell == eSpellStoneWall)
        return amount > 0 && amount <= 127;
    return true;
}

static int spellQuantity(const combatManager* battle, const CastContext& cast, int ordinary, int* creature,
                         const hero* summoner = 0)
{
    int amount = ordinary;
    int type = creature ? *creature : -1;
    if (!battle) {
        BattleEstimate e = {{{0}}};
        e.hit.step = SpellQuantity;
        e.cast = cast;
        if (summoner)
            snapshotCastingHero(*summoner, -1, e.leader, e.order);
        BattleEstimateResult r = {0};
        r.quantity = amount;
        r.creature = type;
        if (!estimateBattle(e, r))
            return ordinary;
        amount = r.quantity;
        type = r.creature;
    } else {
        CastDelivery call(CastQuantity, *battle);
        call.input.cast = cast;
        if (summoner) {
            snapshotCastingHero(*summoner, summoner == battle->Heroes[1], call.input.leader, call.input.order);
            call.input.order.boosted = castBoosted();
        }
        Listener who;
        for (bool more = firstListener(onBattleCast, who); more; more = nextListener(who)) {
            BattleCastResult& r = call.result;
            r.quantity = amount;
            r.creature = type;
            if (!call.send(who))
                continue;
            const bool changed = r.quantity != amount || r.creature != type;
            if (changed && !validQuantity(cast.spell, r.quantity, r.creature, creature != NULL)) {
                rejectRequest(who, "invalid spell quantity");
                continue;
            }
            amount = r.quantity;
            type = r.creature;
        }
    }
    if (creature)
        *creature = type;
    return amount;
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
    const int ordinary = asked > 0 ? asked : usual;
    if (!handles(battle ? onBattleCast : onBattleEstimate))
        return ordinary;
    CastContext cast = {0};
    snapshotCast(cast, who, spell, power, level);
    if (battle)
        cast.terrain = boostedSpellSchools(battle->m_magicTerrain);

    // Hero and creature actions can share a caster pointer. Only a hero
    // order supplies the hero's book and the ordinary elemental.
    const hero* summoner = NULL;
    if (who && unsigned(who->id) < kNumHeroes && unsigned(who->hero_class) < kNumHeroClasses &&
        unitAvailable(creature) && (!battle || (battle->giNextAction == COMBAT_ACTION_CAST_SPELL &&
        creature == get_elemental_type(SpellID(spell)) && (who == battle->Heroes[0] || who == battle->Heroes[1])))) {
        summoner = who;
        cast.elemental = creature;
        cast.elementalHp = max(1, akCreatureTypeTraits[creature].hitPoints);
    }
    return spellQuantity(battle, cast, ordinary, &creature, summoner);
}

}
