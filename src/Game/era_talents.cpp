#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "global.h"
#include "game.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "misc.h"
#include "message.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "spelldefs.h"
#include "textresource.h"
#include "era.h"
#include "era_wog_text.h"
#include "era_actions.h"
#include "era_battle_memory.h"
#include "era_rounds.h"
#include "era_beasts.h"
#include "era_commanders.h"
#include "era_repairs.h"
#include "era_career.h"
#include "era_challenge.h"
#include "era_creatures.h"
#include "era_gear.h"
#include "era_henchmen.h"
#include "era_instinct.h"
#include "era_ranks.h"
#include "era_rank_window.h"
#include "era_site_battle.h"
#include "era_talents.h"
#include "bridge.h"

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>

// What creatures do beyond their traits: the abilities that a stack gains with
// experience (WoG's crexpo.cpp, h3era.exe 0x71DFxx to 0x7227xx) and the powers
// that WoG gives to its own creatures in every battle (Monsters.cpp).
namespace Era {

static Talent g_talents[kNumCreatureAndSiegeWeaponTypes][TALENTS];

// CrExpBon::FindBon: the line of a kind, or the first free one.
static Talent* place(Talent* lines, char kind)
{
    int i;
    for (i = 0; kind && i < TALENTS; ++i)
        if (lines[i].kind == kind)
            return &lines[i];
    for (i = 0; i < TALENTS; ++i)
        if (!lines[i].kind)
            return &lines[i];
    return NULL;
}

static bool readTalent(const TSpreadsheetResource& sheet, int row, int& owner, Talent& line)
{
    if (sheet.GetNumberOfColumns(row) < 14)
        return false;
    const TSpreadsheetResource::TStringVector& cells = sheet.GetRow(row);
    line.kind = *cells[1];
    if (!line.kind || line.kind == ' ' || line.kind == '\t')
        return false;
    owner = atoi(cells[0]);
    // Only # introduces a number. The Paladin's "140" counts as the letter 1.
    line.detail = (unsigned char)(*cells[2] == '#' ? atoi(cells[2] + 1) : *cells[2]);
    for (int i = 0; i < 11; ++i)
        line.level[i] = (unsigned char)atoi(cells[3 + i]);
    return true;
}

void snapshotTalents(RankRow* rows, const Talent* lines)
{
    for (int i = 0; i < TALENTS; ++i) {
        rows[i].kind = (unsigned char)lines[i].kind;
        rows[i].detail = lines[i].detail;
        for (int rank = 0; rank <= 10; ++rank)
            rows[i].level[rank] = lines[i].level[rank];
    }
}

static bool validRows(const RankRow* rows, const RankRow* before)
{
    for (int i = 0; i < TALENTS; ++i) {
        const RankRow& row = rows[i];
        if (!memcmp(&row, &before[i], sizeof(row)))
            continue;
        if (!row.kind) {
            if (row.detail)
                return false;
            for (int rank = 0; rank <= 10; ++rank)
                if (row.level[rank])
                    return false;
        } else if (strchr("cpJjaKks", row.kind) && row.detail >= kNumSpellsAndCreatureEffects)
            return false;
        else if (strchr("Uulh", row.kind) && row.detail >= kNumCreatureAndSiegeWeaponTypes)
            return false;
    }
    return true;
}

// The imported sheet is the starting table for every creature. Each
// listener sees the previous edits, including which slots are still free.
static void projectTalents(int unit, bool basic)
{
    const MonsterPerkResult& p = perks(unit);
    const CreatureRanks e = {unit, basic, hasCareers(), p.penetration, p.slowImmune};
    Talent* lines = g_talents[unit];
    CreatureRanksResult accepted;
    snapshotTalents(accepted.rows, lines);
    Listener listener;
    for (bool more = firstListener(onCreatureRanks, listener); more; more = nextListener(listener)) {
        CreatureRanksResult r = accepted;
        if (!emitOne(listener, e, r))
            continue;
        if (validRows(r.rows, accepted.rows))
            accepted = r;
        else
            rejectRequest(listener, "invalid creature ability row");
    }
    for (int i = 0; i < TALENTS; ++i) {
        const RankRow& row = accepted.rows[i];
        lines[i].kind = char(row.kind);
        lines[i].detail = (unsigned char)row.detail;
        for (int rank = 0; rank <= 10; ++rank)
            lines[i].level[rank] = (unsigned char)row.level[rank];
    }
}

// CrExpBon::Clear. The lines of a tier (-1 to -7) come first, then those of
// everybody (-8), then the creature's own. Each creature has 14 lines at most.
void loadTalents(const TSpreadsheetResource* sheet, bool basic)
{
    memset(g_talents, 0, sizeof(g_talents));
    if (!sheet)
        return;
    Talent common[8][TALENTS];
    memset(common, 0, sizeof(common));
    int row, unit, i, owner;
    Talent line;
    for (row = 1; row < sheet->GetNumberOfRows(); ++row) {
        if (!readTalent(*sheet, row, owner, line) || owner < -8 || owner > -1)
            continue;
        Talent* free = place(common[-owner - 1], 0);
        if (free)
            *free = line;
    }
    for (unit = 0; unit < kNumCreatureAndSiegeWeaponTypes; ++unit) {
        int tier = akCreatureTypeTraits[unit].level;
        for (int pass = 0; pass < 2; ++pass) {
            if (!pass && (tier < 0 || tier > 6))
                continue;
            const Talent* source = common[pass ? 7 : tier];
            for (i = 0; i < TALENTS; ++i) {
                Talent* target = source[i].kind ? place(g_talents[unit], source[i].kind) : NULL;
                if (target && !target->kind)
                    *target = source[i];
            }
        }
    }
    for (row = 1; row < sheet->GetNumberOfRows(); ++row) {
        if (!readTalent(*sheet, row, owner, line) || owner < 0 || owner >= kNumCreatureAndSiegeWeaponTypes)
            continue;
        Talent* target = place(g_talents[owner], strchr("ADHmMS", line.kind) ? line.kind : 0);
        if (target)
            *target = line;
    }
    for (unit = 0; unit < kNumCreatureAndSiegeWeaponTypes; ++unit)
        projectTalents(unit, basic);
}

const Talent* talents(int unit, const army* stack)
{
    const Talent* guard = stack ? guardTalents(*stack) : NULL;
    return guard ? guard : g_talents[unit];
}

// CrExpBon::ApplyMod
float modified(float value, char sign, int amount)
{
    switch (sign) {
    case '+': return value + amount;
    case '-': return value - amount;
    case '%': return value + value * amount / 100.0f + 0.5f;
    case '=': return float(amount);
    }
    return value;
}

// CrExpBon::Prepare: the lines and the rank of a stack. A hero's Commander has
// no part in it, creatures of the same kind have.
static const Talent* own(const army* who, int& rank, bool fallen = false)
{
    if (!who || who->armyType < 0 || who->armyType >= kNumCreatureAndSiegeWeaponTypes)
        return NULL;
    if (commanderHasRecord(*who))
        return NULL;
    if (!fallen && who->numTroops < 1)
        return NULL;
    rank = talentRank(*who);
    const Talent* lines = guardTalents(*who);
    if (lines) {
        rank = max(rank, 0);
        return lines;
    }
    return rank < 0 ? NULL : g_talents[rankCreature(*who)];
}

// Pass only the current columns of the original formation's table. A
// promotion also exposes the older column for comparison. Empty lines
// stay in their slots so temporary bonuses can use the first free one.
static void activeTalents(StackPowers& stack, const Talent* line, int rank, int earlier)
{
    stack.rank = line ? rank : -1;
    if (!line)
        return;
    for (int i = 0; i < TALENTS; ++i) {
        ActiveTalent& row = stack.rows[i];
        row.kind = (unsigned char)line[i].kind;
        row.detail = line[i].detail;
        row.level = line[i].level[rank];
        if (unsigned(earlier) <= 10)
            row.previous = line[i].level[earlier];
    }
}

static void powers(StackPowers& stack, const army& who, int earlier, bool fallen)
{
    stack.unit = who.armyType;
    stack.count = max(0, who.numTroops);
    stack.initial = max(0, who.origNumTroops);
    stack.commander = commanderUnit(who.armyType);
    int rank = -1;
    const Talent* lines = own(&who, rank, fallen);
    stack.banner = lines ? bannerKind(who) : -1;
    activeTalents(stack, lines, rank, earlier);
}

// A preview and the corresponding real attack ask the same read-only
// question. Only StackTrigger is allowed to spend a die roll.
static StackTalentResult evaluate(const army* who, int test, int base = 0, int original = 0,
                                  int enemy = -1, int spell = -1, bool friendly = false, bool active = false)
{
    StackTalentResult stock = {base, active};
    if (!who || !handles(onStackTalent))
        return stock;
    StackTalent e = {0};
    e.test = test;
    powers(e.stack, *who, -1, test == TalentTestRebirth);
    e.clone = who->Is(creatureClone);
    e.base = base;
    e.original = original;
    e.enemy = enemy;
    e.spell = spell;
    e.friendly = friendly;
    if (unsigned(spell) < kNumSpellsAndCreatureEffects) {
        e.level = akSpellTraits[spell].m_level;
        e.schools = akSpellTraits[spell].m_school;
    }
    if (test == TalentTestFear && e.stack.commander)
        e.fear = dreadful(who);
    StackTalentResult r = stock;
    return emit(e, r) ? r : stock;
}

static void describeTrigger(StackTrigger& e, int step, const army& who, const army* opponent = 0,
                            int cursor = 0, int earlier = -1)
{
    e.step = step;
    e.cursor = cursor;
    e.earlier = earlier;
    powers(e.stack, who, earlier, false);
    e.hp = who.sMonInfo.hitPoints;
    if (unsigned(who.armyType) < kNumCreatureAndSiegeWeaponTypes)
        e.baseHp = akCreatureTypeTraits[who.armyType].hitPoints;
    e.living = who.Is(creatureAlive);
    e.summoned = who.Is(creatureSummoned);
    e.clone = who.Is(creatureClone);
    e.trained = e.stack.rank >= 0 && talentRank(who) >= 0;
    e.opponent = -1;
    if (opponent) {
        e.opponent = opponent->armyType;
        e.opponentHp = opponent->sMonInfo.hitPoints;
        e.opponents = max(0, opponent->numTroops);
        e.opponentLiving = opponent->Is(creatureAlive);
    }
    e.active = &who == turnStack();
    e.day = (gpGame->week - 1) * 7 + gpGame->day;
    e.round = roundNow();
    e.classes = hasCareers();
    e.human = gpCombatManager->IsHuman[0] || gpCombatManager->IsHuman[1];
    e.profession = -1;
    const hero* owner = unsigned(who.group) < 2 ? gpCombatManager->Heroes[who.group] : NULL;
    if (owner) {
        e.profession = owner->hero_class;
        for (int i = 0; i < kNumArtifactSlots; ++i) {
            int id = owner->get_artifact(TArtifactSlot(i)).type;
            if (unsigned(id) < kNumArtifactTypes)
                e.worn[id] = true;
        }
    }
}

static bool trigger(const StackTrigger& e, StackTriggerResult& r, int heal = 0)
{
    memset(&r, 0, sizeof r);
    r.unit = r.spell = r.counters = r.effect = -1;
    r.damage = e.damage;
    r.heal = heal;
    r.multiplier = 1;
    return emit(e, r);
}

static void tell(const char* text)
{
    if (!gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow)
        gpCombatManager->mainWindow->combat_message(text, true, false);
}

std::string rankText(int row, const char* fallback)
{
    static TSpreadsheetResource* s_texts;
    static bool s_opened;
    if (!s_opened) {
        s_opened = true;
        s_texts = ResourceManager::ExpansionSheet("zcrexp.txt");
        if (!s_texts)
            report("The texts of the stack experience (zcrexp.txt) are missing");
    }
    return s_texts && row < s_texts->GetNumberOfRows() && s_texts->GetNumberOfColumns(row) > 1 &&
        *s_texts->GetRow(row)[1] ? s_texts->GetRow(row)[1] : fallback;
}

// A full block wakes the stack with Damage(0) and replaces the usual
// damage report. Partial protection still goes through the normal hit.
static const army* s_blocked;

static bool blockDamage(const army* target, int& damage)
{
    if (!handles(onStackTrigger) || !target || !gpCombatManager)
        return false;
    StackTrigger e = {0};
    describeTrigger(e, TalentStepBlock, *target);
    e.damage = damage;
    StackTriggerResult r;
    if (!trigger(e, r) || r.block == TalentBlockNone)
        return false;
    combatManager& battle = *gpCombatManager;
    army* who = const_cast<army*>(target);
    if (r.block == TalentBlockFull) {
        s_blocked = target;
        who->bShowAttackFrames = true;
        who->iShowAttackFrameType = cs_defend;
        if (r.effect >= 0)
            battle.SpellEffect(r.effect, who, 100, false);
        who->Damage(0);
        tell(r.note[0] ? r.note : rankText(12, "The Stack managed to block the next attack").c_str());
        return true;
    }
    if (r.damage < 0 || r.damage > damage)
        return false;
    if (r.effect >= 0)
        battle.SpellEffect(r.effect, who, 100, false);
    if (r.note[0])
        tell(r.note);
    else {
        char text[512];
        _snprintf(text, sizeof(text) - 1, rankText(256,
            "The Stack partially deflected the attack ( %i%% of Damage, %i%% Chance)").c_str(), r.part, r.chance);
        text[sizeof(text) - 1] = 0;
        tell(text);
    }
    damage = r.damage;
    return false;
}

// ApplyDamage (Monsters.cpp 8732) stands in for army::Damage at 0x43F95B and twelve
// other calls: blows, shots, stares, acid, thunder, a Fire Shield, arrow towers, the
// moat and Death Ripple can be blocked, all other spells cannot. The scripts change
// the damage first, then the Commander and the creatures block.
bool landed(army* target, int& damage)
{
    if (!commanderBlock(target) && !blockDamage(target, damage))
        return true;
    damage = 0;
    return false;
}

// A blow without any damage still wakes its victim up and breaks a clone.
int strike(army& target, int& damage)
{
    return landed(&target, damage) ? target.Damage(damage) : 0;
}

// "game bug fixes extended.dll" (0x71C6CF, 0x469670) leaves out the line about
// the damage of a blow that was blocked.
bool blockedReport(const army* target)
{
    if (!target || target != s_blocked)
        return false;
    s_blocked = 0;
    return true;
}

int creatureArmor(const army* attacker, const army* target, int defense)
{
    if (!attacker || !target || !defense)
        return defense;
    const StackTalentResult r = evaluate(attacker, TalentTestArmor, defense, target->sMonInfo.defenseSkill,
                                         target->armyType);
    // A moat can lower defense below zero. A bypass still yields zero.
    return defense > 0 ? max(0, min(defense, r.value)) : min(0, max(defense, r.value));
}

bool braveTalent(const army* who)
{
    return evaluate(who, TalentTestBrave).active != 0;
}

int fearsome(const combatManager& battle, int side)
{
    int count = 0;
    for (int i = 0; i < battle.numArmies[side]; ++i) {
        const army& stack = battle.Armies[side][i];
        const bool natural = stack.armyType == eCreatureAzureDragon;
        if (evaluate(&stack, TalentTestFear, 0, 0, -1, -1, false, natural).active)
            count += stack.numTroops;
    }
    return count;
}

bool rebornTalent(const army* who)
{
    return evaluate(who, TalentTestRebirth).active != 0;
}

int deathStare(const army* who)
{
    return evaluate(who, TalentTestStare, 10).value;
}

int deathBlow(const army* who)
{
    const int natural = who->armyType == eCreatureBlackLord ? 20 : 0;
    const int percent = evaluate(who, TalentTestBlow, natural).value;
    return max(0, min(100, percent));
}

int hatred(const army* who, int enemy, bool natural)
{
    return evaluate(who, TalentTestHatred, natural ? 50 : 0, 0, enemy).value;
}

int defending(const army* who, int bonus)
{
    return evaluate(who, TalentTestDefense, bonus).value;
}

int healing(const army* who)
{
    const int type = who->armyType;
    const bool native = type == eCreatureWight || type == eCreatureWraith || type == eCreatureTroll;
    hero* leader = gpCombatManager->Heroes[who->group];
    const bool elixir = leader && leader->IsWieldingArtifact(eArtifactElixirOfLife);
    const int stock = native || (elixir && (akCreatureTypeTraits[type].attributes & creatureAlive)) ? 50 : 0;
    if (!handles(onStackTrigger))
        return stock;
    StackTrigger e = {0};
    describeTrigger(e, TalentStepRegenerate, *who);
    e.nativeRegen = native;
    e.worn[eArtifactElixirOfLife] = elixir;
    e.commanderRegen = commanderRegen(who, elixir);
    for (int town = 0; town < kNumTownTypes; ++town) {
        const TCreatureType top = gDwellingType[town][TOWN_DWELLING_SLOTS - 1];
        e.topHealth[town] = akCreatureTypeTraits[top].hitPoints;
    }
    StackTriggerResult r;
    return trigger(e, r, stock) ? r.heal : stock;
}

bool farShot(const army* who) { return evaluate(who, TalentTestFarShot).active != 0; }
bool pastWalls(const army* who) { return evaluate(who, TalentTestPastWalls).active != 0; }
bool closeShot(const army* who) { return evaluate(who, TalentTestCloseShot).active != 0; }
bool chargeTalent(const army* who) { return evaluate(who, TalentTestCharge).active != 0; }
bool cheerfulTalent(const army* who) { return evaluate(who, TalentTestCheerful).active != 0; }
bool shelterTalent(const army* who) { return evaluate(who, TalentTestShelter).active != 0; }
bool returnTalent(const army* who) { return evaluate(who, TalentTestReturnAttack).active != 0; }

int thriftTalent(const hero* who, int discount, bool mages)
{
    int best = mages ? discount : 0;
    if (!who || !handles(onStackTalent))
        return best;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        const int unit = who->heroArmy.armies[slot];
        const int rank = slotRank(const_cast<armyGroup&>(who->heroArmy), slot);
        if (unsigned(unit) >= kNumCreatureAndSiegeWeaponTypes || rank < 0)
            continue;
        StackTalent e = {0};
        e.test = TalentTestDiscount;
        e.enemy = e.spell = -1;
        e.base = best;
        e.original = discount;
        e.stack.unit = unit;
        e.stack.count = e.stack.initial = max(0, who->heroArmy.numTroops[slot]);
        e.stack.banner = -1;
        e.stack.commander = commanderUnit(unit);
        activeTalents(e.stack, g_talents[unit], rank, -1);
        StackTalentResult r = {best};
        if (emit(e, r))
            best = r.value;
    }
    return best;
}

