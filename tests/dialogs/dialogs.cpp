// Checks of the dialog library without a window: every dialog of the two
// editors is laid out, and dialogs run by a script.
#include "CampaignEditor/Resources.h"
#include "Dialogs/FileDialog.h"
#include "Dialogs/Layout.h"
#include "Dialogs/MainWindow.h"
#include "Dialogs/Script.h"
#include "Editor/Resources.h"
#include "TroopsDialog.h"
#include "check.h"

#include <filesystem>
#include <fstream>
#include <random>
#include <set>

using namespace dialogs;

namespace {

// Runs a call and says whether it threw.
template <class Error, class Call>
bool throws(Call call)
{
    try {
        call();
    } catch (const Error&) {
        return true;
    }
    return false;
}

// --- The tables -------------------------------------------------------------

// The place of a control in its table, a combo closed.
Rect tablePlace(const ControlTemplate& row)
{
    Rect units = row.units;
    if (row.kind == Kind::Combo)
        units.height = 12;
    return toPixels(units);
}

void checkLayout(const DialogTemplate& shape)
{
    const Dialog dialog(shape);
    const std::string name(shape.name.bytes());
    const Rect inside{ 0, 0, dialog.rect().width, dialog.rect().height };
    const std::vector<Control*>& controls = dialog.children();
    checkEqual(static_cast<i32>(controls.size()), shape.controls.count, name + " has all its controls");
    for (size_t left = 0; left < controls.size(); ++left) {
        const std::string which = name + ", control " + std::to_string(controls[left]->id());
        check(contains(inside, controls[left]->rect()), which + " lies in its dialog");
        for (size_t right = left + 1; right < controls.size(); ++right)
            check(!overlap(controls[left]->rect(), controls[right]->rect())
                      || overlap(tablePlace(shape.controls.first[left]), tablePlace(shape.controls.first[right])),
                  which + " leaves control " + std::to_string(controls[right]->id()) + " free");
    }
}

void checkTables()
{
    Script script;
    i32 dialogs = 0;
    i32 panels = 0;
    i32 controls = 0;
    for (const Resources* resources : { &kMapEditorResources, &kCampaignEditorResources }) {
        const Desktop desktop(script, *resources);
        std::set<i32> ids;
        for (const DialogTemplate& shape : resources->dialogs) {
            ++dialogs;
            panels += (shape.style & kInside) != 0;
            controls += shape.controls.count;
            check(ids.insert(shape.id).second, std::string(shape.name.bytes()) + " has a number of its own");
            checkLayout(shape);
        }
        check(resources->menu(128).items.count > 0, "the main window has a menu");
        check(throws<std::out_of_range>([resources] { resources->dialog(1); }), "a dialog that is not there");
    }
    checkEqual(dialogs, 152, "all dialogs of the two editors");
    checkEqual(panels, 67, "the panels among them");
    checkEqual(controls, 1218, "all their controls");
}

// --- A dialog --------------------------------------------------------------------

void checkTroops()
{
    {
        Script script;
        const Desktop desktop(script, kMapEditorResources);
        TroopsDialog dialog("Archer", 1);
        script.then([&dialog](Dialog& front) {
            check(&front == &dialog, "the dialog is in front");
            checkEqual(front.text(), "Troops", "its title");
            check(dialog.m_typeCombo.hasFocus(), "the first control has the focus");
            checkEqual(dialog.m_typeCombo.count(), 7, "its items");
            checkEqual(dialog.m_typeCombo.text(), "Archer", "one of them is selected");
            checkEqual(dialog.m_quantityEdit.text(), "1", "one of it");
            type(front, IDC_STACK_QUANTITY_EDIT, "0");
        });
        script.then([&dialog](Dialog& front) {
            checkEqual(dialog.m_quantityEdit.text(), "0", "the player may type a wrong number");
            choose(front, IDC_TYPE_COMBO, 4);
            checkEqual(dialog.m_quantityEdit.text(), "1", "and leaving the edit corrects it");
        });
        script.then([&dialog](Dialog& front) {
            step(front, IDC_STACK_QUANTITY_SPIN, -1);
            checkEqual(dialog.m_quantityEdit.text(), "1", "the spin stops at the lowest number");
            step(front, IDC_STACK_QUANTITY_SPIN, 20);
            checkEqual(dialog.m_quantityEdit.text(), "21", "and goes up");
            front.pressKey({ Key::Up });
            checkEqual(dialog.m_quantityEdit.text(), "22", "as the arrow key does in the edit");
            press(front, IDOK);
        });
        checkEqual(dialog.run(), i32{ IDOK }, "OK closes it");
        check(script.isDone() && desktop.dialogs().empty(), "and it is gone");
        check(dialog.troops() == "Dwarf" && dialog.quantity() == 22, "the troops are what the player chose");
    }
    {
        // With the keyboard alone.
        Script script;
        const Desktop desktop(script, kMapEditorResources);
        TroopsDialog dialog("Griffin", 500);
        script.then([&dialog](Dialog& front) {
            front.pressKey({ Key::Down });
            checkEqual(dialog.m_typeCombo.text(), "Angel", "an arrow key selects the next");
            front.pressKey({ static_cast<Key>('P') });
            checkEqual(dialog.m_typeCombo.text(), "Peasant", "a letter the first with it");
            front.pressKey({ static_cast<Key>('Q'), kAlt });
            check(dialog.m_quantityEdit.hasFocus(), "Alt+Q goes to the control behind the label");
            type(front, IDC_STACK_QUANTITY_EDIT, "");
            front.pressKey({ Key::Enter });
        });
        checkEqual(dialog.run(), i32{ IDOK }, "Enter is the OK button");
        check(dialog.troops() == "Peasant" && dialog.quantity() == 1, "which corrects the edit itself");
        check(dialog.m_quantityEdit.text().empty() && dialog.m_quantityEdit.hasFocus(), "as the edit keeps the focus");
    }
    {
        Script script;
        const Desktop desktop(script, kMapEditorResources);
        TroopsDialog dialog("Elf", 7);
        script.then([](Dialog& front) {
            choose(front, IDC_TYPE_COMBO, 0);
            check(throws<std::logic_error>([&front] { type(front, IDC_STACK_QUANTITY_EDIT, "many"); }),
                  "the player cannot type letters into a number");
            check(throws<std::logic_error>([&front] { type(front, IDC_STACK_QUANTITY_EDIT, "12345"); }),
                  "nor more digits than the limit");
            front.pressKey({ Key::Escape });
        });
        checkEqual(dialog.run(), i32{ IDCANCEL }, "Escape cancels");
        checkEqual(dialog.troops(), "Elf", "and nothing changes");
        check(throws<std::logic_error>([&dialog] { dialog.run(); }), "a dialog runs once");
    }
}

// --- Focus, radio buttons and the Tab key -----------------------------------------------

enum { kFirst = 101, kSecond, kRadio1, kRadio2, kRadio3, kLabel, kEnd, kTwoStates, kList };

const ControlTemplate kKeysControls[] = {
    { Kind::Edit, kFirst, { 0, 0, 40, 14 }, 0, "" },
    { Kind::Edit, kSecond, { 0, 20, 40, 14 }, kLines, "" },
    { Kind::RadioButton, kRadio1, { 0, 40, 40, 10 }, kGroupStart, "&one" },
    { Kind::RadioButton, kRadio2, { 0, 50, 40, 10 }, 0, "t&wo" },
    { Kind::RadioButton, kRadio3, { 0, 60, 40, 10 }, 0, "thre&e" },
    { Kind::Text, kLabel, { 0, 70, 40, 8 }, 0, "&end:" },
    { Kind::Edit, kEnd, { 0, 80, 40, 14 }, 0, "" },
    { Kind::CheckBox, kTwoStates, { 0, 100, 40, 10 }, kTabStop, "&box" },
    { Kind::PushButton, IDOK, { 0, 110, 40, 14 }, kDefault, "" },
};
const DialogTemplate kKeys = { 100, "kKeys", 100, 130, 0, "", kKeysControls };

class KeysDialog : public Dialog {
public:
    KeysDialog() : Dialog(kKeys)
    {
        for (i32 id : { kFirst, kSecond, kEnd })
            on(Event::FocusLost, id, [this, id](i32, i32) { return note("-", id); });
        for (i32 id : { kFirst, kSecond, kEnd })
            on(Event::Focus, id, [this, id](i32, i32) { return note("+", id); });
        for (i32 id : { kRadio1, kRadio2, kRadio3, kTwoStates })
            on(Event::Click, id, [this, id](i32, i32) { return note("!", id); });
        for (i32 id : { kFirst, kSecond })
            on(Event::Change, id, [this, id](i32, i32) { return note("=", id); });
        bindText(kFirst, m_text);
        bindRadio(kRadio1, m_radio);
        bindCheck(kTwoStates, m_check);
    }

