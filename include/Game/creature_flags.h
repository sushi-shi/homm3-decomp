#ifndef HOMM3_CREATURE_FLAGS_H
#define HOMM3_CREATURE_FLAGS_H

// The lower bits describe a creature type. Combat also changes the
// stack copy as the creature acts, dies or receives a spell.
//
// Evidence: No native record names these bits. Each name takes the
// words of NH3API creatures.hpp's CF_ constant (CF_DOUBLE_WIDE gives
// creatureDoubleWide), except creatureDead, which NH3API calls
// CF_IMMOBILIZED: death sets the bit and resurrection clears it.
enum creatureFlags {
    creatureDoubleWide            = 0x00000001U,
    creatureFlyingArmy            = 0x00000002U,
    creatureShootingArmy          = 0x00000004U,
    creatureHasExtendedAttack     = 0x00000008U,
    creatureAlive                 = 0x00000010U,
    creatureCatapult              = 0x00000020U,  // The catapult and both Cyclops types can attack walls.
    creatureSiegeWeapon           = 0x00000040U,
    creatureKing1                 = 0x00000080U,
    creatureKing2                 = 0x00000100U,
    creatureKing3                 = 0x00000200U,
    creatureImmuneToMindSpells     = 0x00000400U,
    creatureShootsRay             = 0x00000800U,
    creatureNoMeleePenalty        = 0x00001000U,
    creatureUnused                = 0x00002000U,  // No entry in the creature table sets this bit.
    creatureImmuneToFireSpells     = 0x00004000U,
    creatureTwoAttacks            = 0x00008000U,
    creatureFreeAttack            = 0x00010000U,
    creatureNoMorale              = 0x00020000U,
    creatureUndead                = 0x00040000U,
    creatureMultiHeaded           = 0x00080000U,
    creatureFireballAttack        = 0x00100000U,
    creatureDead                  = 0x00200000U,  // Resurrection clears this bit.
    creatureSummoned              = 0x00400000U,
    creatureClone                 = 0x00800000U,
    creatureMorale                = 0x01000000U,
    creatureWaiting               = 0x02000000U,
    creatureDone                  = 0x04000000U,
    creatureDefending             = 0x08000000U,
    creatureSacrificed            = 0x10000000U,
    creatureRedColoring           = 0x20000000U,
    creatureGreyColoring          = 0x40000000U,
    creatureDragon                = 0x80000000U,
};

#endif
