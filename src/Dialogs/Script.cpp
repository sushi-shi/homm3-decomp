#include "Dialogs/Script.h"

#include "Dialogs/Layout.h"
#include "Platform/Utf8.h"

#include <algorithm>

namespace dialogs {
namespace {

template <class ControlClass>
ControlClass& usable(Dialog& dialog, i32 id)
{
    ControlClass& control = dialog.get<ControlClass>(id);
    if (!control.isUsable())
        throw std::logic_error("the player cannot use control " + std::to_string(id) + " of dialog "
                               + std::to_string(dialog.id()));
    return control;
}

}

Script& Script::then(Step step)
{
    return thenDesktop([step = std::move(step)](Desktop& desktop) {
        if (!desktop.front())
            throw std::logic_error("a scripted step has no dialog to work on");
        step(*desktop.front());
    });
}

Script& Script::thenDesktop(std::function<void(Desktop& desktop)> step)
{
    m_steps.push_back(std::move(step));
    return *this;
}

std::vector<Action> Script::paint(Desktop& desktop, bool wait)
{
    if (!wait)
        return {};
    if (m_steps.empty())
        throw std::logic_error("the script is over, and "
                               + (desktop.front() ? "dialog " + std::to_string(desktop.front()->id())
                                                  : std::string("the main window"))
                               + " still waits");
    std::function<void(Desktop&)> step = std::move(m_steps.front());
    m_steps.pop_front();
    return { { desktop.front(), [&desktop, step = std::move(step)] { step(desktop); } } };
}

i32 Script::textWidth(const std::string& text)
{
    return static_cast<i32>(utf8::count(text)) * kCellWidth;
}

void press(Dialog& dialog, i32 id)
{
    usable<Button>(dialog, id).click();
}

void type(Dialog& dialog, i32 id, const std::string& text)
{
    const auto typeInto = [&text, id](auto& control, bool allowed, bool digits) {
        if (!allowed || static_cast<i32>(utf8::count(text)) > control.limit()
            || (digits && text.find_first_not_of("0123456789") != std::string::npos))
            throw std::logic_error("the player cannot type \"" + text + "\" into control " + std::to_string(id));
        control.type(text);
    };
    if (dynamic_cast<Combo*>(&dialog.control(id))) {
        Combo& combo = usable<Combo>(dialog, id);
        typeInto(combo, combo.has(kTyped), combo.isDigitsOnly());
    } else {
        Edit& edit = usable<Edit>(dialog, id);
        typeInto(edit, !edit.isReadOnly(), edit.has(kDigits));
    }
}

void choose(Dialog& dialog, i32 id, i32 index)
{
    Control& control = usable<Control>(dialog, id);
    if (auto* items = dynamic_cast<ItemControl*>(&control))
        items->choose(index);
    else if (auto* tabs = dynamic_cast<TabStrip*>(&control))
        tabs->choose(index);
    else
        usable<Table>(dialog, id).select(index);
}

void toggle(Dialog& dialog, i32 id, i32 index)
{
    usable<CheckList>(dialog, id).toggle(index);
}

void step(Dialog& dialog, i32 id, i32 step)
{
    usable<Spin>(dialog, id).step(step);
}

Page& turnToPage(Dialog& sheet, i32 id)
{
    const std::vector<Page*>& pages = dynamic_cast<Sheet&>(sheet).pages();
    const auto page = std::find_if(pages.begin(), pages.end(), [id](const Page* candidate) { return candidate->id() == id; });
    if (page == pages.end())
        throw std::logic_error("the sheet has no page " + std::to_string(id));
    for (Control* control : sheet.children())
        if (control->kind() == Kind::TabStrip)
            static_cast<TabStrip*>(control)->choose(static_cast<i32>(page - pages.begin()));
    return **page;
}

void typeFile(Dialog& dialog, const std::string& path)
{
    for (Control* control : dialog.children())
        if (control->kind() == Kind::Edit)
            static_cast<Edit*>(control)->type(path);
    press(dialog, IDOK);
}

}