    std::string takeNotes() { return std::exchange(m_notes, {}); }

    utf8::Text m_text = "text";
    i32 m_radio = 1;
    i32 m_check = 1;

private:
    bool note(const char* sign, i32 id)
    {
        m_notes += sign + std::to_string(id - 100) + " ";
        return true;
    }

    std::string m_notes;
};

void checkKeys()
{
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    KeysDialog dialog;
    script.then([&dialog](Dialog& front) {
        const auto focused = [&front] { return front.focused()->id(); };
        checkEqual(dialog.takeNotes(), "+1 ", "the variable is shown without a word and the first control gets the focus");
        checkEqual(front.radio(kRadio1), 1, "the variable's radio button is on");
        front.pressKey({ Key::Tab });
        front.pressKey({ Key::Tab });
        checkEqual(focused(), i32{ kRadio2 }, "Tab stops at the radio button that is on");
        checkEqual(dialog.takeNotes(), "-1 +2 -2 ", "each control hears of the focus");
        front.pressKey({ Key::Down });
        front.pressKey({ Key::Down });
        checkEqual(focused(), i32{ kRadio1 }, "the arrows go round in the group");
        checkEqual(front.radio(kRadio1), 0, "and turn the button on");
        checkEqual(dialog.takeNotes(), "!5 !3 ", "as clicks");
        front.pressKey({ Key::Tab });
        checkEqual(focused(), i32{ kEnd }, "a label is passed over");
        front.pressKey({ Key::Tab, kShift });
        front.pressKey({ Key::Tab, kShift });
        checkEqual(focused(), i32{ kSecond }, "Shift goes back");
        dialog.takeNotes();

        front.pressKey({ static_cast<Key>('E'), kAlt });
        checkEqual(front.radio(kRadio1), 2, "Alt and a letter press a button");
        front.pressKey({ static_cast<Key>('E'), kAlt });
        checkEqual(focused(), i32{ kEnd }, "and then the next control with it");
        front.pressKey({ static_cast<Key>('B'), kAlt });
        checkEqual(front.get<Button>(kTwoStates).check(), 0, "a check box changes");
        checkEqual(dialog.takeNotes(), "-2 !5 +7 -7 !8 ", "each step was heard once");

        front.control(kFirst).enable(false);
        front.control(kSecond).show(false);
        front.setFocus(&front.control(IDOK));
        front.pressKey({ Key::Tab });
        checkEqual(focused(), i32{ kRadio3 }, "what is disabled or hidden is passed over");
        check(throws<std::logic_error>([&front] { type(front, kFirst, "x"); }), "and cannot be used");
        front.control(kFirst).setText("changed");
        checkEqual(dialog.takeNotes(), "=1 ", "an edit of one line tells of the program's changes");
        front.control(kSecond).setText("changed");
        checkEqual(dialog.takeNotes(), "", "one of several lines does not");

        front.control(kRadio3).remove();
        check(front.find(kRadio3) == nullptr && front.focused() == nullptr, "a removed control is gone");
        checkEqual(front.get<Button>(kRadio1).group().size(), 2u, "from its group too");
        check(throws<std::logic_error>([&front] { front.control(kRadio3); }), "and asking for it is an error");
        check(throws<std::logic_error>([&front] { front.get<Edit>(kLabel); }), "as is asking for another kind");
        front.setRadio(kRadio1, 0);
        press(front, IDOK);
    });
    checkEqual(dialog.run(), i32{ IDOK }, "the dialog closes");
    check(dialog.m_text == "changed" && dialog.m_radio == 0 && dialog.m_check == 0, "the variables have the values");
}

// --- Panels --------------------------------------------------------------------------------

class PanelDialog : public Dialog {
public:
    explicit PanelDialog(i32 id) : Dialog(id) {}

