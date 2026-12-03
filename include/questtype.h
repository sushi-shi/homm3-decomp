#ifndef HOMM3_QUESTTYPE_H
#define HOMM3_QUESTTYPE_H

// The kind of a seer's hut or quest guard quest: the type byte of the h3m
// quest record. The map editor writes and reads it (QuestLocation.cpp) and
// its quest dialog's radios and pages follow this order (EditQuestDlg.cpp);
// the game's quest factory (0x573240) switches on the same nine values,
// one derived quest class each. The enumerators follow the editor's
// RTTI-proven TQuest* classes (TQuestAchieveExperienceLevel ...); the
// enum's own spelling is not recorded. kNumQuestTypes is the editor's
// count.
enum TQuestType {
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
