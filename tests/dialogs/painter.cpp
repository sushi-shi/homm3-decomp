// The window painter on SDL's dummy screen: what the mouse and the keys do
// there reaches the dialogs. The events are SDL's own, as a player's are.
//
//     dialog_window_tests [FOLDER]    pictures of some steps go there
#include "Dialogs/Layout.h"
#include "Dialogs/MainWindow.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/Resources.h"
#include "TroopsDialog.h"
#include "Hand.h"
#include "check.h"

using namespace dialogs;

void checkCanvas(WindowPainter& window, const std::string& folder);

namespace {

std::string g_folder;

void checkTroops(WindowPainter& window)
{
    Hand hand(window, g_folder);
    const Desktop desktop(hand, kMapEditorResources);
    TroopsDialog dialog("Archer", 1);
    Edit& quantity = dialog.m_quantityEdit;
    Combo& type = dialog.m_typeCombo;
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
        // Option on a Mac types, and T is the letter of the list of creatures.
        hand.key(SDLK_T, SDL_KMOD_LALT);
        hand.text("1");
    });
    hand.then([&] {
        check(quantity.hasFocus() && quantity.text() == "421", "a key that types is no mnemonic");
        hand.text("2345");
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
        hand.click(dialog.m_quantitySpin, 0, 6);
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
        // Longer than the limit of four digits.
        quantity.setText("1234567");
    });
    hand.then([&] { hand.key(SDLK_END); });
    hand.then([&] { hand.text("8"); });
    hand.then([&] {
        checkEqual(quantity.text(), "1234567", "a text over the limit gets no longer");
        hand.key(SDLK_BACKSPACE);
    });
    hand.then([&] {
        checkEqual(quantity.text(), "123456", "and loses only what is deleted");
        quantity.setText("7");
        hand.key(SDLK_RETURN);
    });
    checkEqual(dialog.run(), i32{ IDOK }, "Enter closes the dialog");
    check(hand.isDone(), "after every step");
    check(dialog.troops() == "Peasant" && dialog.quantity() == 7, "the troops are what the player chose");
}

// The largest dialogs are all in sight in the smallest window.
void checkSmallestWindow()
{
    const std::unique_ptr<WindowPainter> window =
        openHiddenWindow("Small", { 100, 100 }, roomForDialogs(kMapEditorResources));
    for (const i32 id : { i32{ IDD_NEW_MAP }, i32{ IDD_GARRISON_PROPS } }) {
        Hand hand(*window);
        const Desktop desktop(hand, kMapEditorResources);
        Dialog dialog(id);
        hand.then([&] {
            const Rect place = window->placeOf(dialog);
            check(place.x >= 0 && place.y >= 0 && place.right() <= window->size().width
                      && place.bottom() <= window->size().height,
                  "dialog " + std::to_string(id) + " is in sight");
            dialog.cancel();
        });
        dialog.run();
    }
}

class TextsDialog : public Dialog {
public:
    TextsDialog() : Dialog(IDD_EDIT_RUMOR)
    {
        onClick(IDOK, &TextsDialog::OnAsk);
        bindText(IDC_RUMOR_TEXT_EDIT, m_text);
    }

    std::string m_text = "one \x98\r\ntwo"; // the code page 1251 has no 0x98
    i32 m_answer = 0;

private:
    void OnAsk() { m_answer = messageBox("Is it true?", "Rumor", Buttons::YesNo, Sign::Question); }
};