    bool m_changed = false;

protected:
    void onEnable(bool enabled) override
    {
        m_changed = true;
        for (Control* control : children())
            control->enable(enabled);
    }
};

void checkPanels()
{
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    Dialog dialog(IDD_HERO_PROPS_CREATURES);
    {
        PanelDialog army(IDD_ARMY);
        army.create(dialog);
        Control& frame = dialog.control(IDC_FRAME);
        const Rect place = frame.rect();
        army.placeAt(frame);
        frame.remove();
        check(army.rect().x == place.x && army.rect().y == place.y, "a panel lies where the frame was");
        script.then([&army](Dialog& front) {
            check(front.find(IDC_FRAME) == nullptr && front.children().back() == &army, "and takes its turn");
            front.setFocus(&front.control(IDC_CUSTOMIZE_CHECK));
            front.pressKey({ Key::Tab });
            front.pressKey({ Key::Tab });
            check(army.control(IDC_TYPE_COMBO1).hasFocus(), "the Tab key goes into the panel");
            army.enable(false);
            check(army.m_changed && !army.control(IDC_QTY_EDIT1).isEnabled(), "a panel disables its controls");
            front.pressKey({ Key::Tab });
            check(front.control(IDC_CUSTOMIZE_CHECK).hasFocus(), "and the Tab key goes past it");
            army.enable();
            front.pressKey({ Key::Tab, kShift });
            check(army.control(IDC_QTY_EDIT7).hasFocus(), "back into its end");
            army.show(false);
            check(!army.control(IDC_QTY_EDIT7).isUsable(), "a hidden panel hides its controls");
            front.pressKey({ Key::Escape });
        });
        checkEqual(dialog.run(), i32{ IDCANCEL }, "the dialog with a panel closes");
    }
    checkEqual(dialog.children().back()->id(), i32{ IDC_GROUPED_RADIO }, "a panel that goes leaves its dialog");
    check(dialog.focused() == nullptr, "with the focus it had");
}

// --- Sheets ---------------------------------------------------------------------------------

class NotingPage : public Page {
public:
    NotingPage(i32 id, const char* name, std::string& notes) : Page(id), m_name(name), m_notes(notes) { setText(utf8::View::parse(name)); }

    void onInit() override
    {
        Page::onInit();
        note("init");
    }
    void onShow() override
    {
        Page::onShow();
        note("show");
    }
    void onHide() override
    {
        Page::onHide();
        note("hide");
    }
    bool onApply() override
    {
        note(m_refuses ? "refuses" : "allows");
        return !m_refuses;
    }
    void onOK() override
    {
        Page::onOK();
        note("OK");
    }

    bool m_refuses = false;

private:
    void note(const char* what) { m_notes += std::string(m_name) + " " + what + ", "; }

