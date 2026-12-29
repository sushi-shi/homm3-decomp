#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "sskilltraits.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_actions.h"
#include "era_rule_host.h"
#include "era_actor.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_town_menu.h"
#include "module_memory.h"
#include "era_rematch.h"
#include "era_officers.h"
#include "era_career.h"
#include "era_hits.h"
#include "era_neutral.h"
#include "era_specialist.h"
#include "era_creatures.h"
#include "era_commanders.h"
#include "era_deploy.h"
#include "era_commander_window.h"
#include "era_machines.h"
#include "era_repairs.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_frame.h"
#include "era_window.h"
#include "bridge.h"
#include "era_store.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>
#include <string>

namespace Era {

static int faction(const hero* who)
{
    return unsigned(who->hero_class) < kNumHeroClasses ? who->hero_class/2 : 0;
}

// The Commander's record goes along to the next map of a campaign. A rule
// opens a number of it by name, such as State.career("commander.level").
static const Store::Run s_runs[] = {
    {CommanderStatus, 1, "commander.status"}, {CommanderFaction, 1, "commander.faction"},
    {CommanderLevel, 1, "commander.level"}, {CommanderExperience, 1, "commander.experience"},
    {CommanderAbilities, 1, "commander.abilities"}, {CommanderLessons, 1, "commander.lessons"},
    {CommanderRanks, 6, "commander.skill"}, {CommanderGear, 6, "commander.gear"},
    {CommanderBattles, 6, "commander.battles"}, {CommanderSpoils, 1, "commander.spoils"},
    {CommanderStoneRow, 4, "commander.stone"}, {CommanderResistance, 1, "commander.resistance"},
};
static const Store::Record s_record(s_runs, sizeof(s_runs) / sizeof(s_runs[0]));

static int recorded(int heroId, int place)
{
    return s_record.get(Store::ScopeCareer,heroId,place);
}

static void record(int heroId, int place, int value)
{
    s_record.set(Store::ScopeCareer,heroId,place,value);
}

// A class selector or a modifier may subscribe even when the map has
// no Commanders. Only the provider of the actual rules enables them.
static bool commanderRules(const CommanderRules& e, CommanderRulesResult& r)
{
    if (!handles(onCommanderRules) || !unitAvailable(eCreatureCommanderAttacker))
        return false;
    memset(&r,0,sizeof(r));
    r.limit = 6;
    r.maxLevel = 74;
    r.maxRank = 5;
    r.startingFaction = r.initialResistance = -1;
    return emit(e,r) && r.enabled;
}

static bool rules(const hero* who, CommanderRulesResult& r)
{
    if (!who || unsigned(who->id) >= kNumHeroes)
        return false;
    CommanderRules e = {who->id,faction(who)};
    e.starting = !recorded(who->id,CommanderStatus);
    e.profession = unsigned(who->hero_class)<kNumHeroClasses ? int(who->hero_class) : -1;
    return commanderRules(e,r);
}

bool commandersEnabled()
{
    CommanderRules e = {0};
    CommanderRulesResult r;
    return commanderRules(e,r);
}

bool enhancedCommanders()
{
    CommanderRules e = {0};
    CommanderRulesResult r;
    return commanderRules(e,r) && r.enhanced;
}

void saveCommander(int heroId, const Commander& c)
{
    record(heroId,CommanderStatus,c.status+1);
    record(heroId,CommanderFaction,c.faction);
    record(heroId,CommanderLevel,c.level);
    record(heroId,CommanderExperience,c.experience);
    record(heroId,CommanderAbilities,c.abilities);
    record(heroId,CommanderLessons,c.lessons);
    for (int i = 0; i < 6; ++i) {
        record(heroId,CommanderRanks+i,c.skills[i]);
        record(heroId,CommanderGear+i,c.equipment[i]+1);
        record(heroId,CommanderBattles+i,c.battles[i]);
    }
    for (int j = 0; j < 4; ++j)
        record(heroId,CommanderStoneRow+j,c.stones[j]);
    record(heroId,CommanderSpoils,c.spoils);
    record(heroId,CommanderResistance,c.resistanceRank);
}

static void empty(Commander& c, int type)
{
    memset(&c,0,sizeof(c));
    c.faction = type;
    for (int i = 0; i < 6; ++i)
        c.equipment[i] = -1;
}

static bool readCommander(const hero* who, const CommanderRulesResult& config, Commander& c)
{
    const int id = who->id;
    const int status = recorded(id,CommanderStatus);
    if (!status) {
        // A newly created hero can be inspected before the first change to
        // its roster. Preview the starting Commander without altering a save.
        empty(c,faction(who));
        if (config.starts) {
            if (config.startingFaction >= 0)
                c.faction = config.startingFaction;
            int learned = 0;
            for (int skill = 0; skill < 6; ++skill) {
                if (config.initialSkills[skill] > config.maxRank)
                    return false;
                c.skills[skill] = config.initialSkills[skill];
                if (c.skills[skill])
                    ++learned;
            }
            if (learned > config.limit || config.initialResistance > config.maxRank)
                return false;
            c.resistanceRank = config.initialResistance < 0 ? c.skills[4] : config.initialResistance;
            c.status = 1;
            c.abilities = config.initialAbilities;
        }
        return true;
    }
    c.status = status-1;
    c.faction = recorded(id,CommanderFaction);
    c.level = recorded(id,CommanderLevel);
    c.experience = recorded(id,CommanderExperience);
    c.abilities = recorded(id,CommanderAbilities);
    c.lessons = recorded(id,CommanderLessons);
    for (int i = 0; i < 6; ++i) {
        c.skills[i] = recorded(id,CommanderRanks+i);
        c.equipment[i] = recorded(id,CommanderGear+i)-1;
        c.battles[i] = recorded(id,CommanderBattles+i);
        if (unsigned(c.skills[i]) > 5 || c.equipment[i] < -1 ||
            (c.equipment[i] >= 0 && (c.equipment[i] < 146 || c.equipment[i] > 155)) ||
            unsigned(c.battles[i]) > 32767)
            return false;
    }
    for (int j = 0; j < 4; ++j) {
        c.stones[j] = recorded(id,CommanderStoneRow+j);
        if (unsigned(c.stones[j]) > 100000)
            return false;
    }
    c.spoils = recorded(id,CommanderSpoils) != 0;
    c.resistanceRank = recorded(id,CommanderResistance);
    return unsigned(c.status) <= 2 && unsigned(c.faction) < kNumTownTypes &&
        unsigned(c.level) <= 74 && c.experience >= -INT_MAX && unsigned(c.abilities) <= 32767 &&
        unsigned(c.resistanceRank) <= 5;
}

bool commanderState(hero* who, Commander& c, CommanderRulesResult& config)
{
    return rules(who,config) && readCommander(who,config,c);
}

bool commanderState(hero* who, Commander& c)
{
    CommanderRulesResult config;
    return commanderState(who,c,config);
}

void commanderRecord(hero* who, Commander& c)
{
    if (!commanderState(who,c))
        empty(c,faction(who));
}

// NPCOnlyInCastle (0x762B24, 0x762B76): a hero in the garrison without troops
// still defends the town as long as the Commander lives.
bool commanderGuards(int heroId)
{
    Commander c;
    CommanderRulesResult config;
    return unsigned(heroId) < kNumHeroes && commanderState(gpGame->GetHero(THeroID(heroId)),c,config) &&
        c.status == 1 && config.guards;
}

static int primary(const hero* who, int skill)
{
    return who->GetStoredPrimarySkill(skill) & 255;
}

bool commanderNumbers(hero* who, const Commander& npc, bool enhanced, CommanderStatsResult& r,
                      CommanderUse use, Officer* officer, const Officer* previous)
{
    if (!who || unsigned(who->id)>=kNumHeroes || !npc.status)
        return false;
    CommanderStats e = {{0}};
    e.npc = npc;
    e.enhanced = enhanced;
    e.context = use;
    e.hero = who->id;
    e.heroAttack = use == commanderEstimate ? primary(who,0) : who->GetPrimarySkill(ePriSkillAttack);
    e.heroDefense = use == commanderEstimate ? primary(who,1) : who->GetPrimarySkill(ePriSkillDefense);
    officerStats(who,e);
    if (previous)
        e.previous = *previous;
    memset(&r,0,sizeof(r));
    r.spell = r.additional = -1;
    if (!emit(e,r) || r.hp <= 0 || r.speed <= 0 || r.low > r.high)
        return false;
    for (int i = 0; i < 3; ++i) {
        const HitCast& effect = r.enchantments[i];
        if (!effect.turns ? (effect.spell || effect.rank) :
            (effect.spell < eSpellFirstCombatSpell || effect.spell >= kNumSpells ||
             !(akSpellTraits[effect.spell].m_flags & SPELL_FLAG_DURATION)))
            return false;
    }
    if (!r.displayPower)
        r.displayPower = r.power;
    if (officer)
        *officer = e.officer;
    return true;
}

// Only RealClickNPC runs CO0 (npc.cpp 2541). AddExp and ShowBFNPCInfo
// open the same window without the script's temporary stat changes.
static bool viewCommander(hero* who, const CommanderRulesResult& config, const Commander& c,
                          CommanderStatsResult& stats, CommanderView& view, CommanderUse use)
{
    memset(&view,0,sizeof(view));
    if (!commanderNumbers(who,c,config.enhanced!=0,stats,use))
        return false;
    view.who = who;
    view.npc = &c;
    view.stats = &stats;
    view.enhanced = config.enhanced != 0;
    view.commands = who->playerOwner >= 0 && who->playerOwner == giCurPlayer && gpGame->IsLocalHuman(giCurPlayer);
    return true;
}

// The specialty and the table of skill bonuses can change between maps.
struct CommanderValue {
    int fields[CommanderFields+6];
    int worth;
};
static CommanderValue s_values[kNumHeroes];

bool commanderStats(hero* who, CommanderStatsResult& r, CommanderUse use,const Officer* previous)
{
    CommanderRulesResult config;
    Commander c;
    return rules(who,config) && readCommander(who,config,c) && c.status &&
        commanderNumbers(who,c,config.enhanced!=0,r,use,NULL,previous);
}

// Only a living Commander contributes to a hero's army estimate.
int commanderWorth(const hero* who)
{
    if (!who || unsigned(who->id) >= kNumHeroes || !handles(onCommanderStats))
        return 0;
    CommanderValue now = {{0}};
    for (int i = 0; i < CommanderFields; ++i)
        now.fields[i] = recorded(who->id,i);
    now.fields[CommanderFields] = primary(who,0) | primary(who,1) << 8;
    now.fields[CommanderFields+1] = careerValue(who->id,CommanderPath) << 16 ^ careerValue(who->id,CommanderKills);
    now.fields[CommanderFields+2] = careerValue(who->id,InheritedPath);
    now.fields[CommanderFields+3] = careerValue(who->id,SecondPassive);
    now.fields[CommanderFields+4] = careerValue(who->id,AncientTotal);
    now.fields[CommanderFields+5] = who->Level;
    CommanderValue& known = s_values[who->id];
    if (known.worth && !memcmp(known.fields,now.fields,sizeof(now.fields)))
        return known.worth;
    hero* owner = gpGame->GetHero(who->id);
    CommanderRulesResult config;
    Commander c;
    CommanderStatsResult s;
    if (rules(owner,config) && readCommander(owner,config,c) && c.status == 1 &&
        commanderNumbers(owner,c,config.enhanced!=0,s,commanderEstimate))
        now.worth = s.worth;
    known = now;
    return now.worth;
}

i32 commandedValue(const armyGroup& group, i32 creatures)
{
    if (!plugins() || !gpGame)
        return creatures;
    // A town, a detached estimate and a hero's own army can all be
    // queried in any order. Only the exact hero army has an officer.
    const size_t first = reinterpret_cast<size_t>(gpGame->GetHero(THeroID(0)));
    const size_t offset = reinterpret_cast<size_t>(&group)-first;
    if (offset >= kNumHeroes*sizeof(hero))
        return creatures;
    const hero* owner = gpGame->GetHero(THeroID(offset/sizeof(hero)));
    if (&owner->heroArmy != &group)
        return creatures;
    const __int64 value = __int64(creatures)+commanderWorth(owner);
    // GEM caps creatures alone before this separate overflow fallback.
    return value < 0 || value >= INT_MAX-500 ? INT_MAX-Random(550,600) : i32(value);
}

}

