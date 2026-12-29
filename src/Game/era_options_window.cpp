#include "platform.h"
#include "includes.h"
#include "era.h"
#include "era_choice.h"
#include "era_file_window.h"
#include "era_language.h"
#include "era_options_window.h"
#include "era_panels.h"
#include "era_profile.h"
#include "era_rule_host.h"
#include "textscroller.h"
#include "expansion.h"
#include "inputmgr.h"
#include "kb.h"
#include "smackmgr.h"
#include "text.h"
#include "textresource.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <wchar.h>

namespace Era {

// WoG native dialogs 0x10011ad0 uses ERA's code page, then GetACP if
// conversion fails. Fold case and collapse spaces only after decoding
// so the second byte of a letter can never match a word on its own.
std::wstring optionSearchText(const std::string& text, unsigned page)
{
    std::wstring result;
    int count = MultiByteToWideChar(page, 0, text.c_str(), -1, NULL, 0);
    if (!count && page != GetACP()) {
        page = GetACP();
        count = MultiByteToWideChar(page, 0, text.c_str(), -1, NULL, 0);
    }
    if (count <= 1)
        return result;
    std::vector<wchar_t> wide(count);
    if (!MultiByteToWideChar(page, 0, text.c_str(), -1, &wide[0], count))
        return result;
    CharLowerBuffW(&wide[0], count - 1);
    bool gap = false;
    for (int i = 0; i < count - 1; ++i) {
        if (iswspace(wide[i]))
            gap = !result.empty();
        else {
            if (gap)
                result += L' ';
            result += wide[i];
            gap = false;
        }
    }
    return result;
}

namespace {

const unsigned LeftMiddle = font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const unsigned Centered = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;

enum { Pages = 8, Groups = 4, Shown = 18, DullLine = 0x9ba6 };

// A row as the window needs it. The rows of one option exclude each other.
struct Entry {
    const OptionRow* row;
    int choice;                 // of the option, -1 for a check box
    std::string name, hint, text;
    std::wstring sought;         // what the search looks at, in small letters
};

struct Match {
    int entry, rank;
    bool operator<(const Match& other) const
    {
        return rank != other.rank ? rank < other.rank : entry < other.entry;
    }
};

// "#42", "option 42" or "42" is the number of an option, -1 is none.
int soughtOption(std::wstring query)
{
    if (query.substr(0, 6) == L"option")
        query.erase(0, 6);
    while (!query.empty() && (query[0] == L' ' || query[0] == L'#'))
        query.erase(0, 1);
    if (query.empty() || query.size() > 9 || query.find_first_not_of(L"0123456789") != std::wstring::npos)
        return -1;
    return _wtoi(query.c_str());
}

std::string groupPlace(int page, int group)
{
    char place[60];
    sprintf(place, group < 0 ? "wog_options.page%d." : "wog_options.page%d.group%d.", page, group);
    return place;
}

std::string searchText(const char* name) { return modText(std::string("wnd.dlg_wog_options.search.") + name); }

// A text of WoG's own table, whose rows begin with their numbers.
std::string setupText(int number)
{
    TSpreadsheetResource* sheet = ResourceManager::ExpansionSheet("zsetup00.txt");
    std::string text;
    for (int row = 0; sheet && row < sheet->GetNumberOfRows() && text.empty(); ++row)
        if (sheet->GetNumberOfColumns(row) > 1 && atoi(sheet->GetRow(row)[0]) == number)
            text = sheet->GetRow(row)[1];
    delete sheet;
    // The setup dialog keeps a blank before each embedded line break.
    // It changes the centering of the first line of the Load instructions.
    for (unsigned i = 0; i < text.size(); ++i)
        if (text[i] == '\n' && i && text[i - 1] != ' ' && text[i - 1] != '\r') {
            text.insert(i, " ");
            ++i;
        }
    if (text.empty()) {
        char message[80];
        sprintf(message, "zsetup00.txt has no text with the number %d", number);
        report(message);
    }
    return text;
}

// ---- the text of a right click ----

int linesOf(const std::string& text, int w)
{
    font* used = ResourceManager::GetFont(dialogFont(MediumFont));
    const int lines = used->LineLength(text.c_str(), w);
    ResourceManager::Dispose(used);
    return lines;
}

//   +--=======--+   a cut of WOGODARK, edges 8 wide and corners of 46 x 46 over it,
//   | text      |   the text 20 inside. In the middle of the screen
//   +--=======--+
struct PopupSize {
    int w, h;
    PopupSize(const std::string& text) : w(400)
    {
        const int lines = linesOf(text, 360);
        h = max(80, lines * 16);
        if (lines > 30) {
            w = 580;
            h = linesOf(text, 540) * 16;
        }
        h += 40;
        if (h > 580) {
            h = 580;
            w += 200;
        }
    }
};

class PopupWindow : public PanelWindow {
    const std::string m_text;

protected:
    virtual void build()
    {
        enum { Edge = 8, Corner = 46 };
        plate(0, 0, width, height, "wogodark.pcx");
        plate(0, 0, width, Edge, "wogopt.pcx");
        plate(0, height - Edge, width, Edge, "wogopb.pcx");
        plate(0, 0, Edge, height, "wogopl.pcx");
        plate(width - Edge, 0, Edge, height, "wogopr.pcx");
        plate(0, 0, Corner, Corner, "wogotl.pcx");
        plate(width - Corner, 0, Corner, Corner, "wogotr.pcx");
        plate(0, height - Corner, Corner, Corner, "wogobl.pcx");
        plate(width - Corner, height - Corner, Corner, Corner, "wogobr.pcx");
        // ShowWoGOptionPopup uses the active font for the size at
        // 0x100118A0 and a fixed face for this label at 0x1001195D.
        label(20, 20, width - 40, height - 40, m_text, "medfont2.fnt", font::PRIMARY, Centered);
    }
    virtual void act(int, int) {}

public:
    PopupWindow(const std::string& text, const PopupSize& size)
        : PanelWindow(-1, -1, size.w, size.h, true, Bare), m_text(text)
    {
        ready();
    }
};

void showPopupText(const std::string& text)
{
    const std::string rich = richText(text);
    PopupWindow window(rich, PopupSize(rich));
    window.hold();
}

// ---- the window ----

//   (0,0)                                             800 x 600, the picture WOGOBASE
//     +--------------------------------------------+
//     |                   title                    |  (214,20)
//     | [page 0] | heading        heading          |  labels (23,49 + 59 * page), the chosen
//     | [page 1] | +-----------+  +-----------+    |  one on WOGOSEL
//     |   ...    | | [] option |  | [] option |    |  groups 0 and 1 at x 225, 2 and 3 at 500,
//     | [page 7] | +-----------+  +-----------+    |  the first of each column at y 52
//     | [? search  ]   [all][none][def][load]..[ok]|  (19,531), buttons at y 528
//     | hint                                       |  (20,568)
//     +--------------------------------------------+
class OptionsWindow : public PanelWindow {
    enum {
        Intro = 1, OpenPage, Heading, Option, Result,
        CheckAll, ClearAll, Restore, LoadFile, SaveFile, Accept, FieldId = 9410
    };
    ScriptChoice& m_choice;
    const bool m_editable;
    std::vector<Entry> m_entries;
    std::vector<int> m_groups[Pages][Groups];
    int m_page;                         // -1 is the start
    PanelField* m_field;
    unsigned m_fieldBack;
    bool m_pageDirty;
    std::string m_query;
    std::string m_told;                 // stands in the line below until the mouse moves
    bool m_built;
    std::vector<Match> m_matches;
    int m_match, m_first;               // the chosen result and the first one on the screen
    int m_pulsing;                      // the option with the frame, -1 for none
    u32 m_pulseStart, m_stepped;
    int m_pulseStep;

