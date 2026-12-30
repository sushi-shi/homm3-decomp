// The Emissaries of the gods and what they give to their hero.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "armygrp.h"
#include "army.h"
#include "cmbtmgr.h"
#include "mapcell.h"
#include "misc.h"
#include "kb.h"
#include "winmgr.h"
#include "era.h"
#include "era_choices.h"
#include "era_wog_text.h"
#include "era_emissary.h"
#include "era_troop_view.h"
#include "state.h"

namespace Era {
namespace {
enum { Gods = 4, FirstBank = 13, Best = 99 };
// An entry exists also with 0 points.
enum { Entry = 1 << 16 };

int god(int unit)
{
    return unit >= eCreatureEmissaryOfWar && unit <= eCreatureEmissaryOfLore ? unit - eCreatureEmissaryOfWar : CatalogPrimaryNone;
}

int god(const armyGroup& group, int slot)
{
    return unsigned(slot) < armyGroup::ARMY_GROUP_SLOT_COUNT ? god(group.armies[slot]) : CatalogPrimaryNone;
}

int entry(const hero* who, int kind) { return read(EmissaryPoints, who->id * Gods + kind); }

// DoesHeroHas
bool blessed(const hero* who)
{
    for (int kind = 0; kind < Gods; ++kind)
        if (entry(who, kind))
            return true;
    return false;
}

// Monsters.cpp 997, 1040, 1126. AddGod takes the first free row of
// GodMonInfo. The next Monday deals out the rolls in that same row order.
// Save one-based row numbers separately so older point totals remain valid.
enum { GodSlots = 1000, OrderBase = 1024 };

int loadGodSlots(int* slots)
{
    int firstFree = 0;
    for (int i = 0; i < kNumHeroes * Gods; ++i) {
        if (!read(EmissaryPoints, i))
            continue;
        int row = read(EmissaryPoints, OrderBase + i);
        if (row <= 0 || row > GodSlots || slots[row - 1]) {
            // Older saves have only points. Keep their hero order until
            // an Emissary leaves and another takes the vacant row.
            if (firstFree == GodSlots)
                break;
            row = firstFree + 1;
            store(EmissaryPoints, OrderBase + i, row);
        }
        slots[row - 1] = i + 1;
        while (firstFree < GodSlots && slots[firstFree])
            ++firstFree;
    }
    return firstFree;
}

// AddGod
int bless(hero* who, int kind)
{
    const int key = who->id * Gods + kind;
    int points = entry(who, kind);
    if (!points) {
        int slots[GodSlots] = { 0 };
        const int row = loadGodSlots(slots);
        if (row == GodSlots)
            return 0;
        store(EmissaryPoints, OrderBase + key, row + 1);
        points = Entry;
    }
    // AddGod gives a joining point independently of the Monday limit.
    const int gain = min(1, primaryRoom(who, kind));
    store(EmissaryPoints, key, points + gain);
    who->AdjustPrimarySkill(kind, gain);
    return gain;
}

// RemGod
void forsake(hero* who)
{
    for (int kind = 0; kind < Gods; ++kind)
        if (entry(who, kind)) {
            who->AdjustPrimarySkill(kind, Entry - entry(who, kind));
            store(EmissaryPoints, who->id * Gods + kind, 0);
            store(EmissaryPoints, OrderBase + who->id * Gods + kind, 0);
        }
}

hero* leader(const armyGroup& group)
{
    for (int i = 0; i < kNumHeroes; ++i)
        if (&gpGame->heroPool[i].heroArmy == &group)
            return &gpGame->heroPool[i];
    return NULL;
}

bool agrees() { return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT; }
}

// DoesHeroGot
int emissary(const hero* who)
{
    for (int i = 0; who && i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (god(who->heroArmy, i) >= 0)
            return god(who->heroArmy, i);
    return CatalogPrimaryNone;
}

int emissaryPoints(const hero* who)
{
    for (int kind = 0; kind < Gods; ++kind)
        if (entry(who, kind))
            return entry(who, kind) - Entry;
    return 0;
}

// DaylyGodsBonus. The points come also while the Emissary is not in the army, until the
// hero's next battle.
void emissaryMorning(int player)
{
    if (!plugins() || gpGame->get_current_turn() % DAYS_PER_WEEK != DAY_OF_WEEK_MONDAY)
        return;
    int slots[GodSlots] = { 0 };
    loadGodSlots(slots);
    for (int row = 0; row < GodSlots; ++row) {
        if (!slots[row])
            continue;
        const int i = slots[row] - 1;
        const int points = read(EmissaryPoints, i), kind = i % Gods;
        hero* who = gpGame->GetHero(THeroID(i / Gods));
        if (who->playerOwner != player)
            continue;
        // Even a capped hero takes a roll in the original joining order.
        const int roll = Random(1, 3);
        const int gain = min(roll, primaryRoom(who, kind, Best));
        who->AdjustPrimarySkill(kind, gain);
        store(EmissaryPoints, i, points + gain);
    }
}

// G2B_After
void emissaryLost(hero* who)
{
    if (plugins() && who && emissary(who) < 0)
        forsake(who);
}

void carryEmissary(int id)
{
    for (int i = id * Gods; i < id * Gods + Gods; ++i)
        store(CarriedEmissary, i, read(EmissaryPoints, i));
}

// CrossOverGodBonus
void leavePoints(hero* who)
{
    for (int kind = 0; kind < Gods; ++kind) {
        const int points = read(CarriedEmissary, who->id * Gods + kind);
        if (points)
            who->AdjustPrimarySkill(kind, Entry - points);
    }
}

// Enter2Bank
GodVisit::GodVisit(hero* who, const NewmapCell& bank, bool human)
    : m_who(NULL), m_human(human), m_entered(false)
{
    const int kind = bank.objectIndex - FirstBank;
    if (!plugins() || bank.type != CREATURE_BANK || kind < 0 || kind >= Gods)
        return;
    m_who = who;
    if (bank.creature_bank_info.empty) {
        if (human)
            NormalDialog(wogText(Wog::EmissaryGone), NORMAL_DIALOG_DEFAULT);
        return;
    }
    const int unit = eCreatureEmissaryOfWar + kind, other = emissary(who);
    if (human)
        NormalDialog(wogText(Wog::EmissaryGreeting), NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER, unit);
    if (other < 0) {
        m_entered = true;
        return;
    }
    if (human)
        NormalDialog(wogText(Wog::EmissaryAlreadyPresent), NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_MONSTER, eCreatureEmissaryOfWar + other, RES_MONSTER, unit);
}

bool GodVisit::over() const { return m_who && !m_entered; }

// EnterOutOfBank
GodVisit::~GodVisit()
{
    const int kind = m_entered ? emissary(m_who) : CatalogPrimaryNone;
    if (kind < 0)
        return;
    const int gain = bless(m_who, kind);
    if (m_human) {
        if (gain)
            NormalDialog(wogText(Wog::EmissaryJoined), NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_ATTACK + kind, gain);
        else
            NormalDialog(wogText(Wog::EmissaryJoined), NORMAL_DIALOG_DEFAULT);
    }
}

// The two armies of a move.
enum MoveEnd { NoEnd = -1, FromEnd, ToEnd };

// M2MCheck: the Emissary goes from the giver to the taker, who can be on either side.
EmissaryMove::EmissaryMove(armyGroup& from, int slot, armyGroup& to, int other)
    : m_giver(NoEnd), m_allowed(true)
{
    m_group[FromEnd] = &from;
    m_group[ToEnd] = &to;
    m_slot[FromEnd] = slot;
    m_slot[ToEnd] = other;
    if (!plugins() || &from == &to)
        return;
    const int giver = god(from, slot) >= 0 ? FromEnd : god(to, other) >= 0 ? ToEnd : NoEnd;
    if (giver < 0)
        return;
    const hero* taker = leader(*m_group[1 - giver]);
    m_allowed = false;
    if (!taker || blessed(taker)) {
        NormalDialog(wogText(taker ? Wog::OneEmissaryPerHero : Wog::EmissaryNeedsHero), NORMAL_DIALOG_DEFAULT);
        return;
    }
    NormalDialog(wogText(Wog::LoseEmissaryPoints), NORMAL_DIALOG_YESNO);
    if (!agrees())
        return;
    m_allowed = true;
    m_giver = giver;
}

// M2MCheckAfter
void EmissaryMove::done()
{
    if (m_giver < 0)
        return;
    const int taker = 1 - m_giver;
    hero* loser = leader(*m_group[m_giver]);
    if (loser && god(*m_group[m_giver], m_slot[m_giver]) < 0)
        forsake(loser);
    const int kind = god(*m_group[taker], m_slot[taker]);
    if (kind >= 0)
        bless(leader(*m_group[taker]), kind);
}

// M2MRequest
bool dismissTroops(armyGroup& group, int slot)
{
    if (unsigned(slot) >= armyGroup::ARMY_GROUP_SLOT_COUNT)
        return false;
    const int kind = plugins() ? god(group, slot) : CatalogPrimaryNone;
    hero* who = kind < 0 ? NULL : leader(group);
    if (who) {
        const StackSelection before(&group, slot);
        const int points = entry(who, kind);
        NormalDialog(wogText(Wog::DismissEmissary), NORMAL_DIALOG_YESNO, -1, -1, RES_PRIMARY_SKILL_ATTACK + kind,
                     points ? points - Entry : 0);
        if (!agrees() || !before.current(&group, slot) || leader(group) != who || entry(who, kind) != points)
            return false;
    }
    if (plugins() && !dismissing(group, slot))
        return false;
    if (who)
        forsake(who);
    group.Dismiss(slot);
    return true;
}

// ------------------------------------------------- battle

static bool s_told;

void emissaryBattle() { s_told = false; }

// M2B_BFPos: half hexes. Machines stand in the outer columns, which it does not have.
//
//     row 0     1 . 2 . 3 .    x = 1, 3, 5 ...
//     row 1    1 . 2 . 3 .     x = 0, 2, 4 ...
static bool place(int hex, int& x, int& y)
{
    const int column = hex % COMBAT_GRID_ROW_STRIDE;
    y = hex / COMBAT_GRID_ROW_STRIDE;
    x = 2 * column - 1 - y % 2;
    return combatManager::ValidHex(hex) && column >= COMBAT_GRID_FIRST_PLAYABLE_COLUMN &&
        column <= COMBAT_GRID_LAST_PLAYABLE_COLUMN;
}

// M2B_GetPosCode
static int hexAt(int x, int y)
{
    x = x < 0 ? 0 : x > 29 ? 29 : x;
    y = y < 0 ? 0 : y > 10 ? 10 : y;
    if ((x + y) % 2 == 0) {
        if (x == 0)
            x = 1;
        else if (x == 29)
            x = 28;
        else
            x += x < 15 ? 1 : -1;
    }
    return y * COMBAT_GRID_ROW_STRIDE + (x + 1 + y % 2) / 2;
}

// _Monster2Battle. The computer lets an Emissary defend, whatever else it wanted. One who is
// told to strike goes away from the enemy E instead:
//
//     . A . .        . . A .
//      . @ .          E @ . .    @ -> A
//     . . E .        . . . .
void emissaryOrder(combatManager& battle)
{
    const army* who = battle.get_current_army();
    if (!plugins() || !who || god(who->armyType) < 0)
        return;
    if (battle.is_computer_action()) {
        battle.giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        return;
    }
    if (battle.giNextAction != COMBAT_ACTION_ARMY_MELEE_ATTACK)
        return;
    if (!s_told)
        NormalDialog(wogText(Wog::PeacefulEmissary), NORMAL_DIALOG_DEFAULT);
    s_told = true;
    int x, y, enemyX, enemyY;
    if (!place(who->gridIndex, x, y) || !place(battle.giNextActionGridIndex, enemyX, enemyY)) {
        battle.giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        return;
    }
    if (y == enemyY)
        x += x > enemyX ? 2 : -2;
    else {
        y += y > enemyY ? 1 : -1;
        x += x > enemyX ? 1 : -1;
    }
    battle.giNextActionGridIndex = hexAt(x, y);
    battle.giNextAction = COMBAT_ACTION_ARMY_MOVE;
}
}
