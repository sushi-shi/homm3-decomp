#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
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
#include "era_creatures.h"
#include "era_actions.h"
#include "era_ranks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
int veteranHeal(const army& stack)
{
    if (!handles(onVeteranTrait) || !unitAvailable(stack.armyType))
        return 0;
    VeteranTrait e = {stack.armyType,currentRank(stack)};
    VeteranTraitResult r = {0};
    return emit(e,r) && r.regenerate && Random(1,100) <= r.regenerate ? r.healing : 0;
}

bool veteranResists(const army& stack)
{
    if (!handles(onVeteranTrait) || !unitAvailable(stack.armyType))
        return false;
    VeteranTrait e = {stack.armyType,currentRank(stack)};
    VeteranTraitResult r = {0};
    return emit(e,r) && r.resistance && Random(1,100) <= r.resistance;
}


struct Original {
    int type;
    int count;
    int slot;
};
static Original s_origin[2][21];
static ScrollResult s_scrolls[kNumSpells];
static LivingScrolls s_cast;

const char* scrollHint(int spell)
{
    if (!handles(onScroll) || unsigned(spell) >= kNumSpells)
        return NULL;
    Scroll e = {spell, akSpellTraits[spell].m_flags, akSpellTraits[spell].m_karma};
    ScrollResult& r = s_scrolls[spell];
    memset(&r,0,sizeof(r));
    if (!emit(e,r) || !r.target || !r.description[0])
        return NULL;
    return r.description;
}

void actionSetup(combatManager& battle, const type_point& point)
{
    memset(s_origin,0xff,sizeof(s_origin));
    memset(&s_cast,0,sizeof(s_cast));
    if (handles(onMetamorph))
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < battle.numArmies[side]; ++i) {
                army& stack = battle.Armies[side][i];
                Original& base = s_origin[side][i];
                base.type = stack.armyType;
                base.count = stack.numTroops;
                base.slot = stack.origPos;
            }
    hero* caster = battle.Heroes[0];
    if (!handles(onLivingScrolls) || !caster || battle.iPlayer[1] >= 0 ||
        battle.combatTown || !battle.can_cast_spells(COMBAT_ATTACKER,false))
        return;
    for (int i = 0; i < 5; ++i) {
        TArtifactSlot slot = i == 4 ? eArtifactSlotMisc5 : TArtifactSlot(eArtifactSlotMisc1+i);
        type_artifact item = caster->get_artifact(slot);
        if (item.type == eArtifactSpellScroll && scrollHint(item.spell))
            s_cast.spells[s_cast.scrolls++] = item.spell;
    }
    if (!s_cast.scrolls)
        return;
    if (!read(ScriptSeed,0))
        store(ScriptSeed,0,Random(11,55));
    s_cast.seed = read(ScriptSeed,0);
    s_cast.hero = caster->id;
    s_cast.x = point.x;
    s_cast.y = point.y;
    s_cast.z = point.z;
}

static int chooseTarget(combatManager& b, int side, SpellID spell)
{
    int choices[21], count = 0;
    for (int i = 0; i < b.numArmies[side]; ++i) {
        army& a = b.Armies[side][i];
        if (a.numTroops < 1 || !combatManager::ValidHex(a.gridIndex) ||
            !b.ValidSpellTargetArmy(spell,0,&a,true,combatManager::eCasterScroll))
            continue;
        if (side && (a.get_spell_time(eSpellBlind) || a.get_spell_time(eSpellStoneGaze)
                     || a.get_spell_time(eSpellParalyze)))
            continue;
        choices[count++] = a.gridIndex;
    }
    return count ? choices[Random(0,count-1)] : -1;
}

static void cast(combatManager& b, SpellID spell, int chance)
{
    if (!b.Heroes[0] || !b.can_cast_spells(COMBAT_ATTACKER,false))
        return;
    int mode = s_scrolls[spell].target;
    TSkillMastery school = b.Heroes[0]->get_spell_level(spell,TSpecialTerrainType(0));
    if (school > eMasteryAdvanced)
        school = eMasteryAdvanced;
    int pos = -1, destination = -1, count = 0;
    int hexes[COMBAT_GRID_CELLS];
    if (mode == 1 || mode == 2) {
        pos = chooseTarget(b,mode == 1,spell);
    } else if (mode == 3) {
        int side = school >= eMasteryAdvanced ? Random(0,1) : 0;
        pos = chooseTarget(b,side,spell);
        if (pos < 0 && school >= eMasteryAdvanced)
            pos = chooseTarget(b,1-side,spell);
    } else if (mode == 4) {
        pos = chooseTarget(b,0,spell);
        if (pos < 0)
            return;
        army* a = b.cell[pos].get_army();
        if (!a)
            return;
        for (int hex = 0; hex < COMBAT_GRID_CELLS; ++hex)
            if (b.is_valid_teleport(a,hex))
                hexes[count++] = hex;
        if (!count)
            return;
        destination = hexes[Random(0,count-1)];
    } else if (mode == 5) {
        pos = 0;
    } else if (mode == 6 || mode == 7) {
        if (mode == 6 && b.combatTown)
            return;
        for (int hex = 0; hex < COMBAT_GRID_CELLS; ++hex)
            if (!combatManager::InInvisibleColumn(hex) &&
                b.ValidSpellTarget(spell,school,hex,0,true,combatManager::eCasterScroll))
                hexes[count++] = hex;
        if (count) {
            LivingScrolls request = s_cast;
            request.phase = 2;
            request.chance = chance;
            request.targets = count;
            LivingScrollsResult target = {0};
            target.target = -1;
            if (emit(request,target) && target.target >= 0 && target.target < count)
                pos = hexes[target.target];
        }
    } else if (mode == 8 && b.combatTown) {
        pos = 0;
    }
    if (pos < 0)
        return;
    b.CastSpell(spell,pos,combatManager::eCasterScroll,destination,school,b.iSideSpellPower[0]);
}