int resistance(const army* who, int spell, int percent, bool friendly)
{
    if (unsigned(spell) >= kNumSpellsAndCreatureEffects)
        return percent;
    return evaluate(who, TalentTestResist, percent, 0, -1, spell, friendly).value;
}

bool keepsSpells(const army* who, int spell, int side)
{
    return who && evaluate(who, TalentTestPreserve, 0, 0, -1, spell, side == who->get_controlling_side()).active;
}

int spellShield(const army* who, int spell, int original, int damage)
{
    return evaluate(who, TalentTestShield, damage, original, -1, spell).value;
}

// The attack owns its actual target. An answer or nested strike cannot
// borrow the active stack's spell, even when both share an aimed hex.
bool canCastAfterHit(const army& actor, const army* target)
{
    return handles(onStackTrigger) && gpCombatManager && &actor == gpCombatManager->get_current_army() &&
        actor.numTroops > 0 && target && target->numTroops > 0 &&
        combatManager::ValidHex(target->gridIndex) && gpCombatManager->cell[target->gridIndex].get_army() == target;
}

static void castTrigger(combatManager& battle, army& actor, army& target, const StackTriggerResult& r, bool onHit)
{
    if (r.spell < eSpellFirstCombatSpell || r.spell >= kNumSpellsAndCreatureEffects ||
        actor.numTroops < 1 || target.numTroops < 1 || !combatManager::ValidHex(target.gridIndex) ||
        battle.cell[target.gridIndex].get_army() != &target)
        return;
    const SpellID id = SpellID(r.spell);
    const int side = actor.get_controlling_side();
    if (!onHit && id == eSpellEarthquake && (side || !battle.combatTown))
        return;
    if (!battle.SpellCastWorks(id, side, &target, true, combatManager::eCasterCreature))
        return;
    if (onHit) {
        target.iPostPowSpellToCast = id;
        battle.PowEffect(eSpellEffectNone, r.pause);
    } else {
        const unsigned attempt = BattleStorage::serial();
        const int generation = stackGeneration(target);
        battle.CastSpell(id, target.gridIndex, combatManager::eCasterCreature, -1, TSkillMastery(r.rank), r.power);
        if (r.turns && &battle == gpCombatManager && BattleStorage::serial() == attempt &&
            stackGeneration(target) == generation)
            target.spellInfluence[id] = r.turns;
    }
}

