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
#include "era_career.h"
#include "era_sites.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "advmgr.h"
#include "era_field.h"
#include "era_magic.h"
#include "era_training.h"
#include "era_dialog.h"
#include "soundmgr.h"
#include "philai.h"
#include "era_relics.h"
#include "era_rule_combat.h"
#include "townmgr.h"
#include "era_battle_hooks.h"
#include "era_hooks.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Keep the incoming floating point chance until all equipment effects
// have been applied. Nearby creature auras are evaluated afterwards.
float resistanceSet(const hero* target,const hero* caster,float chance)
{
    if (chance<=0.0f || !target)
        return chance;
    const int more=heroNumber(HeroNumberResistance,target,0,0,caster ? int(caster->id) : -1);
    return more ? max(0.0f,chance-more/100.0f) : chance;
}

// The stack that keeps its turn after the spell of its hero was countered.
static army* s_resumed;

void keepTurn(army* stack) { s_resumed=stack; }

army* resumeTurn(army* next)
{
    if (!s_resumed)
        return next;
    army* stack=s_resumed;
    s_resumed=NULL;
    stack->sMonInfo.attributes&=~creatureDone;
    return stack;
}

// Without Tactics nobody arranges the troops before a battle.
void forgetPlacement(hero* left,hero* right)
{
    if (!replaceTactics())
        return;
    if (left)
        left->formation&=~hero::PlacementFormation;
    if (right)
        right->formation&=~hero::PlacementFormation;
}

void clearResumedTurn()
{
    s_resumed=NULL;
}
}
