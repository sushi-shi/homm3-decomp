#ifndef HOMM3_SEERHUTTEXT_H
#define HOMM3_SEERHUTTEXT_H

#include "fixed_ints.h"
#include "questtype.h"

#include "Platform/Utf8.h"

// Five formats per quest kind. The first three supply defaults when
// the map leaves a message blank.
struct type_quest_text {
    utf8::Text m_proposalFormat;
    utf8::Text m_progressFormat;
    utf8::Text m_completionFormat;
    utf8::Text m_descriptionFormat;
    utf8::Text m_questLogFormat;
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
    utf8::Text m_emptyText;
    utf8::Text m_timeLimitFormat;
};

// The spreadsheet has three variants per kind of location.
extern type_quest_text_set g_questGuardColumns[kNumQuestTextVariants];
extern type_quest_text_set g_seerHutTextColumns[kNumQuestTextVariants];

extern const type_quest_text_set* g_seerHutQuestText;
extern const type_quest_text_set* g_questGuardText;

#endif
