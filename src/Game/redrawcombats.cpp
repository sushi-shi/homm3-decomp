// Battles for the checker of partial redraws; POSIX build only
// (redrawcheck.h). HOMM3_REDRAW_COMBATS=1-40 plays those numbers of an
// endless list from the adventure map of any game, both sides moved by the
// computer, and ends the game after them.
//
// The number decides everything: the ground, the town and its walls, the
// boats, the heroes, seven stacks on each side, their fortune, the options
// of the battlefield, and the spells that each side is made to cast.
#include "redrawcheck.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "army.h"
#include "artifact.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "kb.h"

#include "mousemgr.h"
#include "prefs.h"
#include "town.h"

#include "../Platform/Host.h"

namespace {

// The game's own random numbers stay out of the choice of a battle.
class Choice {
public:
    explicit Choice(unsigned seed) : m_state(seed * 2654435761u + 12345u) {}
    int from(int low, int high)
    {
        m_state ^= m_state << 13;
        m_state ^= m_state >> 17;
        m_state ^= m_state << 5;
        return low + static_cast<int>(m_state % static_cast<unsigned>(high - low + 1));
    }
    bool one(int in) { return from(1, in) == 1; }

private:
    unsigned m_state;
};

struct Range {
    int first = 0;
    int last = -1;
};

Range wantedCombats()
{
    Range range;
    const char* value = std::getenv("HOMM3_REDRAW_COMBATS");
    if (value && std::sscanf(value, "%d-%d", &range.first, &range.last) == 1)
        range.last = range.first;
    return range;
}

std::unique_ptr<Choice> g_battle;  // of the battle under way
int g_nextSpell = eSpellQuicksand;

// Seven stacks of about the same strength. Every creature has its turn.
void fillArmy(armyGroup& army, Choice& choice, int number, int side)
{
    const int creatures = eCreatureCatapult;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        int type = slot < 5 ? (number * 10 + side * 5 + slot) % creatures
                                  : choice.from(0, creatures - 1);
        // Four numbers have no pictures.
        if (type == 122 || type == 124 || type == 126 || type == 128)
            --type;
        army.armies[slot] = static_cast<TCreatureType>(type);
        const int health = std::max<int>(1, akCreatureTypeTraits[type].hitPoints);
        army.numTroops[slot] = std::max(1, choice.from(150, 700) / health);
    }
}

void equipHero(hero& leader, Choice& choice)
{
    for (int skill = 0; skill < kNumPrimarySkills; ++skill)
        leader.SetPrimarySkill(skill, choice.from(1, 6));
    leader.reset_artifacts();
    const TArtifact machines[] = { eArtifactSpellbook, eArtifactBallista,
                                   eArtifactAmmoCart, eArtifactFirstAidTent };
    for (TArtifact machine : machines)
        if (machine == eArtifactSpellbook || !choice.one(3))
            leader.GiveArtifact(type_artifact(machine), false, false);
    for (int spell = eSpellQuicksand; spell < kNumSpells; ++spell)
        leader.AddSpell(spell);
    const int mastery = choice.from(0, 3);
    leader.SetSS(eSecSkillSchoolOfFireMagic, mastery);
    leader.SetSS(eSecSkillSchoolOfAirMagic, mastery);
    leader.SetSS(eSecSkillSchoolOfWaterMagic, mastery);
    leader.SetSS(eSecSkillSchoolOfEarthMagic, mastery);
    leader.SetSS(eSecSkillBattleTactics, 0);
    leader.mana = 990;
    leader.moraleBonus = static_cast<signed char>(choice.from(-3, 3));
    leader.luckBonus = static_cast<signed char>(choice.from(-3, 3));
    leader.flags &= ~hero::HERO_FLAG_IN_BOAT;
}

