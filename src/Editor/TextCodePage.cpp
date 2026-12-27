#include "Editor/TextCodePage.h"

#include "codepage.h"
#include "mapcodepage.h"
#include "Dialogs/Desktop.h"
#include "Platform/CodePages.h"

bool useCodePageOf(const std::string& pathName)
{
    const i32 codePage = language::CodePageOfFile(pathName, pathName.substr(pathName.find_last_of("/\\") + 1));
    if (codePage == 0)
        return false;
    // The dialogs have no letters of the Chinese pages and take a byte for one
    // letter. In 1252 each byte shows some letter, and stays the same.
    const bool isShown = codePage != codepage::UTF8 && !codepage::isDoubleByte(codePage);
    dialogs::Desktop::current().setCodePage(isShown ? codePage : i32{ codepage::WESTERN });
    return true;
}

void useSystemCodePage()
{
    dialogs::Desktop::current().setCodePage(platform::systemCodePage());
}
