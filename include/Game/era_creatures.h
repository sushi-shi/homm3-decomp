#ifndef HOMM3_ERA_CREATURES_H
#define HOMM3_ERA_CREATURES_H

#include "armygrp.h"
#include "era_choices.h"
#include <vector>

namespace Era {
// What the definitions of the features say about a creature beside its row in
// the table of the game, see era/AUTHORING.md. The Orb of Vulnerability lifts
// "spellImmune" but not "resistance". A mass spell needs a chance of at least
// "massThreshold" percent, and creatures of a tier from "revivalTier" on
// cannot be raised by this one, 0 for no limit. "walksOverCorpse" lets it go
// to a corpse instead of raising it. It raises "resurrection" health for each
// of its own. The last four are the chances in percent of a blow that drains
// life, stares to death, calls lightning or burns with acid.
struct CreatureDefinition {
    bool spellImmune, walksOverCorpse, teleports;
    int resistance, massThreshold, revivalTier, resurrection;
    int elementalGuard;   // percent less from Magic Elementals
    int drain, stare, lightning, acid;
};
const CreatureDefinition& definitionOf(int id);

// Sets that the rules know too, such as Catalog::creatureCommander(), stand in
// the generated era_choices.h.
inline bool sharpshooter(int id)
{
    return id == eCreatureSharpshooter || id == eCreatureArcticSharpshooter
        || id == eCreatureLavaSharpshooter;
}

// Behind the creatures, war machines and arrow towers of the game.
inline bool addedUnit(int id) { return id >= eCreatureSupremeArchangel; }

extern TCreatureTypeTraits (&creatureTable)[kMaxCreatureRows];
// One past the last enabled row. A disabled feature can leave gaps.
int unitLimit();
const char* unitMissile(int id);
// Appends eligible creatures and returns true for a total replacement.
bool wanderers(int lowest, int highest, std::vector<int>& units);
bool validatePool();
bool installUnits();
void releaseUnits();
bool validateWanderers();
// Map references beyond the built-in range must belong to this scenario.
bool checkMapUnit(int id);
inline bool unitAvailable(int id)
{
    return id >= 0 && (id < kNumCreatureTypes ||
        (addedUnit(id) && id < kMaxCreatureRows &&
         akCreatureTypeTraits[id].m_name != NULL && akCreatureTypeTraits[id].hitPoints > 0));
}

// WOG_CheckIfMonsterIsValid: not a war machine, commander or emissary. Unlike
// Catalog::creatureSoldier() it takes the four numbers that no creature of the
// game uses, and only creatures whose row the installed files fill.
inline bool ordinaryUnit(int id)
{
    return unitAvailable(id) && !Catalog::creatureEmissary(id) && !Catalog::creatureCommander(id);
}
}
namespace Era {
// The upgrades of the definitions, before the rules add theirs.
void configureUpgrades();
// The creature can become another one everywhere.
void trainInto(int unit, int next);
// Only a Hill Fort offers it. False if there is an upgrade already.
bool retrain(int unit, int next, bool free);
}
#endif
