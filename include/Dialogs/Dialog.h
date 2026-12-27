// Dialogs, the panels inside them, sheets of pages and message boxes. A
// dialog class derives from Dialog, Page or Sheet, names its handlers in its
// constructor and fills its controls in onInit; docs/dialogs.md has an
// example.
#ifndef HOMM3_DIALOGS_DIALOG_H
#define HOMM3_DIALOGS_DIALOG_H

#include "Dialogs/Control.h"
#include "Dialogs/StandardIds.h"

#include <map>
#include <stdexcept>

namespace dialogs {

// A dialog without controls, for a class that has nothing to show in the
// place of others that do.
extern const DialogTemplate kEmptyPanel;

class Dialog : public Control {
public:
    // What a handler gets depends on the event (Dialogs/Control.h). Only the
    // answers to Event::Step and Event::Key matter.
    using Handler = std::function<bool(i32 first, i32 second)>;

    // The dialog with this id in the program's tables, with all its controls.
    explicit Dialog(i32 id);
    explicit Dialog(const DialogTemplate& shape);
    ~Dialog() override;

    // --- Opening and closing ---------------------------------------------

    // Shows the dialog over the others until it is closed and returns the
    // answer it was closed with. An object runs once.
    virtual i32 run();
    // Shows it beside the main window, which stays in use.
    void open();
    void close(i32 answer);
    // Makes it a panel of another dialog. It shows if its table says so, or
    // else with show().
    void create(Dialog& parent);
    // Puts a panel where a control is, and behind it in the order of the Tab
    // key. The control itself is usually removed next.
    void placeAt(const Control& frame);

    // --- The controls --------------------------------------------------------

    // The control with an id: any, or of a class. Without one, or one of
    // another class, they throw std::logic_error.
    Control& control(i32 id) const;
    template <class ControlClass>
    ControlClass& get(i32 id) const
    {
        auto* found = dynamic_cast<ControlClass*>(&control(id));
        if (!found)
            throw std::logic_error(describe(id) + " is of another kind");
        return *found;
    }
    // nullptr if there is none, or no longer.
    Control* find(i32 id) const;
    // All that are left, in the order of the Tab key, the panels among them.
    const std::vector<Control*>& children() const { return m_children; }

    // Which radio button of a group is on, counted from the one with the id;
    // -1 for none.
    i32 radio(i32 firstId) const;
    void setRadio(i32 firstId, i32 index);

    // --- Variables shown in controls -------------------------------------------

    // showValues() writes them into the controls and takeValues() reads them
    // back. Dialog does the first in onInit and the second in onOK. No
    // handler hears of the changes that showValues() makes.
    void bindText(i32 id, std::string& value);
    void bindCheck(i32 id, i32& value);
    void bindRadio(i32 firstId, i32& value);
    void showValues();
    void takeValues();

    // --- The focus, of the whole window ------------------------------------------

    Control* focused() const { return m_focus; }
    // Tells the control that had it, then the one that gets it.
    void setFocus(Control* control);
    // To the first control behind another one that can have it.
    void focusAfter(const Control& other);
    // Whether the focus came with a key, which selects an edit's text.
    bool isFocusFromKeyboard() const { return m_focusFromKeyboard; }
    // The window that the dialog or panel lies in, itself if in none.
    Dialog& root();
    const Dialog& root() const;
    // Whether a key press means this button now.
    bool isDefault(const Button& button) const;

    // --- What the player does ---------------------------------------------------

    // A key anywhere in the window.
    virtual void pressKey(KeyPress press);
    // The close box.
    void cancel() { onCancel(); }
    // A file let go over the window while the dialog waits, by its path.
    virtual void onFileDropped(const std::string&) {}

    // --- Handlers --------------------------------------------------------------

    void on(Event event, i32 id, Handler handler);
    bool handles(Event event, i32 id) const { return m_handlers.count({ event, id }) != 0; }
    template <class Self>
    void onClick(i32 id, void (Self::*handler)()) { on(Event::Click, id, call(handler)); }
    template <class Self>
    void onDoubleClick(i32 id, void (Self::*handler)()) { on(Event::DoubleClick, id, call(handler)); }
    template <class Self>
    void onChange(i32 id, void (Self::*handler)()) { on(Event::Change, id, call(handler)); }
    template <class Self>
    void onSelect(i32 id, void (Self::*handler)()) { on(Event::Select, id, call(handler)); }
    template <class Self>
    void onCheck(i32 id, void (Self::*handler)()) { on(Event::Check, id, call(handler)); }
    template <class Self>
    void onFocus(i32 id, void (Self::*handler)()) { on(Event::Focus, id, call(handler)); }
    template <class Self>
    void onFocusLost(i32 id, void (Self::*handler)()) { on(Event::FocusLost, id, call(handler)); }
    // Whether the spin may step.
    template <class Self>
    void onStep(i32 id, bool (Self::*handler)(i32 position, i32 step))
    {
        on(Event::Step, id, [self = static_cast<Self*>(this), handler](i32 position, i32 step) {
            return (self->*handler)(position, step);
        });
    }
    template <class Self>
    void onColumnClick(i32 id, void (Self::*handler)(i32 column))
    {
        on(Event::ColumnClick, id, [self = static_cast<Self*>(this), handler](i32 column, i32) {
            (self->*handler)(column);
            return true;
        });
    }
    // Whether the key was meant for the handler.
    template <class Self>
    void onKey(i32 id, bool (Self::*handler)(KeyPress press))
    {
        on(Event::Key, id, [self = static_cast<Self*>(this), handler](i32 key, i32 modifiers) {
            return (self->*handler)({ static_cast<Key>(key), static_cast<u32>(modifiers) });
        });
    }

