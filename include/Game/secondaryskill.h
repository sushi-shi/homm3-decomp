#ifndef HOMM3_SECONDARYSKILL_H
#define HOMM3_SECONDARYSKILL_H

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

// A learned skill has three levels. A table indexed by mastery also
// needs slot zero for a hero who has not learned the skill.
//
//      level         none    basic   advanced   expert
//      hero table      0       1         2         3
//      skilllev.txt    -       0         1         2
//
// Evidence: Dreamcast 0x1a78 gives kNumMasteries as 3. Loki uses
// eMasteryBasic + kNumMasteries as the exclusive upper bound in
// BlackBox.cpp, Hero.cpp and SeersHut.cpp.
enum TSkillMastery {
    eMasteryInvalid = -1,
    eMasteryNone = 0,
    eMasteryBasic = 1,
    eMasteryAdvanced = 2,
    eMasteryExpert = 3,
    kNumMasteries = 3
};

// Each rank of Wisdom opens the next level of spells for learning.
const int MAX_SPELL_LEVEL_WITHOUT_WISDOM = 2;

#endif  /* HOMM3_SECONDARYSKILL_H */