    void readEntries();
    bool isOn(const Entry& entry) const;
    void setOn(const Entry& entry, bool on);
    std::string status(const Entry& entry) const { return fillText(searchText("status_format"), numberText(entry.row->option), entry.hint); }
    std::string popup(const Entry& entry) const { return fillText(searchText("popup_format"), entry.name, entry.text); }

    void start();
    void page();
    void results();
    void command(int x, int frame, int action, int key, const char* hint);

    void show(int page);
    void search();
    void clearSearch();
    void choose(int match);
    void takeResult();
    void setAll(bool on);
    void restore();
    void file(bool save);

protected:
    virtual void build();
    virtual void act(int action, int value);
    virtual void explain(int action, int value);
    virtual void hinted(const std::string& hint);
    virtual bool typed(int code, int modifiers);
    virtual void clicked(int px, int py);
    virtual void turned(int steps);
    virtual void waited();
    virtual void told(const message& msg);

public:
    OptionsWindow(ScriptChoice& choice, bool editable);
};

OptionsWindow::OptionsWindow(ScriptChoice& choice, bool editable)
    : PanelWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, false, Bare), m_choice(choice), m_editable(editable), m_page(-1),
      m_built(false), m_match(-1), m_first(0), m_pulsing(-1), m_pulseStart(0), m_stepped(0), m_pulseStep(0)
{
    readEntries();
    append(m_field = new PanelField(42, 535, 251, 17, 255, font::WHITE, FieldId));
    m_field->textX += 2;
    m_field->textWidth -= 4;
    ready();
}

void OptionsWindow::readEntries()
{
    std::vector<int> rows(OptionCount, 0), seen(OptionCount, 0);
    int i;
    for (i = 0; i < optionRowCount; ++i)
        ++rows[optionRows[i].option];
    for (i = 0; i < optionRowCount; ++i) {
        const OptionRow& row = optionRows[i];
        Entry entry;
        entry.row = &row;
        entry.choice = rows[row.option] > 1 ? seen[row.option]++ : -1;
        if (!row.listed(entry.choice))
            continue;
        char place[60];
        sprintf(place, entry.choice < 0 ? "wog_options.%d." : "wog_options.%d.%d.", row.option, entry.choice);
        entry.name = modText(std::string(place) + "name");
        entry.hint = modText(std::string(place) + "hint");
        entry.text = modText(std::string(place) + "text");
        entry.sought = optionSearchText(entry.name + " " + entry.hint + " " + entry.text + " " +
                                        numberText(row.option), modCodePage());
        m_groups[row.page][row.group].push_back(m_entries.size());
        m_entries.push_back(entry);
    }
}

// WoG stores the options 1 to 4 the other way round.
bool OptionsWindow::isOn(const Entry& entry) const
{
    if (m_choice.disabled(entry.row->option))
        return entry.choice == 0;
    const int value = m_choice.option(entry.row->option);
    if (entry.choice >= 0)
        return value == entry.choice;
    return entry.row->option >= 1 && entry.row->option <= 4 ? value == 0 : value != 0;
}

void OptionsWindow::setOn(const Entry& entry, bool on)
{
    const int option = entry.row->option;
    if (entry.choice < 0)
        m_choice.setOption(option, option >= 1 && option <= 4 ? !on : on);
    else if (on)
        m_choice.setOption(option, entry.choice);
}

// ---- its contents ----

void OptionsWindow::start()
{
    label(230, 50, 538, 468, richText(modText("wog_options.main.intro")),
          dialogFont(OptionsIntroFont), font::PRIMARY, Centered)
        .does(Intro).says(modText("wog_options.main.hint")).atOnce = true;
}

void OptionsWindow::page()
{
    enum { LeftColumn = 225, RightColumn = 500, Top = 52, HeadingHeight = 19, Pitch = 19, HeadingWidth = 267, Wider = 275 };
    int x = LeftColumn, y = Top, second = Top;
    for (int group = 0; group < Groups; ++group) {
        const std::vector<int>& rows = m_groups[m_page][group];
        if (rows.empty())
            continue;
        const int wider = group == 0 && m_groups[m_page][2].empty() ? Wider : 0;
        if (group >= 2 && x == LeftColumn) {
            x = RightColumn;
            y = group == 2 ? int(Top) : second;
        }
        if (group == 1)
            second = y;
        const std::string place = groupPlace(m_page, group);
        const Entry& first = m_entries[rows.front()];
        if (!first.row->editable()) {
            // The four former radio rows hold a single searchable explanation.
            const int height = 4 * Pitch + 3;
            label(x, y, HeadingWidth, HeadingHeight, "ERA", dialogFont(BigFont), font::PRIMARY_DIM, Centered)
                .does(Option, rows.front()).says(status(first));
            outline(x, y + HeadingHeight, HeadingWidth, height, rows.front() == m_pulsing ? FrameColor : DullLine);
            label(x + 6, y + HeadingHeight, HeadingWidth - 12, height, richText(first.hint),
                  dialogFont(MediumFont), font::PRIMARY, Centered).does(Option, rows.front()).says(status(first));
            y += HeadingHeight + height;
            continue;
        }
        label(x, y, HeadingWidth + wider, HeadingHeight, modText(place + "name"), dialogFont(BigFont), font::PRIMARY_DIM, Centered)
            .does(Heading, group).says(modText(place + "hint"));
        const int h = rows.size() * Pitch + 3;
        outline(x, y + HeadingHeight, HeadingWidth + wider, h, DullLine);
        for (unsigned i = 0; i < rows.size(); ++i) {
            const Entry& entry = m_entries[rows[i]];
            const int top = y + HeadingHeight + 3 + i * Pitch;
            const bool disabled = m_choice.disabled(entry.row->option);
            // Disabled options change the button frame and keep the label color.
            label(x + 25, top, 238 + wider, 16, richText(entry.name), dialogFont(SmallFont), font::PRIMARY, LeftMiddle);
            Part& box = pressable(x + 3, top, 262 + wider, 16, entry.choice < 0 ? "wogochk.def" : "wogorad.def", "", dialogFont(SmallFont),
                                  font::PRIMARY);
            box.does(Option, rows[i]).says(status(entry));
            box.frame = isOn(entry) ? 2 : 0;
            box.down = box.frame + 1;
            box.useless = disabled;
            box.dim = box.frame ? 5 : 4;
            if (rows[i] == m_pulsing) {
                // The space between the row and the frame that points at it.
                static const signed char spaces[][2] = {
                    { 1, 1 }, { 2, 1 }, { 2, 2 }, { 3, 2 }, { 3, 3 }, { 4, 3 }, { 4, 4 }, { 5, 4 }, { 5, 5 }, { 6, 5 }, { 6, 6 },
                    { 7, 6 }, { 7, 7 }, { 7, 6 }, { 6, 6 }, { 6, 5 }, { 5, 5 }, { 5, 4 }, { 4, 4 }, { 4, 3 }, { 3, 3 }, { 3, 2 },
                    { 2, 2 }, { 2, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 2 }, { 2, 2 }, { 2, 3 }, { 3, 3 },
                    { 3, 4 }, { 4, 4 }, { 4, 5 }, { 5, 5 }, { 4, 5 }, { 4, 4 }, { 3, 4 }, { 3, 3 }, { 2, 3 }, { 2, 2 }, { 1, 2 },
                    { 1, 1 }, { 1, 1 }, { 1, 1 }, { 1, 1 }
                };
                const int right = spaces[m_pulseStep][0], down = spaces[m_pulseStep][1];
                outline(x + 3 - right, top - down, 262 + wider + 2 * right, 16 + 2 * down);
            }
        }
        y += HeadingHeight + h;
    }
}

void OptionsWindow::results()
{
    enum { X = 232, W = 536, Top = 80, Pitch = 24, H = 22 };
    label(X, 54, W, 22, fillText(searchText("result_count"), numberText(m_matches.size())),
          dialogFont(BigFont), font::PRIMARY_DIM, Centered);
    if (m_matches.empty())
        label(X, 230, W, 40, searchText("no_results"), "medfont.fnt", font::PRIMARY, Centered);
    for (int i = 0; i < Shown && m_first + i < int(m_matches.size()); ++i) {
        const int match = m_first + i;
        const Entry& entry = m_entries[m_matches[match].entry];
        const int page = entry.row->page, group = entry.row->group;
        // Five values, the last of them for a locked option. No mod of the release locks one.
        std::string line = fillText(searchText("result_format"), numberText(entry.row->option), entry.name,
                                    modText(groupPlace(page, -1) + "name"));
        line = fillText(line, modText(groupPlace(page, group) + "name"), "");
        // A result occupies one line even when the page has a multiline title.
        line = line.substr(0, line.find_first_of("\r\n"));
        Part& row = label(X, Top + i * Pitch, W, H, richText(line), dialogFont(SmallFont), match == m_match ? font::WHITE : font::PRIMARY,
                          LeftMiddle);
        row.does(Result, match).says(status(entry));
        if (match == m_match)
            outline(X - 2, Top + i * Pitch - 1, W + 4, H + 2);
    }
}

void OptionsWindow::command(int x, int frame, int action, int key, const char* hint)
{
    Part& made = pressable(x, 528, 64, 30, "wogobtn.def", "", dialogFont(SmallFont), font::PRIMARY);
    made.does(action).says(hint).key(key);
    made.frame = frame;
    made.down = frame + 1;
}

void OptionsWindow::build()
{
    m_pageDirty = false;
    plate(0, 0, width, height, "wogobase.pcx");
    label(214, 20, 370, 20, richText(modText("wog_options.main.name")), dialogFont(BigFont), font::WHITE, Centered)
        .does(Intro).says(modText("wog_options.main.hint")).atOnce = true;
    if (m_page >= 0)
        plate(22, 49 + 59 * m_page, 194, 54, "wogosel.pcx");
    for (int i = 0; i < Pages; ++i) {
        const std::string place = groupPlace(i, -1);
        label(23, 49 + 59 * i, 192, 55, richText(modText(place + "name")), dialogFont(MediumFont), font::PRIMARY, Centered)
            .does(OpenPage, i).says(modText(place + "hint")).atOnce = true;
    }
    if (!m_query.empty())
        results();
    else if (m_page < 0)
        start();
    else
        page();

    outline(19, 531, 277, 25, DullLine);
    m_fieldBack = m_parts.size();
    plate(42, 535, m_field->textWidth, 17, "wogostat.pcx");
    label(42, 535, 251, 17, "", dialogFont(SmallFont), font::PRIMARY).says(searchText("placeholder"));
    if (m_query.empty() && !m_field->focus)
        label(44, 535, 246, 17, searchText("placeholder"), dialogFont(SmallFont), font::PRIMARY, LeftMiddle);

    // The texts for the line below stand in txtres.txt of WoG.
    if (m_editable) {
        command(375, 15, CheckAll, KEYCODE_B, dialogText(85, "Select All"));
        command(440, 18, ClearAll, KEYCODE_N, dialogText(86, "Unselect All"));
        command(510, 12, Restore, KEYCODE_R, dialogText(82, "Restore Default"));
        command(580, 6, LoadFile, KEYCODE_L, dialogText(87, "Load"));
    }
    command(645, 9, SaveFile, KEYCODE_S, dialogText(81, "Save"));
    command(715, 0, Accept, KEYCODE_ENTER, dialogText(84, "OK"));
    m_parts.back().key(KEYCODE_ESCAPE);

    plate(20, 568, 759, 18, "wogostat.pcx");
    outline(19, 567, 761, 20, 0xa468);
    label(20, 568, 759, 18, "", dialogFont(SmallFont), font::PRIMARY, Centered);      // hinted() writes it
    m_built = true;
}

void OptionsWindow::hinted(const std::string& hint)
{
    const Part* under = partUnderMouse();
    for (unsigned i = 0; i < m_parts.size(); ++i)
        if (m_parts[i].action == OpenPage)
            m_parts[i].color = m_parts[i].value == m_page ? font::WHITE :
                               under == &m_parts[i] ? font::PRIMARY_HIGHLIGHT : font::PRIMARY;
    // Replacing the result list under a stationary mouse (0x10015e29)
    // leaves the status alone. Only moving onto another control or
    // following a search result writes a new hint.
    if (!m_built)
        m_told = hint;
    m_built = false;
    m_parts.back().text = richText(m_told);
}

// ---- what the player does ----

void OptionsWindow::show(int page)
{
    m_page = page;
    m_pulsing = -1;
    refresh();
}

void OptionsWindow::clearSearch()
{
    m_query = "";
    m_matches.clear();
    m_match = -1;
    m_first = 0;
    m_field->SetText("");
    m_field->displayOffset = 0;
    SetFocus(NO_WIDGET_ID);
}

void OptionsWindow::search()
{
    const unsigned page = modCodePage();
    const std::wstring query = optionSearchText(m_query, page);
    const int number = soughtOption(query);
    std::vector<std::wstring> words;
    std::wstring::size_type at = 0;
    while (at < query.size()) {
        std::wstring::size_type end = query.find(L' ', at);
        if (end == std::wstring::npos)
            end = query.size();
        words.push_back(query.substr(at, end - at));
        at = end + 1;
    }
    m_matches.clear();
    for (unsigned i = 0; i < m_entries.size() && !words.empty(); ++i) {
        const Entry& entry = m_entries[i];
        if (m_choice.disabled(entry.row->option))
            continue;
        Match match;
        match.entry = i;
        if (entry.row->option == number) {
            match.rank = 0;
        } else {
            bool all = true;
            for (unsigned w = 0; w < words.size(); ++w)
                all = all && entry.sought.find(words[w]) != std::wstring::npos;
            if (!all)
                continue;
            const std::wstring name = optionSearchText(entry.name, page);
            const std::wstring::size_type place = name.find(query);
            if (name == query)
                match.rank = 1;
            else if (place != std::wstring::npos)
                match.rank = place == 0 ? 2 : 3;
            else if (optionSearchText(entry.hint, page).find(query) != std::wstring::npos)
                match.rank = 4;
            else if (optionSearchText(entry.text, page).find(query) != std::wstring::npos)
                match.rank = 5;
            else
                match.rank = 6;
        }
        m_matches.push_back(match);
    }
    std::sort(m_matches.begin(), m_matches.end());
    m_match = m_matches.empty() ? -1 : 0;
    m_first = 0;
    m_pulsing = -1;
}

void OptionsWindow::choose(int match)
{
    if (m_matches.empty())
        return;
    m_match = max(0, min(int(m_matches.size()) - 1, match));
    m_first = max(m_match - Shown + 1, min(m_first, m_match));
    refresh();
}

// Shows the option on its page, with a frame that grows and shrinks twice.
void OptionsWindow::takeResult()
{
    if (m_match < 0)
        return;
    const int entry = m_matches[m_match].entry;
    clearSearch();
    show(m_entries[entry].row->page);
    m_pulsing = entry;
    m_pulseStep = 0;
    m_pulseStart = GetTickCount();
    m_told = status(m_entries[entry]);
    refresh();
}

// The check boxes of the page. The rows that exclude each other stay.
void OptionsWindow::setAll(bool on)
{
    if (m_page < 0)
        return;
    for (int group = 0; group < Groups; ++group)
        for (unsigned i = 0; i < m_groups[m_page][group].size(); ++i) {
            const Entry& entry = m_entries[m_groups[m_page][group][i]];
            if (entry.choice < 0)
                setOn(entry, on);
        }
    m_choice.updateControls();
}

void OptionsWindow::restore()
{
    if (m_page >= 0)
        m_choice.restoreDefaults();
}

// 4 bytes for each of the 1000 options, as WoG stores them.
void OptionsWindow::file(bool save)
{
    FileQuestion question;
    question.title = setupText(save ? 128 : 129);
    question.description = setupText(save ? 130 : 131);
    // 0x779337, 0x777A2C and 0x777BAD. Keep the last setup file with
    // the profile whose choices it holds, including a manual installation.
    const char section[] = "WoGification", folderKey[] = "Options_File_Path", nameKey[] = "Options_File_Name";
    const char* const base = profileDirectory() ? profileDirectory() : ".";
    const std::string ini = std::string(base) + "\\wog.ini";
    char folder[MAX_PATH], name[MAX_PATH];
    GetPrivateProfileStringA(section, folderKey, base, folder, sizeof(folder), ini.c_str());
    GetPrivateProfileStringA(section, nameKey, "WoGSetupEx.dat", name, sizeof(name), ini.c_str());
    question.folder = *folder ? folder : base;
    question.name = *name ? name : "WoGSetupEx.dat";
    // 0x7786dd. When the previous file is missing, WoG starts over
    // in the default folder even if the old directory still exists.
    const std::string last = question.folder + (question.folder[question.folder.size() - 1] == '\\' ? "" : "\\") +
                             question.name;
    if (GetFileAttributesA(last.c_str()) == (DWORD)-1) {
        question.folder = base;
        question.name = "WoGSetupEx.dat";
    }
    question.extension = "dat";
    std::string path, data;
    if (m_page < 0) {
        clearSearch();
        show(0);
    }
    if (!askFile(question, path))
        return;
    if (save) {
        data.assign(reinterpret_cast<const char*>(m_choice.options()), OptionCount * sizeof(int));
        if (!replaceFile(path.c_str(), data)) {
            NormalDialog(setupText(125).c_str(), NORMAL_DIALOG_DEFAULT);
            return;
        }
    } else {
        if (!readFile(path.c_str(), data) || !m_choice.importOptions(data)) {
            NormalDialog(setupText(126).c_str(), NORMAL_DIALOG_DEFAULT);
            return;
        }
        m_choice.updateControls();
    }
    if (!WritePrivateProfileStringA(section, folderKey, question.folder.c_str(), ini.c_str()) ||
        !WritePrivateProfileStringA(section, nameKey, question.name.c_str(), ini.c_str()))
        report(("Cannot remember the WoG setup file in " + ini).c_str());
}

void OptionsWindow::act(int action, int value)
{
    switch (action) {
    case Intro: explain(action, value); return;
    case OpenPage:
        clearSearch();
        show(value);
        return;
    case Option:
        // During a game the rows go down and stay as they are.
        if (m_editable && m_entries[value].row->editable() && !m_choice.disabled(m_entries[value].row->option)) {
            setOn(m_entries[value], m_entries[value].choice >= 0 || !isOn(m_entries[value]));
            m_choice.updateControls(m_entries[value].row->option);
        }
        break;
    case Result:
        m_match = value;
        takeResult();
        return;
    case CheckAll: if (m_editable) setAll(true); break;
    case ClearAll: if (m_editable) setAll(false); break;
    case Restore: if (m_editable) restore(); break;
    case LoadFile: if (m_editable) file(false); break;
    case SaveFile: file(true); break;
    case Accept: leave(1); return;
    default: return;
    }
    refresh();
}

void OptionsWindow::explain(int action, int value)
{
    switch (action) {
    case Intro: showPopupText(modText("wog_options.main.popup")); break;
    case OpenPage: showPopupText(modText(groupPlace(value, -1) + "popup")); break;
    case Heading: showPopupText(modText(groupPlace(m_page, value) + "popup")); break;
    case Option: showPopupText(popup(m_entries[value])); break;
    case Result: showPopupText(popup(m_entries[m_matches[value].entry])); break;
    }
}

bool OptionsWindow::typed(int code, int modifiers)
{
    if (code == KEYCODE_F && (modifiers & MESSAGE_MODIFIER_CONTROL_KEYS)) {
        SetFocus(FieldId);
        refresh();
        return true;
    }
    if (m_query.empty())
        return false;
    switch (code) {
    case KEYCODE_UP:
    case KEYCODE_DOWN:
        // A key that is held moves at most ten times a second.
        if (GetTickCount() - m_stepped >= 100) {
            m_stepped = GetTickCount();
            choose(m_match + (code == KEYCODE_UP ? -1 : 1));
        }
        break;
    case KEYCODE_PAGE_UP: choose(m_match - Shown); break;
    case KEYCODE_PAGE_DOWN: choose(m_match + Shown); break;
    case KEYCODE_ENTER: takeResult(); break;
    case KEYCODE_ESCAPE:
        // 0x100174C5, 0x10016850. Esc replaces the result widgets
        // immediately, but the edit box alone is redrawn on this key.
        clearSearch();
        rebuild();
        paint(m_parts[m_fieldBack], false);
        m_pageDirty = true;
        break;
    default: return false;
    }
    return true;
}

void OptionsWindow::clicked(int px, int py)
{
    if (px >= 42 && py >= 535 && px < 293 && py < 552 && !m_field->focus) {
        SetFocus(FieldId);
        refresh();
    }
}

void OptionsWindow::turned(int steps)
{
    if (!m_query.empty())
        choose(m_match - (steps > 0 ? 1 : -1));
}

void OptionsWindow::waited()
{
    if (m_pageDirty) {
        m_pageDirty = false;
        DrawWindow(true);
    }
    if (m_pulsing < 0)
        return;
    const int step = (GetTickCount() - m_pulseStart) / 30;
    if (step == m_pulseStep)
        return;
    if (step >= 48)
        m_pulsing = -1;
    else
        m_pulseStep = step;
    refresh();
}

void OptionsWindow::told(const message& msg)
{
    if (msg.codeY != FieldId || msg.codeX != widget::WIDGET_SELECT || m_query == m_field->GetText())
        return;
    m_query = m_field->GetText();
    search();
    refresh();
}
}

