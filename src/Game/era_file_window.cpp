#include "platform.h"
#include "includes.h"
#include "era.h"
#include "era_language.h"
#include "era_file_window.h"
#include "era_panels.h"
#include "inputmgr.h"

#include <algorithm>
#include <string.h>
#include <vector>

namespace Era {
namespace {

const int BackspaceKey = 0x0e;
const unsigned LeftMiddle = font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const unsigned Centered = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;

struct FileRow {
    std::string name;
    bool folder;
};

bool byName(const FileRow& a, const FileRow& b) { return _stricmp(a.name.c_str(), b.name.c_str()) < 0; }

//   (0,0)
//     +------------------------------+     512 x 520, the picture WOGOPRST
//     |            title             |     (24,20)
//     |         description          |     (28,50)
//     | folder                       |     (32,116)
//     | +--------------------------+ |     (24,140), WOGOLST. 13 rows, one each 19 from
//     | | [] a folder            |^| |     y 144. The folders stand first
//     | | [] a file              |v| |
//     | +--------------------------+ |
//     |        Selected file:        |     (24,390)
//     | [ name                     ] |     (26,420), WOGOTXT
//     |        [ OK ] [ Cancel ]     |     (177,447) and (273,447)
//     |     hint                     |     (48,494), WOGOPHNT
//     +------------------------------+
class FileWindow : public PanelWindow {
    enum { ChooseRow = 1, Accept, Cancel };
    enum { Rows = 13, FirstRow = 144, RowPitch = 19, NameId = 9400, NameLength = 64, DoubleClick = 300 };
    FileQuestion& m_question;
    std::vector<FileRow> m_rows;
    PanelSlider* m_slider;
    PanelField* m_field;
    std::string m_name;
    int m_chosen;
    u32 m_clicked;        // when the chosen row was clicked

