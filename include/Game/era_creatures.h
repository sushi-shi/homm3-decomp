#ifndef HOMM3_ERA_CREATURES_H
#define HOMM3_ERA_CREATURES_H

#include "armygrp.h"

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

inline bool isDevil(int id)
{
    return id == eCreatureDevil || id == eCreatureArchDevil || id == eCreatureHellBaron;
}

inline bool deathCloud(int id)
{
    return id == eCreatureLich || id == eCreaturePowerLich || id == eCreatureDracolich;
}

inline bool sharpshooter(int id)
{
    return id == eCreatureSharpshooter || id == eCreatureArcticSharpshooter
        || id == eCreatureLavaSharpshooter;
}

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
inline bool unitAvailable(int id)
{
    return id >= 0 && (id < kNumCreatureTypes ||
        (id >= eCreatureSupremeArchangel && id < kNumCreatureAndSiegeWeaponTypes &&
         akCreatureTypeTraits[id].m_name != NULL && akCreatureTypeTraits[id].hitPoints > 0));
}

inline bool figureUnit(int id)
{
    return id >= eCreatureCommanderAttacker && id < eCreatureCommanderDefender + kNumTownTypes;
}

// WOG_CheckIfMonsterIsValid: not a war machine, commander or emissary.
inline bool ordinaryUnit(int id)
{
    return unitAvailable(id) && !(id >= eCreatureEmissaryOfWar && id <= eCreatureEmissaryOfLore) &&
        !(id >= eCreatureCommanderAttacker && id <= eCreatureCommanderDefender + kNumTownTypes - 1);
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