// Choose in the order supplied by the rule, excluding illegal targets
// before spending the draw. Resistance still runs on the chosen spell.
static int chooseHitSpell(combatManager& battle, const army& actor, army& target,
                          const StackTriggerResult& r)
{
    const int side = actor.get_controlling_side();
    int total = 0;
    int i;
    for (i = 0; i < sizeof r.candidates / sizeof r.candidates[0]; ++i) {
        const WeightedCast& candidate = r.candidates[i];
        if (candidate.weight && candidate.spell >= eSpellFirstCombatSpell &&
            battle.ValidSpellTargetArmy(SpellID(candidate.spell), side, &target, true, combatManager::eCasterCreature))
            total += candidate.weight;
    }
    if (!total)
        return r.spell;
    int pick = Random(0, total - 1);
    for (i = 0; i < sizeof r.candidates / sizeof r.candidates[0]; ++i) {
        const WeightedCast& candidate = r.candidates[i];
        if (!candidate.weight || candidate.spell < eSpellFirstCombatSpell ||
            !battle.ValidSpellTargetArmy(SpellID(candidate.spell), side, &target, true, combatManager::eCasterCreature))
            continue;
        if (pick < candidate.weight)
            return candidate.spell;
        pick -= candidate.weight;
    }
    return eSpellNone;
}

