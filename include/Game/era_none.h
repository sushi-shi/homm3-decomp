#ifndef HOMM3_ERA_NONE_H
#define HOMM3_ERA_NONE_H

namespace Era {
// What stands for nothing where the engine has no name for it. Its own names
// come first: eHeroNone, eCreatureNone, eArtifactNone, eSpellNone, NO_PLAYER,
// combatManager::INVALID_HEX_INDEX.
enum Nothing {
    NoSlot = -1,    // no place in an army or on a hero, or any for armyGroup::Add
    NoRow = -1,     // no row of a list, control of a window or answer to a choice
    NotSet = -1,    // a setting, column or option that nobody gave
    AnySubtype = -1 // all of a kind of map object, for nextObject() and placeKey()
};
}

#endif
