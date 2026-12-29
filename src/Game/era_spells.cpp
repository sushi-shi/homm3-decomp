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
#include "era_ranks.h"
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
#include "era_setup.h"
#include "advmgr.h"
#include "state.h"
#include "era_options.h"
#include <limits.h>

#include <string.h>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];
extern const char* cRandomTavernText[RANDOM_TAVERN_RUMOUR_COUNT];

namespace Era {
// 35 wog stores a rune at PO (the trigger square). The first 48 have
// their own visit slots, also used as keys in older scenario saves.
// Extended Object Limits reuses those slots for visits, never for PO.
static int extraRuneKey(const NewmapCell* cell)
{
    return MAX_OBELISKS_ON_MAP + int(cell - gpGame->worldMap.cell(0, 0, 0));
}

int siteSpell(const NewmapCell* cell)
{
    if (cell->type != OBELISK || unsigned(cell->extraInfo) >= sizeof(gpGame->obeliskPool))
        return 0;
    const int extra = read(RuneSpell, extraRuneKey(cell));
    const int spell = extra ? extra : read(RuneSpell, cell->extraInfo);
    return spell > 0 && spell < kNumAdventureSpells && !gpGame->m_spellDisabledInfo[spell] &&
           !optionBan(spell) ? spell : 0;
}

void assignSiteSpells()
{
    const SiteScan scan(SiteStageSeed);
    if (!scan.selected(OBELISK))
        return;
    MapSite e = {0};
    e.stage = SiteStageSeed;
    e.width = MAP_WIDTH;
    e.levels = gpGame->GetNumMapLevels();
    // 35 wog:29 uses WOG_CHECK_SPELL_BAN even with guild bans off.
    for (int i = 0; i < kNumAdventureSpells; ++i)
        e.allowed[i] = !gpGame->m_spellDisabledInfo[i] && !optionBan(i);
    // The !# instruction runs before RandomizeEvents numbers the obelisks
    // in the same row order as UN:U. At this point extraInfo is unset.
    int ordinal = 0;
    type_point at(-1,0,0);
    while (NewmapCell* cell = nextObject(OBELISK,-1,at)) {
        e.object = cell->type;
        e.subtype = cell->objectIndex;
        e.x = at.x;
        e.y = at.y;
        e.z = at.z;
        e.terrain = cell->GroundSet;
        MapSiteResult r = {0};
        int key = ordinal < MAX_OBELISKS_ON_MAP ? ordinal : extraRuneKey(cell);
        if (scan.choose(e,r))
            store(RuneSpell,key,r.spell);
        ++ordinal;
    }
}

enum MagicPurpose { MagicCast, MagicBook, MagicMovement, MagicAutomatic };
enum MagicAction { MagicNormal, MagicStop, MagicRecruit };

static void creatureChoices(const hero& who, int spell, int terrain, AdventureMagic& e)
{
    static const int schools[] = {eSecSkillSchoolOfFireMagic,eSecSkillSchoolOfEarthMagic,
        eSecSkillSchoolOfWaterMagic,eSecSkillSchoolOfAirMagic};
    e.spell = spell;
    e.power = who.GetPrimarySkill(ePriSkillPower);
    const TSpecialTerrainType magic = TSpecialTerrainType(terrain);
    e.cursed = magic == MAGIC_TERRAIN_CURSED_GROUND;
    e.mana = who.mana;
    e.used = read(SummonedWeek,who.id) == (gpGame->get_current_turn()-1)/7+1;
    for (int i = 0; i < 4; ++i) {
        const int id = eSpellSummonFireElemental + i;
        e.units[i] = -1;
        if (spell != -1 && spell != id)
            continue;
        e.learned[i] = who.SpellIsAvailable(id);
        e.skills[i] = who.SSLevel[schools[i]];
        e.levels[i] = who.get_spell_level(SpellID(id), magic);
        e.prices[i] = summonPrice(who, id, terrain);
        int unit = get_elemental_type(SpellID(id));
        e.counts[i] = elemental(&who, id, e.power, e.levels[i], unit);
        e.units[i] = unit;
        for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; ++j)
            if (who.heroArmy.armies[j] < 0 || who.heroArmy.armies[j] == unit)
                e.fits[i] = true;
    }
}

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
    if (!adventure || !handles(onAdventureMagic))
        return quote;
    AdventureMagic e = {0};
    e.purpose = MagicBook;
    e.spell = spell;
    e.human = unsigned(who.playerOwner) < kNumPlayers && gpGame->IsHuman(who.playerOwner);
    e.mana = who.mana;
    e.cursed = terrain == MAGIC_TERRAIN_CURSED_GROUND;
    // The open book already has the hero's price adjustments.
    if (spell >= eSpellSummonFireElemental && spell <= eSpellSummonAirElemental)
        e.prices[spell - eSpellSummonFireElemental] = cost;
    AdventureMagicResult r = {-1};
    r.cost = cost;
    if (emit(e,r)) {
        quote.cost=r.cost;
        quote.affordable=who.mana>=r.cost;
    }
    return quote;
}