// Re-read the formation after each cast. Resolving a spell can alter
// the rank, kill the target or invoke a completely different attack.
static void castSequence(army& actor, army& target, int step, bool shot = false)
{
    if (!handles(onStackTrigger) || !gpCombatManager)
        return;
    combatManager& battle = *gpCombatManager;
    const unsigned attempt = BattleStorage::serial();
    const int source = stackGeneration(actor), victim = stackGeneration(target);
    int cursor = 0;
    while (actor.numTroops > 0 && target.numTroops > 0) {
        if (step == TalentStepHit && !canCastAfterHit(actor, &target))
            return;
        StackTrigger e = {0};
        describeTrigger(e, step, actor, &target, cursor);
        e.shot = shot;
        StackTriggerResult r;
        if (!trigger(e, r))
            return;
        if (step == TalentStepHit)
            r.spell = chooseHitSpell(battle, actor, target, r);
        castTrigger(battle, actor, target, r, step == TalentStepHit);
        if (r.resume <= cursor || &battle != gpCombatManager || BattleStorage::serial() != attempt ||
            stackGeneration(actor) != source || stackGeneration(target) != victim)
            return;
        cursor = r.resume;
    }
}

void talentCast(army& actor, army& target, bool after)
{
    castSequence(actor, target, after ? TalentStepAfter : TalentStepBefore);
}