    const char* m_name;
    std::string& m_notes;
};

void checkSheet()
{
    std::string notes;
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    Sheet sheet("Map Specifications");
    NotingPage general(IDD_MAP_SPECS_GENERAL, "general", notes);
    NotingPage rumors(IDD_MAP_SPECS_RUMORS, "rumors", notes);
    NotingPage events(IDD_MAP_SPECS_TIMED_EVENTS, "events", notes);
    utf8::Text name = "a name";
    general.bindText(IDC_MAP_NAME_EDIT, name);
    for (NotingPage* page : { &general, &rumors, &events })
        sheet.addPage(*page);
    script.then([&](Dialog& front) {
        checkEqual(std::exchange(notes, {}), "general init, general show, ", "only the first page is made");
        check(contains({ 0, 0, front.rect().width, front.rect().height }, sheet.control(IDCANCEL).rect()),
              "the buttons lie in the sheet");
        check(general.control(IDC_VERSION_ROE_RADIO).hasFocus(), "the page has the focus");
        type(general, IDC_MAP_NAME_EDIT, "another");
        front.pressKey({ Key::Tab, kControl });
        checkEqual(std::exchange(notes, {}), "general hide, rumors init, rumors show, ", "Ctrl+Tab turns the page");
        checkEqual(name, "another", "which reads its variables");
        check(rumors.control(IDC_RUMORS_LIST).hasFocus() && !general.isVisible(), "and the new one gets the focus");
        name = "from another page";
        sheet.setActivePage(general);
        checkEqual(general.control(IDC_MAP_NAME_EDIT).text(), name, "coming back shows them again");
        checkEqual(std::exchange(notes, {}), "rumors hide, general show, ", "without making the page again");
        sheet.control(IDOK).enable(false);
        front.pressKey({ Key::Enter });
        check(notes.empty(), "a disabled OK does nothing");
        sheet.control(IDOK).enable();
        rumors.m_refuses = true;
        front.pressKey({ Key::Enter });
        checkEqual(std::exchange(notes, {}), "general hide, general allows, rumors refuses, ", "a page can refuse OK");
        check(general.isVisible() && sheet.activePage() == &general, "and the sheet stays as it is");
        rumors.m_refuses = false;
        front.pressKey({ Key::Enter });
    });
    checkEqual(sheet.run(), i32{ IDOK }, "OK closes the sheet");
    checkEqual(notes, "general hide, general allows, rumors allows, general OK, rumors OK, ",
               "and is passed to the pages that were made");
}

// --- Questions over questions --------------------------------------------------------------------

class AskingDialog : public Dialog {
public:
    AskingDialog() : Dialog(IDD_MAP_SPECS_RUMORS)
    {
        onClick(IDC_RUMORS_REMOVE_ALL_BUTTON, &AskingDialog::OnRemoveAllButton);
        onKey(IDC_RUMORS_LIST, &AskingDialog::OnListKey);
        onDoubleClick(IDC_RUMORS_LIST, &AskingDialog::OnDblclkList);
    }

    i32 m_answer = 0;
    i32 m_deleted = 0;
    i32 m_edited = 0;

protected:
    void onInit() override
    {
        Dialog::onInit();
        List& list = get<List>(IDC_RUMORS_LIST);
        for (const char* text : { "Zealot", "angel", "Ogre", "Elf's", "Elfin" })
            list.setItemData(list.add(utf8::View::parse(text)), text[0]);
    }

private:
    void OnRemoveAllButton()
    {
        m_answer = messageBox("Remove all && every rumor?\nThis cannot be undone.", "Rumors", Buttons::YesNoCancel, Sign::Question);
        if (m_answer == IDYES)
            get<List>(IDC_RUMORS_LIST).clear();
    }
    bool OnListKey(KeyPress press)
    {
        m_deleted += press.key == Key::Delete;
        return press.key == Key::Delete;
    }
    void OnDblclkList() { ++m_edited; }
};

void checkQuestions()
{
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    AskingDialog dialog;
    List& list = dialog.get<List>(IDC_RUMORS_LIST);
    script.then([&](Dialog& front) {
        utf8::Text items;
        for (i32 index = 0; index < list.count(); ++index)
            items += list.itemText(index) + " ";
        checkEqual(items, "angel Elfin Elf's Ogre Zealot ", "a sorted list, as Windows sorts words");
        checkEqual(list.selected(), -1, "nothing is selected at first");
        checkEqual(list.itemData(list.selected()), -1, "and has no number");
        choose(front, IDC_RUMORS_LIST, 3);
        checkEqual(list.itemData(3), intptr_t{ 'O' }, "an item keeps its number");
        list.removeItem(0);
        checkEqual(list.selected(), 2, "the selected item stays so");
        list.doubleClick();
        front.pressKey({ Key::Delete });
        check(dialog.m_deleted == 1 && dialog.m_edited == 1, "the dialog hears of keys and double clicks");
        press(front, IDC_RUMORS_REMOVE_ALL_BUTTON);
        // Only the steps below let press() return.
        checkEqual(dialog.m_answer, i32{ IDYES }, "the answer came back into the handler");
        checkEqual(list.count(), 0, "which went on");
        press(front, IDC_RUMORS_REMOVE_ALL_BUTTON);
        checkEqual(dialog.m_answer, i32{ IDCANCEL }, "Escape is Cancel");
        front.pressKey({ Key::Escape });
    });
    script.then([&](Dialog& front) {
        check(&front != &dialog && front.text() == "Rumors", "the question is in front");
        check(!desktop.isUsable(&dialog) && desktop.isUsable(&front), "and the dialog has to wait");
        const Rect inside{ 0, 0, front.rect().width, front.rect().height };
        for (const Control* control : front.children())
            check(contains(inside, control->rect()), "what is in the question fits");
        checkEqual(misfits(front).size(), 0u, "and its words too");
        front.pressKey({ static_cast<Key>('Y'), kAlt });
    });
    script.then([](Dialog& front) { front.pressKey({ Key::Escape }); });
    checkEqual(dialog.run(), i32{ IDCANCEL }, "the dialog closes");
    check(script.isDone(), "after every step");
    check(throws<std::logic_error>([] { messageBox("?", "?"); }), "a script that ends too early is an error");
    check(desktop.dialogs().empty(), "and leaves nothing open");
}

// --- Files -----------------------------------------------------------------------------------------

// A folder of the test's own, gone after it.
class Folder {
public:
    Folder() : m_path(std::filesystem::temp_directory_path() / ("dialog_tests_" + std::to_string(std::random_device()())))
    {
        std::filesystem::create_directories(m_path / "Old");
    }
    ~Folder() { std::filesystem::remove_all(m_path); }

