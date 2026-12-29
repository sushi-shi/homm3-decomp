#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "prefs.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_career.h"
#include "era_rule_battle.h"
#include "era_rounds.h"
#include "era_creatures.h"
#include "era_actions.h"
#include "era_magic.h"
#include "era_ranks.h"
#include "era_battle.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "module_memory.h"
#include "battle_turns.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
// A slot can be reused by a summon of the very same creature. Keep spawn
// identity separate from army so copying a stack for estimates cannot copy it.
void startStack(const army& stack)
{
    static int sequence;
    BattleOrigin* slot = battleOrigin(stack);
    if (!slot)
        return;
    sequence = sequence==INT_MAX ? 1 : sequence+1;
    const BattleOrigin fresh = {sequence,-1,0,-1,0,false};
    *slot = fresh;
    Rules::born(stack);
}

int stackGeneration(const army& stack)
{
    const BattleOrigin* slot = battleOrigin(stack);
    return slot ? slot->generation : 0;
}

// The text for a right click on a scroll, living or not.
const char* scrollHint(int spell)
{
    const ScrollSpec& item = scrollSpec(spell);
    return item.description[0] ? item.description : NULL;
}

// A free scroll needs neither a spellbook nor permission for the active
// creature to cast. Battlefield restrictions still apply to every target,
// including empty cells used by walls and land mines.
static bool scrollAllowed(const combatManager& battle, int spell)
{
    if (unsigned(spell) >= kNumSpells || battle.OnAntiMagicGarrison ||
        battle.m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return false;
    for (int side = 0; side < 2; ++side) {
        const hero* who = battle.Heroes[side];
        if (who && (who->IsWieldingArtifact(eArtifactOrbOfInhibition) ||
                    (akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK &&
                     who->IsWieldingArtifact(eArtifactRecantersCloak))))
            return false;
    }
    return true;
}

void actionSetup(combatManager& battle, const type_point& point)
{
    BattleScrolls& hand = BattleStorage::turns().hand;
    memset(&hand,0,sizeof(hand));
    if (handles(onMetamorph))
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < battle.numArmies[side]; ++i) {
                army& stack = battle.Armies[side][i];
                BattleOrigin* base = battleOrigin(stack);
                if (!base || stack.armyType != eCreatureEarthMessenger ||
                    stack.Is(creatureClone | creatureSummoned) || unsigned(stack.origPos) >= 7)
                    continue;
                base->type = stack.armyType;
                base->count = stack.origNumTroops;
                base->slot = stack.origPos;
                base->lostHealth = 0;
            }
    hero* caster = battle.Heroes[0];
    if (!caster || !handles(onSpellDefinition))
        return;
    for (int i = 0; i < 5; ++i) {
        TArtifactSlot slot = i == 4 ? eArtifactSlotMisc5 : TArtifactSlot(eArtifactSlotMisc1+i);
        type_artifact item = caster->get_artifact(slot);
        if (item.type == eArtifactSpellScroll && scrollAllowed(battle,item.spell) && scrollSpec(item.spell).target)
            hand.spells[hand.scrolls++] = item.spell;
    }
    if (!hand.scrolls)
        return;
    const int size = gpGame->worldMap.GetMapSize();
    if (point.x < 0 || point.y < 0 || point.x >= size || point.y >= size ||
        point.z < 0 || point.z >= gpGame->GetNumMapLevels()) {
        hand.scrolls = 0;
        return;
    }
    hand.object = gpGame->get_cell(point)->type;
    hand.enemy = battle.iPlayer[1];
    hand.hero = caster->id;
    hand.x = point.x;
    hand.y = point.y;
    hand.z = point.z;
    battleAction(battle, ScrollEquipment, NULL);
}

static int chooseTarget(combatManager& b, int side, SpellID spell, TSkillMastery school)
{
    int choices[21], count = 0;
    for (int i = 0; i < b.numArmies[side]; ++i) {
        army& a = b.Armies[side][i];
        if (a.numTroops < 1 || !combatManager::ValidHex(a.gridIndex) ||
            b.cell[a.gridIndex].get_army() != &a ||
            !b.ValidSpellTargetArmy(spell,0,&a,true,combatManager::eCasterScroll))
            continue;
        if (side && (a.get_spell_time(eSpellBlind) || a.get_spell_time(eSpellStoneGaze)
                     || a.get_spell_time(eSpellParalyze)))
            continue;
        if (spell == eSpellTeleport) {
            int hex;
            for (hex = 0; hex < COMBAT_GRID_CELLS; ++hex)
                if (!b.InInvisibleColumn(hex) && b.is_valid_teleport(&a,hex,school))
                    break;
            if (hex == COMBAT_GRID_CELLS)
                continue;
        }
        choices[count++] = a.gridIndex;
    }
    return count ? choices[Random(0,count-1)] : -1;
}