void talentHit(army& actor, army* target, bool shot)
{
    if (target)
        castSequence(actor, *target, TalentStepHit, shot);
}

// The two rosters are settled by this point. Each side sees the bonuses
// the other side's earlier listeners actually left on the heroes.
void creatureOmens(combatManager& battle)
{
    if (!handles(onBattlePrepare))
        return;
    for (int side = 0; side < 2; ++side) {
        BattlePrepare e = {0};
        e.stage = PrepareStageAuras;
        e.side = side;
        e.continuousAuras = omensReplaced();
        e.attacker = battle.Heroes[0] ? int(battle.Heroes[0]->id) : -1;
        e.defender = battle.Heroes[1] ? int(battle.Heroes[1]->id) : -1;
        e.leftHuman = battle.IsHuman[0];
        e.rightHuman = battle.IsHuman[1];
        e.id = side ? e.defender : e.attacker;
        e.rival = side ? e.attacker : e.defender;
        e.human = battle.IsHuman[side];
        e.enemyHuman = battle.IsHuman[1 - side];
        e.armies = battle.ArmyGroups[0] && battle.ArmyGroups[1];
        for (int i = 0; i < 2; ++i) {
            const armyGroup* group = battle.ArmyGroups[i ? 1 - side : side];
            Gift* troops = i ? e.enemy : e.army;
            for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
                troops[slot].unit = group ? int(group->armies[slot]) : -1;
                if (troops[slot].unit >= 0)
                    troops[slot].count = max(0, group->numTroops[slot]);
            }
        }
        Listener listener;
        for (bool more = firstListener(onBattlePrepare, listener); more; more = nextListener(listener)) {
            BattlePrepareResult r = {0};
            int team;
            for (team = 0; team < 2; ++team) {
                const hero* h = battle.Heroes[team];
                if (h) {
                    r.fortune[team].morale = h->moraleBonus;
                    r.fortune[team].luck = h->luckBonus;
                }
            }
            if (!emitOne(listener, e, r))
                continue;
            for (team = 0; team < 2; ++team) {
                hero* h = battle.Heroes[team];
                if (h) {
                    h->moraleBonus = char(r.fortune[team].morale);
                    h->luckBonus = char(r.fortune[team].luck);
                }
            }
        }
    }
}