int travelCost(int spell, int maxMobility, int level, int ordinary, bool human)
{
    if (!handles(onAdventureMagic) || unsigned(spell) >= kNumSpells || unsigned(level) > 3)
        return ordinary;
    AdventureMagic e = {0};
    e.purpose = MagicMovement;
    e.spell = spell;
    e.human = human;
    e.maxMobility = maxMobility;
    e.mastery = level;
    e.effect = akSpellTraits[spell].m_mastery_bonus[level];
    AdventureMagicResult r = {-1};
    r.movement = ordinary;
    return emit(e,r) ? r.movement : ordinary;
}

bool castAdventureSpell(hero* who, int spell, bool human)
{
    if (!who || !handles(onAdventureMagic) || unsigned(who->id) >= kNumHeroes ||
        spell < -1 || spell >= kNumSpells)
        return false;
    AdventureMagic e = {0};
    e.purpose = spell == -1 ? MagicAutomatic : MagicCast;
    e.human = human;
    // The mastery lookup omits Cursed Ground. WoG reads TR:G and
    // rejects it for both the player and the end-of-turn AI cast.
    const TAdventureObjectType ground = who->get_special_terrain();
    const TSpecialTerrainType magic = ground == CURSED_GROUND ? MAGIC_TERRAIN_CURSED_GROUND :
                                      NewmapCell::spellMasteryTerrain(ground);
    creatureChoices(*who,spell,magic,e);
    AdventureMagicResult r = {-1};
    if (!emit(e,r) || r.action == MagicNormal)
        return false;
    if (human && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    if (r.action != MagicRecruit || !unitAvailable(r.unit) || r.count <= 0 ||
        r.cost < 0 || r.cost > who->mana || e.cursed || (r.weekly && e.used))
        return true;
    bool offered = false;
    for (int i = 0; i < 4; ++i)
        if (e.units[i] == r.unit && e.learned[i] && e.fits[i] && e.counts[i] == r.count)
            offered = true;
    if (!offered)
        return true;
    const TCreatureType unit = TCreatureType(r.unit);
    const int before = who->heroArmy.get_creature_total(unit);
    if (before < 0 || before > INT_MAX-r.count)
        return true;
    // Never open a replacement dialog for a failed summon. Add commits
    // the whole stack, including its rank bookkeeping, or changes nothing.
    if (!addStack(who->heroArmy, r.unit, r.count, -1))
        return true;
    who->mana = short(who->mana - r.cost);
    if (r.weekly)
        store(SummonedWeek,who->id,(gpGame->get_current_turn()-1)/7+1);
    if (human && r.sound[0] && validSample(r.sound,sizeof(r.sound)))
        launch_sample(r.sound);
    return true;
}

void automaticSpells(int owner)
{
    if (!handles(onAdventureMagic) || gpGame->IsHuman(owner))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i && who->playerOwner == owner && who->get_location().is_valid())
            castAdventureSpell(who,-1,false);
    }
}

// Resolve the target and description types once per active spell sheet.
// Hovering a stack still uses its live health and the current caster.
static ScrollSpec s_scrolls[kNumSpells];
static SpellCaption s_captions[kNumSpells];
static SummonChoices s_summons[kNumSpells];
static bool s_recast[kNumSpells];
static SpellLimits s_limits[kNumSpellsAndCreatureEffects];
static TSpellTraits* g_spells;

// Seed the draft with Complete's restrictions. Creature effects have
// their own rows even when they cannot appear in a hero's spellbook.
static const SpellLimits& ordinaryLimits(int spell)
{
    static const SpellLimits ordinary = {-1};
    static const SpellLimits mind = {eArtifactBadgeOfCourage};
    static const SpellLimits mine = {-1,SpellRecipientAny,SpellTrapHidden};
    if (spell == eSpellLandMine)
        return mine;
    return unsigned(spell)<kNumSpellsAndCreatureEffects && IsMindSpell(spell) ? mind : ordinary;
}

const SpellLimits& spellLimits(int spell)
{
    return g_spells && unsigned(spell)<kNumSpellsAndCreatureEffects
        ? s_limits[spell] : ordinaryLimits(spell);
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
    return who && unsigned(spell)<kNumSpells && s_recast[spell];
}