static bool freeHex(const combatManager& b, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !b.cell[hex].HasArmy() && !(b.cell[hex].attributes & hexcell::IS_OBSTACLIZED);
}

// A wall or obstacle needs a second decision once the legal positions
// are known. Only the listener that chose the spell receives the count.
static int aimScroll(const Listener& who, const BattleAction& action, int spell, int count)
{
    if (!activeListener(who))
        return -1;
    BattleAction e = action;
    e.stage = ScrollAim;
    e.spell = spell;
    e.hand.targets = count;
    snapshotStack(e.actor, resolveStack(action.actor));
    snapshotStack(e.target, resolveStack(action.target));
    if (!readMemory(who, MemoryActor::forMap(), e.memory))
        return -1;
    BattleMemory cells(who, e.left, e.right);
    BattleActionResult r = {{{0}}};
    if (!emitOne(who, e, r))
        return -1;
    // A continuation can select one index or decline. It cannot issue
    // another action, including a second cast or another memory write.
    BattleActionResult choice = {{{0}}};
    if (r.scroll == AimScroll && r.target < count) {
        choice.scroll = AimScroll;
        choice.target = r.target;
    }
    if (memcmp(&r, &choice, sizeof r)) {
        rejectRequest(who, "invalid scroll target");
        return -1;
    }
    return r.scroll == AimScroll ? r.target : -1;
}

// The spell of a scroll is cast as the hero knows it, but costs nothing.
// Returns false when there was nothing to cast it on.
static bool cast(combatManager& b, SpellID spell, const Listener& who, const BattleAction& action)
{
    if (!b.Heroes[0] || !scrollAllowed(b,spell))
        return false;
    int mode = scrollSpec(spell).target;
    const TSkillMastery school = b.targetMastery(*b.Heroes[0],spell,combatManager::eCasterScroll);
    int pos = -1, count = 0, landing = -1;
    int hexes[COMBAT_GRID_CELLS];
    if (mode == 1 || mode == 2) {
        pos = chooseTarget(b,mode == 1,spell,school);
        // Frost Ring leaves its center untouched. Aim beside the
        // chosen stack so at least that stack lies within the ring.
        if (pos >= 0 && spell == eSpellFrostRing) {
            std::vector<i32> ring;
            b.mark_area_effect(pos,1,false,ring);
            if (ring.empty())
                return false;
            pos = ring[Random(0,int(ring.size())-1)];
        }
    } else if (mode == 3) {
        int side = school >= eMasteryAdvanced ? Random(0,1) : 0;
        pos = chooseTarget(b,side,spell,school);
        if (pos < 0 && school >= eMasteryAdvanced)
            pos = chooseTarget(b,1-side,spell,school);
    } else if (mode == 4) {
        pos = chooseTarget(b,0,spell,school);
        army* a = pos < 0 ? NULL : b.cell[pos].get_army();
        if (!a)
            return false;
        for (int hex = 0; hex < COMBAT_GRID_CELLS; ++hex)
            if (!b.InInvisibleColumn(hex) && b.is_valid_teleport(a,hex,school))
                hexes[count++] = hex;
        if (!count)
            return false;
        landing = hexes[Random(0,count-1)];
    } else if (mode == 5) {
        if (spell == eSpellLandMine && b.OnNativeTerrain[COMBAT_DEFENDER] && !advancedClasses())
            return false;
        for (int hex = 0; hex < COMBAT_GRID_CELLS; ++hex)
            if (freeHex(b,hex) && !b.cell[hex].iBodiesInHex) {
                pos = hex;
                break;
            }
    } else if (mode == 6 || mode == 7) {
        // Use the ordinary wall shape and obstacle restrictions for
        // this mastery, including every cell of a tall Force Field.
        for (int hex = 0; hex < COMBAT_GRID_CELLS; ++hex)
            if (!b.InInvisibleColumn(hex) &&
                b.ValidSpellTarget(spell,school,hex,COMBAT_ATTACKER,true,combatManager::eCasterScroll))
                hexes[count++] = hex;
        if (count) {
            const int target = aimScroll(who, action, spell, count);
            if (target >= 0)
                pos = hexes[target];
        }
    }
    if (pos < 0)
        return false;
    i32 power = b.iSideSpellPower[0];
    if (akSpellTraits[spell].m_flags & SPELL_FLAG_DURATION)
        power += b.Heroes[0]->GetSpellDurationBonus();
    b.CastSpell(spell,pos,combatManager::eCasterScroll,landing,school,power);
    return true;
}

