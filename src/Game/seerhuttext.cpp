#include <string>
#include <vector>

#include "seerhuttext.h"

#include "resourcemanager.h"
#include "textresource.h"

TSeerHutTextColumn g_seerHutTextColumns[3];

TSeerHutTextColumn g_questGuardTextColumns[3];
// The quest readers use 52 contiguous strings per column; the loader's aggregate owns their construction.
// The two cells point to the seer-hut columns and quest-guard columns.
const TSeerHutTextColumn* g_seerHutQuestText = g_seerHutTextColumns;
const TSeerHutTextColumn* g_questGuardText = g_questGuardTextColumns;

std::vector<std::string> g_seerHutNames;

// Copy one seerhut.txt column into one TSeerHutTextColumn.

// The tables above are defined before the loader, as in the original order
// (docs/vc6/phase-flag.md).
void loadSeerHutTextColumn(TSpreadsheetResource* sheet,
                           TSeerHutTextColumn* column, int col)
{
    column->m_name = sheet->GetRow(1)[col];

    for (int q = 1; q < 10; ++q) {
        column->m_quest[q].m_text0 = sheet->GetRow(5 * q - 3)[col];
        column->m_quest[q].m_text1 = sheet->GetRow(5 * q - 2)[col];
        column->m_quest[q].m_text2 = sheet->GetRow(5 * q - 1)[col];
        column->m_quest[q].m_text3 = sheet->GetRow(5 * q)[col];
        column->m_quest[q].m_text4 = sheet->GetRow(5 * q + 1)[col];
    }

    column->m_completion = sheet->GetRow(47)[col];
}

std::vector<std::string>& g_seerHutNameList = g_seerHutNames;

// Pull seerhut.txt out of the resource cache, fill both three-column tables
// from it, then take every named row from 50 on as a seer name. Complete
// loads quest text from a spreadsheet.
bool InitializeSeerHutText()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        "seerhut.txt");
    if (!sheet)
        return false;

    if (sheet->GetNumberOfRows() < 60)
        return false;

    for (int c = 0; c < 3; ++c) {
        loadSeerHutTextColumn(sheet, &g_seerHutTextColumns[c], c + 1);
        loadSeerHutTextColumn(sheet, &g_questGuardTextColumns[c], c + 4);
    }

    for (int row = 50; row < sheet->GetNumberOfRows(); ++row) {
        const char* name = sheet->GetRow(row)[0];
        if (!name[0] || name[0] == ' ')
            continue;
        g_seerHutNames.push_back(name);
    }

    ResourceManager::Dispose(sheet);
    return true;
}
