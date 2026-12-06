// customcampaign_legacy.h - fixed pre-v28 campaign save records.
#ifndef HOMM3_CUSTOMCAMPAIGN_LEGACY_H
#define HOMM3_CUSTOMCAMPAIGN_LEGACY_H

#include "hero.h"

// Complete constructs sixteen 0x462-byte heroes inside the 0x66a9-byte
// legacy campaign record before reading it wholesale.
#pragma pack(push, 1)
struct LegacyCampaignHero : public type_obscuring_object {
    short m_mana;
    THeroID m_id;
    signed char m_owner;
    char m_name[13];
    THeroClass m_heroClass;
    unsigned char m_portrait;
    int m_targetX;
    int m_targetY;
    short m_targetZ;
    short m_lastMagicSchoolLevel;
    unsigned short m_targetDistance;
    unsigned char m_targetIsCritical;
    unsigned char m_patrolX;
    unsigned char m_patrolY;
    signed char m_patrolRadius;
    unsigned char m_facing;
    unsigned char m_formation;
    int m_maxMobility;
    int m_currMobility;
    int m_experience;
    short m_level;
    unsigned long m_trainingGroundFlags;
    unsigned long m_defenseTowerFlags;
    unsigned long m_gardenOfRevelationFlags;
    unsigned long m_mercCampFlags;
    unsigned long m_powerSchoolFlags;
    unsigned long m_treeOfKnowledgeFlags;
    unsigned long m_libraryFlags;
    unsigned long m_arenaFlags;
    unsigned long m_magicSchoolFlags;
    unsigned long m_warSchoolFlags;
    unsigned long m_universityFlags;
    unsigned long m_shrine1Flags;
    unsigned long m_shrine2Flags;
    unsigned long m_shrine3Flags;
    unsigned char m_levelSeed;
    unsigned char m_lastWisdom;
    armyGroup m_army;
    signed char m_skillLevel[kNumSecSkills];
    unsigned char m_skillOrder[kNumSecSkills];
    int m_skillCount;
    unsigned long m_flags;
    float m_turnExperienceToRvRatio;
    signed char m_dWalkSpellsCast;
    TSkillMastery m_disguiseLevel;
    TSkillMastery m_flightLevel;
    TSkillMastery m_waterWalkLevel;
    TSkillMastery m_identifyLevel;
    signed char m_moraleBonus;
    signed char m_luckBonus;
    unsigned char m_isSleeping;
    long m_bounty;
    std::bitset<48> m_townSpecialGrantedMask;
    type_artifact m_equipped[kNumArtifactSlots];
    type_artifact m_backpack[HERO_BACKPACK_CAPACITY];
    signed char m_backpackCount;
    unsigned char m_inSpellbook[kNumSpells];
    unsigned char m_availableSpells[kNumSpells];
    signed char m_stats[kNumPrimarySkills];
    float m_aggression;
    long m_valueOfPower;
    long m_valueOfDuration;
    long m_valueOfKnowledge;
    long m_valueOfSpring;
    long m_valueOfWell;
};

enum TCarryOverPoolNumber {
    e_pool_1 = 0,
    e_pool_2 = 1,
    e_pool_choice = 2,
    e_pool_both = 3
};

// These old data records are read wholesale; no current runtime constructor
// is implied.
struct LegacyCampaignArtifactRequirement {
    TArtifact m_artifact;
    signed char m_guardBit;
};

struct LegacyCampaignMapTraits {
    int m_expCap;
    signed char m_numIncomingHeroes;
    signed char m_numOutgoingHeroes;
    TCarryOverPoolNumber m_incomingHeroPool;
    TCarryOverPoolNumber m_outgoingHeroPool;
    LegacyCampaignArtifactRequirement m_artifactReq[2];
    signed char m_startingPosition[2];
    signed char m_difficulty;
};

struct LegacyCampaignSave {
    signed char m_currentMap;
    signed char m_currentCampaign;
    unsigned char m_isCheater;
    unsigned char m_secretActive;
    unsigned char m_customCampaign;
    int m_numScenarios;
    char m_campaignFilename[61];
    unsigned char m_scenarioChoosable[8];
    unsigned char m_mapChoosable[32];
    bool m_scenarioCompleted[8][32];
    short m_scenarioDays[8][32];
    short m_scenarioScores[8][32];
    unsigned char m_campaignCompleted[8];
    int m_briefingChoice;
    LegacyCampaignMapTraits m_mapTraits[8][32];
    LegacyCampaignArtifactRequirement m_carryoverArtifact;
    LegacyCampaignHero m_carryOverHeroes[2][8];
    signed char m_carryOverHeroCounts[2];
    signed char m_assignedCarryover[8];
};
#pragma pack(pop)

#endif