    const std::filesystem::path& path() const { return m_path; }
    void write(const char* name) const { std::ofstream(m_path / std::filesystem::u8path(name)) << name; }

private:
    std::filesystem::path m_path;
};

template <class ControlClass>
ControlClass& first(Dialog& dialog)
{
    for (Control* control : dialog.children())
        if (auto* found = dynamic_cast<ControlClass*>(control))
            return *found;
    throw std::logic_error("the dialog has no such control");
}

utf8::Text itemsOf(const ItemControl& list)
{
    utf8::Text items;
    for (i32 index = 0; index < list.count(); ++index)
        items += list.itemText(index) + " ";
    return items;
}

void checkFiles()
{
    const Folder folder;
    for (const char* name : { "Gem.h3c", "gelu.H3C", "notes.txt", "Old/Yog.h3c", "\xC3\xA4gypten.h3c" })
        folder.write(name);
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    checkEqual(shownPath("Äg日.h3c"), "Äg日.h3c", "a path keeps all its letters");

    FileQuestion question;
    question.title = "Open";
    question.filters = { { "Campaigns", "h3c" }, { "All Files", "" } };
    question.folder = utf8::Text::fromBytes(folder.path().u8string() + "/");
    script.then([](Dialog& front) {
        List& list = first<List>(front);
        checkEqual(itemsOf(list), "[..] [Old] gelu.H3C Gem.h3c ägypten.h3c ", "the folders, and the files of the filter");
        first<Combo>(front).choose(1);
        checkEqual(list.count(), 6, "all files");
        list.choose(1);
        press(front, IDOK);
        checkEqual(itemsOf(list), "[..] Yog.h3c ", "OK goes into the folder that is selected");
        list.choose(0);
        list.doubleClick();
        first<Edit>(front).type("nobody.h3c");
        press(front, IDOK);
    });
    script.then([](Dialog& front) {
        check(first<Text>(front).text().find("nobody.h3c cannot be found") != std::string::npos, "a file to open must be there");
        press(front, IDOK);
    });
    script.then([](Dialog& front) {
        first<List>(front).choose(5);
        press(front, IDOK);
    });
    checkEqual(askForFile(question).value_or(utf8::Text{}).bytes(), (folder.path() / std::filesystem::u8path("\xC3\xA4gypten.h3c")).u8string(),
               "the path of the file");

    question.purpose = FileQuestion::Purpose::Save;
    question.name = "Mine.h3c";
    script.then([](Dialog& front) {
        checkEqual(first<Edit>(front).text(), "Mine.h3c", "a name to begin with");
        first<Edit>(front).type("Gem");
        press(front, IDOK);
    });
    script.then([](Dialog& front) { press(front, IDNO); });
    script.then([](Dialog& front) {
        first<Edit>(front).type("Old/Gem");
        press(front, IDOK);
    });
    checkEqual(askForFile(question).value_or(utf8::Text{}).bytes(), (folder.path() / "Old" / "Gem.h3c").u8string(),
               "a name without an extension gets it, and no file is replaced without a question");
    script.then([](Dialog& front) { front.pressKey({ Key::Escape }); });
    check(!askForFile(question), "Escape gives no file");

    folder.write("Old/\xE6\x97\xA5.h3c");
    question.purpose = FileQuestion::Purpose::Open;
    question.folder = utf8::Text::fromBytes((folder.path() / "Old").u8string());
    script.then([](Dialog& front) {
        first<List>(front).choose(2);
        checkEqual(first<Edit>(front).text(), "日.h3c", "a selected name in UTF-8");
        press(front, IDOK);
    });
    checkEqual(askForFile(question).value_or(utf8::Text{}).bytes(), (folder.path() / "Old" / std::filesystem::u8path("\xE6\x97\xA5.h3c")).u8string(),
               "is the one of the list all the same");

    question.purpose = FileQuestion::Purpose::Save;
    question.folder = utf8::Text::fromBytes(folder.path().u8string());
    question.name = "\xE6\x97\xA5.h3c";
    script.then([](Dialog& front) {
        checkEqual(first<Edit>(front).text(), "日.h3c", "a suggested name in UTF-8");
        press(front, IDOK);
    });
    checkEqual(askForFile(question).value_or(utf8::Text{}).bytes(), (folder.path() / std::filesystem::u8path("\xE6\x97\xA5.h3c")).u8string(),
               "stays as it is, too");
    script.then([](Dialog& front) {
        first<Edit>(front).type("Part 1. Dawn");
        press(front, IDOK);
    });
    checkEqual(askForFile(question).value_or(utf8::Text{}).bytes(), (folder.path() / "Part 1. Dawn.h3c").u8string(),
               "a dot in a name begins no extension");
    check(script.isDone(), "after every step");
}

// The system's own dialog, which answers a few pictures later.
class SystemScript : public Script {
public:
    bool showFileDialog(const FileQuestion&, std::function<void(const FileAnswer&)> answer) override
    {
        m_tell = std::move(answer);
        m_pictures = 3;
        return true;
    }