void resetScrollChance()
{
    BattleStorage::turns().hand.chance = 0;
}

void snapshotScrolls(const combatManager& battle, BattleAction& e)
{
    const BattleScrolls& hand = BattleStorage::turns().hand;
    if ((e.stage != ScrollEquipment && e.stage != RoundBegins && e.stage != AfterOrder) ||
        !hand.scrolls || !battle.Heroes[0] || battle.Heroes[0]->id != hand.hero)
        return;
    e.hand = hand;
    if (e.stage != AfterOrder || !e.hand.chance || !e.actor.generation || e.battle.placement)
        return;
    int count = 0;
    for (int side = 0; side < 2; ++side) {
        bool alive = false;
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            const army& stack = battle.Armies[side][i];
            if (stack.armyType != eCreatureNone && stack.numTroops > 0) {
                ++count;
                if (!stack.Is(creatureSiegeWeapon))
                    alive = true;
            }
        }
        if (!alive)
            return;
    }
    e.hand.stacks = count;
}

void useScrolls(combatManager& battle, const Listener& who, const BattleAction& e, const BattleActionResult& r)
{
    BattleScrolls& hand = BattleStorage::turns().hand;
    if (r.scroll == EnableScrolls || r.scroll == DisableScrolls)
        hand.ready = r.scroll == EnableScrolls;
    else if (r.scroll == ChargeScrolls)
        hand.chance = r.chance;
    else if (r.scroll == CastScroll) {
        // The attempt spends this round's charge even without a legal target.
        hand.chance = 0;
        const int spell = e.hand.spells[r.index];
        // The opponent may have acted last. Both targeting and casting
        // use the owner of the equipped scroll.
        const ECombatSide control = battle.currControl;
        battle.currControl = COMBAT_ATTACKER;
        const bool ok = cast(battle, SpellID(spell), who, e);
        battle.currControl = control;
        if (!ok && battle.mainWindow && !battle.IsQuickCombat())
            battle.mainWindow->combat_message(scrollSpec(spell).failure, true, false);
    }
}

// A stack of side 0 keeps its hex D and needs the one in front of it, F.
//             side 0   D F ->   <- F D   side 1
static bool room(const army& who, int id)
{
    if (!(akCreatureTypeTraits[id].attributes & creatureDoubleWide))
        return true;
    combatManager& battle = *gpCombatManager;
    const int anchor = who.Is(creatureDoubleWide) && who.facing != initial_combat_facing(who.group)
        ? who.get_second_grid_index() : who.gridIndex;
    const int front = anchor + (who.group ? -1 : 1);
    return !battle.IsInMoat(anchor,NULL) && combatManager::ValidHex(front) &&
        (who.Is(creatureDoubleWide) ? battle.cell[front].get_army() == &who && !battle.IsInMoat(front,NULL)
                                    : openHex(battle,front));
}

// Script 22 leaves before EA:O (line 244). CrExpBon::MakeCur still uses the
// rank table that StartAllBF copied for the original occupant of this slot.
int rankCreature(const army& who)
{
    const BattleOrigin* base = battleOrigin(who);
    return base && base->type==eCreatureEarthMessenger && base->slot==who.origPos ? base->type : who.armyType;
}

// A new shape cannot mint health, occupy a blocked hex or replace an
// unrelated slot. Restoration is limited to the originating formation.
static bool validForm(const Metamorph& e, const MetamorphResult& r)
{
    if (!ordinaryUnit(r.unit) || !r.count || !e.room[r.unit] || e.hp[r.unit] <= 0)
        return false;
    if (e.phase == 2)
        return r.unit == e.origin && r.count <= e.initial;
    return r.unit != e.unit && (__int64)r.count * e.hp[r.unit] <= (__int64)e.count * e.hp[e.unit];
}

