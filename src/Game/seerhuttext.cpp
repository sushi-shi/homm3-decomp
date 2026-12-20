// Evidence: the column loader, tables and name list precede the
// initializer guard at 0x56c570. Dreamcast keeps the earlier fixed
// table in seerhut.cpp. The Windows source filename is inferred.
#include "va.h"

#include <string>
#include <vector>

#include "seerhuttext.h"

#include "resourcemanager.h"
#include "textresource.h"

DATA(0x0069f0e8) type_quest_text_set g_seerHutTextColumns[kNumQuestTextVariants];

VA_COMPGEN(0x0056bde0, 0x5A, CLASS_CTOR, type_quest_text_set)

VA_COMPGEN(0x0056be40, 0x8A, IMPLICIT_DTOR, type_quest_text_set)

VA_COMPGEN(0x0056bed0, 0x56, CLASS_CTOR, type_quest_text)

VA_COMPGEN(0x0056bf30, 0xF4, IMPLICIT_DTOR, type_quest_text)

// Evidence: the inferred guard table name places it before the hut
// table in the Windows uninitialized data segment.
DATA(0x0069e728) type_quest_text_set g_questGuardColumns[kNumQuestTextVariants];
DATA(0x0068320c) const type_quest_text_set* g_seerHutQuestText = g_seerHutTextColumns;
DATA(0x00683210) const type_quest_text_set* g_questGuardText = g_questGuardColumns;

DATA(0x0069faa8) std::vector<std::string> g_seerHutNames;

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
VA(0x0056c120, 0x2A3)
MAC_ADDRESS(0x2543f0, 0x1fc)
OD_ADDRESS(0x65c650, 0x172)
void loadSeerHutTextColumn(TSpreadsheetResource* sheet,
                           type_quest_text_set* column, int col)
{
    column->m_emptyText = sheet->GetRow(1)[col];

    for (int q = 1; q < kNumQuestTypes; ++q) {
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

// Evidence: Windows 0x56c3d0 binds this reference once. The SoD
// GetName at 0x663ff0 uses the const vector subscript.
DATA(0x0069fab8) const std::vector<std::string>& g_seerHutNameList = g_seerHutNames;

VA(0x0056c3e0, 0x183)
DC_ADDRESS(0x12cd28, 0x35c)
MAC_ADDRESS(0x2545ec, 0x124)
DC_LOC(50, 85)  // seerhut.cpp
bool InitializeSeerHutText()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00683214, seerHutSpreadsheetName, "seerhut.txt"));
    if (!sheet)
        return false;

    // Retail bug: a short table fails without releasing the cache
    // reference acquired above.
    if (sheet->GetNumberOfRows() < 60)
        return false;

    int i;
    for (i = 0; i < kNumQuestTextVariants; i++) {
        loadSeerHutTextColumn(sheet, &g_seerHutTextColumns[i],
                              i + kSeersHutTextColumn);
        loadSeerHutTextColumn(sheet, &g_questGuardColumns[i],
                              i + kQuestGuardTextColumn);
    }

    for (i = 50; i < sheet->GetNumberOfRows(); i++) {
        const char* name = sheet->GetRow(i)[0];
        if (name[0] && name[0] != ' ')
            g_seerHutNames.push_back(std::string(name));
    }

    ResourceManager::Dispose(sheet);
    return true;
}
