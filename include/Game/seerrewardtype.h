#ifndef HOMM3_SEERREWARDTYPE_H
#define HOMM3_SEERREWARDTYPE_H

// Seer hut reward tags. The map stores one byte and a saved game
// stores the full enum. The editor uses this order for reward pages.
//
// Evidence: Dreamcast TSeerData uses enum 0x7182 with no count.
// The Windows readers and the reward switch agree on values 0..10.
enum TSeerRewardType {
    eRewardNone = 0,
    eRewardExperience = 1,
    eRewardMana = 2,
    eRewardMorale = 3,
    eRewardLuck = 4,
    eRewardResource = 5,
    eRewardPrimarySkill = 6,
    eRewardSecondarySkill = 7,
    eRewardArtifact = 8,
    eRewardSpell = 9,
    eRewardCreature = 10
};

#endif
