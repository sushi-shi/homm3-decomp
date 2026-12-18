// secondaryskill.h - shared secondary-skill domain.
#ifndef HOMM3_SECONDARYSKILL_H
#define HOMM3_SECONDARYSKILL_H

// Dreamcast TSecondarySkill (0x1ad8) includes the two limits and
// the alias for its first skill after the skill IDs.
enum TSecondarySkill {
    eSecSkillNone = -1,
    eSecSkillPathfinding = 0,
    eSecSkillArchery = 1,
    eSecSkillLogistics = 2,
    eSecSkillScouting = 3,
    eSecSkillDiplomacy = 4,
    eSecSkillNavigation = 5,
    eSecSkillLeadership = 6,
    eSecSkillWisdom = 7,
    eSecSkillMysticism = 8,
    eSecSkillLuck = 9,
    eSecSkillSiegeBallistics = 10,
    eSecSkillEagleEye = 11,
    eSecSkillNecromancy = 12,
    eSecSkillEstates = 13,
    eSecSkillSchoolOfFireMagic = 14,
    eSecSkillSchoolOfAirMagic = 15,
    eSecSkillSchoolOfWaterMagic = 16,
    eSecSkillSchoolOfEarthMagic = 17,
    eSecSkillMagicScholar = 18,
    eSecSkillBattleTactics = 19,
    eSecSkillBattlefieldBallistics = 20,
    eSecSkillLearning = 21,
    eSecSkillOffense = 22,
    eSecSkillDefense = 23,
    eSecSkillIntelligence = 24,
    eSecSkillSorcery = 25,
    eSecSkillMagicResistance = 26,
    eSecSkillFirstAid = 27,
    kNumSecSkills = 28,
    kNumSecSkillsPerHero = 8,
    const_first_secondary_skill = eSecSkillPathfinding
};

#endif  /* HOMM3_SECONDARYSKILL_H */