    void read();
    void enter(const std::string& folder);
    void open(int row);
    void choose(int row);
    void step(int by);
    bool overList() const
    {
        const Part* part = partUnderMouse();
        return part && part->action == ChooseRow;
    }

protected:
    virtual void build();
    virtual void act(int action, int value);
    virtual void hinted(const std::string& hint) { m_parts.back().text = hint; }
    virtual bool typed(int code, int modifiers);
    virtual void turned(int steps);
    virtual void clicked(int px, int py);
    virtual void told(const message& msg);

public:
    FileWindow(FileQuestion& question);
    std::string path() const;
};

std::string wholeFolder(const std::string& folder)
{
    char whole[MAX_PATH], *name;
    const DWORD size = GetFullPathNameA(folder.empty() ? "." : folder.c_str(), sizeof(whole), whole, &name);
    std::string result = size && size < sizeof(whole) ? whole : folder.c_str();
    while (result.size() > 3 && result[result.size() - 1] == '\\')
        result.erase(result.size() - 1);
    return result;
}

FileWindow::FileWindow(FileQuestion& question)
    : PanelWindow(-1, -1, 512, 520, true, Bare), m_question(question), m_chosen(0), m_clicked(0)
{
    append(m_slider = new PanelSlider(*this, 1, false));
    m_slider->dress("wogoscr.def", "wogoscv.pcx");
    append(m_field = new PanelField(26, 420, 460, 16, NameLength, font::PRIMARY, NameId));
    m_question.folder = wholeFolder(m_question.folder);
    read();
    m_name = m_question.name;
    if (m_name.empty() && !m_rows.empty())
        m_name = m_rows[0].name;
    m_field->SetText(m_name.c_str());
    ready();
}

void FileWindow::read()
{
    std::vector<FileRow> files;
    m_rows.clear();
    const std::string folder = m_question.folder + (m_question.folder.size() > 3 ? "\\" : "");
    WIN32_FIND_DATAA found;
    FileRow row;
    for (int pass = 0; pass < 2; ++pass) {
        row.folder = pass == 0;
        HANDLE search = FindFirstFileA((folder + (row.folder ? std::string("*") : "*." + m_question.extension)).c_str(), &found);
        if (search == INVALID_HANDLE_VALUE)
            continue;
        do {
            row.name = found.cFileName;
            const bool isFolder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (isFolder == row.folder && row.name != "." && row.name != "..")
                (row.folder ? m_rows : files).push_back(row);
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    std::sort(m_rows.begin(), m_rows.end(), byName);
    std::sort(files.begin(), files.end(), byName);
    if (m_question.folder.size() > 3) {
        row.name = "..";
        row.folder = true;
        m_rows.insert(m_rows.begin(), row);
    }
    for (unsigned i = 0; i < files.size(); ++i)
        m_rows.push_back(files[i]);
    m_chosen = 0;
    m_clicked = 0;
    m_slider->put(0);
}

void FileWindow::enter(const std::string& folder)
{
    m_question.folder = wholeFolder(folder);
    read();
    choose(0);
}

void FileWindow::choose(int row)
{
    if (row < 0 || row >= int(m_rows.size()))
        return;
    m_chosen = row;
    m_name = m_rows[row].name;
    m_field->SetText(m_name.c_str());
    m_field->displayOffset = 0;
    refresh();
}

// Opens a folder. A file is taken.
void FileWindow::open(int row)
{
    if (row < 0 || row >= int(m_rows.size()))
        return;
    if (m_rows[row].folder)
        enter(m_question.folder + "\\" + m_rows[row].name);
    else
        act(Accept, 0);
}

void FileWindow::build()
{
    const int count = m_rows.size();
    plate(0, 0, width, height, "wogoprst.pcx");
    label(24, 20, 464, 26, m_question.title, dialogFont(MediumFont), font::PRIMARY_DIM, Centered);
    label(28, 50, 456, 66, m_question.description, dialogFont(SmallFont), font::PRIMARY, Centered);
    label(32, 116, 448, 24, m_question.folder, dialogFont(SmallFont), font::PRIMARY, LeftMiddle);
    plate(24, 140, 464, 254, "wogolst.pcx");
    m_slider->place(470, 142, 250, count, Rows);
    for (int i = 0; i < Rows && m_slider->currentState + i < count; ++i) {
        const int row = m_slider->currentState + i, y = FirstRow + i * RowPitch;
        icon(29, y + 1, "wndfolder.def", m_rows[row].name == ".." ? 0 : m_rows[row].folder ? 1 : 2);
        label(49, y, 420, 18, m_rows[row].name, dialogFont(SmallFont), font::PRIMARY, LeftMiddle);
        if (row == m_chosen)
            outline(27, y, 440, 18);
        label(27, y, 440, 18, "", dialogFont(SmallFont), font::PRIMARY).does(ChooseRow, row).atOnce = true;
    }
    label(24, 390, 464, 30, dialogText(96, "Selected file:"), dialogFont(MediumFont), font::PRIMARY_DIM, Centered);
    plate(26, 420, 460, 16, "wogotxt.pcx");
    Part& ok = pressable(177, 447, 64, 30, "wogobtn.def", "", dialogFont(SmallFont), font::PRIMARY);
    ok.does(Accept).says(dialogText(10, "Yes")).key(KEYCODE_ENTER);
    ok.useless = m_name.empty();
    Part& cancel = pressable(273, 447, 64, 30, "wogobtn.def", "", dialogFont(SmallFont), font::PRIMARY);
    cancel.does(Cancel).says(dialogText(11, "Cancel")).key(KEYCODE_ESCAPE);
    cancel.frame = 3;
    cancel.down = 4;
    cancel.dim = 5;
    plate(48, 494, 416, 18, "wogophnt.pcx");
    label(48, 494, 416, 18, "", dialogFont(SmallFont), font::PRIMARY, Centered);      // hinted() writes it
}

void FileWindow::act(int action, int value)
{
    switch (action) {
    case ChooseRow: {
        const bool again = value == m_chosen && m_clicked && GetTickCount() - m_clicked < DoubleClick;
        m_clicked = 0;
        if (again) {
            open(value);
        } else {
            choose(value);
            m_clicked = GetTickCount();
        }
        break;
    }
    case Accept:
        if (!m_name.empty())
            leave(1);
        break;
    case Cancel:
        leave(0);
        break;
    }
}

void FileWindow::step(int by)
{
    const int row = m_chosen + by;
    if (row < 0 || row >= int(m_rows.size()))
        return;
    if (row < m_slider->currentState)
        m_slider->put(row);
    else if (row >= m_slider->currentState + Rows)
        m_slider->put(row - Rows + 1);
    choose(row);
}

// The keys belong to the list while the mouse is over it, else to the name.
bool FileWindow::typed(int code, int)
{
    if (!overList())
        return false;
    switch (code) {
    case BackspaceKey:
    case KEYCODE_LEFT:
        if (!m_rows.empty() && m_rows[0].name == "..")
            open(0);
        break;
    case KEYCODE_ENTER:
    case KEYCODE_RIGHT:
        if (m_chosen >= int(m_rows.size()) || !m_rows[m_chosen].folder)
            return false;
        open(m_chosen);
        break;
    case KEYCODE_UP: step(-1); break;
    case KEYCODE_DOWN: step(1); break;
    case KEYCODE_HOME: enter("."); break;
    default: return false;
    }
    return true;
}

void FileWindow::turned(int steps)
{
    m_slider->put(m_slider->currentState - steps);
    refresh();
}

void FileWindow::clicked(int px, int py)
{
    const bool field = px >= 26 && py >= 420 && px < 486 && py < 436;
    if (field != m_field->focus)
        SetFocus(field ? int(NameId) : int(NO_WIDGET_ID));
}

void FileWindow::told(const message& msg)
{
    if (msg.codeY != NameId || msg.codeX != widget::WIDGET_SELECT || m_name == m_field->GetText())
        return;
    m_name = m_field->GetText();
    refresh();
}

// The part of the name before its last point, with the extension of the question.
std::string FileWindow::path() const
{
    std::string name = m_name.substr(0, m_name.rfind('.'));
    return m_question.folder + (m_question.folder.size() > 3 ? "\\" : "") + name + "." + m_question.extension;
}
}

bool askFile(FileQuestion& question, std::string& path)
{
    FileWindow window(question);
    if (window.run() != 1)
        return false;
    path = window.path();
    question.name = path.substr(path.rfind('\\') + 1);
    return true;
}
}