static void enchantSide(combatManager& battle, int side, const TalentWard& ward)
{
    const SpellID id = SpellID(ward.spell);
    for (int group = 0; group < 2; ++group)
        for (int i = 0; i < battle.numArmies[group]; ++i) {
            army& who = battle.Armies[group][i];
            if (who.numTroops < 1 || who.armyType < 0 || who.get_controlling_side() != side)
                continue;
            if (ward.resisted) {
                int works = int(get_spell_work_chance(id, who.armyType, battle.Heroes[1 - side],
                                                       battle.Heroes[side]) * 100.0f);
                int resist = resistance(&who, id, 100 - works, akSpellTraits[id].m_karma > 0);
                if (resist >= 100 || Random(0, 100) <= resist)
                    continue;
            }
            who.SetSpellInfluence(id, ward.turns, TSkillMastery(ward.rank), NULL);
        }
}

static void enchant(combatManager& battle, army& who, const StackTriggerResult& r)
{
    for (int i = 0; i < sizeof r.wards / sizeof r.wards[0]; ++i) {
        const TalentWard& ward = r.wards[i];
        if (!ward.turns || ward.spell < eSpellFirstCombatSpell || ward.spell >= kNumSpellsAndCreatureEffects)
            continue;
        if (ward.scope != TalentScopeAllies)
            who.SetSpellInfluence(ward.spell, ward.turns, TSkillMastery(ward.rank), NULL);
        if (ward.scope != TalentScopeSelf)
            enchantSide(battle, who.get_controlling_side(), ward);
    }
}

static void renew(combatManager& battle, army& who, int step)
{
    if (!handles(onStackTrigger))
        return;
    StackTrigger e = {0};
    describeTrigger(e, step, who);
    e.prayer = prayedFor(who.armyType);
    StackTriggerResult r;
    if (!trigger(e, r))
        return;
    if (r.rearm) {
        who.set_retaliation_count();
        who.retaliationCount += extraCounters(who);
    }
    if (r.counters >= 0)
        who.retaliationCount = r.counters;
    enchant(battle, who, r);
}

// The hex so many half hexes and rows away, or -1, as WoG counts them (M2B_BFPos):
// the odd rows begin half a hex further left.
static int stepHalves(int hex, int halves, int rows)
{
    const int row = hex / 17 + rows, half = 2 * (hex % 17) - hex / 17 % 2 + halves;
    const int column = (half + (row & 1)) / 2;
    return row < 0 || row > 10 || column < 1 || column > 15 ? -1 : row * 17 + column;
}

static int summonNeighbor(combatManager& battle, int origin, ECombatDirection direction)
{
    if (!combatManager::ValidHex(origin))
        return combatManager::INVALID_HEX_INDEX;
    const int hex = battle.gAdjacentIndex[origin][direction];
    if (!combatManager::ValidHex(hex))
        return combatManager::INVALID_HEX_INDEX;
    const army* stack = battle.cell[hex].get_army();
    if ((stack && stack->numTroops > 0) || battle.HexIsBlocked(hex))
        return combatManager::INVALID_HEX_INDEX;
    return hex;
}

static bool fitsStack(int type, int count)
{
    if (count < 1 || !unitAvailable(type))
        return false;
    const int hp = akCreatureTypeTraits[type].hitPoints;
    return hp > 0 && count <= INT_MAX / hp;
}

