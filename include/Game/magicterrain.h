// The domain is armygrp.h's EMagicTerrain: the value
// NewmapCell::getMagicTerrainType returns, hero::get_special_terrain
// passes on, hero::GetSpellSchoolLevel switches over and
// type_AI_combat_data::m_magicTerrain and combatManager::m_magicTerrain
// store. This header's TMagicTerrain named five of its values a second
// time and is retired; the file stays only because hero.cpp and
// ai_combat.cpp still include it.
#ifndef HOMM3_MAGICTERRAIN_H
#define HOMM3_MAGICTERRAIN_H

#endif