const char* wogOptionsName()
{
    return ruleProfile() ? "Active rules" : modText("wnd.dlg_wog_options.bttn_name");
}

std::string ruleBookText(unsigned& count)
{
    count = 0;
    const Rules::Api* api = Rules::catalogue();
    if (!api)
        return "";
    std::string text;
    bool training = false, bank = false;
    for (unsigned k = 0; k < api->triggerCount; ++k) {
        const Rules::Source source = api->triggers[k].source;
        training |= source == Rules::Training;
        bank |= source == Rules::Market || source == Rules::Project;
    }
    if (training)
        text += "{Training}  Click the experience icon on a hero's sheet.\n";
    if (bank)
        text += "{Marketplace}  Click the gold income in a town with a Marketplace.\n";
    const std::vector<ScriptHead>& heads = scriptHeads();
    for (unsigned i = 0; i < heads.size(); ++i) {
        const ScriptHead& h = heads[i];
        if (api->setting(api->session, h.name.c_str()) < 0)
            continue;
        ++count;
        std::string name = h.name;
        for (unsigned j = 0; j < name.size(); ++j) {
            if (name[j] == '_')
                name[j] = ' ';
            else if ((!j || name[j-1] == ' ') && name[j] >= 'a' && name[j] <= 'z')
                name[j] = char(name[j] - 'a' + 'A');
        }
        if (!text.empty())
            text += "\n";
        text += "{" + name + "}\n" + featureDescription(h.feature) + "\n";
    }
    return count ? text : "This profile has no active rules.";
}

