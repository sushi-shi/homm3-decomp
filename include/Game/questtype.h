#ifndef HOMM3_QUESTTYPE_H
#define HOMM3_QUESTTYPE_H

// The map stores one byte per quest tag. The editor uses the same
// order for the quest dialog pages and the game uses it to create
// the matching subclass. Zero means no quest.
//
// Evidence: the names follow the editor's TQuest classes. The enum
// type fits all nine SoD incremental jumps for get_type().
enum type_quest_type {
    eQuestNone = 0,
    eQuestAchieveExperienceLevel = 1,
    eQuestAchievePrimarySkillLevel = 2,
    eQuestDefeatHero = 3,
    eQuestDefeatMonster = 4,
    eQuestBringArtifacts = 5,
    eQuestBringCreatures = 6,
    eQuestBringResources = 7,
    eQuestBeASpecificHero = 8,
    eQuestBelongToASpecificPlayer = 9,
    kNumQuestTypes = 10
};

#endif  // HOMM3_QUESTTYPE_H
