#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "adventureobjecttype.h"
#include "mapcell.h"
#include "advmgr.h"
#include "kb.h"
#include "misc.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "era.h"
#include "era_wog_text.h"
#include "era_fate.h"
#include "era_sphinx.h"
#include "bridge.h"
#include "era_window.h"

#include <ctype.h>

namespace Era {
namespace {
static TSpreadsheetResource* s_riddles;

// StrCmpExt: the words have to be the same. Spaces around them and the case do not matter.
bool sameWords(const char* left, const char* right)
{
    for (;;) {
        while (isspace((unsigned char)*left))
            ++left;
        while (isspace((unsigned char)*right))
            ++right;
        if (!*left || !*right)
            return *left == *right;
        while (*left && !isspace((unsigned char)*left)) {
            if (toupper((unsigned char)*left) != toupper((unsigned char)*right))
                return false;
            ++left;
            ++right;
        }
        if (*right && !isspace((unsigned char)*right))
            return false;
    }
}

// SphinxReq (0x00772E48): the riddle above a line for the answer, without Cancel.
// Every populated column after the question is an accepted answer.
bool solve(const TSpreadsheetResource& riddles, int number)
{
    char answer[64];
    const TSpreadsheetResource::TStringVector& row = riddles.GetRow(number);
    if (row.empty() || !askText(row[0], wogText(Wog::AnswerRiddle), answer, sizeof(answer), false) ||
        sameWords(answer, ""))
        return false;
    for (unsigned i = 1; i < row.size(); ++i)
        if (row[i] && sameWords(row[i], answer))
            return true;
    return false;
}
}

bool isSphinx(const NewmapCell* cell)
{
    return cell->type == PYRAMID && cell->objectIndex >= 10 && cell->objectIndex <= 13;
}

int riddleCount()
{
    if (!s_riddles)
        s_riddles = ResourceManager::ExpansionSheet("zsphinx0.txt");
    if (!s_riddles || !s_riddles->GetNumberOfRows()) {
        report("The riddles of the Sphinx (zsphinx0.txt) are missing");
        return 0;
    }
    return s_riddles->GetNumberOfRows();
}

bool askRiddle(int number)
{
    return s_riddles && unsigned(number) < s_riddles->GetNumberOfRows() && solve(*s_riddles,number);
}

bool awardFate(hero* who, const SphinxFate& fate)
{
    // Do not admit unused saved codes or a request for a particular seal.
    if (!fate.days || fate.kind < Dazzled || (fate.kind > Slowed && fate.kind < GainsWood) ||
        fate.kind == 63 || fate.kind >= FateKinds ||
        (fate.kind == LockedPlace ? fate.value != -1 : fate.value < 0))
        return false;
    addFate(who,fate.kind,fate.value,fate.days);
    return true;
}
}