// +------------------------------------------+
// |             Active rules                 |
// |   Training  Click ...                ^   |
// |   Marketplace  Click ...             #   |
// |                                      |   |
// |   Rule name                          |   |
// |   What the player can do             v   |
// |   Selection guidance             [OK]    |
// +------------------------------------------+
class RuleBook : public FrameWindow {
public:
    RuleBook(const std::string& text, unsigned count) : FrameWindow(-1, -1, 608, 504)
    {
        frame(0, false);
        char title[80];
        sprintf(title, "%s  (%u)", running() ? "Rules of this scenario" : "Active rules", count);
        append(new textWidget(30, 22, 548, 32, title, "bigfont.fnt", font::HEADING, 1,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        append(new type_text_scroller(text.c_str(), 36, 68, 536, 350, "medfont.fnt", font::PRIMARY, slider::BROWN));
        const char* help = running() ? "These rules stay with this save." :
            "Choose rules in the launcher before starting a new game.";
        append(new textWidget(36, 444, 440, 32, help, "smalfont.fnt", font::PRIMARY, 2, font::VERT_CENTER_JUSTIFIED));
        okay(504, 444, DIALOG_RETURN_ACCEPT, "iOKAY.def", KEYCODE_ESCAPE);
        static_cast<button*>(GetWidget(DIALOG_RETURN_ACCEPT))->set_hotkey(KEYCODE_ENTER);
    }
    void run() { show(); }
};

void wogOptions()
{
    if (ruleProfile()) {
        unsigned count;
        const std::string text = ruleBookText(count);
        VideoPause();
        RuleBook(text, count).run();
        VideoResume();
        return;
    }
    ScriptChoice choice;
    std::string error;
    const bool playing = running();
    if (!ScriptChoice::known()) {
        NormalDialog("The scripts of this version do not say which of WoG's options they stand for. "
                     "Choose them in the launcher.", NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (playing) {
        if (!choice.loadCurrent()) {
            NormalDialog("Cannot read the options of this scenario.", NORMAL_DIALOG_DEFAULT);
            return;
        }
    } else if (!choice.load(error)) {
        NormalDialog(error.c_str(), NORMAL_DIALOG_DEFAULT);
        return;
    }
    choice.updateControls();
    VideoPause();
    OptionsWindow(choice, !playing).run();
    VideoResume();
    if (!playing && !choice.save(error))
        NormalDialog(error.c_str(), NORMAL_DIALOG_DEFAULT);
}
}
