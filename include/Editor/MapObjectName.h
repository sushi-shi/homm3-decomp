// How the editor names an object of a map in its lists and notes: by what it
// is and by its place, "Castle at (5, 6, 0)". The place is the cell that the
// object is entered from, where its trigger is, and the level.
#ifndef HOMM3_EDITOR_MAPOBJECTNAME_H
#define HOMM3_EDITOR_MAPOBJECTNAME_H

#include "Platform/Utf8.h"

class TGameMap;
class TMapObjectRef;

utf8::Text createTownStr(const TGameMap& gameMap, const TMapObjectRef& townRef);
// Of a hero, or of the hero who visits a town.
utf8::Text createHeroStr(const TGameMap& gameMap, const TMapObjectRef& heroRef);
utf8::Text createMonsterStr(const TGameMap& gameMap, const TMapObjectRef& monsterRef);

#endif
