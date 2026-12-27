// The window painter on SDL's dummy screen: what the mouse and the keys do
// there reaches the dialogs. The events are SDL's own, as a player's are.
//
//     dialog_window_tests [FOLDER]    pictures of some steps go there
#include "Dialogs/MainWindow.h"
#include "Dialogs/WindowPainter.h"
#include "EditCreatureStackDlg.h"
#include "Editor/Resources.h"
#include "check.h"

#include <SDL3/SDL.h>

#include <deque>

using namespace dialogs;

namespace {

std::string g_folder;

// Sends events before the pictures of a window painter. A step waits until
// the window has followed the one before it.
class Hand : public Painter {
public:
    explicit Hand(WindowPainter& window) : m_window(window)
    {
        SDL_Window** windows = SDL_GetWindows(nullptr);
        m_id = SDL_GetWindowID(windows[0]);
        SDL_free(windows);
    }

    void then(std::function<void()> step) { m_steps.push_back(std::move(step)); }
    bool isDone() const { return m_steps.empty(); }

    void point(SDL_FPoint at)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = m_id;
        event.motion.x = at.x;
        event.motion.y = at.y;
        SDL_PushEvent(&event);
        m_at = at;
    }

    void button(bool down)
    {
        SDL_Event event{};
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID = m_id;
        event.button.button = SDL_BUTTON_LEFT;
        event.button.down = down;
        event.button.x = m_at.x;
        event.button.y = m_at.y;
        SDL_PushEvent(&event);
    }

    // A click on a point of a control, counted from its middle.
    void click(const Control& control, float right = 0, float down = 0)
    {
        const Rect place = m_window.placeOf(control);
        click({ static_cast<float>(place.x) + static_cast<float>(place.width) / 2 + right,
                static_cast<float>(place.y) + static_cast<float>(place.height) / 2 + down });
    }

    void click(SDL_FPoint at)
    {
        point(at);
        button(true);
        button(false);
    }

    void key(SDL_Keycode code, SDL_Keymod modifiers = SDL_KMOD_NONE)
    {
        for (const bool down : { true, false }) {
            SDL_Event event{};
            event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = m_id;
            event.key.key = code;
            event.key.scancode = SDL_GetScancodeFromKey(code, nullptr);
            event.key.mod = down ? modifiers : SDL_KMOD_NONE;
            event.key.down = down;
            SDL_PushEvent(&event);
        }
    }

    void text(const char* utf8)
    {
        SDL_Event event{};
        event.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = m_id;
        event.text.text = utf8;
        SDL_PushEvent(&event);
    }

    // Of the last picture, if there is a folder for them.
    void save(const char* name)
    {
        if (!g_folder.empty())
            check(m_window.savePicture(g_folder + "/" + name + ".png"), std::string("the picture of ") + name);
    }

    std::vector<Action> paint(Desktop& desktop, bool) override
    {
        if (++m_pictures % 8 == 0) {
            if (m_steps.empty())
                throw std::logic_error("the steps are over, and a dialog still waits");
            const std::function<void()> step = std::move(m_steps.front());
            m_steps.pop_front();
            step();
        }
        return m_window.paint(desktop, false);
    }

    i32 textWidth(const std::string& text) override { return m_window.textWidth(text); }

private:
    WindowPainter& m_window;
    SDL_WindowID m_id;
    SDL_FPoint m_at{};
    std::deque<std::function<void()>> m_steps;
    i32 m_pictures = 0;
};

void checkCreatureStack(WindowPainter& window)
{
    Hand hand(window);
    const Desktop desktop(hand, kMapEditorResources);
    std::bitset<kNumCreatureTypes> allowed;
    allowed.set();
    TEditCreatureStackDlg dialog(allowed);
    Edit& quantity = dialog._m_quantityEdit;
    Combo& type = dialog._m_typeCombo;
    hand.then([&] {
        check(type.hasFocus(), "the first control has the focus");
        hand.click(quantity);
    });
    hand.then([&] {
        check(quantity.hasFocus(), "a click gives the focus to an edit");
        hand.key(SDLK_A, SDL_KMOD_LCTRL);
    });
    hand.then([&] { hand.text("4x2"); });
    hand.then([&] {
        checkEqual(quantity.text(), "42", "digits arrive in it, letters do not");
        hand.text("12345");
    });
    hand.then([&] {
        checkEqual(quantity.text(), "4212", "nor more of them than the limit");
        hand.key(SDLK_BACKSPACE);
    });
    hand.then([&] {
        checkEqual(quantity.text(), "421", "Backspace takes one away");
        hand.key(SDLK_UP);
    });
    hand.then([&] {
        checkEqual(quantity.text(), "422", "the arrow keys step");
        hand.click(dialog._m_quantitySpin, 0, 6);
    });
    hand.then([&] {
        checkEqual(quantity.text(), "421", "as the spin does");
        quantity.setText("0");
    });
    hand.then([&] {
        check(quantity.hasFocus(), "the spin leaves the focus in the edit");
        hand.click(type);
    });
    hand.then([&] {
        checkEqual(quantity.text(), "1", "a click elsewhere is heard as a lost focus");
        hand.save("combo");
        // The third item of the open list.
        const Rect closed = window.placeOf(type);
        hand.click({ static_cast<float>(closed.x + 30), static_cast<float>(closed.bottom() + 45) });
    });
    hand.then([&] {
        checkEqual(type.text(), "Angel", "a click in the open list chooses");
        hand.key(SDLK_P);
    });
    hand.then([&] {
        checkEqual(type.text(), "Peasant", "a letter goes to the closed list");
        hand.key(SDLK_TAB);
    });
    hand.then([&] {
        check(quantity.hasFocus(), "the Tab key goes on");
        hand.text("7");
    });
    hand.then([&] {
        checkEqual(quantity.text(), "7", "and has selected the edit's text");
        hand.key(SDLK_RETURN);
    });
    checkEqual(dialog.run(), i32{ IDOK }, "Enter closes the dialog");
    check(hand.isDone(), "after every step");
    check(dialog.getStack().getCreatureType() == eCreaturePeasant && dialog.getStack().getQuantity() == 7,
          "the stack is what the player chose");
}