// At 0x71E031 the plugin replaces WoG's three forward positions. Try
// the rear diagonals twice so a wide summon can extend either way.
// The caster's own side decides the order even under Hypnotize.
//
//      attacker             defender
//     3/5     1            1     3/5
//    7   [@][>] 0        0 [<][@]   7
//     4/6     2            2     4/6
static void summon(combatManager& battle, const army& who, int type, int count, int flags, bool redraw)
{
    static const ECombatDirection search[] = {
        COMBAT_DIRECTION_EAST, COMBAT_DIRECTION_NORTHEAST, COMBAT_DIRECTION_SOUTHEAST,
        COMBAT_DIRECTION_NORTHWEST, COMBAT_DIRECTION_SOUTHWEST,
        COMBAT_DIRECTION_NORTHWEST, COMBAT_DIRECTION_SOUTHWEST, COMBAT_DIRECTION_WEST
    };
    const int front = who.get_second_grid_index();
    for (int i = 0; i < 8; ++i) {
        const ECombatDirection direction = who.group == COMBAT_ATTACKER ? search[i]
            : ECombatDirection(COMBAT_DIRECTION_COUNT - 1 - search[i]);
        int hex = summonNeighbor(battle, i < 3 ? front : who.gridIndex, direction);
        if (hex == combatManager::INVALID_HEX_INDEX)
            continue;
        if (akCreatureTypeTraits[type].attributes & creatureDoubleWide) {
            const bool east = (i < 5) == (who.group == COMBAT_ATTACKER);
            const int other = summonNeighbor(battle, hex, east ? COMBAT_DIRECTION_EAST : COMBAT_DIRECTION_WEST);
            if (other == combatManager::INVALID_HEX_INDEX)
                continue;
            if (i >= 5)
                hex = other;
        }
        battle.AddArmy(who.group, TCreatureType(type), count, hex, flags, redraw);
        return;
    }
}

// An effect can change the next row's effective rank. Resolve each
// enchantment or placement before presenting a fresh stack to the rule.
void applyLines(combatManager& battle, army& who, int earlier)
{
    if (!handles(onStackTrigger))
        return;
    const unsigned attempt = BattleStorage::serial();
    const int generation = stackGeneration(who);
    int cursor = 0;
    for (;;) {
        StackTrigger e = {0};
        describeTrigger(e, TalentStepEnchant, who, NULL, cursor, earlier);
        StackTriggerResult r;
        if (!trigger(e, r))
            return;
        enchant(battle, who, r);
        if (fitsStack(r.unit, r.count) && !battle.InPlacementPhase && who.origPos != -1 &&
            who.numTroops > 0 && unsigned(who.group) < 2 && combatManager::ValidHex(who.gridIndex)) {
            const int flags = r.clone ? creatureClone | creatureSummoned : 0;
            summon(battle, who, r.unit, r.count, flags, r.redraw != 0);
        }
        if (r.resume <= cursor || &battle != gpCombatManager || BattleStorage::serial() != attempt ||
            stackGeneration(who) != generation)
            return;
        cursor = r.resume;
    }
}

void creatureStart(combatManager& battle)
{
    if (!plugins())
        return;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& who = battle.Armies[side][i];
            plainRank(who);
            renew(battle, who, TalentStepDeploy);
            applyLines(battle, who);
        }
    veteranTowers(battle);
}

// An escort may be pinned until the stack it protects has fallen.
// A new occupant of either slot never inherits this relationship.
struct Escort {
    army* leader;
    army* guard;
    int leaderGeneration, guardGeneration, speed, multiplier;
    bool stationary;
};
static Escort s_escorts[2 * combatManager::MAX_COMBAT_ARMIES];
static int s_escortCount;
static unsigned s_escortBattle;

void santaRelease(combatManager& battle)
{
    if (&battle != gpCombatManager || BattleStorage::serial() != s_escortBattle)
        return;
    for (int i = 0; i < s_escortCount; ++i) {
        Escort& entry = s_escorts[i];
        if (entry.stationary && stackGeneration(*entry.guard) == entry.guardGeneration &&
            (stackGeneration(*entry.leader) != entry.leaderGeneration || entry.leader->numTroops < 1))
            entry.guard->sMonInfo.speed = entry.speed;
    }
}

void creatureTurn(army& who)
{
    if (!plugins())
        return;
    commanderRound(who);
    combatManager& battle = *gpCombatManager;
    renew(battle, who, TalentStepTurn);
    applyLines(battle, who);
    santaRelease(battle);
}