    // Before the dialog first shows: fills its controls.
    virtual void onInit() { showValues(); }
    // The OK button, also as the Enter key; a sheet calls it on its pages.
    virtual void onOK();
    // The Cancel button, the Escape key and the close box.
    virtual void onCancel() { close(IDCANCEL); }
    // The main window's contents have another size.
    virtual void onSize() {}

protected:
    // Runs onInit and gives the first control the focus.
    void start();
    Control& adopt(std::unique_ptr<Control> control);

private:
    friend class Control;
    friend class Button;
    friend class Sheet;

    struct Binding {
        std::function<void()> show;
        std::function<void()> take;
    };

    template <class Self>
    Handler call(void (Self::*handler)())
    {
        return [self = static_cast<Self*>(this), handler](i32, i32) {
            (self->*handler)();
            return true;
        };
    }
    bool notify(Event event, i32 id, i32 first, i32 second);
    // A button without a handler of its own.
    void answer(i32 id);
    std::string describe(i32 id) const;
    void detach();
    // The controls of the window that the player can use, those of the panels
    // in the panels' places.
    std::vector<Control*> usableControls() const;
    void stepFocus(bool backwards);
    void stepRadio(Button& from, i32 step);
    bool pressMnemonic(i32 character);
    Button* defaultButton() const;

    std::vector<std::unique_ptr<Control>> m_owned;
    std::vector<Control*> m_children;
    std::map<std::pair<Event, i32>, Handler> m_handlers;
    std::vector<Binding> m_bindings;
    Control* m_focus = nullptr;
    bool m_focusFromKeyboard = false;
    bool m_started = false;
    bool m_showing = false;
    i32 m_answer = 0;
};

// A page of a sheet. Its text is its tab's.
class Page : public Dialog {
public:
    using Dialog::Dialog;

    // The page comes to the front, after onInit the first time, and goes.
    virtual void onShow();
    virtual void onHide() { takeValues(); }
    // Whether OK may go on. The sheet asks each page that was made before it
    // calls onOK on any, and stays open if one says no.
    virtual bool onApply() { return true; }
    // The sheet has called onHide on the page in front before.
    void onOK() override {}

private:
    friend class Sheet;

    bool m_initialized = false;
    bool m_shown = false;
};

// Pages under tabs, with the buttons OK and Cancel:
//
//     +-----------------------------+
//     | [General] [Players] [Teams] |
//     | [Rumors] [Events]           |
//     | +-------------------------+ |
//     | | the page in front       | |
//     | +-------------------------+ |
//     |             [ OK ] [Cancel] |
//     +-----------------------------+
//
// A page runs onInit when it first comes to the front, and OK calls onOK only
// on the pages that did. Ctrl+Tab goes to the next page.
class Sheet : public Dialog {
public:
    explicit Sheet(const std::string& title);

    // The pages stay their owner's.
    void addPage(Page& page);
    void removePage(Page& page);
    const std::vector<Page*>& pages() const { return m_pages; }
    Page* activePage() const { return m_active; }
    void setActivePage(Page& page);

    void onInit() override;
    void onOK() override;
    void pressKey(KeyPress press) override;

private:
    void layOut();
    void onTab();

    TabStrip& m_tabs;
    Button& m_ok;
    Button& m_cancel;
    std::vector<Page*> m_pages;
    Page* m_active = nullptr;
};

enum class Buttons : u8 { OK, OKCancel, YesNo, YesNoCancel };
enum class Sign : u8 { None, Information, Question, Warning, Error };

// Asks and waits. Returns IDOK, IDCANCEL, IDYES or IDNO; the Escape key gives
// IDCANCEL if there is such a button, or else IDOK, and nothing between Yes
// and No.
i32 messageBox(const std::string& text, const std::string& title, Buttons buttons = Buttons::OK,
               Sign sign = Sign::None);

}

#endif
