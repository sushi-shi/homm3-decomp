#ifndef HOMM3_SEERREWARDTYPE_H
#define HOMM3_SEERREWARDTYPE_H

// The kind of a Seer's Hut reward: the type byte of the h3m reward record,
// which the game's TSeerReward::m_rewardType and the map editor's reward
// reader and writer (SeersHut.cpp) carry. The editor's reward dialog lists
// its radios and pages in the same order (EditRewardDlg.cpp).
//
// Dreamcast names this domain on TSeerData (CodeView enum 0x7182). Retail's
// ten-way helper dispatch and the three adjacent users preserve the same
// 0..10 values even though the x86 build split the reward into its own
// 12-byte record. Dreamcast declares no count member.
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
