#ifndef HOMM3_SEERHUTTEXT_H
#define HOMM3_SEERHUTTEXT_H

#include "va.h"
#include "questtype.h"

#include <string>

// Five formats per quest kind. The first three supply defaults when
// the map leaves a message blank.
//
// Evidence: 0x56bed0 and 0x56bf30 construct and destroy five strings
// individually. The enclosing record handles its array in a loop.
struct type_quest_text {
    std::string m_proposalFormat;
    std::string m_progressFormat;
    std::string m_completionFormat;
    std::string m_descriptionFormat;
    std::string m_questLogFormat;
};
SIZE(type_quest_text, 0x50);

// One column of seerhut.txt. Index zero is reserved for an empty
// quest and has no group of five rows.
struct type_quest_text_set {
    type_quest_text m_quest[kNumQuestTypes];
    std::string m_emptyText;
    std::string m_timeLimitFormat;
};
SIZE(type_quest_text_set, 0x340);

// The spreadsheet has three variants per kind of location.
DATA(0x0069e728) extern type_quest_text_set g_questGuardColumns[kNumQuestTextVariants];
DATA(0x0069f0e8) extern type_quest_text_set g_seerHutTextColumns[kNumQuestTextVariants];

extern const type_quest_text_set* g_seerHutQuestText;
extern const type_quest_text_set* g_questGuardText;

#endif /* HOMM3_SEERHUTTEXT_H */
