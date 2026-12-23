#ifndef HOMM3_SEERHUTTEXT_H
#define HOMM3_SEERHUTTEXT_H

#include "fixed_ints.h"
#include "questtype.h"

#include <string>

// Five formats per quest kind. The first three supply defaults when
// the map leaves a message blank.
struct type_quest_text {
    std::string m_proposalFormat;
    std::string m_progressFormat;
    std::string m_completionFormat;
    std::string m_descriptionFormat;
    std::string m_questLogFormat;
};

// The first of the five rows for a kind of quest.
inline i32 questTextRow(type_quest_type type)
{
    return kFirstQuestTextRow + (type - 1) * kNumQuestTextRows;
}

// One column of seerhut.txt. Index zero is reserved for an empty
// quest and has no group of five rows.
struct type_quest_text_set {
    type_quest_text m_quest[kNumQuestTypes];
    std::string m_emptyText;
    std::string m_timeLimitFormat;
};

// The spreadsheet has three variants per kind of location.
extern type_quest_text_set g_questGuardColumns[kNumQuestTextVariants];
extern type_quest_text_set g_seerHutTextColumns[kNumQuestTextVariants];

extern const type_quest_text_set* g_seerHutQuestText;
extern const type_quest_text_set* g_questGuardText;

#endif