void checkTexts(WindowPainter& window)
{
    Hand hand(window, g_folder);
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
        checkEqual(text.text(), "one \x98\r\ntwo", "a text nobody edits stays as it is");
        hand.key(SDLK_END, SDL_KMOD_LCTRL);
    });
    // This edit takes a new line only with Ctrl.
    hand.then([&] { hand.key(SDLK_RETURN, SDL_KMOD_LCTRL); });
    hand.then([&] { hand.text("three"); });
    hand.then([&] {
        checkEqual(text.text(), "one \x98\r\ntwo\r\nthree", "and one that is keeps its line ends and its other bytes");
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
    Hand hand(window, g_folder);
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
        hand.wheel(3);
    });
    // Rows further up, which the wheel has brought into sight.
    i32 clicked = -1;
    hand.then([&] { hand.click(list, 0, 40); });
    hand.then([&] {
        clicked = list.selected();
        check(clicked > 0 && clicked < 59, "a row further up can be clicked");
        hand.click(list, 0, 40);
    });
    hand.then([&] {
        checkEqual(list.selected(), clicked, "a second click there finds the same row");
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

// Its rows and buttons are a panel in the editor.
class RowsDialog : public Dialog {
public:
    RowsDialog() : Dialog(IDD_ARTIFACTS)
    {
        m_table.addColumn("Artifact", 200);
        for (i32 index = 0; index < 40; ++index)
            m_table.insert(index, "Artifact " + std::to_string(100 + index), index);
    }

    Table& m_table = get<Table>(IDC_ARTIFACTS_LIST);
};

void checkRows(WindowPainter& window)
{
    Hand hand(window, g_folder);
    const Desktop desktop(hand, kMapEditorResources);
    RowsDialog dialog;
    Table& table = dialog.m_table;
    const float low = static_cast<float>(table.rect().height) / 2 - 30;
    i32 clicked = -1;
    hand.then([&] { hand.click(table, 0, low); });
    hand.then([&] {
        clicked = table.selected();
        check(clicked > 4, "a row near the lower edge can be clicked");
        hand.click(table, 0, low);
    });
    hand.then([&] {
        checkEqual(table.selected(), clicked, "and stays where it is");
        hand.key(SDLK_END);
    });
    hand.then([&] { hand.click(table, 0, static_cast<float>(table.rect().height) / 2 - 10); });
    hand.then([&] {
        checkEqual(table.selected(), 39, "the End key brings the last row into sight");
        hand.key(SDLK_ESCAPE);
    });
    dialog.run();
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

    void onFileDropped(const std::string& path) override { m_dropped = path; }

    i32 m_new = 0;
    i32 m_saved = 0;
    std::string m_dropped;

private:
    void OnFileNew() { ++m_new; }
    void OnFileSave() { ++m_saved; }
};

void checkMainWindow(WindowPainter& window)
{
    Hand hand(window, g_folder);
    Desktop desktop(hand, kMapEditorResources);
    EditorWindow editor;
    hand.then([&] {
        hand.drop("/maps/Gem.h3c");
    });
    hand.then([&] {
        checkEqual(editor.m_dropped, "/maps/Gem.h3c", "a file can be let go over the window");
        hand.click({ 20, 12 });
    });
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
        hand.hold(SDLK_LCTRL, true, SDL_KMOD_LCTRL);
    });
    // Between two pictures the key goes down and all goes up again.
    hand.then([&] {
        hand.hold(SDLK_S, true, SDL_KMOD_LCTRL);
        hand.hold(SDLK_LCTRL, false);
        hand.hold(SDLK_S, false);
    });
    hand.then([&] {
        checkEqual(editor.m_saved, 2, "a quick one too");
        hand.key(SDLK_F, SDL_KMOD_LALT);
    });
    hand.then([&] {
        hand.save("menu_by_key");
        hand.key(SDLK_DOWN);
    });
    hand.then([&] { hand.key(SDLK_RETURN); });
    hand.then([&] {
        checkEqual(editor.m_new + editor.m_saved, 5, "Alt opens a menu and the arrow keys choose in it");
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
    checkSmallestWindow();
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1000, 700 });
    checkTroops(*window);
    checkTexts(*window);
    checkSheet(*window);
    checkRows(*window);
    checkMainWindow(*window);
    checkCanvas(*window, g_folder);
    return verdict("window");
}