namespace Era {

// Keep the position and identity together. AddArmy can recycle a dead
// summoned stack's slot, including between the attack and DoVictory.
struct BattleCommander {
    hero* owner;
    army* unit;
    int generation;
    int type;
    int level;
    int mana;
    int abilities;
    bool enhanced;
    char hint[512];
    CommanderStatsResult stats;
};

static BattleCommander s_officers[2];

// npc.cpp IsNPCNotCreature. CO-3 and CO-4 give the whole lineup of
// the respective side an officer record. A hero's own Commander keeps
// its record to itself. Summoning the creature with BU:S creates neither.
static const BattleCommander* battleRecord(const army& actor)
{
    if (!commanderUnit(actor.armyType))
        return NULL;
    const BattleCommander& o = s_officers[actor.armyType >= eCreatureCommanderDefender ? 1 : 0];
    if (!o.owner)
        return o.unit ? &o : NULL;
    return o.unit==&actor && o.generation==stackGeneration(actor) ? &o : NULL;
}

static const BattleCommander* officer(const army* actor)
{
    if (!actor || unsigned(actor->group) >= 2)
        return NULL;
    const BattleCommander* o = battleRecord(*actor);
    return o == &s_officers[actor->group] && (!o->owner || actor->armyType == o->type) ? o : NULL;
}

bool commanderHasRecord(const army& actor)
{
    return battleRecord(actor) != NULL;
}

// Enhanced Creature Information, AddCommanderSkills (0x10009D74).
// The smaller portrait shows the skills of the side's hero, or of
// the additional Commander on a side without a hero (CO-3, CO-4).
int commanderAbilities(const army* actor, hero* owner)
{
    if (actor) {
        if (unsigned(actor->group) >= 2)
            return 0;
        owner = gpCombatManager->Heroes[actor->group];
        if (!owner)
            return s_officers[actor->group].abilities;
    }
    Commander c;
    return owner && commanderState(owner,c) ? c.abilities : 0;
}

void beginCommanders()
{
    beginOfficers();
    beginHits();
    memset(s_officers,0,sizeof(s_officers));
}

// What a commander may learn (npc.cpp:1526, SetMonInitPars).
enum { SpecialPowers = creatureShootingArmy | creatureNoMeleePenalty | creatureFlyingArmy | creatureFreeAttack |
    creatureMultiHeaded | creatureHasExtendedAttack | creatureDragon | creatureTwoAttacks };

// NPC::ToHint (npc.cpp:1147). The abbreviations in the language table
// have their own order, different from the bits of the paired skills.
static void battleHint(BattleCommander& o)
{
    const CommanderTexts texts(o.enhanced);
    const int faction = (o.type-eCreatureCommanderAttacker)%kNumTownTypes;
    TCreatureTypeTraits& t = o.unit->sMonInfo;
    const std::string hint = texts.battleHint(faction,o.level+1,o.abilities,int(t.m_numSpells),o.stats);
    strncpy(o.hint,hint.c_str(),sizeof(o.hint)-1);
    o.hint[sizeof(o.hint)-1] = 0;
    t.special_ability = o.hint;
}

// Create this Commander's starting traits before applying the hero's
// bonuses. Other stacks of the same creature keep the map's base traits.
int putCommander(combatManager& battle, int side, int index, bool bank)
{
    if (unsigned(side) >= 2 || unsigned(index) >= combatManager::MAX_COMBAT_ARMIES)
        return 0;
    hero* who = battle.Heroes[side];
    CommanderRulesResult config;
    Commander c;
    BattleCommander& o = s_officers[side];
    Officer officer = {0};
    if (!rules(who,config) || gpGame->GetHero(who->id) != who ||
        unsigned(who->playerOwner) >= kNumPlayers ||
        !readCommander(who,config,c) || c.status != 1 ||
        !commanderNumbers(who,c,config.enhanced!=0,o.stats,commanderBattle,&officer))
        return 0;
    BattleDeploy plan = {0};
    plan.level = c.level;
    plan.faction = c.faction;
    plan.limit = extraMachineLimit();
    commanderDeployment(plan, battle, side, bank);
    if (!plan.commanderHex)
        return 0;
    const CommanderStatsResult& s = o.stats;
    o.type = eCreatureCommanderAttacker + side*kNumTownTypes + c.faction;
    o.owner = who;
    o.level = c.level;
    o.mana = who->mana;
    o.enhanced = config.enhanced != 0;
    o.abilities = c.abilities;
    TCreatureTypeTraits t = creatureTable[o.type];
    t.attackSkill = s.attack;
    t.defenseSkill = s.defense;
    t.hitPoints = s.hp;
    t.speed = s.speed;
    t.damageLowBound = s.low;
    t.damageHighBound = s.high;
    t.m_numSpells = s.casts;
    t.numShots = s.shots;
    t.attributes &= ~SpecialPowers;
    if (s.ranged) t.attributes |= creatureShootingArmy | creatureNoMeleePenalty;
    if (s.flight) t.attributes |= creatureFlyingArmy;
    if (s.freeAttack) t.attributes |= creatureFreeAttack;
    if (s.adjacent) t.attributes |= creatureMultiHeaded;
    if (s.breath) t.attributes |= creatureHasExtendedAttack | creatureDragon;
    if (s.twice) t.attributes |= creatureTwoAttacks;
    if (s.undead) t.attributes |= creatureUndead;
    army& a = battle.Armies[side][index];
    a.Init(TCreatureType(o.type),1,who,ECombatSide(side),index,plan.commanderHex,-1,&t);
    a.LoadResources();
    o.unit = &a;
    o.generation = stackGeneration(a);
    battleHint(o);
    // npc.cpp:1629 and game bug fixes extended.dll at 0x492A63.
    // The spell cursor reads the same stack field as for a Faerie Dragon.
    a.m_faerieDragonSpell = s.spell;
    // A Shaman takes the hero's part of the attack and defense once more.
    a.sMonInfo.attackSkill += (a.sMonInfo.attackSkill-s.attack)*s.share/100;
    a.sMonInfo.defenseSkill += (a.sMonInfo.defenseSkill-s.defense)*s.share/100;
    joinOfficer(&a,who,officer,s);
    commanderRound(a);
    if (!plan.support)
        return 1;
    const int machine = plan.support == 1 ? eCreatureFirstAidTent : eCreatureBallista;
    return 1 + addMachines(battle, who, side, index+1, machine, plan.number, bank);
}

// A bank captain has no hero or permanent training record. Its deployment
// snapshot is shared by the other Commander stacks of the same side.
static void deployGuard(army& actor,const CommanderStatsResult& stats);

void guardOfficer(army& actor,int flags,const CommanderStatsResult& stats)
{
    BattleCommander& o=s_officers[actor.group];
    if (o.unit)
        return;
    o.unit=&actor;
    o.generation=stackGeneration(actor);
    o.type=actor.armyType;
    o.level=0;
    o.abilities=flags;
    o.stats=stats;
    deployGuard(actor,o.stats);
}

// npc.cpp:1591-1641 applies the CO-4 record to every defending Commander
// creature, including those of another class in an earlier slot.
void applyGuardOfficer(army& actor)
{
    const BattleCommander* o=officer(&actor);
    if (!o || o->owner || (o->unit==&actor && o->generation==stackGeneration(actor)))
        return;
    deployGuard(actor,o->stats);
}

static void deployGuard(army& actor,const CommanderStatsResult& s)
{
    TCreatureTypeTraits& t=actor.sMonInfo;
    t.attackSkill=s.attack;
    t.defenseSkill=s.defense;
    t.damageLowBound=s.low;
    t.damageHighBound=s.high;
    t.speed=actor.origSpeed=s.speed;
    t.hitPoints=actor.origHitPoints=s.hp;
    t.m_numSpells=s.casts;
    actor.m_faerieDragonSpell=s.spell;
    t.attributes&=~SpecialPowers;
    if (s.freeAttack)
        t.attributes|=creatureFreeAttack;
    if (s.ranged) {
        t.attributes|=creatureShootingArmy|creatureNoMeleePenalty;
        t.numShots=s.shots;
    }
    if (s.adjacent)
        t.attributes|=creatureMultiHeaded;
    if (s.twice)
        t.attributes|=creatureTwoAttacks;
    if (s.flight)
        t.attributes|=creatureFlyingArmy;
    if (s.breath)
        t.attributes|=creatureHasExtendedAttack | creatureDragon;
    if (s.undead)
        t.attributes|=creatureUndead;
    commanderRound(actor);
}

// The losses are noted once the battle is over ("game bug fixes extended" takes out
// the call at 0x76B3A0, the one at 0x75D2F4 is left). A computer's hero has its levels
// checked before that, so its Commander still learns from the battle it fell in.
void BattleOutcome::finishCommanders(combatManager& battle)
{
    for (int side = 0; side < 2; ++side) {
        const BattleCommander& o = s_officers[side];
        const bool survived = o.unit && officer(o.unit) && o.unit->numTroops > 0;
        if (o.unit && o.owner && battle.Heroes[side] == o.owner) {
            Participant& p = m_commanders[side];
            p.id = o.owner->id;
            p.owner = o.owner->playerOwner;
            p.faction = o.type - eCreatureCommanderAttacker - side*kNumTownTypes;
            p.survived = survived;
        }
        finishHits(o.owner,side,survived);
        finishOfficer(side);
    }
    memset(s_officers,0,sizeof(s_officers));
}

enum CommanderMoment {
    CommanderNewRound = CommanderActionPhaseRound, CommanderStackTurn = CommanderActionPhaseTurn,
    CommanderAfterStrike = CommanderActionPhaseStrike
};

// Only the stack selected by the combat manager may act. A summoned
// Commander creature can have a turn without its own persistent record.
static bool commanderAction(const army& actor,const BattleCommander* o,CommanderMoment phase,
                            CommanderAction& e,CommanderActionResult& r)
{
    if (!handles(onCommanderAction) || !commanderUnit(actor.armyType))
        return false;
    e.phase=phase;
    e.faction=(actor.armyType-eCreatureCommanderAttacker)%kNumTownTypes;
    e.hero=-1;
    if (o) {
        e.record=true;
        e.level=o->level;
        e.abilities=o->abilities;
        e.enhanced=o->enhanced;
        if (o->owner)
            e.hero=o->owner->id;
    }
    if (phase!=CommanderAfterStrike)
        e.target=-1;
    r.spell=r.through=-1;
    return emit(e,r);
}

// Record mana at the point requested by the rule. A refund may never
// exceed the amount spent or the capacity of the hero's mana field.
static void returnMana(BattleCommander& o)
{
    combatManager& battle = *gpCombatManager;
    if (!o.owner || o.unit->numTroops != 1 || battle.InPlacementPhase)
        return;
    CommanderAction e={0};
    CommanderActionResult r={0};
    e.previous=o.mana;
    e.mana=o.owner->mana;
    e.knowledge=highSkills() ? o.owner->GetPrimarySkill(ePriSkillKnowledge) :
                               o.owner->GetStoredPrimarySkill(ePriSkillKnowledge);
    e.intelligence=o.owner->SSLevel[eSecSkillIntelligence];
    if (!commanderAction(*o.unit,&o,CommanderNewRound,e,r))
        return;
    if (r.restore && (r.restore>e.previous-e.mana || r.restore>SHRT_MAX-e.mana))
        return;
    if (r.restore)
        o.owner->mana=short(e.mana+r.restore);
    if (r.remember)
        o.mana=o.owner->mana;
    if (r.restore && !battle.IsQuickCombat())
        battle.SpellEffect(0x4B,o.unit->group ? 16 : 0,0x128,false);
}

// 27 wog, lines 101-107. BM:U4 belongs to this stack, even when several
// creatures share CO-4. The spell changes even after the last charge.
void commanderTurn(army& actor)
{
    if (!commanderUnit(actor.armyType))
        return;
    CommanderAction e={0};
    CommanderActionResult r={0};
    if (!commanderAction(actor,officer(&actor),CommanderStackTurn,e,r) || r.spell<0 ||
        (r.through>=0 && r.through<r.spell))
        return;
    actor.m_faerieDragonSpell = r.through>r.spell ? SRandom(r.spell,r.through) : r.spell;
}

// AddMagic2NPC, at the start of each round.
void commanderRound(army& actor)
{
    const BattleCommander* o = officer(&actor);
    if (!o)
        return;
    const CommanderStatsResult& s=o->stats;
    if (s.counters)
        actor.retaliationCount=s.counters;
    if (s.ward && s.wardRounds) {
        const SpellID spell=s.ward==1 ? eSpellFireShield : eSpellBacklash;
        actor.SetSpellInfluence(spell,s.wardRounds,TSkillMastery(s.wardMastery),NULL);
    }
    returnMana(s_officers[actor.group]);
}

bool ballistaMaster(const hero* who)
{
    hero* owner=const_cast<hero*>(who);
    CommanderRulesResult config;
    Commander c;
    CommanderStatsResult s;
    return plugins() && who && commanderState(owner,c,config) && c.status==1 &&
        commanderNumbers(owner,c,config.enhanced!=0,s,commanderPlain) && s.aim;
}

void commanderSpellChange(army& actor,int spell)
{
    if (officer(&actor) && spell>=0)
        actor.m_faerieDragonSpell=spell;
}

int commanderSpell(const army& actor)
{
    const BattleCommander* o = officer(&actor);
    return o && actor.sMonInfo.m_numSpells > 0 ? actor.get_dragon_spell() : -1;
}

bool commanderCanCast(const army& actor, int hex)
{
    int id = commanderSpell(actor);
    int side = actor.get_controlling_side();
    combatManager& battle = *gpCombatManager;
    if (id < 0 || !battle.can_cast_spells(ECombatSide(side),false))
        return false;
    if (!combatManager::ValidHex(hex))
        return false;
    // As for a Faerie Dragon (0x44756E): the spell has to work on the troops that stand there.
    // Soul Eaters raise no troops that are all dead, and elementals need somebody to point at.
    const army* target = battle.cell[hex].get_army();
    return target && battle.ValidSpellTargetArmy(SpellID(id),side,target,true,combatManager::eCasterCreature);
}

void commanderCast(army& actor, int hex)
{
    const BattleCommander* o = officer(&actor);
    if (!o)
        return;
    // army::cast_spell has already debited the charge.
    if (o->owner)
        battleHint(s_officers[actor.group]);
    const SpellID spell = actor.get_dragon_spell();
    if (unsigned(spell) >= kNumSpells)
        return;
    const CommanderStatsResult& s = o->stats;
    combatManager& battle = *gpCombatManager;
    int side = actor.get_controlling_side();
    TCreatureType previous = battle.SummonedElemental[side];
    if (!officerCast(actor,hex,spell,s.power))
        battle.CastSpell(spell,spell >= eSpellSummonFireElemental ? 0 : hex,
                         combatManager::eCasterCreature,-1,TSkillMastery(s.spellRank),s.power);
    if (spell >= eSpellSummonFireElemental && s.mixedSummons)
        battle.SummonedElemental[side] = previous;
}

// "27 wog - enhanced commanders.erm" line 175: once the action is over, after its morale.
void commanderSecondSpell(combatManager& battle)
{
    const army* actor = battle.get_current_army();
    const BattleCommander* o = battle.giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL ? officer(actor) : NULL;
    const int hex = battle.giNextActionGridIndex;
    if (!o || o->stats.additional < 0 || !combatManager::ValidHex(hex))
        return;
    const SpellID spell = SpellID(o->stats.additional);
    const TSkillMastery rank=TSkillMastery(o->stats.spellRank);
    if (battle.ValidSpellTarget(spell,rank,hex,actor->get_controlling_side(),true,
                                combatManager::eCasterCreature))
        battle.CastSpell(spell,hex,combatManager::eCasterCreature,-1,rank,o->stats.power);
}

int commanderDefense(const army* attacker, int defense)
{
    const BattleCommander* o = officer(attacker);
    return o ? int(__int64(defense)*(100-o->stats.penetration)/100) : defense;
}

bool commanderCharge(const army* attacker)
{
    const BattleCommander* o = officer(attacker);
    return o && o->stats.charge && !attacker->Is(creatureShootingArmy);
}

bool commanderBlock(army* recipient)
{
    const BattleCommander* o = officer(recipient);
    if (!o || !o->stats.block || Random(1,100) > o->stats.block)
        return false;
    // "game bug fixes extended.dll" (0x76E7D7) shows the pose of a defender in place
    // of the order itself, and nothing of the blow is left (0x76E80B).
    // Bank Commanders can share the skill. The struck stack shows the block.
    recipient->bShowAttackFrames = true;
    recipient->iShowAttackFrameType = cs_defend;
    if (gpCombatManager && !gpCombatManager->IsQuickCombat()) {
        gpCombatManager->SpellEffect(eSpellEffectOfficerBlock,recipient,combatManager::DEFAULT_FRAME_DELAY,false);
        if (gpCombatManager->mainWindow)
            gpCombatManager->mainWindow->combat_message(CommanderTexts::notice(CommanderTexts::Blocked).c_str(),true,false);
    }
    return true;
}

int commanderPower(const army& actor)
{
    // GetNPCMagicPower (0x76BEEA) uses the hero's record only for that
    // commander's own stack. NPCAttack0 initializes CO-3 and CO-4 to 1.
    const BattleCommander* o=battleRecord(actor);
    return o ? o->stats.power : 1;
}

int commanderResist(const army* recipient, int damage)
{
    const BattleCommander* o = officer(recipient);
    return o ? int(__int64(damage)*(100-o->stats.absorb)/100) : damage;
}

// npc.cpp HasNPCFear checks the hero's own Commander or the side's
// additional Commander record for the combined Attack and Hit Points skill.
bool dreadful(const army* stack)
{
    const BattleCommander* o = stack ? battleRecord(*stack) : NULL;
    return o && o->stats.fear;
}

// WoG 27 lets Resurrection reach a Commander, who is not alive (0x5A4029 and
// 0x5A40C1).
bool revivable(const army* fallen)
{
    if (fallen->Is(creatureAlive))
        return true;
    if (!commanderUnit(fallen->armyType))
        return false;
    CommanderRules e={0,(fallen->armyType-eCreatureCommanderAttacker)%kNumTownTypes};
    CommanderRulesResult config;
    return commanderRules(e,config) && config.resurrect;
}

bool commanderOverWalls(const army* shooter)
{
    const BattleCommander* o = officer(shooter);
    return o && o->stats.overWalls;
}

bool commanderLongShot(const army* shooter)
{
    const BattleCommander* o = officer(shooter);
    return o && o->stats.longShot;
}

bool commanderParalyzes(const army* attacker)
{
    const BattleCommander* o = officer(attacker);
    return o && o->stats.paralyze && Random(1,100) > 100-o->stats.paralyze;
}

bool commanderPoison(const army* a)
{
    const BattleCommander* o = officer(a);
    return o && o->stats.poison;
}

// Return how many creatures the stare kills. The caller checks that the victim
// is alive.
int commanderStare(const army* attacker, const army* target, bool paralyzed)
{
    const BattleCommander* o = officer(attacker);
    if (!o || !o->stats.deathStare || !target || !unitAvailable(target->armyType))
        return 0;
    CommanderAction e={0};
    CommanderActionResult r={0};
    e.target=target->armyType;
    e.tier=akCreatureTypeTraits[target->armyType].level;
    e.count=max(0,target->numTroops);
    e.paralyzed=paralyzed;
    if (!commanderAction(*attacker,o,CommanderAfterStrike,e,r) || r.kills>e.count || (r.kills && r.poison))
        return 0;
    army* victim = const_cast<army*>(target);
    if (r.poison && Random(1,100)<=r.poison && victim->numTroops>0 &&
        gpCombatManager->SpellCastWorks(eSpellPoison,attacker->get_controlling_side(),
                                        target,true,combatManager::eCasterCreature))
        victim->iPostPowSpellToCast = eSpellPoison;
    if (r.clearEffect)
        gpCombatManager->PowEffect(eSpellEffectNone,0);
    return r.kills;
}

// Advanced classes have their own rules for these two abilities of an
// officer with a hero.
bool commanderHeals(const army* actor)
{
    const BattleCommander* o = officer(actor);
    return o && o->owner && o->stats.heal;
}

bool commanderBlocks(const army* actor)
{
    const BattleCommander* o = officer(actor);
    return o && o->owner && o->stats.intercept;
}

bool commanderRegen(const army* actor, bool elixir)
{
    const BattleCommander* o = officer(actor);
    return o && (o->stats.regeneration || (elixir && !actor->Is(creatureUndead)));
}

int commanderRetals(const army* actor)
{
    const BattleCommander* o = officer(actor);
    return o && o->stats.counters ? o->stats.counters-1 : 0;
}

// NPC::ToText(0,1,0) (trainer.erm 3194 and npc.cpp 2606). Even the
// owner can only look at the Commander and his equipment.
bool commanderSheet(hero* who)
{
    Commander c;
    CommanderRulesResult config;
    CommanderStatsResult stats;
    CommanderView view;
    if (!who || !rules(who,config) || !readCommander(who,config,c) || !c.status ||
        !viewCommander(who,config,c,stats,view,commanderPlain))
        return false;
    view.commands = false;
    int slot;
    showCommander(view,slot);
    return true;
}

// ShowBFNPCInfo (npc.cpp:2591, 0x76EB79) looks up the stack itself
// before falling back to the additional Commander of its side.
bool commanderSheet(const army& actor)
{
    const BattleCommander* o = battleRecord(actor);
    if (!o)
        return false;
    if (o->owner)
        return commanderSheet(o->owner);
    Commander c;
    empty(c,(o->type-eCreatureCommanderAttacker)%kNumTownTypes);
    c.status = 1;
    c.abilities = o->abilities;
    CommanderView view = {0};
    view.npc = &c;
    view.stats = &o->stats;
    view.enhanced = enhancedCommanders();
    int slot;
    showCommander(view,slot);
    return true;
}
} // namespace Era
