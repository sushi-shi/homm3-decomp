#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "button.h"
#include "dialogbox.h"
#include "kb.h"
#include "message.h"
#include "text.h"
#include "textntry.h"
#include "winmgr.h"
#include "era.h"
#include "bridge.h"

#include <string.h>

namespace Era {
bool pagedSkills()
{
    return handles(onHeroSkills);
}

int heroSkills(hero* current, int requested, int* visible, int& totalPages)
{
    totalPages = 1;
    for (int i = 0; i < kNumSecSkillsPerHero; ++i)
        visible[i] = i < current->numSSs ? current->GetNthSS(i) : -1;
    if (!pagedSkills())
        return 0;

    HeroSkills e;
    e.requested = requested;
    for (int id = 0; id < kNumSecSkills; ++id)
        e.mastery[id] = current->SSLevel[id];
    HeroSkillsResult r = {0, 1};
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        r.skills[i] = visible[i];
    if (!emit(e, r) || r.page >= r.pages)
        return 0;
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        if (r.skills[i] >= 0 && !e.mastery[r.skills[i]])
            return 0;
    for (i = 0; i < kNumSecSkillsPerHero; ++i)
        visible[i] = r.skills[i];
    totalPages = r.pages;
    return r.page;
}

static bool requestName(NameKind kind, int owner, const char* name, RenameResult& result)
{
    Rename e = {0};
    e.player = gpGame->GetLocalPlayerGamePos();
    if (owner < 0 || owner != e.player || !handles(onRename) || strlen(name) >= sizeof(e.name))
        return false;
    e.kind = kind;
    e.owner = owner;
    strcpy(e.name, name);
    return emit(e, result);
}

bool nameHint(NameKind kind, int owner, const char* name, char* hint)
{
    RenameResult result = {0};
    if (!requestName(kind, owner, name, result) || !result.hint[0])
        return false;
    strcpy(hint, result.hint);
    return true;
}

class NameDialog : public TDialogBox {
    textEntryWidget* field;
    void append(widget* item)
    {
        Widgets.push_back(item);
        AddWidget(item, -1);
    }

public:
    NameDialog(const RenameResult& text, int limit)
        : TDialogBox((SCREEN_WIDTH - 448) / 2, (SCREEN_HEIGHT - 192) / 2,
                     448, 192, SAVEBACK | DIALOG | DROP_SHADOW)
    {
        append(new textWidget(24, 21, 400, 27, text.title, "medfont.fnt",
                              font::HEADING, 101, font::CENTER_JUSTIFIED, 0, 8));
        append(new textWidget(24, 50, 400, 30, text.prompt, "medfont.fnt",
                              font::PRIMARY, 102, font::CENTER_JUSTIFIED, 0, 8));
        field = new textEntryWidget(32, 85, 384, 26, limit + 1, "", "medfont.fnt",
                                    font::WHITE, 5, NULL, 0, 100, 0, 4, 0, 0);
        field->type = textEntryWidget::DISPLAY_TYPE_SCROLLED;
        append(field);
        append(new button(64, 130, 64, 32, DIALOG_RETURN_OK,
                          "iOk6432.def", 0, 1, true, KEYCODE_ENTER, 2));
        append(new button(320, 130, 64, 30, DIALOG_RETURN_CANCEL,
                          "iCancel.def", 0, 1, true, KEYCODE_ESCAPE, 2));
        SetFocus(100);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT ||
            (msg.codeY != DIALOG_RETURN_OK && msg.codeY != DIALOG_RETURN_CANCEL))
            return MESSAGE_DISPATCH_CONSUME;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }

    const char* value() { return field->GetText(); }
};

bool rename(NameKind kind, int owner, const char* name, std::string& result)
{
    RenameResult text = {0};
    if (!requestName(kind, owner, name, text) || !text.prompt[0])
        return false;
    const unsigned limit = kind == HeroName ? 12 : 31;
    NameDialog dialog(text, limit);
    dialog.DoModal(false);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
        return false;
    const char* value = dialog.value();
    // Some original call sites pass names as format strings.
    if (!*value || strlen(value) > limit || strpbrk(value, "%{}\r\n"))
        return false;
    result = value;
    return true;
}
}
