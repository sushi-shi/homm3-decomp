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

#include <string.h>

namespace Era {
static TSpreadsheetResource* s_riddles;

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

void describeQuestions(Visit& e)
{
    e.riddles = riddleCount();
    if (!e.human)
        return;
    VisitQuestion& q = e.question;
    strncpy(q.caption,wogText(Wog::AnswerRiddle),sizeof q.caption - 1);
    strncpy(q.refused,wogText(Wog::NotEnoughMovement),sizeof q.refused - 1);
    strncpy(q.right,wogText(Wog::CorrectAnswer),sizeof q.right - 1);
    strncpy(q.wrong,wogText(Wog::WrongAnswer),sizeof q.wrong - 1);
}

// Pass every populated answer column to the visiting rule, one bounded
// page at a time. Never present a clipped answer as an accepted spelling.
bool readAnswers(VisitQuestion& q, int number, unsigned& cursor)
{
    if (!s_riddles || unsigned(number) >= s_riddles->GetNumberOfRows())
        return false;
    const TSpreadsheetResource::TStringVector& row = s_riddles->GetRow(number);
    memset(q.answers,0,sizeof q.answers);
    unsigned n = 0;
    while (cursor < row.size() && n < sizeof q.answers / sizeof q.answers[0]) {
        const char* text = row[cursor++];
        if (text && *text && strlen(text) < sizeof q.answers[0])
            strcpy(q.answers[n++],text);
    }
    q.more = cursor < row.size();
    return true;
}

bool askRiddle(Visit& e, const VisitResult& r)
{
    e.query[0] = 0;
    if (!e.human)
        return false;
    const char* prompt = r.prompt;
    if (!prompt[0]) {
        if (!s_riddles || unsigned(r.riddle) >= s_riddles->GetNumberOfRows())
            return false;
        const TSpreadsheetResource::TStringVector& row = s_riddles->GetRow(r.riddle);
        if (row.empty() || !row[0])
            return false;
        prompt = row[0];
    }
    // The text box admits 63 characters, without Cancel.
    return askText(prompt,r.caption,e.query,64,false);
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
