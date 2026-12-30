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
#include "era_dialog.h"
#include "era_town_menu.h"
#include "era_gear.h"
#include "era_changes.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "module_memory.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "armygrp.h"
#include "era_career.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "path.h"
#include "advmgr.h"
#include "townmgr.h"
#include "bridge.h"
#include "state.h"

#include <vector>
#include <memory>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
static bool s_temporary;

BattleGear::BattleGear(Phase phase) : m_previous(s_temporary)
{
    s_temporary=phase==Temporary;
}

BattleGear::~BattleGear()
{
    s_temporary=m_previous;
}

bool temporaryEquipment() { return s_temporary; }

// A hero who starts anew has all weekly effects switched on (stdlib line 205).
void enableGear(int id)
{
    if (unsigned(id)<kNumHeroes)
        store(GearDisabled,id,0);
}

} // namespace Era