void fight(int number)
{
    Choice choice(static_cast<unsigned>(number));
    hero& attacker = gpGame->heroPool[gpGame->GetCurrHero()->id];
    hero& defender = gpGame->heroPool[(attacker.id + 1 + choice.from(0, 120)) % 128];
    const hero savedAttacker = attacker;
    const hero savedDefender = defender;
    const configStruct savedConfig = gConfig;

    int enemy = (attacker.playerOwner + 1) % kNumPlayers;
    defender.playerOwner = static_cast<signed char>(enemy);
    equipHero(attacker, choice);
    equipHero(defender, choice);
    fillArmy(attacker.heroArmy, choice, number, 0);
    fillArmy(defender.heroArmy, choice, number, 1);

    // One battle of three is a siege, one of six has no enemy hero.
    std::unique_ptr<town> city;
    const bool leaderless = number % 6 == 5;
    if (number % 3 == 0) {
        city.reset(new town(gpGame->townPool[0]));
        city->townType = static_cast<signed char>(number / 3 % kNumTownTypes);
        city->playerOwner = static_cast<signed char>(enemy);
        city->set_mask(0);
        city->BuildBuilding(CASTLE_FORT_ID, false, false);
        if (!choice.one(4))
            city->BuildBuilding(CASTLE_CITADEL_ID, false, false);
        if (!choice.one(3))
            city->BuildBuilding(CASTLE_CASTLE_ID, false, false);
    } else if (choice.one(8)) {
        attacker.flags |= hero::HERO_FLAG_IN_BOAT;
        defender.flags |= hero::HERO_FLAG_IN_BOAT;
    }
    const type_point place = attacker.get_location();
    NewmapCell* cell = gpAdvManager->GetCell(place);
    const NewmapCell savedCell = *cell;
    cell->GroundSet = static_cast<TTerrainType>(number % eTerrainWater);
    cell->IsBeachBorder = choice.one(12);

    gConfig.bCombatShowEntireGrid = choice.from(0, 1);
    gConfig.bCombatShowMouseHex = choice.from(0, 1);
    gConfig.iCombatGridLevel = choice.from(0, 1);
    gConfig.iCombatViewArmy = choice.from(0, 1);
    gConfig.iCombatSpeed = choice.from(0, 2);
    gConfig.QuickCombat = 0;

    platform::host::log("battle %d", number);
    g_battle.reset(new Choice(choice));
    gbInCombat = 1;
    gbGoSolo = true;
    armyGroup guards = defender.heroArmy;
    gpCombatManager->SetupCombat(place, &attacker, &attacker.heroArmy, enemy, city.get(),
                                 leaderless ? NULL : &defender,
                                 leaderless ? &guards : &defender.heroArmy, place.x, place.y,
                                 number, choice.one(10));
    *cell = savedCell;
    attacker.flags &= ~hero::HERO_FLAG_IN_BOAT;
    // The call comes from the wait for input, between two managers.
    gpExec->currentManager = gpAdvManager;
    gpExec->CallManager(gpCombatManager);
    gbGoSolo = false;
    gbInCombat = 0;
    g_battle.reset();

    gConfig = savedConfig;
    attacker = savedAttacker;
    defender = savedDefender;
}

}

namespace redraw_check {

bool combatsWanted()
{
    static const Range range = wantedCombats();
    return range.first <= range.last;
}

void playCombats()
{
    static bool started = false;
    if (started)
        return;
    started = true;
    const Range range = wantedCombats();
    for (int number = range.first; number <= range.last; ++number)
        fight(number);
    platform::host::log("the battles are over");
    std::fflush(NULL);
    std::_Exit(platform::host::reported() ? 70 : 0);
}

// Before a stack acts, its hero is made to cast the next spell.
void chooseSpell()
{
    combatManager* combat = gpCombatManager;
    if (!g_battle || combat->giNextAction != COMBAT_ACTION_NONE || combat->bBattleOver
        || combat->InPlacementPhase || !combat->Heroes[combat->currControl] || !g_battle->one(3)
        || !combat->can_cast_spells(combat->currControl, true))
        return;
    const SpellID spell = static_cast<SpellID>(g_nextSpell);
    if (++g_nextSpell >= kNumSpells)
        g_nextSpell = eSpellQuicksand;

    std::vector<int> targets[combatManager::NUM_SIDES];
    std::vector<int> victims;
    for (int side = 0; side < combatManager::NUM_SIDES; ++side) {
        for (int slot = 0; slot < combat->numArmies[side]; ++slot) {
            const army& stack = combat->Armies[side][slot];
            if (!combat->ValidHex(stack.gridIndex) || stack.Is(creatureSiegeWeapon))
                continue;
            if (combat->ValidSpellTargetArmy(spell, combat->currControl, &stack, true,
                                             combatManager::eCasterHero))
                targets[0].push_back(stack.gridIndex);
            if (side == combat->currControl && stack.numTroops > 0)
                victims.push_back(stack.gridIndex);
        }
    }
    int target = g_battle->from(2, 14) + COMBAT_GRID_ROW_STRIDE * g_battle->from(0, 10);
    int second = combatManager::INVALID_HEX_INDEX;
    if (SpellTargetsASingleArmy(spell, eMasteryBasic)) {
        if (targets[0].empty())
            return;
        target = targets[0][g_battle->from(0, static_cast<int>(targets[0].size()) - 1)];
    } else if (!targets[0].empty() && !g_battle->one(4)) {
        target = targets[0][g_battle->from(0, static_cast<int>(targets[0].size()) - 1)];
    }
    if (spell == eSpellSacrifice || spell == eSpellTeleport)
        return;
    // The player's own pointer would refuse these.
    if (!combat->ValidSpellTarget(spell,
                                  combat->Heroes[combat->currControl]->get_spell_level(
                                      spell, combat->m_magicTerrain),
                                  target, combat->currControl, true,
                                  combatManager::eCasterHero))
        return;
    platform::host::log("side %d casts %d at %d", combat->currControl, spell,
                        target);
    combat->giNextAction = COMBAT_ACTION_CAST_SPELL;
    combat->giNextActionExtra = spell;
    combat->giNextActionGridIndex = target;
    combat->giNextActionGridIndex2 = second;
}

}