    std::vector<Action> paint(Desktop& desktop, bool wait) override
    {
        if (!m_tell)
            return Script::paint(desktop, wait);
        check(!desktop.isUsable(nullptr), "nothing else can be used meanwhile");
        if (--m_pictures > 0)
            return {};
        const FileAnswer answer = m_answers.front();
        m_answers.pop_front();
        return { { desktop.front(), [tell = std::exchange(m_tell, nullptr), answer] { tell(answer); } } };
    }

    std::deque<FileAnswer> m_answers;

private:
    std::function<void(const FileAnswer&)> m_tell;
    i32 m_pictures = 0;
};

void checkSystemFiles()
{
    using Result = FileAnswer::Result;
    const Folder folder;
    folder.write("Gem.h3c");
    const auto gem = utf8::Text::fromBytes((folder.path() / "Gem").u8string());
    SystemScript script;
    const Desktop desktop(script, kMapEditorResources);
    FileQuestion question;
    question.purpose = FileQuestion::Purpose::Save;
    question.filters = { filterOf("Campaigns (*.h3c)\n.h3c") };
    question.folder = utf8::Text::fromBytes(folder.path().u8string());
    checkEqual(question.filters[0].text + "|" + question.filters[0].extension, "Campaigns (*.h3c)|h3c", "a filter in one piece");
    script.m_answers = { { Result::Chosen, gem }, { Result::Chosen, gem + ".h3c" } };
    script.then([](Dialog& front) { press(front, IDNO); });
    checkEqual(askForFile(question).value_or(utf8::Text{}), gem + ".h3c",
               "a No to an extension of the library's asks again, and the system has asked about a whole name");
    script.m_answers = { { Result::Cancelled, "" } };
    check(!askForFile(question), "Cancel");
    script.m_answers = { { Result::NoDialog, "" } };
    script.then([](Dialog& front) {
        first<Edit>(front).type("New");
        press(front, IDOK);
    });
    checkEqual(askForFile(question).value_or(utf8::Text{}).bytes(), (folder.path() / "New.h3c").u8string(), "without a dialog of its own the library's opens");
    check(script.isDone() && script.m_answers.empty(), "after every step");
}

// --- The other controls -----------------------------------------------------------------------------

class ControlsDialog : public Dialog {
public:
    explicit ControlsDialog(i32 id) : Dialog(id) {}

    i32 m_events = 0;