const SpellCaption& spellCaption(int spell)
{
    static const SpellCaption stock = {0};
    return unsigned(spell) < kNumSpells ? s_captions[spell] : stock;
}

const ScrollSpec& scrollSpec(int spell)
{
    static const ScrollSpec empty = {0};
    return unsigned(spell) < kNumSpells ? s_scrolls[spell] : empty;
}

static TSpreadsheetResource* g_spellText;
static const char* g_rumours[RANDOM_TAVERN_RUMOUR_COUNT];
static TSpreadsheetResource* g_rumourText;

// A mounted resource has a single leaf name and the expected format.
static bool resourceName(const char* name,const char* extension)
{
    const size_t n = strspn(name,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
    return n && !stricmp(name+n,extension);
}

static void replaceRumours(const char* sheet)
{
    g_rumourText = ResourceManager::ClassTable(sheet);
    if (!g_rumourText)
        return;
    memcpy(g_rumours, cRandomTavernText, sizeof(g_rumours));
    for (int i = 0; i < RANDOM_TAVERN_RUMOUR_COUNT && i < g_rumourText->GetNumberOfRows(); ++i)
        if (g_rumourText->GetNumberOfColumns(i))
            cRandomTavernText[i] = g_rumourText->GetSpreadsheet(i, 0);
}

void restoreSpells()
{
    memset(s_scrolls,0,sizeof(s_scrolls));
    memset(s_captions,0,sizeof(s_captions));
    memset(s_recast,0,sizeof(s_recast));
    memset(s_summons,-1,sizeof(s_summons));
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
    delete g_spellText;
    g_spellText = NULL;
}

void configureSpells()
{
    // A mod can listen to casts without replacing any spell definitions.
    memset(s_summons,-1,sizeof(s_summons));
    if (!plugins() || !handles(onSpellDefinition))
        return;
    g_spells = new TSpellTraits[kNumSpellsAndCreatureEffects];
    memcpy(g_spells, g_spellTraitsImp, sizeof(g_spellTraitsImp));
    for (int spell=0; spell<kNumSpellsAndCreatureEffects; ++spell)
        s_limits[spell]=ordinaryLimits(spell);
    SpellDefinition source = {0};
    source.source = true;
    SpellDefinitionResult files = {0};
    if (emit(source,files)) {
        if (resourceName(files.sheet,".txt")) {
            if (files.text == 1)
                g_spellText = ResourceManager::EraScriptsSheet(files.sheet);
            else if (files.text == 2)
                g_spellText = ResourceManager::ClassTable(files.sheet);
        }
        if (resourceName(files.rumours,".txt"))
            replaceRumours(files.rumours);
    }
    for (int id = 0; id < kNumSpellsAndCreatureEffects; ++id) {
        TSpellTraits& t = g_spellTraitsImp[id];
        const int row = id + (id < kNumAdventureSpells ? 5 : id < kNumSpells ? 8 : 11);
        const bool hasRow = g_spellText && row < g_spellText->GetNumberOfRows() &&
                            g_spellText->GetNumberOfColumns(row) >= 33;
        SpellDefinition e = {id};
        e.flags = t.m_flags;
        e.karma = t.m_karma;
        if (t.m_name)
            strncpy(e.name,t.m_name,sizeof(e.name)-1);
        if (hasRow)
            strncpy(e.sheetName,g_spellText->GetSpreadsheet(row,0),sizeof(e.sheetName)-1);
        SpellDefinitionResult r = {t.m_level, t.m_school};
        r.limits = s_limits[id];
        r.summon.messenger = r.summon.greater = r.summon.orb = -1;
        r.power = t.m_power_factor;
        r.damage = (t.m_flags & SPELL_FLAG_DAMAGE) != 0;
        r.adventure = (t.m_flags & SPELL_FLAG_ADVENTURE) != 0;
        int i;
        for (i = 0; i < 4; ++i) {
            r.cost[i] = t.m_manaCost[i];
            r.effect[i] = t.m_mastery_bonus[i];
            r.value[i] = t.m_AI_value[i];
        }
        for (i = 0; i < kNumTownTypes; ++i)
            r.probability[i] = t.m_townGetsItChance[i];
        if (!emit(e, r))
            continue;
        s_limits[id] = r.limits;
        t.m_level = r.level;
        t.m_school = TSpellSchool(r.schools);
        t.m_power_factor = r.power;
        if (r.damage) t.m_flags |= SPELL_FLAG_DAMAGE;
        else t.m_flags &= ~SPELL_FLAG_DAMAGE;
        if (r.adventure) t.m_flags |= SPELL_FLAG_ADVENTURE;
        else t.m_flags &= ~SPELL_FLAG_ADVENTURE;
        for (i = 0; i < 4; ++i) {
            t.m_manaCost[i] = r.cost[i];
            t.m_mastery_bonus[i] = r.effect[i];
            t.m_AI_value[i] = r.value[i];
        }
        for (i = 0; i < kNumTownTypes; ++i)
            t.m_townGetsItChance[i] = r.probability[i];
        if (id < kNumSpells) {
            s_scrolls[id] = r.scroll;
            s_captions[id] = r.caption;
            s_summons[id] = r.summon;
            s_recast[id] = r.recast && (t.m_flags & SPELL_FLAG_DURATION);
        }
        if (r.text && r.text == files.text && hasRow) {
            t.m_name = g_spellText->GetSpreadsheet(row, 0);
            t.m_abbreviated_name = g_spellText->GetSpreadsheet(row, 1);
            for (i = 0; i < 4; ++i)
                t.m_description[i] = g_spellText->GetSpreadsheet(row, 29+i);
        }
    }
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

// The human targeting dialog has already resolved Magic Mirror. An AI
// order reaches this point with its second hex still vacant.
void reflectMagic(combatManager& battle)
{
    const int side = battle.currControl;
    const int spell = battle.giNextActionExtra;
    if (!handles(onBattleCast) || battle.giNextAction != COMBAT_ACTION_CAST_SPELL ||
        unsigned(side) >= 2 || !combatManager::ValidHex(battle.giNextActionGridIndex) ||
        battle.giNextActionGridIndex2 != combatManager::INVALID_HEX_INDEX ||
        spell < eSpellFirstCombatSpell || spell >= kNumSpells ||
        spell == eSpellSacrifice || spell == eSpellTeleport)
        return;
    const hero* caster = battle.Heroes[side];
    if (!caster || unsigned(caster->id)>=kNumHeroes || gpGame->IsHuman(caster->playerOwner))
        return;
    const int rank = caster->get_spell_level(SpellID(spell),battle.m_magicTerrain);
    if (unsigned(rank)>eMasteryExpert || !SpellTargetsASingleArmy(spell,rank))
        return;
    const army* target = battle.cell[battle.giNextActionGridIndex].get_army();
    if (!reflectsSpell(target, spell, side) || target->get_spell_time(eSpellBacklash) <= 0)
        return;
    const int mastery = target->get_spell_level(eSpellBacklash);
    if (unsigned(mastery) > eMasteryExpert)
        return;

    CastDelivery call(CastReflect,battle);
    BattleCast& e = call.input;
    snapshotCast(e.cast,caster,spell,battle.iSideSpellPower[side],rank);
    snapshotStack(e.subject,target);
    e.order.side = side;
    e.mirrorEffect = akSpellTraits[eSpellBacklash].m_mastery_bonus[mastery];
    if (!call.collect())
        return;
    const int index = call.result.target;
    if (index >= 0 && index < battle.numArmies[side] && activeTarget(battle.Armies[side][index]))
        battle.giNextActionGridIndex2 = battle.Armies[side][index].gridIndex;
}

static Cast* g_cast;

Cast::Cast(const hero* who, int spell, const CastCharge* charge)
    : m_who(who), m_spell(spell), m_previous(g_cast)
{
    if (charge)
        m_charge = *charge;
    else
        m_charge.damage = 0;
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
    cast.hero = cast.spellSpecialty = cast.messenger = cast.elemental = cast.greater = -1;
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
    if (step==CastSetup || step==CastStart || step==CastOpening || step==CastReflect ||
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
    if (r.target<0 || e.step==CastReflect) {
        if (strike.spell || strike.rank || strike.power)
            return false;
        return r.target<0 || e.targets[e.order.side*21+r.target].active;
    }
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
    if (step != CastPrepare && (r.effect || r.flashes))
        return false;
    if (step != CastPrepare && step != CastOffer && (r.charge || r.prompt[0]))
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

int Cast::quantity(const combatManager& battle, int power, int level, int ordinary, const int* counts) const
{
    if (!handles(onBattleCast) || unsigned(level) > eMasteryExpert || unsigned(m_spell) >= kNumSpells)
        return ordinary;
    CastContext cast = {0};
    snapshotCast(cast, m_who, m_spell, power, level);
    cast.terrain = boostedSpellSchools(battle.m_magicTerrain);
    if (counts)
        for (int i = 0; i < 4; ++i)
            cast.effect[i] = counts[i];
    return spellQuantity(&battle, cast, ordinary, NULL);
}

int elemental(const hero* who, int spell, int power, int level, int& creature, const combatManager* battle)
{
    if (dragonCount())
        return dragonCount();
    if (unsigned(level) > eMasteryExpert || spell < eSpellSummonFireElemental || spell > eSpellSummonAirElemental)
        return 0;
    const int ordinary = akSpellTraits[spell].m_mastery_bonus[level] * power;
    if (!handles(battle ? onBattleCast : onBattleEstimate))
        return ordinary;
    const SummonChoices& choices = s_summons[spell];
    CastContext cast = {0};
    snapshotCast(cast, who, spell, power, level);
    cast.orb = who && unsigned(choices.orb)<kNumArtifactTypes &&
               who->IsWieldingArtifact(TArtifact(choices.orb));
    if (choices.messenger >= 0) {
        const int type = unitAvailable(choices.messenger) ? choices.messenger : creature;
        if (unitAvailable(type)) {
            cast.messenger = type;
            cast.messengerHp = akCreatureTypeTraits[type].hitPoints;
        }
    }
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
        if (battle && choices.greater >= 0 && unitAvailable(choices.greater)) {
            cast.greater = choices.greater;
            cast.greaterHp = max(1, akCreatureTypeTraits[cast.greater].hitPoints);
        }
    }
    return spellQuantity(battle, cast, ordinary, &creature, summoner);
}

// A single choice belongs to the player casting, even when the map turn
// belongs to the other hero. A declined offer leaves the ordinary spell.
CastCharge Cast::prepare(const combatManager& battle, int spell, int hex, int mastery)
{
    CastCharge none = {0};
    const int side = battle.currControl;
    if (!handles(onBattleCast) || network() || unsigned(side) > 1 ||
        unsigned(spell) >= kNumSpells || unsigned(mastery) > eMasteryExpert)
        return none;
    const hero* caster = battle.Heroes[side];
    if (!caster || unsigned(caster->id) >= kNumHeroes)
        return none;
    const bool human = gpGame->IsHuman(battle.iPlayer[side]);
    if (human && (battle.IsQuickCombat() || unsigned(caster->playerOwner) >= kNumPlayers ||
        !(iMPNetProtocol == MP_HOTSEAT ? gpGame->IsHuman(caster->playerOwner)
                                     : gpGame->IsLocalHuman(caster->playerOwner))))
        return none;
    Listener who;
    for (bool more = firstListener(onBattleCast, who); more; more = nextListener(who)) {
        CastDelivery call(CastPrepare, battle);
        BattleCast& e = call.input;
        snapshotCast(e.cast, caster, spell, battle.iSideSpellPower[side], mastery);
        e.cast.terrain = boostedSpellSchools(battle.m_magicTerrain);
        e.hex = hex;
        if (!call.send(who))
            continue;
        const BattleCastResult& r = call.result;
        if ((r.effect != 0) != (r.flashes != 0) ||
            (r.charge != 0) != (r.prompt[0] != 0) ||
            (!r.charge && r.effect)) {
            rejectRequest(who, "incomplete spell charge");
            continue;
        }
        if (!r.charge)
            continue;
        if (human) {
            NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_SPELL, spell,
                         -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return none;
        }
        if (!activeListener(who) || gpCombatManager != &battle || battle.currControl != side || battle.Heroes[side] != caster ||
            caster->id != e.cast.hero || caster->mana != e.cast.mana)
            return none;
        CastCharge chosen = {r.charge, r.effect, r.flashes};
        return chosen;
    }
    return none;
}

// The accepted quote replaces the base before Sorcery, orbs, protection
// and resistance. A reflected shot flashes over its actual recipient.
bool Cast::chargeHit(const combatManager& battle, const hero* caster, int spell, const army& target, i32& damage)
{
    if (!active(spell) || !g_cast->m_charge.damage || !caster || caster != source() ||
        unsigned(battle.currControl) >= 2 || battle.Heroes[battle.currControl] != caster)
        return false;
    const CastCharge chosen = g_cast->m_charge;
    g_cast->m_charge.damage = 0;
    if (damage >= chosen.damage)
        return false;
    damage = chosen.damage;
    if (chosen.effect && !battle.IsQuickCombat() && combatManager::ValidHex(target.gridIndex)) {
        combatManager& scene = const_cast<combatManager&>(battle);
        for (int i = 0; i < chosen.flashes; ++i)
            scene.SpellEffect(chosen.effect, const_cast<army*>(&target), 100, false);
    }
    return true;
}

}