class TextsDialog : public Dialog {
public:
    TextsDialog() : Dialog(IDD_EDIT_RUMOR)
    {
        onClick(IDOK, &TextsDialog::OnAsk);
        bindText(IDC_RUMOR_TEXT_EDIT, m_text);
    }

    std::string m_text = "one\r\ntwo";
    i32 m_answer = 0;

private:
    void OnAsk() { m_answer = messageBox("Is it true?", "Rumor", Buttons::YesNo, Sign::Question); }
};

void checkTexts(WindowPainter& window)
{
    Hand hand(window);
    Desktop desktop(hand, kMapEditorResources);
    desktop.setCodePage(1251);
    TextsDialog dialog;
    Edit& name = dialog.get<Edit>(IDC_RUMOR_NAME_EDIT);
    Edit& text = dialog.get<Edit>(IDC_RUMOR_TEXT_EDIT);
    hand.then([&] { hand.text("\xD0\x9C\xD0\xB8\xD1\x80 \xE2\x82\xAC \xE2\x98\xBA"); });
    hand.then([&] {
        checkEqual(name.text(), "\xCC\xE8\xF0 \x88 ", "text arrives in the code page, without what it lacks");
        hand.key(SDLK_TAB);
    });
    hand.then([&] {
        check(text.hasFocus(), "the Tab key leaves an edit");
        checkEqual(text.text(), "one\r\ntwo", "a text nobody edits stays as it is");
        hand.key(SDLK_END, SDL_KMOD_LCTRL);
    });
    // This edit takes a new line only with Ctrl.
    hand.then([&] { hand.key(SDLK_RETURN, SDL_KMOD_LCTRL); });
    hand.then([&] { hand.text("three"); });
    hand.then([&] {
        checkEqual(text.text(), "one\r\ntwo\r\nthree", "and one that is keeps its line ends");
        hand.click(dialog.control(IDOK));
    });
    hand.then([&] {
        check(desktop.front() != &dialog, "the click opened a question");
        hand.save("question");
        hand.click(name);
    });
    hand.then([&] {
        check(!name.hasFocus(), "under which the dialog cannot be used");
        hand.click(desktop.front()->control(IDNO));
    });
    hand.then([&] {
        checkEqual(dialog.m_answer, i32{ IDNO }, "the answer arrives");
        hand.key(SDLK_ESCAPE);
    });
    checkEqual(dialog.run(), i32{ IDCANCEL }, "Escape closes the dialog");
    check(hand.isDone(), "after every step");
}

class SheetPage : public Page {
public:
    explicit SheetPage(i32 id, const char* title) : Page(id) { setText(title); }

    void onInit() override
    {
        Page::onInit();
        if (auto* list = dynamic_cast<CheckList*>(find(IDC_AVAILABLE_SPELLS_LIST)))
            for (i32 index = 0; index < 60; ++index)
                list->add("Spell " + std::to_string(100 + index));
        if (auto* list = dynamic_cast<List*>(find(IDC_RUMORS_LIST)))
            for (i32 index = 0; index < 60; ++index)
                list->add("Rumor " + std::to_string(100 + index));
    }
};

