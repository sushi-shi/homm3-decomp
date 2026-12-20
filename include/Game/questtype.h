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

const int QUEST_NO_DEADLINE = -1;

// The editor offers the first variant in each set of seerhut.txt columns.
// The game chooses a variant when it creates a quest.
enum EQuestTextLayout {
    kNumQuestTextVariants = 3,
    kSeersHutTextColumn = 1,
    kQuestGuardTextColumn = kSeersHutTextColumn + kNumQuestTextVariants,
    kFirstQuestTextRow = 2,
    kNumQuestTextRows = 5
};

#endif  // HOMM3_QUESTTYPE_H