void advanceScrolls(combatManager& battle, army* actor)
{
    if (!s_cast.scrolls || battle.InPlacementPhase || !battle.Heroes[0])
        return;
    s_cast.round = battle.turn_number > 0 ? battle.turn_number-1 : 0;
    s_cast.roll = 1;
    s_cast.phase = actor != NULL;
    if (actor) {
        if (s_cast.chance <= 0 || actor->index < 0 || actor->index > 20)
            return;
        s_cast.actor = actor->index + 21*actor->group;
        s_cast.stacks = 0;
        for (int side = 0; side < 2; ++side) {
            bool alive = false;
            for (int i = 0; i < battle.numArmies[side]; ++i) {
                army& a = battle.Armies[side][i];
                if (a.numTroops > 0) {
                    ++s_cast.stacks;
                    if (!a.Is(creatureSiegeWeapon))
                        alive = true;
                }
            }
            if (!alive)
                return;
        }
        s_cast.roll = Random(1,100);
    }
    LivingScrollsResult r = {0};
    if (!emit(s_cast,r))
        return;
    int chance = s_cast.chance;
    s_cast.chance = r.chance;
    if (r.cast && r.index < s_cast.scrolls) {
        const ECombatSide control = battle.currControl;
        battle.currControl = COMBAT_ATTACKER;
        cast(battle,SpellID(s_cast.spells[r.index]),chance);
        battle.currControl = control;
    }
}

// On a two-hex stack the trailing cell B is behind the anchor A.
//             side 0   B A ->   <- A B   side 1
static bool room(const army& who, int id)
{
    if (!(akCreatureTypeTraits[id].attributes & creatureDoubleWide))
        return true;
    int back = who.gridIndex + (who.group ? 1 : -1);
    if (!combatManager::ValidHex(back) || combatManager::InInvisibleColumn(back))
        return false;
    army* occupant = gpCombatManager->cell[back].get_army();
    return occupant == &who || (!occupant && !gpCombatManager->HexIsBlocked(back));
}

static bool form(army& who, int phase, int victim, MetamorphResult& r)
{
    if (!handles(onMetamorph) || unsigned(who.group) > 1 || unsigned(who.index) > 20 ||
        who.numTroops <= 0 || !unitAvailable(who.armyType))
        return false;
    Original& base = s_origin[who.group][who.index];
    if (base.type != eCreatureEarthMessenger || base.slot != who.origPos ||
        (!phase && who.armyType != base.type))
        return false;
    Metamorph e = {phase,base.type,who.armyType,base.count,who.origNumTroops,who.numTroops,
                   victim,phase == 0 ? roll16() : 0};
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!unitAvailable(i))
            continue;
        if (phase == 2 || who.armyType == i || room(who,i)) {
            e.hp[i] = akCreatureTypeTraits[i].hitPoints;
            e.level[i] = akCreatureTypeTraits[i].level+1;
        }
    }
    r.unit = -1;
    return emit(e,r) && r.count > 0 && unitAvailable(r.unit) && e.hp[r.unit] > 0;
}

void transform(army* who, army* victim)
{
    if (!who || (victim && victim->numTroops > 0) || gpCombatManager->InPlacementPhase ||
        !combatManager::ValidHex(who->gridIndex))
        return;
    MetamorphResult r = {0};
    if (!form(*who,victim ? 1 : 0,victim ? victim->armyType : -1,r) || r.unit == who->armyType)
        return;
    combatManager& b = *gpCombatManager;
    unsigned flags = who->sMonInfo.attributes & (creatureDone|creatureWaiting|creatureClone|creatureSummoned);
    int retals = who->retaliationCount;
    who->remove_aura();
    who->remove_binding();
    b.RemoveArmyFromGrid(*who);
    who->Init(TCreatureType(r.unit),r.count,b.Heroes[who->group],who->group,who->index,who->gridIndex,who->origPos);
    who->LoadResources();
    adaptRank(*who);
    who->sMonInfo.attributes |= flags;
    who->retaliationCount = retals;
    who->eraReinforced = true;
}

void restoreForms(combatManager& battle)
{
    if (!handles(onMetamorph))
        return;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            Original& base = s_origin[side][i];
            if (base.type != eCreatureEarthMessenger || base.slot != a.origPos)
                continue;
            MetamorphResult r = {0};
            if (form(a,2,-1,r) && r.unit == base.type)
                a.numTroops = r.count;
            a.origNumTroops = base.count;
            a.armyType = TCreatureType(base.type);
            base.type = -1;
        }
}
}
