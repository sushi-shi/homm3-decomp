// seerhuttext.h - Complete text-table layouts and helper declarations.
#ifndef HOMM3_SEERHUTTEXT_H
#define HOMM3_SEERHUTTEXT_H

#include <string>
#include <vector>

class TSpreadsheetResource;

// One quest type's five text variants. They are five SEPARATE members and
// not an array - which is exactly what the enclosing record's own pair does
// for its ten quests.
struct TSeerHutQuestText {
    std::string m_text0;
    std::string m_text1;
    std::string m_text2;
    std::string m_text3;
    std::string m_text4;
};

// One seerhut.txt column.
struct TSeerHutTextColumn {
    TSeerHutQuestText m_quest[10];  // quest[0] never written
    std::string m_name;             // spreadsheet row 1
    std::string m_completion;       // spreadsheet row 47
};

// The two three-column tables the loader fills, and the name list the same entry point appends to.
extern TSeerHutTextColumn g_questGuardTextColumns[3];
extern TSeerHutTextColumn g_seerHutTextColumns[3];
extern std::vector<std::string> g_seerHutNames;

// type_quest::getTextColumn selects one of the two array pointers according
// to the quest object's m_seerHut flag.
extern const TSeerHutTextColumn* g_seerHutQuestText;
extern const TSeerHutTextColumn* g_questGuardText;

void loadSeerHutTextColumn(TSpreadsheetResource* sheet,
                           TSeerHutTextColumn* column, int col);

std::string joinTextList(const std::vector<std::string>& items);

#endif