    void count(Event event, i32 id)
    {
        on(event, id, [this](i32, i32) {
            ++m_events;
            return true;
        });
    }
};

void checkControls()
{
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    {
        ControlsDialog dialog(IDD_TOWN_PROPS_BUILDINGS);
        dialog.count(Event::Select, IDC_BUILDING_TREE);
        Tree& tree = dialog.get<Tree>(IDC_BUILDING_TREE);
        Tree::Item* hall = tree.add(nullptr, "Hall", 1);
        Tree::Item* city = tree.add(tree.add(hall, "Town", 2), "City", 3);
        Tree::Item* fort = tree.add(nullptr, "Fort", 4);
        check(tree.firstChild(nullptr) == hall && tree.nextSibling(hall) == fort && !tree.nextSibling(fort), "a tree's items");
        checkEqual(tree.itemsInSight().size(), 2u, "a tree starts closed");
        tree.select(city);
        checkEqual(tree.itemsInSight().size(), 4u, "and opens for what is selected");
        checkEqual(dialog.m_events, 1, "the program's choice is heard");
        tree.press({ Key::Left });
        checkEqual(tree.selected()->data, intptr_t{ 2 }, "Left goes to the parent");
        tree.press({ Key::Left });
        checkEqual(tree.itemsInSight().size(), 3u, "or closes the item");
        tree.press({ Key::Down });
        check(tree.selected() == fort, "Down goes to the next in sight");
        tree.select(nullptr);
        checkEqual(dialog.m_events, 4, "every change is heard once");
        tree.select(city);
        tree.expand(fort, false);
        check(tree.selected() == city, "another item that closes changes nothing");
        tree.expand(hall, false);
        check(tree.selected() == hall && dialog.m_events == 6, "one that hides the selected item is selected");
        tree.press({ static_cast<Key>('F') });
        check(tree.selected() == fort, "a letter goes to the next item that begins with it");
        check(!tree.press({ static_cast<Key>('C') }) && tree.selected() == fort, "but not to one out of sight");
    }
    {
        ControlsDialog dialog(IDD_ARTIFACTS);
        dialog.count(Event::Select, IDC_ARTIFACTS_LIST);
        Table& table = dialog.get<Table>(IDC_ARTIFACTS_LIST);
        table.addColumn("Name", 200);
        table.addColumn("Location", 100);
        for (const char* name : { "Sword", "Axe", "Helm" })
            table.setCell(table.insert(table.count(), utf8::View::parse(name), name[0]), 1, "Head");
        table.select(0);
        table.press({ static_cast<Key>('H') });
        checkEqual(table.selected(), 2, "a letter goes to a row that begins with it");
        table.press({ static_cast<Key>('S') });
        checkEqual(table.selected(), 0, "also to one further up");
        table.sort([](intptr_t left, intptr_t right) { return left < right; });
        check(table.cell(0, 0) == "Axe" && table.cell(2, 0) == "Sword" && table.cell(1, 1) == "Head", "a table is sorted");
        checkEqual(table.selected(), 2, "and the selected row goes along");
        table.removeRow(2);
        check(table.selected() == -1 && dialog.m_events == 4, "a removed row is no longer selected");
    }
    {
        ControlsDialog dialog(IDD_MAP_SPECS_SPELLS);
        dialog.count(Event::Check, IDC_AVAILABLE_SPELLS_LIST);
        CheckList& list = dialog.get<CheckList>(IDC_AVAILABLE_SPELLS_LIST);
        for (i32 index = 0; index < 60; ++index)
            list.add("Spell " + utf8::Text::number(100 + index));
        toggle(dialog, IDC_AVAILABLE_SPELLS_LIST, 5);
        list.enableItem(6, false);
        toggle(dialog, IDC_AVAILABLE_SPELLS_LIST, 6);
        check(list.check(5) == 1 && list.check(6) == 0 && dialog.m_events == 1, "a disabled box stays as it is");
        list.click(6);
        checkEqual(list.selected(), 5, "and a click does not select its row");
        list.choose(0);
        list.press({ Key::Right });
        checkEqual(list.selected(), list.rowsInSight(), "Right goes to the next column");
    }
    {
        // The portrait of a hero: a spin that the dialog follows.
        ControlsDialog dialog(IDD_HERO_PROPS_GENERAL);
        Spin& spin = dialog.get<Spin>(IDC_PORTRAIT_SPIN);
        spin.setRange(0, 162);
        spin.setPosition(161);
        dialog.on(Event::Step, IDC_PORTRAIT_SPIN, [](i32 position, i32 way) { return position + way < 162; });
        step(dialog, IDC_PORTRAIT_SPIN, 1);
        checkEqual(spin.position(), 161, "a step the dialog refuses");
        step(dialog, IDC_PORTRAIT_SPIN, -1);
        checkEqual(spin.position(), 160, "and one it allows");
        check(spin.stepAfter(1) == 1 && spin.stepAfter(3) == 5 && spin.stepAfter(8) == 20,
              "an arrow that is held takes longer steps");
        spin.setLongestStep(1);
        checkEqual(spin.stepAfter(8), 1, "unless the dialog wants every number shown");
        Combo& experience = dialog.get<Combo>(IDC_EXPERIENCE_COMBO);
        experience.add("1000");
        choose(dialog, IDC_EXPERIENCE_COMBO, 0);
        checkEqual(experience.text(), "1000", "a combo with an edit takes the item's text");
        type(dialog, IDC_EXPERIENCE_COMBO, "1234");
        check(experience.text() == "1234" && experience.selected() == -1, "or any other");
        check(throws<std::out_of_range>([&experience] { experience.itemData(1); }), "an item that is not there");
        experience.setItemData(experience.add("2000"), 7);
        checkEqual(experience.itemWith(7), 1, "the place of the item with a number");
        checkEqual(experience.itemWith(8), -1, "which none can have");
        check(experience.selectedData(8) == 8, "a number that is not offered stays while nothing is chosen");
        choose(dialog, IDC_EXPERIENCE_COMBO, 1);
        check(experience.selectedData(8) == 7, "and goes with a choice");
    }
}

// --- The main window ----------------------------------------------------------------------------------

class EditorWindow : public MainWindow {
public:
    EditorWindow() : MainWindow("Editor", IDR_MAINFRAME, IDR_MAINFRAME)
    {
        onCommand(ID_APP_EXIT, &EditorWindow::close);
        onCommand(ID_VIEW_GRID, &EditorWindow::OnViewGrid);
        onState(ID_VIEW_GRID, &EditorWindow::OnUpdateViewGrid);
        onCommand(ID_EDIT_UNDO, &EditorWindow::OnUndo);
        onState(ID_EDIT_UNDO, &EditorWindow::OnUpdateUndo);
        onCommands(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE1 + 3, &EditorWindow::OnRecentFile);
        onStates(ID_FILE_MRU_FILE1, ID_FILE_MRU_FILE1 + 3, &EditorWindow::OnUpdateRecentFile);
    }