void checkSheet(WindowPainter& window)
{
    Hand hand(window);
    const Desktop desktop(hand, kMapEditorResources);
    Sheet sheet("Map Specifications");
    SheetPage general(IDD_MAP_SPECS_GENERAL, "General");
    SheetPage rumors(IDD_MAP_SPECS_RUMORS, "Rumors");
    SheetPage spells(IDD_MAP_SPECS_SPELLS, "Spells");
    for (SheetPage* page : { &general, &rumors, &spells })
        sheet.addPage(*page);
    TabStrip* tabs = nullptr;
    const auto clickTab = [&](i32 index) {
        const Rect strip = window.placeOf(*tabs);
        const Rect tab = tabs->places()[static_cast<size_t>(index)];
        hand.click({ static_cast<float>(strip.x + tab.x + 10), static_cast<float>(strip.y + tab.y + 10) });
    };
    hand.then([&] {
        tabs = static_cast<TabStrip*>(sheet.children().back());
        hand.click(general.control(IDC_VERSION_AB_RADIO), -100);
    });
    hand.then([&] {
        checkEqual(general.radio(IDC_VERSION_ROE_RADIO), 1, "a radio button can be clicked");
        clickTab(1);
    });
    List& list = rumors.get<List>(IDC_RUMORS_LIST);
    hand.then([&] {
        check(sheet.activePage() == &rumors, "a click turns the page");
        hand.save("sheet");
        hand.click(list, 0, -100);
    });
    hand.then([&] {
        check(list.selected() > 0 && list.hasFocus(), "an item of a list can be clicked");
        hand.key(SDLK_END);
    });
    hand.then([&] {
        checkEqual(list.selected(), 59, "the End key goes to the last");
        hand.click(list, 0, static_cast<float>(list.rect().height) / 2 - 8);
    });
    hand.then([&] {
        checkEqual(list.selected(), 59, "which has come into sight");
        clickTab(2);
    });
    CheckList& checks = spells.get<CheckList>(IDC_AVAILABLE_SPELLS_LIST);
    hand.then([&] {
        const Rect place = window.placeOf(checks);
        hand.click({ static_cast<float>(place.x + 10), static_cast<float>(place.y + 10) });
    });
    hand.then([&] {
        check(checks.check(0) == 1 && checks.selected() == 0, "a check list's box can be clicked");
        hand.click(sheet.control(IDOK));
    });
    checkEqual(sheet.run(), i32{ IDOK }, "a click on OK closes the sheet");
    check(hand.isDone(), "after every step");
}

class EditorWindow : public MainWindow {
public:
    EditorWindow() : MainWindow("Editor", IDR_MAINFRAME, IDR_MAINFRAME)
    {
        menu().setTexts({ "&File", "&Edit", "&View", "&Tools", "&Player", "&Help" });
        menu().submenu(0).setTexts({ "&New", "&Open", "&Save" });
        onCommand(ID_APP_EXIT, &EditorWindow::close);
        onCommand(ID_FILE_NEW, &EditorWindow::OnFileNew);
        onCommand(ID_FILE_SAVE, &EditorWindow::OnFileSave);
        addToolbar(IDR_MAINFRAME);
    }

    i32 m_new = 0;
    i32 m_saved = 0;

private:
    void OnFileNew() { ++m_new; }
    void OnFileSave() { ++m_saved; }
};

void checkMainWindow(WindowPainter& window)
{
    Hand hand(window);
    Desktop desktop(hand, kMapEditorResources);
    EditorWindow editor;
    hand.then([&] { hand.click({ 20, 12 }); });
    hand.then([&] {
        hand.save("menu");
        // The first item below the bar.
        hand.click({ 30, 38 });
    });
    hand.then([&] {
        checkEqual(editor.m_new, 1, "a menu item can be clicked");
        // The toolbar's first button, under the menu bar.
        hand.click({ 12, 40 });
    });
    hand.then([&] {
        checkEqual(editor.m_new, 2, "and a button of a toolbar");
        hand.key(SDLK_S, SDL_KMOD_LCTRL);
    });
    hand.then([&] {
        checkEqual(editor.m_saved, 1, "a shortcut works");
        hand.key(SDLK_F, SDL_KMOD_LALT);
    });
    hand.then([&] {
        hand.save("menu_by_key");
        hand.key(SDLK_DOWN);
    });
    hand.then([&] { hand.key(SDLK_RETURN); });
    hand.then([&] {
        checkEqual(editor.m_new + editor.m_saved, 4, "Alt opens a menu and the arrow keys choose in it");
        // A context menu opens where the pointer is.
        hand.point({ 400, 300 });
    });
    hand.then([&] {
        Menu menu(kMapEditorResources.menu(IDR_CONTEXT_MENU));
        menu.setTexts({ "&Place", "&Undo", "&Redo", "Cu&t", "&Copy", "&Paste" });
        // It returns after the next steps.
        checkEqual(runContextMenu(menu), 0, "Escape closes a context menu");
    });
    hand.then([&] {
        hand.save("context");
        hand.key(SDLK_ESCAPE);
    });
    hand.then([&] {
        check(!desktop.contextMenu(), "and it is gone");
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
    });
    editor.run();
    check(hand.isDone(), "the window's close box closes it");
}

}

int main(int argc, char** argv)
{
    if (argc > 1)
        g_folder = argv[1];
    const std::unique_ptr<WindowPainter> window = openWindow("Dialogs", 1000, 700);
    checkCreatureStack(*window);
    checkTexts(*window);
    checkSheet(*window);
    checkMainWindow(*window);
    return verdict("window");
}
