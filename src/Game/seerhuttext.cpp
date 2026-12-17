// seerhuttext.cpp - provisional owner for Complete's text-table helpers.
// Retail bodies prove these layouts and helpers; the original source filename
// is unresolved. Dreamcast's InitializeSeerHutText is in seerhut.cpp (line
// 50) and fills a fixed table; Complete's spreadsheet version closes this
// retail object (0x56bd90..0x56c58f, no terrain masks, guard at 0x56c570),
// which links ahead of the one holding the masks and the quest classes.
#include "va.h"

#include <string>
#include <vector>

#include "seerhuttext.h"

#include "resourcemanager.h"
#include "textresource.h"

// Retail runs this table's initializer (0x56bd90) ahead of the
// constructor at 0x56bde0, and the other table's (0x56c030) and the
// name list's (0x56c080) behind the destructor at 0x56bf30.
DATA(0x0069f0e8) type_quest_text_set g_seerHutTextColumns[3];

VA_COMPGEN(0x0056bde0, 0x5A, CLASS_CTOR, type_quest_text_set)

VA_COMPGEN(0x0056be40, 0x8A, IMPLICIT_DTOR, type_quest_text_set)

VA_COMPGEN(0x0056bed0, 0x56, CLASS_CTOR, type_quest_text)

VA_COMPGEN(0x0056bf30, 0xF4, IMPLICIT_DTOR, type_quest_text)

// Retail walks this table first, ahead of g_seerHutTextColumns (266);
// name chosen for its .bss bucket (183), no native spelling.
DATA(0x0069e728) type_quest_text_set g_questGuardColumns[3];
// Initial contents recovered from the pinned Complete image.
// The quest readers use 52 contiguous strings per column; the loader's
// aggregate owns their construction. The two cells point to the seer-hut columns and quest-guard columns.
DATA(0x0068320c) const type_quest_text_set* g_seerHutQuestText = g_seerHutTextColumns;
DATA(0x00683210) const type_quest_text_set* g_questGuardText = g_questGuardColumns;

DATA(0x0069faa8) std::vector<std::string> g_seerHutNames;

// Copy one seerhut.txt column into one type_quest_text_set.

// Row 1 goes into `name` before the loop, then nine groups of five rows
// (2..46) into quest[1..9].text[0..4], then row 47 into `completion`; the
// quest stride is 0x50 and the record 0x340 bytes. The five inner statements
// are one source statement each.
//
// The tables above are defined before the loader, as in the original order
// (docs/vc6/phase-flag.md).
VA(0x0056c120, 0x2A3)
MAC_ADDRESS(0x2543f0, 0x1fc)  // anchor-string(seerhut.txt caller 0x56c3e0) + anchor-callee(basic_string::assign) + retail-only
OD_ADDRESS(0x65c650, 0x172)
void loadSeerHutTextColumn(TSpreadsheetResource* sheet,
                           type_quest_text_set* column, int col)
{
    column->m_emptyText = sheet->GetRow(1)[col];

    for (int q = 1; q < 10; ++q) {
        column->m_quest[q].m_proposalFormat = sheet->GetRow(5 * q - 3)[col];
        column->m_quest[q].m_progressFormat = sheet->GetRow(5 * q - 2)[col];
        column->m_quest[q].m_completionFormat = sheet->GetRow(5 * q - 1)[col];
        column->m_quest[q].m_descriptionFormat = sheet->GetRow(5 * q)[col];
        column->m_quest[q].m_questLogFormat = sheet->GetRow(5 * q + 1)[col];
    }

    column->m_timeLimitFormat = sheet->GetRow(47)[col];
}

// Retail's object runs to the guard at 0x56c570: the reference and the
// entry point below are its last definitions (moved from seerhut.cpp).
// CRT 0x56c3d0 binds this reference to the text loader's vector.
// The five other references only read the binding. SoD's GetName at
// 0x663ff0 calls the const vector subscript at 0x6658e0.
DATA(0x0069fab8) const std::vector<std::string>& g_seerHutNameList = g_seerHutNames;

// Pull seerhut.txt out of the resource cache, fill both three-column
// tables from it, then take every named row from 50 on as a seer name.
// Complete loads quest text from a spreadsheet; Dreamcast initializes a fixed
// table. The name-row append is inferred from retail; Mac retains the
// temporary string's constructor, push_back and destructor in order.
VA(0x0056c3e0, 0x183)
DC_ADDRESS(0x12cd28, 0x35c)
MAC_ADDRESS(0x2545ec, 0x124)  // anchor-string(seerhut.txt) + anchor-callee(LoadSeerHutTextColumn)
DC_LOC(50, 85)  // seerhut.cpp
bool InitializeSeerHutText()
{
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(
        DATA_COMPGEN(0x00683214, seerHutSpreadsheetName, "seerhut.txt"));
    if (!sheet)
        return false;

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