// Place escorts around the original occupants only.
//
//       3 5
//      1 @ 0
//       2 4
void santaGuards(combatManager& battle)
{
    s_escortCount = 0;
    s_escortBattle = BattleStorage::serial();
    if (!handles(onStackTrigger))
        return;
    static const int around[6][2] = {{2, 0}, {-2, 0}, {-1, 1}, {-1, -1}, {1, 1}, {1, -1}};
    for (int side = 0; side < 2; ++side) {
        const int placed = battle.numArmies[side];
        for (int i = 0; i < placed; ++i) {
            army& leader = battle.Armies[side][i];
            if (leader.numTroops < 1 || !combatManager::ValidHex(leader.gridIndex))
                continue;
            StackTrigger e = {0};
            describeTrigger(e, TalentStepGuard, leader);
            e.multiplier = henchGuards(&leader);
            StackTriggerResult r;
            if (!trigger(e, r))
                continue;
            if (!r.multiplier || r.count > INT_MAX / r.multiplier || !fitsStack(r.unit, r.count * r.multiplier))
                continue;
            for (int n = 0; n < r.copies && s_escortCount < 2 * combatManager::MAX_COMBAT_ARMIES; ++n) {
                const int hex = stepHalves(leader.gridIndex, around[n][0], around[n][1]);
                if (hex < 0 || summonPosition(battle, hex, side, r.unit, 0) < 0)
                    continue;
                army* guard = battle.AddArmy(ECombatSide(side), TCreatureType(r.unit), r.count, hex, 0, 0);
                if (!guard)
                    continue;
                Escort& entry = s_escorts[s_escortCount++];
                entry.leader = &leader;
                entry.guard = guard;
                entry.leaderGeneration = stackGeneration(leader);
                entry.guardGeneration = stackGeneration(*guard);
                entry.speed = guard->sMonInfo.speed;
                entry.multiplier = r.multiplier;
                entry.stationary = r.stationary != 0;
                if (entry.stationary)
                    guard->sMonInfo.speed = -1;
            }
        }
    }
    for (int i = 0; i < s_escortCount; ++i) {
        Escort& entry = s_escorts[i];
        if (stackGeneration(*entry.guard) == entry.guardGeneration &&
            entry.guard->numTroops <= INT_MAX / entry.multiplier)
            entry.guard->numTroops *= entry.multiplier;
    }
}

static void replaceVictim(combatManager& battle, army& actor, army& target, const StackTriggerResult& r)
{
    if (!ordinaryUnit(r.unit) || !fitsStack(r.unit, r.count) || target.numTroops < 1 || target.sMonInfo.hitPoints < 1 ||
        target.Is(creatureSiegeWeapon) || commanderHasRecord(target) || unsigned(target.group) >= 2 ||
        !combatManager::ValidHex(target.gridIndex) || battle.cell[target.gridIndex].get_army() != &target)
        return;
    const TCreatureType type = TCreatureType(r.unit);
    const int hex = target.gridIndex, slot = target.origPos;
    const ECombatSide side = target.group;
    if ((akCreatureTypeTraits[type].attributes & creatureDoubleWide) && !target.Is(creatureDoubleWide) &&
        summonNeighbor(battle, hex, side == COMBAT_ATTACKER ? COMBAT_DIRECTION_EAST : COMBAT_DIRECTION_WEST)
            == combatManager::INVALID_HEX_INDEX)
        return;
    const __int64 health = __int64(target.sMonInfo.hitPoints) * target.numTroops;
    if (health >= INT_MAX)
        return;
    const unsigned flags = target.sMonInfo.attributes & (creatureWaiting | creatureDone | creatureDefending);
    const unsigned attempt = BattleStorage::serial();
    const int generation = stackGeneration(target);
    std::string text = r.note;
    if (text.empty())
        text = format_string(wogText(actor.numTroops == 1 ? Wog::WerewolfBiteOne : Wog::WerewolfBiteMany),
            actor.GetName(), target.GetName(), GetArmyName(type, r.count));
    target.sMonInfo.m_numSpells = 0;
    target.Damage(int(health) + 1);
    target.sMonInfo.attributes |= creatureSacrificed;
    target.bShowPowEffect = true;
    tell(text.c_str());
    battle.PowEffect(TSpellEffectID(r.effect), 1);
    if (&battle != gpCombatManager || BattleStorage::serial() != attempt ||
        stackGeneration(target) != generation || target.numTroops > 0)
        return;
    army* turned = battle.AddArmy(side, type, r.count, hex, flags, true);
    if (turned) {
        turned->origPos = slot;
        inheritRank(*turned, target);
    }
}

// This contact is resolved before the actor's after-attack spells.
// A self-cast may precede the decision to replace the victim.
void lycanthropy(army& actor, army& target)
{
    if (!handles(onStackTrigger) || !gpCombatManager)
        return;
    combatManager& battle = *gpCombatManager;
    const unsigned attempt = BattleStorage::serial();
    const int source = stackGeneration(actor), victim = stackGeneration(target);
    int cursor = 0;
    for (;;) {
        StackTrigger e = {0};
        describeTrigger(e, TalentStepImpact, actor, &target, cursor);
        StackTriggerResult r;
        if (!trigger(e, r))
            return;
        castTrigger(battle, actor, actor, r, false);
        if (&battle != gpCombatManager || BattleStorage::serial() != attempt ||
            stackGeneration(actor) != source || stackGeneration(target) != victim)
            return;
        if (r.count) {
            replaceVictim(battle, actor, target, r);
            return;
        }
        if (r.resume <= cursor)
            return;
        cursor = r.resume;
    }
}
}
