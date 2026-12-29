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
#include "era_talents.h"
#include "bridge.h"

#include <stdio.h>
#include <stdlib.h>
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
    const CreatureRanks e = {unit, basic, advancedClasses(), p.penetration, p.slowImmune};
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

static float rate(const army* who, char kind, float value)
{
    int rank;
    const Talent* line = own(who, rank);
    for (int i = 0; line && i < TALENTS; ++i)
        if (line[i].kind == kind)
            value = modified(value, char(line[i].detail), line[i].level[rank]);
    return value;
}

// The lines f are on (1), off (0) or have no say (2).
static int flag(const army* who, char detail, bool fallen = false)
{
    int rank, value = 0;
    const Talent* line = own(who, rank, fallen);
    for (int i = 0; line && i < TALENTS; ++i)
        if (line[i].kind == 'f' && line[i].detail == detail)
            value = line[i].level[rank];
    return value;
}

static bool chance(int percent)
{
    return Random(1, 100) <= percent;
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

// StackBlock and StackBlockPartial (0x71C4xx): a blow, a shot, an acid or a
// fire shield can be blocked. The Dracolich blocks without any experience.
static const army* s_blocked;

static bool blockDamage(const army* target, int& damage)
{
    if (!plugins() || !target)
        return false;
    combatManager& battle = *gpCombatManager;
    army* who = const_cast<army*>(target);
    int rank;
    const Talent* line = own(target, rank);
    int percent = target->armyType == eCreatureDracolich ? 20 : 0;
    int i;
    for (i = 0; line && i < TALENTS; ++i)
        if (line[i].kind == 'B')
            percent = int(modified(0, char(line[i].detail), line[i].level[rank]) + 0.5f);
    if (percent && chance(percent)) {
        s_blocked = target;
        // "game bug fixes extended.dll" (0x71C685) shows the pose of a defender in
        // place of the order itself. The blow without damage wakes the stack up.
        who->bShowAttackFrames = true;
        who->iShowAttackFrameType = cs_defend;
        battle.SpellEffect(eSpellEffectBlock, who, 100, false);
        who->Damage(0);
        tell(rankText(12, "The Stack managed to block the next attack").c_str());
        return true;
    }
    if (!line)
        return false;
    int odds = 0, part = damage;
    for (i = 0; i < TALENTS; ++i)
        if (line[i].kind == 'L') {
            // Above 100 the detail gives the odds, below the part that is held off.
            odds = line[i].detail >= 100 ? line[i].detail - 100 : line[i].level[rank];
            part = line[i].detail >= 100 ? line[i].level[rank] : line[i].detail + 1;
        }
    bool held = odds > 0 && chance(odds);
    if (bannerKind(*target) == 7 && chance(25)) {
        part = held ? max(part, 50) : 50;
        held = true;
        odds = max(odds, 25);
    }
    if (!held || part < 1)
        return false;
    battle.SpellEffect(eSpellEffectPartialBlock, who, 100, false);
    char text[512];
    _snprintf(text, sizeof(text) - 1, rankText(256,
        "The Stack partially deflected the attack ( %i%% of Damage, %i%% Chance)").c_str(), part, odds);
    text[sizeof(text) - 1] = 0;
    tell(text);
    part = min(part, 100);
    damage = int((__int64)damage * (100 - part) / 100);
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

// WoG's ReduceDefence skips zero at 0x75D47C. Before that branch,
// "game bug fixes extended.dll" (0x75D42C, handler 0x10005B10)
// stores the current defense in RD_Ret2, including zero from Frenzy.
// Claws already lowered the supplied defense. Apply an earned reduction
// to the same full defense and keep whichever protection is weaker.
int creatureArmor(const army* attacker, const army* target, int defense)
{
    if (!plugins() || !attacker || defense <= 0 || commanderUnit(attacker->armyType))
        return defense;
    if (attacker->armyType == eCreatureGhostBehemoth)
        return 0;
    int whole = defense;
    if (attacker->armyType == eCreatureYoungBehemoth)
        whole = int(whole + target->sMonInfo.defenseSkill * 0.4);
    else if (attacker->armyType == eCreatureAncientBehemoth)
        whole = int(whole + target->sMonInfo.defenseSkill * 0.8);
    int rank, left = whole;
    const Talent* line = own(attacker, rank);
    if (line) {
        const bool banner = bannerKind(*attacker) == 6;
        int i;
        for (i = 0; i < TALENTS && line[i].kind != 'b'; ++i) {}
        if (i < TALENTS) {
            float percent = max(0.0f, modified(0, char(line[i].detail), line[i].level[rank]));
            if (banner)
                percent += 25;
            percent = min(100.0f, percent);
            left = int(whole * (100.0f - percent) / 100.0f);
        } else if (banner)
            left = int(whole * 0.75);
    }
    return min(defense, left);
}

// WoG's own creatures know no fear, those of others learn it.
bool braveTalent(const army* who)
{
    return plugins() && ((who->armyType >= eCreatureSupremeArchangel && who->armyType <= eCreatureCommanderDefender + 8) ||
        flag(who, 'f') == 1);
}

// Monsters.cpp Fear2 asks HasNPCFear for every Commander type, even a
// summoned creature with its own Fear line in crexpbon.txt (178 and 187).
int fearsome(const combatManager& battle, int side)
{
    int count = 0;
    for (int i = 0; i < battle.numArmies[side]; ++i) {
        const army& stack = battle.Armies[side][i];
        if (stack.armyType == eCreatureAzureDragon || (plugins() &&
            (stack.armyType == eCreatureHellBaron || stack.armyType == eCreatureDarknessDragon ||
             (commanderUnit(stack.armyType) ? dreadful(&stack) : int(rate(&stack, 'F', 0)) != 0))))
            count += stack.numTroops;
    }
    return count;
}

bool rebornTalent(const army* who)
{
    return plugins() && flag(who, 'r', true) == 1;
}

int deathStare(const army* who)
{
    int percent = plugins() ? int(rate(who, 'E', 0)) : 0;
    return percent ? percent : 10;
}

int deathBlow(const army* who)
{
    const int natural = who->armyType == eCreatureBlackLord ? 20 : 0;
    const int percent = plugins() ? int(rate(who, 'e', float(natural))) : natural;
    return max(0, min(100, percent));
}

// PersonalHate (0x766E4E) gives an explicit matchup priority. A row
// can specify zero or even reduce damage against one kind of enemy.
int hatred(const army* who, int enemy, bool natural)
{
    int percent = natural ? 50 : 0;
    int rank;
    const Talent* line = plugins() ? own(who, rank) : NULL;
    for (int i = 0; line && i < TALENTS; ++i)
        if (line[i].kind == 'h' && line[i].detail == enemy) {
            int level = line[i].level[rank];
            percent = level > 200 ? (200 - level) * 10 : level * 10;
        }
    return percent;
}

int defending(const army* who, int bonus)
{
    return plugins() ? int(rate(who, 'd', float(bonus))) : bonus;
}

// Era.dll+7D948 takes 40% of the average health of the nine upgraded
// seventh-level creatures, or 20% of this stack's hit points if greater.
static int standardHealing(const army* who)
{
    __int64 health = 0;
    for (int town = 0; town < kNumTownTypes; ++town) {
        TCreatureType type = gDwellingType[town][TOWN_DWELLING_SLOTS - 1];
        health += akCreatureTypeTraits[type].hitPoints;
    }
    int amount = int(health * 40 / (100 * kNumTownTypes));
    return max(amount, int(who->sMonInfo.hitPoints / 5));
}

// Triggers.Hook_BattleDoRegenerate supersedes WoG's IsTroll. Native
// regeneration and the Elixir do not stack. A rank bonus adds health.
int healing(const army* who)
{
    const int type = who->armyType;
    const bool native = type == eCreatureWight || type == eCreatureWraith || type == eCreatureTroll;
    hero* leader = gpCombatManager->Heroes[who->group];
    const bool elixir = leader && leader->IsWieldingArtifact(eArtifactElixirOfLife);
    if (!plugins())
        return native || (elixir && (akCreatureTypeTraits[type].attributes & creatureAlive)) ? 50 : 0;

    const bool commander = commanderRegen(who, elixir);
    int amount = 0;
    if (native || type == eCreatureHellHydra || commander || (elixir && who->Is(creatureAlive)))
        amount = standardHealing(who);
    if (commander)
        return amount;

    int rank;
    const Talent* line = own(who, rank);
    for (int i = 0; line && i < TALENTS; ++i)
        if (line[i].kind == 'r')
            return amount + (chance(line[i].detail) ? line[i].level[rank] : 0);
    return amount;
}

bool farShot(const army* who) { return plugins() && rate(who, 'i', 0) > 0.5f; }
bool pastWalls(const army* who) { return plugins() && int(rate(who, 'o', 0)) != 0; }
bool closeShot(const army* who) { return plugins() && flag(who, 's') == 1; }
bool chargeTalent(const army* who) { return plugins() && flag(who, 'c') == 1; }
bool cheerfulTalent(const army* who) { return plugins() && flag(who, 'm') == 1; }
bool shelterTalent(const army* who) { return plugins() && flag(who, 'u') == 1; }
bool returnTalent(const army* who) { return plugins() && flag(who, 'b') != 0; }

// StackSubSpCost: the best stack of the hero makes spells cheaper. The discount
// of Mages belongs to their stack and grows with it.
int thriftTalent(const hero* who, int discount, bool mages)
{
    int best = mages ? discount : 0;
    if (!plugins())
        return best;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        int unit = who->heroArmy.armies[slot];
        int rank = slotRank(const_cast<armyGroup&>(who->heroArmy), slot);
        if (unit < 0 || unit >= kNumCreatureAndSiegeWeaponTypes || rank < 0)
            continue;
        float value = float(unit == eCreatureMage || unit == eCreatureArchMage ? discount : 0);
        for (int i = 0; i < TALENTS; ++i)
            if (g_talents[unit][i].kind == 'C') {
                value = modified(value, char(g_talents[unit][i].detail), g_talents[unit][i].level[rank]);
                best = max(best, int(value));
            }
    }
    return best;
}

// The details of the lines w, for one spell.
static bool ward(char detail, int spell, bool friendly)
{
    const TSpellTraits& s = akSpellTraits[spell];
    if (detail >= '6' && detail <= ':')
        return s.m_level <= detail - '5';
    if (detail == 'a' || (detail == 'A' && !friendly)) return (s.m_school & eSchoolAir) != 0;
    if (detail == 'f' || (detail == 'F' && !friendly)) return (s.m_school & eSchoolFire) != 0;
    if (detail == 'w' || (detail == 'W' && !friendly)) return (s.m_school & eSchoolWater) != 0;
    if (detail == 'e' || (detail == 'E' && !friendly)) return (s.m_school & eSchoolEarth) != 0;
    if (friendly)
        return false;
    if (detail >= '1' && detail <= '5')
        return s.m_level <= detail - '0';
    switch (detail) {
    case 'C': return spell == eSpellIceRay || spell == eSpellFrostRing;
    case 'L': return spell == eSpellLightningBolt || spell == eSpellChainLightning ||
                     spell == eSpellTitansLightningBolt;
    case 'R': return spell == eSpellFirestorm;
    case 'M': return spell == eSpellMeteorShower;
    case 'I': return spell == eSpellDecay;
    case 'B': return spell == eSpellBlind;
    case 'K': return spell == eSpellBerserk;
    case 'H': return spell == eSpellHypnotize;
    case 'S': return spell == eSpellMuckAndMire;
    case 'O': return spell == eSpellFireWall || spell == eSpellSpontaneousCombustion || spell == eSpellLandMine ||
                     spell == eSpellFirestorm || spell == eSpellFireShield || spell == eSpellFireblast;
    case 'D': return (spell >= eSpellMagicBolt && spell <= eSpellMeteorShower) || spell == eSpellFirestorm;
    case 'm': return spell == eSpellBlind || spell == eSpellBerserk || spell == eSpellSorrow ||
                     spell == eSpellHypnotize || spell == eSpellForgetfulness;
    }
    return false;
}

// DwarfResist and DwarfResistFriendly (0x71CDxx): the percentage of spells that
// fail against the stack, from the percentage by its nature.
int resistance(const army* who, int spell, int percent, bool friendly)
{
    int rank;
    const Talent* line = plugins() ? own(who, rank) : NULL;
    if (!line || unsigned(spell) >= kNumSpellsAndCreatureEffects)
        return percent;
    if (!friendly)
        percent = int(rate(who, 'W', float(percent)));
    for (int i = 0; i < TALENTS; ++i)
        if (line[i].kind == 'w' && line[i].level[rank] == 1) {
            if (friendly && line[i].detail == '0')
                percent = 0;
            else if (ward(char(line[i].detail), spell, friendly))
                percent = 100;
        }
    return percent;
}

bool keepsSpells(const army* who, int spell, int side)
{
    int rank;
    const Talent* line = plugins() ? own(who, rank) : NULL;
    for (int i = 0; line && i < TALENTS; ++i) {
        if (line[i].kind != 'w' || line[i].level[rank] != 1)
            continue;
        if (spell == eSpellDispel && (line[i].detail == 'P' ||
            (line[i].detail == 'p' && side != who->get_controlling_side())))
            return true;
        if (spell == eSpellDispelHelpful && line[i].detail == 'N')
            return true;
    }
    return false;
}

// GolemResist (0x71D5xx): the first line g takes the place of the protection
// that golems have by nature.
int spellShield(const army* who, int spell, int original, int damage)
{
    int rank, i;
    const Talent* line = plugins() ? own(who, rank) : NULL;
    if (!line)
        return damage;
    if (spell == eSpellFireShield)
        for (i = 0; i < TALENTS; ++i)
            if (line[i].kind == 'w' && line[i].level[rank] == 1 && line[i].detail &&
                strchr("9:45ODFf", line[i].detail))
                return 0;
    for (i = 0; i < TALENTS; ++i)
        if (line[i].kind == 'g')
            return max(0, int(original * (1.0f - line[i].level[rank] / 100.0f)));
    return damage;
}

// IntCastMassSpell (0x71CFxx): each line makes its own cast at the hex of the
// target, once the target fails to resist it.
static void castLines(army& actor, army& target, char kind, TSkillMastery mastery)
{
    int rank;
    combatManager& battle = *gpCombatManager;
    // Advanced Classes 14119, 16035. Titan's Thunder puts a basic spell
    // in the first free experience line of each original creature stack.
    const hero* owner = battle.Heroes[actor.group];
    bool thunder = kind == 'k' && advancedClasses() && actor.armyType < eCreatureCatapult &&
        !actor.Is(creatureSummoned | creatureClone) && owner && wornOnce(owner, eArtifactTitansThunder) &&
        talentRank(actor) >= 0;
    for (int i = 0; i < TALENTS; ++i) {
        const Talent* line = own(&actor, rank);
        if (!line || target.numTroops < 1)
            return;
        const bool extra = thunder && !line[i].kind;
        if (extra)
            thunder = false;
        else if (line[i].kind != kind)
            continue;
        const int spell = extra ? eSpellTitansLightningBolt : line[i].detail;
        const int percent = extra ? 25 : line[i].level[rank];
        if (!percent || spell >= kNumSpellsAndCreatureEffects || !chance(percent))
            continue;
        const int side = actor.get_controlling_side();
        if (spell == eSpellEarthquake && (side || !battle.combatTown))
            continue;
        if (battle.SpellCastWorks(SpellID(spell), side, &target, true, combatManager::eCasterCreature))
            battle.CastSpell(SpellID(spell), target.gridIndex, combatManager::eCasterCreature, -1, mastery, 3);
    }
}

void talentCast(army& actor, army& target, bool after)
{
    // IntCastMassSpell (crexpo.cpp 2218) skips all six kinds between computers.
    if (!plugins() || (!gpCombatManager->IsHuman[0] && !gpCombatManager->IsHuman[1]))
        return;
    castLines(actor, target, after ? 'a' : 'p', eMasteryExpert);
    castLines(actor, target, after ? 'K' : 'J', eMasteryAdvanced);
    castLines(actor, target, after ? 'k' : 'j', eMasteryBasic);
}

// The attack owns its actual target. An answer or nested strike cannot
// borrow the active stack's spell, even when both share an aimed hex.
bool canCastAfterHit(const army& actor, const army* target)
{
    return plugins() && gpCombatManager && &actor == gpCombatManager->get_current_army() &&
        actor.numTroops > 0 && target && target->numTroops > 0 &&
        combatManager::ValidHex(target->gridIndex) && gpCombatManager->cell[target->gridIndex].get_army() == target;
}

void talentHit(army& actor, army* target)
{
    if (!canCastAfterHit(actor, target))
        return;
    combatManager& battle = *gpCombatManager;
    int rank;
    for (int i = 0; i < TALENTS; ++i) {
        const Talent* line = own(&actor, rank);
        if (!line)
            return;
        const int spell = line[i].detail, percent = line[i].level[rank];
        if (line[i].kind != 'c' || !percent || spell >= kNumSpellsAndCreatureEffects ||
            (percent < 100 && !chance(percent)) ||
            !battle.SpellCastWorks(SpellID(spell), actor.get_controlling_side(), target, true,
                                   combatManager::eCasterCreature))
            continue;
        target->iPostPowSpellToCast = SpellID(spell);
        battle.PowEffect(eSpellEffectNone, 0);
        if (!canCastAfterHit(actor, target))
            return;
    }
}

static bool holds(const armyGroup* group, int unit)
{
    return group && group->IsMember(TCreatureType(unit));
}

// _SetUpBeforeBattle (0x7650xx): before the armies take their places some of
// WoG's creatures cheer their hero or trouble the enemy's until the battle ends.
void creatureOmens(combatManager& battle)
{
    if (!plugins() || omensReplaced())
        return;
    for (int side = 0; side < 2; ++side) {
        const armyGroup* group = battle.ArmyGroups[side];
        hero* ours = battle.Heroes[side];
        hero* theirs = battle.Heroes[1 - side];
        if (ours && holds(group, eCreatureSupremeArchangel))
            ++ours->moraleBonus;
        if (ours && holds(group, eCreatureGhostBehemoth))
            ours->luckBonus += 2;
        if (!theirs)
            continue;
        if (holds(group, eCreatureHellBaron))
            theirs->luckBonus = char(max(0, theirs->luckBonus - 1));
        if (holds(group, eCreatureBloodDragon))
            theirs->moraleBonus -= 2;
        else if (holds(group, eCreatureDracolich))
            --theirs->moraleBonus;
    }
}

static void enchant(army& who, int spell, TSkillMastery mastery, int turns = 1000)
{
    who.SetSpellInfluence(spell, turns, mastery, NULL);
}

// The spells that WoG's creatures are born with, renewed in each of their turns.
static void innate(army& who)
{
    switch (who.armyType) {
    case eCreatureLordOfThunder:
    case eCreatureArcticSharpshooter:
        enchant(who, eSpellAirShield, eMasteryExpert);
        break;
    case eCreatureGhostBehemoth:
        who.retaliationCount = 2;
        break;
    case eCreatureSacredPhoenix:
        enchant(who, eSpellFireShield, eMasteryBasic);
        enchant(who, eSpellSlayer, eMasteryExpert);
        break;
    case eCreatureHellSteed:
    case eCreatureLavaSharpshooter:
        enchant(who, eSpellFireShield, eMasteryBasic);
        break;
    case eCreatureEmissaryOfWar:
    case eCreatureEmissaryOfPeace:
    case eCreatureEmissaryOfMana:
    case eCreatureEmissaryOfLore:
        who.retaliationCount = 0;
        break;
    case eCreatureFireMessenger:
        enchant(who, eSpellProtectionFromFire, eMasteryExpert);
        break;
    case eCreatureEarthMessenger:
        enchant(who, eSpellProtectionFromEarth, eMasteryExpert);
        break;
    case eCreatureAirMessenger:
        enchant(who, eSpellProtectionFromAir, eMasteryExpert);
        break;
    case eCreatureWaterMessenger:
        enchant(who, eSpellProtectionFromWater, eMasteryExpert);
        break;
    case eCreatureWarZealot:
        enchant(who, eSpellBacklash, eMasteryExpert);
        break;
    case eCreatureSylvanCentaur:
        enchant(who, eSpellMirth, eMasteryExpert);
        break;
    default:
        break;
    }
    if (prayedFor(who.armyType))
        enchant(who, eSpellPrayer, eMasteryExpert);
}

// The spell of a line s for a whole side.
static void enchantSide(combatManager& battle, int side, int spell, bool resisted)
{
    for (int group = 0; group < 2; ++group)
        for (int i = 0; i < battle.numArmies[group]; ++i) {
            army& who = battle.Armies[group][i];
            if (who.numTroops < 1 || who.armyType < 0 || who.get_controlling_side() != side)
                continue;
            if (resisted) {
                int works = int(get_spell_work_chance(SpellID(spell), who.armyType, battle.Heroes[1 - side],
                                                      battle.Heroes[side]) * 100.0f);
                int resist = resistance(&who, spell, 100 - works, akSpellTraits[spell].m_karma > 0);
                if (resist >= 100 || Random(0, 100) <= resist)
                    continue;
            }
            enchant(who, spell, eMasteryExpert, 999);
        }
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

// A promotion grants the newly unlocked enchantments. Summons and
// renewal of existing spells run at their scheduled battle stages.
void applyLines(combatManager& battle, army& who, int earlier)
{
    int rank;
    const Talent* line;
    for (int i = 0; i < TALENTS && (line = own(&who, rank)) != NULL; ++i) {
        const int level = line[i].level[rank], detail = line[i].detail;
        const char kind = line[i].kind;
        if (kind == 's') {
            if (!level || detail >= kNumSpellsAndCreatureEffects ||
                (earlier >= 0 && line[i].level[earlier] >= level))
                continue;
            if (level < 4)
                enchant(who, detail, TSkillMastery(level), 999);
            else {
                if (level == 6)
                    enchant(who, detail, eMasteryExpert, 999);
                enchantSide(battle, who.get_controlling_side(), detail, level > 4);
            }
        } else if (earlier < 0 && (kind == 'u' || kind == 'U' || kind == 'l')) {
            const int day = roundNow();
            const int count = int(who.numTroops * level / 100.0f + 0.5f);
            if (battle.InPlacementPhase || who.origPos == -1 || count < 1 || !unitAvailable(detail))
                continue;
            if (kind == 'u' ? day != 1 : kind == 'U' ? day % 4 != 1 : day < 1)
                continue;
            summon(battle, who, detail, count, kind == 'l' ? creatureClone | creatureSummoned : 0, day > 1);
        }
    }
}

// _SetUpBeforeBattle2: all stacks are in place.
void creatureStart(combatManager& battle)
{
    if (!plugins())
        return;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& who = battle.Armies[side][i];
            plainRank(who);
            innate(who);
            applyLines(battle, who);
        }
    veteranTowers(battle);
}

// The guards of the Santa Gremlins. They stand still until the Gremlins die.
struct SantaGuard {
    army* santa;
    army* guard;
    int speed;
};
static SantaGuard s_santa[2 * combatManager::MAX_COMBAT_ARMIES];
static int s_santas;

void santaRelease(combatManager& battle)
{
    for (int i = 0; i < s_santas; ++i)
        if (s_santa[i].santa->numTroops < 1)
            s_santa[i].guard->sMonInfo.speed = s_santa[i].speed;
}

// _SetUpNewRound (0x760627), when the round of a stack starts.
void creatureTurn(army& who)
{
    if (!plugins())
        return;
    commanderRound(who);
    combatManager& battle = *gpCombatManager;
    int rank;
    const Talent* line = own(&who, rank);
    bool answers = line && bannerKind(who) == 8;
    for (int i = 0; line && i < TALENTS; ++i)
        answers = answers || line[i].kind == 'R';
    if (answers) {
        who.set_retaliation_count();
        who.retaliationCount += extraCounters(who);
    }
    innate(who);
    applyLines(battle, who);
    santaRelease(battle);
}

// MakeSGGuards (0x7627xx), once the armies stand where they will fight. The
// guards come from the hero's class and are as many as the Santa Gremlins.
//
//       G G
//      G @ G
//       G G
void santaGuards(combatManager& battle)
{
    s_santas = 0;
    if (!plugins())
        return;
    static const int around[6][2] = {{2, 0}, {-2, 0}, {-1, 1}, {-1, -1}, {1, 1}, {1, -1}};
    for (int side = 0; side < 2; ++side) {
        const int placed = battle.numArmies[side];
        for (int i = 0; i < placed; ++i) {
            army& santa = battle.Armies[side][i];
            if (santa.armyType != eCreatureSantaGremlin)
                continue;
            santa.m_faerieDragonSpell = eSpellIceRay;
            int type = eCreatureApprenticeGremlin;
            float count = float(santa.origNumTroops);
            if (battle.Heroes[side]) {
                type = int(battle.Heroes[side]->hero_class) / 2 * 14;
                if (type == eCreatureCentaur) {
                    type = eCreatureDwarf;
                    count = float(max(1, santa.origNumTroops / 2));
                } else if (type == eCreatureAirElemental)
                    type = eCreaturePixie;
            }
            int rank;
            const Talent* line = own(&santa, rank);
            for (int k = 0; line && k < TALENTS; ++k) {
                if (line[k].kind != 'G')
                    continue;
                if (line[k].detail != '=')
                    count = modified(count, char(line[k].detail), line[k].level[rank]);
                else if (line[k].level[rank] == 1)
                    ++type;
            }
            for (int n = 0; n < 6 && s_santas < 2 * combatManager::MAX_COMBAT_ARMIES; ++n) {
                const int hex = stepHalves(santa.gridIndex, around[n][0], around[n][1]);
                if (hex < 0 || int(count) < 1)
                    continue;
                army* guard = battle.AddArmy(ECombatSide(side), TCreatureType(type), int(count), hex, 0, 0);
                if (!guard)
                    continue;
                SantaGuard& entry = s_santa[s_santas++];
                entry.santa = &santa;
                entry.guard = guard;
                entry.speed = guard->sMonInfo.speed;
                guard->sMonInfo.speed = -1;
            }
        }
    }
    for (int i = 0; i < s_santas; ++i)
        s_santa[i].guard->numTroops *= henchGuards(s_santa[i].santa);
}

// WereWolf (0x7673AD), after a blow and before the lines a, K and k. The full
// moon makes the Werewolf rage, and its bite turns whole stacks more often.
void lycanthropy(army& actor, army& target)
{
    if (!plugins() || actor.armyType != eCreatureWerewolf)
        return;
    combatManager& battle = *gpCombatManager;
    const int night = ((gpGame->week - 1) * 7 + gpGame->day) % 28;
    const bool moon = night >= 14 && night <= 16 && &actor == turnStack();
    if (moon && battle.SpellCastWorks(eSpellBerserk, actor.get_controlling_side(), &actor, true,
                                      combatManager::eCasterCreature)) {
        battle.CastSpell(eSpellBerserk, actor.gridIndex, combatManager::eCasterCreature, -1, eMasteryNone, 3);
        actor.spellInfluence[eSpellBerserk] = 2;
    }
    const int type = target.armyType;
    if (type == eCreatureWerewolf || (type >= eCreatureAzureDragon && type <= eCreatureRustDragon) ||
        (type >= eCreatureSupremeArchangel && type <= eCreatureSacredPhoenix) ||
        (type >= eCreatureEmissaryOfWar && type <= eCreatureEmissaryOfLore) || commanderUnit(type) ||
        !target.Is(creatureAlive) || !chance(moon ? 40 : 20) || target.numTroops < 1)
        return;
    const int health = target.sMonInfo.hitPoints * target.numTroops;
    const int count = max(1, health / akCreatureTypeTraits[eCreatureWerewolf].hitPoints);
    const unsigned flags = target.sMonInfo.attributes & (creatureWaiting | creatureDone | creatureDefending);
    const int hex = target.gridIndex, slot = target.origPos;
    const ECombatSide side = target.group;
    std::string text = format_string(wogText(actor.numTroops == 1 ? Wog::WerewolfBiteOne : Wog::WerewolfBiteMany),
        actor.GetName(), target.GetName(), GetArmyName(eCreatureWerewolf, count));
    target.sMonInfo.m_numSpells = 0;
    target.Damage(health + 1);
    target.sMonInfo.attributes |= creatureSacrificed;
    target.bShowPowEffect = true;
    tell(text.c_str());
    battle.PowEffect(TSpellEffectID(0x33), 1);
    army* turned = battle.AddArmy(side, eCreatureWerewolf, count, hex, flags, true);
    if (turned) {
        turned->origPos = slot;
        inheritRank(*turned, target);
    }
}
}
