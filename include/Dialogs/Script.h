// A player without a window: a painter that draws nothing and does one
// scripted step after each frame. Dialogs run with it as they do for a
// person.
//
//     Script script;
//     script.then([](Dialog& dialog) { type(dialog, IDC_NAME_EDIT, "Gem"); });
//     script.then([](Dialog& dialog) { press(dialog, IDOK); });
//     Desktop desktop(script, kMapEditorResources);
//     answer = dialog.run();
#ifndef HOMM3_DIALOGS_SCRIPT_H
#define HOMM3_DIALOGS_SCRIPT_H

#include "Platform/Utf8.h"

#include "Dialogs/Desktop.h"

#include <deque>

namespace dialogs {

class Script : public Painter {
public:
    // A step gets the dialog in front. A handler that opens another dialog
    // returns only after the steps of that one.
    using Step = std::function<void(Dialog& front)>;

    Script& then(Step step);
    // A step for the main window or an open context menu.
    Script& thenDesktop(std::function<void(Desktop& desktop)> step);
    bool isDone() const { return m_steps.empty(); }

    // Throws std::logic_error if a dialog still waits and no step is left.
    // Without wait, as Desktop::refresh() asks, it takes no step.
    std::vector<Action> paint(Desktop& desktop, bool wait) override;
    // Every character is as wide as the mean letter of the dialogs' font.
    i32 textWidth(const utf8::Text& text) override;

private:
    std::deque<std::function<void(Desktop&)>> m_steps;
};

// What the player can do in a dialog. All of them throw std::logic_error for
// what a player could not do either: the control is hidden or disabled, or
// the text has more bytes or other characters than an edit takes.
void press(Dialog& dialog, i32 id);                          // a button, a box
void type(Dialog& dialog, i32 id, const utf8::Text& text);  // the whole new text
void choose(Dialog& dialog, i32 id, i32 index);              // an item, a row or a tab
void toggle(Dialog& dialog, i32 id, i32 index);              // the box of an item
void step(Dialog& dialog, i32 id, i32 step);                 // an arrow of a spin
Page& turnToPage(Dialog& sheet, i32 id);                     // the page with an id, by its tab
void typeFile(Dialog& dialog, const utf8::Text& path);      // a path in the library's own dialog for files, and OK

}

#endif
