// The toolkit and tool bar bases. A toolkit is a panel with labels and tool
// bars, one under the other. A tool bar's buttons are commands of the main
// window, which also has their words and states.
#ifndef HOMM3_EDITOR_TOOLKITBASE_H
#define HOMM3_EDITOR_TOOLKITBASE_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Dialogs/MainWindow.h"

class TToolkitBaseToolBar : public dialogs::Toolbar {
public:
    explicit TToolkitBaseToolBar(i32 id);
};

class TToolkitBase : public dialogs::Dialog {
public:
    explicit TToolkitBase(i32 id);

    void onSize() override;

protected:
    // The next of the stack: a label of the dialog's template, or a new tool
    // bar.
    void _addLabel(i32 id, const utf8::Text& text);
    void _addToolBar(i32 id);

private:
    std::vector<dialogs::Control*> _m_stack;
};

#endif
