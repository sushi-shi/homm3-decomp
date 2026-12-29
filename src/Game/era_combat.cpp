#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "army.h"
#include "soundmgr.h"
#include "creaturetype.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "csprite.h"
#include "misc.h"
#include "era.h"
#include "era_factions.h"
#include "era_field.h"
#include "era_site_battle.h"
#include "era_repairs.h"
#include "era_dialog.h"
#include "era_difficulty.h"
#include "era_mastery.h"
#include "era_engineering.h"
#include "era_officers.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_strikes.h"
#include "era_damage.h"
#include "era_machines.h"
#include "era_instinct.h"
#include "era_health_bars.h"
#include "era_commanders.h"
#include "era_battle.h"
#include "era_battle_hooks.h"
#include "era_actions.h"
#include "era_rounds.h"
#include "battle_turns.h"
#include "era_magic.h"
#include "era_ranks.h"
#include "era_talents.h"
#include "modpicture.h"
#include "artifact.h"
#include "text.h"
#include "kb.h"
#include "inputmgr.h"
#include "winmgr.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

namespace Era {
static void replace(std::string& line, const char* key, const char* value)
{
    size_t pos = line.find(key);
    if (pos != std::string::npos)
        line.replace(pos, strlen(key), value);
}

static void show(const army* stack, const char* text, TSpellEffectID effect,
                 const char* sound = NULL)
{
    if (!text[0] || !gpCombatManager || gpCombatManager->IsQuickCombat() || !gpCombatManager->mainWindow)
        return;
    std::string line = text;
    const char* name = stack->GetName();
    replace(line, "@mon@", name);
    replace(line, "@halfling@", name);
    gpCombatManager->mainWindow->combat_message(line.c_str(), true, false);
    // ES 750 and 995 all use SN:P followed by BM:V.
    // The animation starts with the sound and never waits for it to finish.
    if (sound)
        launch_sample(sound);
    if (effect != eSpellEffectNone)
        gpCombatManager->SpellEffect(effect, const_cast<army*>(stack), 100, false);
}

void actionNotice(const army& actor, const char* text, bool frenzy)
{
    show(&actor, text, frenzy ? eSpellEffectFrenzy : eSpellEffectNone, frenzy ? "FRENZY.wav" : NULL);
}

const char* battlefield(combatManager& battle, const type_point& point, const char* standard)
{
    if (!handles(onBattlefield) || !point.is_valid() || siteFog())
        return standard;
    NewmapCell* tile = gpGame->get_cell(point);
    Battlefield e = {tile->get_map_object(), tile->objectIndex, tile->GroundSet, battle.m_magicTerrain,
                     battle.Heroes[1] != NULL && !randomLeader(), battle.combatTown != NULL, battle.IsQuickCombat()};
    BattlefieldResult r = {0};
    if (!emit(e,r) || !r.stem[0] || strspn(r.stem, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != strlen(r.stem))
        return standard;
    static char files[101][13];
    int count = 0;
    for (int i = -1; i < 100; ++i) {
        char file[20];
        if (i < 0)
            sprintf(file, "Bk%s.pcx", r.stem);
        else
            sprintf(file, "Bk%s%d.pcx", r.stem, i);
        if (bitmapAvailable(file) || ResourceManager::HasModPicture(file))
            strcpy(files[count++], file);
    }
    if (!count)
        return standard;
    Backdrop choice = { count, tile->GroundIndex & 255 };
    BackdropResult pick = {0};
    if (!emit(choice,pick) || pick.index >= count)
        return standard;
    return files[pick.index];
}

int armor(const army* enemy, const army* target, int defense)
{
    defense = creatureArmor(enemy, target, commanderDefense(enemy, defense));
    return defense == 0 ? 0 : machineArmor(enemy, defense);
}

static bool vacant(combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !battle.cell[hex].HasArmy() && !(battle.cell[hex].attributes & hexcell::IS_OBSTACLIZED);
}

bool openHex(combatManager& battle, int hex)
{
    return vacant(battle,hex) && !battle.IsInMoat(hex,NULL) && !battle.HexIsBlocked(hex);
}

// OnStackToStackDamage, at the end of army::adjust_damage. Of the real hits only
// blows and shots come here.
int stackDamage(const army* attacker, const army* defender, int damage, bool ranged, bool simulated)
{
    damage = combatClamp(damage);
    const int untouched = damage;
    damage = damaging(attacker, *defender, attacker->get_controller(), -1, untouched, damage, ranged, simulated);
    if (ranged)
        damage = machineDamage(attacker,damage,untouched,simulated);
    if (!simulated && openingShot())
        damage = openingShot();
    damage = weighHit(attacker,defender,damage,untouched,ranged,simulated);
    return adjustImpact(*attacker, *defender, untouched, damage, ranged, !simulated);
}

// OnMonsterPhysicalDamage for blows and shots. "lands" is false for a blow that
// the scripts have stopped, which still counts in the report with its damage.
int physicalDamage(const army* attacker, const army* defender, int damage, bool ranged, bool indirect,
                   bool& lands, int* preyHp, bool* blind)
{
    if (preyHp)
        *preyHp = 0;
    if (blind)
        *blind = false;
    bool blocked = false;
    const int kind = hitKind(attacker,ranged,indirect);
    damage = strikeHit(attacker,defender,damage,ranged,indirect,false,blocked);
    if (kind != kindBehind)
        damage = physicalImpact(PhysicalReaction, *attacker, *defender, damage, ranged, indirect, blocked, NULL, blind);
    damage = physicalImpact(PhysicalSecondary, *attacker, *defender, damage, ranged, indirect, blocked);
    damage = strikeHit(attacker,defender,damage,ranged,indirect,true,blocked);
    damage = physicalImpact(PhysicalImpact, *attacker, *defender, damage, ranged, indirect, blocked, preyHp);
    lands = !blocked;
    return damage;
}

bool avoidSpell(const army* target, bool indirect)
{
    if (!handles(onAvoidSpell) || !indirect)
        return false;
    AvoidSpell e = { target->armyType, indirect, target->IsIncapacitated() };
    AvoidSpellResult r = {0};
    if (!emit(e, r) || !r.evade)
        return false;
    show(target, r.log, eSpellEffectPartialBlock);
    return true;
}

// BM:C and BH:C ask about the live occupant. The cell names the same
// stack for either hex of a wide creature and stores its corpses separately.
bool firstSpellTargetLives(const combatManager& b, int hex)
{
    if (!combatManager::ValidHex(hex))
        return false;
    const hexcell& cell = b.cell[hex];
    if (unsigned(cell.armyGroup) >= combatManager::NUM_SIDES ||
        unsigned(cell.armyIndex) >= combatManager::MAX_COMBAT_ARMIES)
        return false;
    const army& stack = b.Armies[cell.armyGroup][cell.armyIndex];
    return stack.armyType != eCreatureNone && stack.numTroops > 0;
}

// BM:C lets a stack cast even when it is not its turn.
void castAs(const army& who, int spell, int hex, int mastery, int power, bool look)
{
    if (who.numTroops <= 0)
        return;
    combatManager& b = *gpCombatManager;
    if (look && !firstSpellTargetLives(b,hex))
        return;
    const ECombatSide group = b.currArmyGroup;
    const int index = b.currArmyIndex;
    const unsigned attempt = BattleStorage::serial();
    b.currArmyGroup = ECombatSide(who.group);
    b.currArmyIndex = who.index;
    b.CastSpell(SpellID(spell), hex, combatManager::eCasterCreature, -1, TSkillMastery(mastery), power);
    if (gpCombatManager == &b && BattleStorage::serial() == attempt) {
        b.currArmyGroup = group;
        b.currArmyIndex = index;
    }
}

// A creature's spell, power and count come from its physical slot.
// Hypnotize changes only the controlling hero.
const army& spellCasterSlot(const combatManager& battle)
{
    return *battle.get_current_army();
}

// era.dll wraps CastSpell (0x5A0140, wrapper 0x4724B0). A script lets a creature cast
// outside of its turn: its traps, walls and curses then belong to the side that commands
// it, which is the other one for a hypnotized stack. All casts restore the
// acting stack and controller on return (0x47259A).
int CasterSide::depth()
{
    return BattleStorage::turns().castDepth;
}

CasterSide::CasterSide(combatManager& battle, int kind)
    : m_battle(plugins() ? &battle : NULL), m_attempt(BattleStorage::serial())
{
    if (!m_battle)
        return;
    ++BattleStorage::turns().castDepth;
    m_control = battle.currControl;
    m_group = battle.currArmyGroup;
    m_index = battle.currArmyIndex;
    if (kind == combatManager::eCasterCreature && unsigned(m_group) < 2 &&
        unsigned(m_index) < combatManager::MAX_COMBAT_ARMIES)
        battle.currControl = battle.get_current_army()->get_controlling_side();
}

CasterSide::~CasterSide()
{
    if (!m_battle || BattleStorage::serial() != m_attempt)
        return;
    --BattleStorage::turns().castDepth;
    if (m_battle != gpCombatManager)
        return;
    m_battle->currControl = ECombatSide(m_control);
    m_battle->currArmyGroup = ECombatSide(m_group);
    m_battle->currArmyIndex = m_index;
}

// During an ordinary answer, the striker becomes the acting stack for
// spell attribution. Track the answer explicitly for damage modifiers.
// The Gnolls' first strike leaves both roles with the original attacker.
Answer::Answer(const army& striker)
    : m_battle(plugins() && !answering() ? gpCombatManager : NULL), m_attempt(BattleStorage::serial())
{
    if (!m_battle)
        return;
    BattleTurns& turns = BattleStorage::turns();
    turns.turnGroup = m_battle->currArmyGroup;
    turns.turnIndex = m_battle->currArmyIndex;
    const army* stack = turnStack();
    turns.turnGeneration = stack ? stackGeneration(*stack) : 0;
    m_battle->currArmyGroup = striker.group;
    m_battle->currArmyIndex = striker.index;
    turns.answering = true;
}

Answer::~Answer()
{
    if (!m_battle || BattleStorage::serial() != m_attempt)
        return;
    BattleTurns& turns = BattleStorage::turns();
    turns.answering = false;
    if (m_battle == gpCombatManager) {
        m_battle->currArmyGroup = ECombatSide(turns.turnGroup);
        m_battle->currArmyIndex = turns.turnIndex;
    }
}

bool answering()
{
    return BattleStorage::turns().answering;
}

const army* turnStack()
{
    if (!gpCombatManager)
        return NULL;
    const BattleTurns& turns = BattleStorage::turns();
    const int side = turns.answering ? turns.turnGroup : int(gpCombatManager->currArmyGroup);
    const int slot = turns.answering ? turns.turnIndex : gpCombatManager->currArmyIndex;
    if (unsigned(side) >= 2 || unsigned(slot) > combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    const army* actor = &gpCombatManager->Armies[side][slot];
    if (turns.answering && turns.turnGeneration && stackGeneration(*actor) != turns.turnGeneration)
        return NULL;
    return actor;
}
}
