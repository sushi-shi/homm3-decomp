#include "va.h"

#include <string>
#include <vector>

#include "seerhuttext.h"

#include "resourcemanager.h"
#include "textresource.h"

type_quest_text_set g_seerHutTextColumns[3];

type_quest_text_set g_questGuardColumns[3];
const type_quest_text_set* g_seerHutQuestText = g_seerHutTextColumns;
const type_quest_text_set* g_questGuardText = g_questGuardColumns;

std::vector<std::string> g_seerHutNames;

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
                           type_quest_text_set* column, int col)
{
    column->m_emptyText = sheet->GetRow(1)[col];

    for (int q = 1; q < kNumQuestTypes; ++q) {
        column->m_quest[q].m_proposalFormat = sheet->GetRow(5 * q - 3)[col];
        column->m_quest[q].m_progressFormat = sheet->GetRow(5 * q - 2)[col];
        column->m_quest[q].m_completionFormat = sheet->GetRow(5 * q - 1)[col];
        column->m_quest[q].m_descriptionFormat = sheet->GetRow(5 * q)[col];
        column->m_quest[q].m_questLogFormat = sheet->GetRow(5 * q + 1)[col];
    }

    column->m_timeLimitFormat = sheet->GetRow(47)[col];
}

const std::vector<std::string>& g_seerHutNameList = g_seerHutNames;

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

    int i;
    for (i = 0; i < 3; i++) {
        loadSeerHutTextColumn(sheet, &g_seerHutTextColumns[i], i + 1);
        loadSeerHutTextColumn(sheet, &g_questGuardColumns[i], i + 4);
    }

    for (i = 50; i < sheet->GetNumberOfRows(); i++) {
        const char* name = sheet->GetRow(i)[0];
        if (name[0] && name[0] != ' ')
            g_seerHutNames.push_back(std::string(name));
    }

    ResourceManager::Dispose(sheet);
    return true;
}
