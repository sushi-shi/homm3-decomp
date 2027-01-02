#include <string>
#include <vector>

#include "seerhuttext.h"

#include "resourcemanager.h"
#include "textresource.h"

type_quest_text_set g_seerHutTextColumns[kNumQuestTextVariants];

type_quest_text_set g_questGuardColumns[kNumQuestTextVariants];
const type_quest_text_set* g_seerHutQuestText = g_seerHutTextColumns;
const type_quest_text_set* g_questGuardText = g_questGuardColumns;

std::vector<utf8::Text> g_seerHutNames;

// Rows and columns of seerhut.txt, using the indices passed to GetRow.
//
//   row              col 0        cols 1..3         cols 4..6
//    1                              empty hut        empty guard
//    2..6                           level            level
//    7..11                          skills           skills
//       .                              .                .
//   42..46                          player           player
//   47                              deadline         deadline
//   50 onward        seer names
//
// In each group the rows are proposal, progress, completion,
// description and quest log, in that order.
void loadSeerHutTextColumn(TSpreadsheetResource* sheet,
                           type_quest_text_set* column, i32 col)
{
    column->m_emptyText = sheet->GetRow(1)[col];

    for (i32 q = 1; q < kNumQuestTypes; ++q) {
        column->m_quest[q].m_proposalFormat =
            sheet->GetRow(kNumQuestTextRows * q - 3)[col];
        column->m_quest[q].m_progressFormat =
            sheet->GetRow(kNumQuestTextRows * q - 2)[col];
        column->m_quest[q].m_completionFormat =
            sheet->GetRow(kNumQuestTextRows * q - 1)[col];
        column->m_quest[q].m_descriptionFormat =
            sheet->GetRow(kNumQuestTextRows * q)[col];
        column->m_quest[q].m_questLogFormat =
            sheet->GetRow(kNumQuestTextRows * q + 1)[col];
    }

    column->m_timeLimitFormat = sheet->GetRow(
        kFirstQuestTextRow + (kNumQuestTypes - 1) * kNumQuestTextRows)[col];
}

const std::vector<utf8::Text>& g_seerHutNameList = g_seerHutNames;

bool InitializeSeerHutText()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "seerhut.txt");
    if (!sheet)
        return false;

    // Retail bug: a short table fails without releasing the cache
    // reference acquired above.
    if (sheet->GetNumberOfRows() < 60)
        return false;

    i32 i;
    for (i = 0; i < kNumQuestTextVariants; i++) {
        loadSeerHutTextColumn(sheet, &g_seerHutTextColumns[i],
                              i + kSeersHutTextColumn);
        loadSeerHutTextColumn(sheet, &g_questGuardColumns[i],
                              i + kQuestGuardTextColumn);
    }

    // A language switch reads the names again.
    g_seerHutNames.clear();
    for (i = 50; i < sheet->GetNumberOfRows(); i++) {
        utf8::View name = sheet->GetRow(i)[0];
        if (!name.empty() && !name.startsWith(" "))
            g_seerHutNames.push_back(utf8::Text(name));
    }

    ResourceManager::Dispose(sheet);
    return true;
}