    bool m_grid = false;
    i32 m_undone = 0;
    i32 m_recent = 0;

private:
    void OnViewGrid() { m_grid = !m_grid; }
    void OnUpdateViewGrid(CommandState& state) { state.checked = m_grid; }
    void OnUndo() { ++m_undone; }
    void OnUpdateUndo(CommandState& state) { state.enabled = m_grid; }
    void OnRecentFile(i32 command) { m_recent = command - ID_FILE_MRU_FILE1; }
    void OnUpdateRecentFile(i32 command, CommandState& state) { state.hidden = command > ID_FILE_MRU_FILE1 + 1; }
};

class Document : public CommandTarget {
public:
    Document() { onCommand(ID_FILE_SAVE, &Document::OnFileSave); }

    i32 m_saved = 0;

private:
    void OnFileSave() { ++m_saved; }
};

void checkMainWindow()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    EditorWindow window;
    Document document;
    window.addTarget(document);
    Menu& file = window.menu().submenu(0);
    file.setTexts({ "&New\tCtrl+N", "&Open", "&Save" });
    checkEqual(file.items()[2].text, "&Save", "the menu's items get their texts in order");
    checkEqual(window.menu().submenu(3).submenu(0).items().size(), 15u, "a menu inside a menu");
    checkEqual(window.addToolbar(IDR_MODE_BAR).commands().front(), i32{ ID_TOOLS_TERRAIN }, "a toolbar's commands");
    script.thenDesktop([&](Desktop& screen) {
        window.command(ID_FILE_MRU_FILE1 + 1);
        checkEqual(window.m_recent, 1, "a handler of several commands is told which");
        check(!window.state(ID_FILE_MRU_FILE1 + 1).hidden && window.state(ID_FILE_MRU_FILE1 + 2).hidden, "as for their state");
        screen.pressKey({ static_cast<Key>('S'), kControl });
        checkEqual(document.m_saved, 1, "a shortcut reaches the document");
        check(!window.state(ID_FILE_OPEN).enabled && !window.command(ID_FILE_OPEN), "a command nobody has is disabled");
        window.toolbars().front()->click(ID_FILE_SAVE);
        checkEqual(document.m_saved, 2, "as does a button");
        screen.pressKey({ static_cast<Key>('Z'), kControl });
        checkEqual(window.m_undone, 0, "a command that is disabled now does nothing");
        window.command(ID_VIEW_GRID);
        check(window.state(ID_VIEW_GRID).checked, "a command can be checked");
        screen.pressKey({ static_cast<Key>('Z'), kControl });
        checkEqual(window.m_undone, 1, "and enabled");
        Menu menu(kMapEditorResources.menu(IDR_CONTEXT_MENU));
        checkEqual(runContextMenu(menu), i32{ ID_EDIT_UNDO }, "a context menu waits for the player");
        checkEqual(window.m_undone, 2, "and does what was chosen");
        messageBox("Really?", "Editor");
        screen.quit();
    });
    script.thenDesktop([](Desktop& screen) { screen.chooseFromContextMenu(ID_EDIT_UNDO); });
    script.then([&](Dialog& front) {
        check(!desktop.isUsable(nullptr), "the main window waits for a question");
        desktop.pressKey({ static_cast<Key>('S'), kControl });
        checkEqual(document.m_saved, 2, "with its shortcuts");
        press(front, IDOK);
    });
    window.run();
    check(script.isDone(), "the main window closes");
}

// --- Texts -------------------------------------------------------------------------------------------------

void checkTexts()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    const Caption caption = captionOf("Save && &quit");
    check(caption.text == "Save & quit" && caption.underlined == 7, "a caption's marks");
    // Every character of the script's font is 8 pixels wide.
    check(breakLines("one two three", 64) == std::vector<utf8::Text>({ "one two", "three" }), "a line breaks at a space");
    check(breakLines("incomprehensible\r\n\r\nx", 64) == std::vector<utf8::Text>({ "incomprehensible", "", "x" }),
          "a word stays whole, and line ends count");
    checkEqual(upperCase(U'ж'), i32(U'Ж'), "a Russian capital");
    checkEqual(upperCase(U'ї'), i32(U'Ї'), "a Ukrainian one");
    checkEqual(mnemonicOf("É&ф"), i32(U'Ф'), "a multibyte mnemonic");
    checkEqual(upperCase(U'ą'), i32(U'Ą'), "a Polish capital");
    checkEqual(upperCase(U'ź'), i32(U'Ź'), "and another");
    checkEqual(upperCase(U'ß'), i32(U'ß'), "a letter without one");
    check(comesBefore("аб", "Б") && !comesBefore("Б", "аб"), "Russian words in order");
    checkEqual(script.textWidth("aé日🍎"), 4 * 8, "one cell per Unicode character");

    Dialog dialog(IDD_EDIT_CREATURE_STACK);
    dialog.control(IDC_TYPE_STATIC).setText("Type:");
    dialog.control(IDCANCEL).setText("Do not change anything");
    const std::vector<Misfit> found = misfits(dialog);
    check(found.size() == 1 && found[0].control->id() == IDCANCEL && found[0].needed == 22 * 8 && found[0].room == 120,
          "a caption that is too long is found");
}

}

int main()
{
    checkTables();
    checkTroops();
    checkKeys();
    checkPanels();
    checkSheet();
    checkQuestions();
    checkFiles();
    checkSystemFiles();
    checkControls();
    checkMainWindow();
    checkTexts();
    return verdict("dialog");
}
