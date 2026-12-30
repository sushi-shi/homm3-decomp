#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "army.h"
#include "hero.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "soundmgr.h"
#include "spelleffect_type.h"
#include "era.h"
#include "era_actions.h"
#include "era_battle_memory.h"
#include "era_creatures.h"
#include "era_rounds.h"
#include "era_strikes.h"
#include "bridge.h"
#include "path.h"

#include <limits.h>
#include <string.h>
#include <vector>

namespace Era {

static const StrikeFrame* s_blow;

StrikeFrame::StrikeFrame(const army* a, const army* d, bool shot, StrikeRole reply, int number)
    : m_previous(s_blow), source(a), target(d),
      sourceGeneration(a ? stackGeneration(*a) : 0), targetGeneration(d ? stackGeneration(*d) : 0),
      ranged(shot), role(reply), ordinal(number), depth(m_previous ? m_previous->depth + 1 : 1)
{
    if (m_previous && source == m_previous->source)
        ordinal += m_previous->ordinal;
    s_blow = this;
}

StrikeFrame::~StrikeFrame()
{
    s_blow = m_previous;
}

const StrikeFrame* StrikeFrame::current()
{
    return s_blow;
}

bool activeStrike(const army& source, const army& target)
{
    if (s_blow)
        return s_blow->role == StrikeOrdinary && s_blow->source == &source &&
            s_blow->target == &target && s_blow->sourceGeneration == stackGeneration(source) &&
            s_blow->targetGeneration == stackGeneration(target);
    return gpCombatManager && gpCombatManager->currArmyGroup == source.group &&
           gpCombatManager->currArmyIndex == source.index;
}

int stackHealth(int count, int hp, int lost)
{
    if (count <= 0 || hp <= 0)
        return 0;
    if (count > INT_MAX / hp)
        return INT_MAX;
    return count * hp > lost ? count * hp - lost : 0;
}

bool validSample(const char* wave, unsigned size)
{
    const size_t n = strlen(wave);
    // Weapon impacts have spaces in their resource names. No drives,
    // paths or further extensions are valid here.
    return !n || (n >= 5 && n < size && !stricmp(wave + n - 4, ".wav") &&
        wave[0] != ' ' && wave[n - 5] != ' ' &&
        strspn(wave, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_- ") == n - 4);
}
}
