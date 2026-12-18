// magicterrain.h - formerly the battlefield magic-terrain domain.
// The domain is armygrp.h's TSpecialTerrainType: the value
// NewmapCell::get_special_magic_terrain (0x4fcf40) returns,
// hero::get_location_special_terrain passes on, hero::GetSpellSchoolLevel
// (0x4e5100) switches over and type_AI_combat_data::m_magicTerrain and
// combatManager::m_magicTerrain store. This header's TMagicTerrain named
// five of its values a second time and is retired; the file stays only
// because ai_combat.cpp still includes it.
#ifndef HOMM3_MAGICTERRAIN_H
#define HOMM3_MAGICTERRAIN_H

#endif  /* HOMM3_MAGICTERRAIN_H */