static bool form(army& who, int phase, int victim, MetamorphResult& result)
{
    if (unsigned(who.group) > 1 || unsigned(who.index) >= combatManager::MAX_COMBAT_ARMIES ||
        who.numTroops <= 0 || !unitAvailable(who.armyType))
        return false;
    const BattleOrigin* original = battleOrigin(who);
    if (!original || !original->generation || original->slot!=who.origPos)
        return false;
    const BattleOrigin& base = *original;
    if (base.type != eCreatureEarthMessenger || (!phase && who.armyType != base.type))
        return false;
    const hero* owner = gpCombatManager->Heroes[who.group];
    Metamorph e = {phase,base.type,who.armyType,base.type < 0 ? 0 : base.count,
                   who.origNumTroops,who.numTroops,victim,owner ? owner->id : -1};
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!unitAvailable(i))
            continue;
        const TCreatureTypeTraits& t = akCreatureTypeTraits[i];
        e.level[i] = t.level;
        e.hp[i] = t.hitPoints;
        e.high[i] = t.wanderingHigh;
        e.fight[i] = t.baseFightValue;
        e.room[i] = phase == 2 || room(who,i);
    }
    // Carry exact losses across earlier forms as whole Metamorphs
    // and a partial wound. The final form is still live in the event.
    const int hp = e.hp[eCreatureEarthMessenger];
    if (phase != 2 && who.sMonInfo.hitPoints > 0) {
        e.wound = int((__int64)who.residualDamage * e.hp[e.unit] / who.sMonInfo.hitPoints);
    } else if (hp > 0 && base.lostHealth > 0) {
        e.lost = int(base.lostHealth / hp);
        e.wound = int(base.lostHealth % hp);
    }
    Listener listener;
    for (bool more = firstListener(onMetamorph, listener); more; more = nextListener(listener)) {
        MetamorphResult r = {-1};
        if (!emitOne(listener, e, r) || (r.unit == -1 && !r.count && !r.notice[0]))
            continue;
        if (!validForm(e, r)) {
            rejectRequest(listener, "invalid Metamorph placement or troop count");
            continue;
        }
        result = r;
        return true;
    }
    return false;
}

army* transform(army* who, army* victim)
{
    if (!handles(onMetamorph) || !who || !gpCombatManager || gpCombatManager->InPlacementPhase ||
        !combatManager::ValidHex(who->gridIndex) || gpCombatManager->cell[who->gridIndex].get_army() != who ||
        who->Is(creatureClone | creatureSummoned) || who->numTroopsBattleResurrected > 0 ||
        (victim && (victim->numTroops > 0 || who != turnStack() || who->group == victim->group ||
                    victim->Is(creatureClone | creatureSummoned))))
        return who;
    MetamorphResult r = {0};
    if (!form(*who,victim ? 1 : 0,victim ? victim->armyType : -1,r))
        return who;
    combatManager& b = *gpCombatManager;
    BattleOrigin& base = *battleOrigin(*who);
    const int fallen = max(0, who->origNumTroops - who->numTroops);
    const __int64 lost = (__int64)fallen * akCreatureTypeTraits[who->armyType].hitPoints;

    who->changeForm(TCreatureType(r.unit),r.count);
    if (lost > 0) {
        const __int64 initial = (__int64)base.count * akCreatureTypeTraits[base.type].hitPoints;
        const __int64 total = base.lostHealth + lost;
        base.lostHealth = total < initial ? total : initial;
    }
    if (r.notice[0] && b.mainWindow && !b.IsQuickCombat())
        b.mainWindow->combat_message(r.notice,true,false);
    return who;
}

void restoreForms(combatManager& battle)
{
    if (!handles(onMetamorph))
        return;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            BattleOrigin* original = battleOrigin(a);
            if (!original || original->type!=eCreatureEarthMessenger || original->slot!=a.origPos)
                continue;
            BattleOrigin& base = *original;
            MetamorphResult r = {0};
            // Return losses in the original species before the game
            // settles temporary resurrection, experience and necromancy.
            const int temporary = min(a.numTroops,a.numTroopsBattleResurrected);
            a.numTroops -= temporary;
            a.numTroopsBattleResurrected = 0;
            if (form(a,2,-1,r))
                a.numTroops = r.count;
            else if (!a.numTroops && temporary)
                a.numTroops = a.numTroopsBattleResurrected = 1;
            a.origNumTroops = base.count;
            a.armyType = TCreatureType(base.type);
            base.type = -1;
        }
}
}
