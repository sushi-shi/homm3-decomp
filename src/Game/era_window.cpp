#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "border.h"
#include "button.h"
#include "iconwdgt.h"
#include "textwdgt.h"
#include "textntry.h"
#include "textscroller.h"
#include "palette.h"
#include "window.h"
#include "dialogbox.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "textresource.h"
#include "bitmap816.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "sample.h"
#include "soundmgr.h"
#include "text.h"
#include "winmgr.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "viewarmywindow.h"
#include "inputmgr.h"
#include "artifact.h"
#include "spelldefs.h"
#include "sskilltraits.h"
#include "creaturetype.h"
#include "objnames.h"
#include "era_creatures.h"
#include "era.h"
#include "remote.h"
#include "modpicture.h"
#include "era_dialog.h"
#include "era_language.h"
#include "era_profile.h"
#include "era_window.h"
#include "era_frame.h"
#include "bridge.h"

#include <map>
#include <memory>
#include <string.h>
#include <stdlib.h>

namespace Era {
namespace {
// Identifiers the original windows give their own widgets.
enum { FrameId = 100000, RowMark = 34, RowText = 10, RowFrame = 22, ButtonBase = 15,
       ButtonText = 19, ButtonMark = 25, FieldId = 256, HintBar = 115, PictureId = 10,
       FileWidth = 400, FileHeight = 100 };

}

void clickSound()
{
    if (!button::click_sample)
        return;
    const int saved = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    button::click_sample->memSample.memVolume = BUTTON_CLICK_VOLUME;
    button::click_sample->memSample.memLooping = MILES_PLAY_ONCE;
    button::click_sample->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
    gpSoundManager->MemorySample(button::click_sample);
    gpSoundManager->m_playSounds = saved;
}

bool havePicture(const char* window, const char* name, bool sprite)
{
    if (*name && (sprite ? ResourceManager::PointToSpriteResource(name) != NULL
                         : ResourceManager::GetModPicture(name) || ResourceManager::PointToBitmapResource(name) ||
                               ResourceManager::GetFilePicture(name, FileWidth, FileHeight)))
        return true;
    // The line under the mage guild (HD_kRes4.pcx) comes with the HD mod only.
    if (strncmp(name, "HD_", 3) == 0)
        return false;
    char line[160];
    _snprintf(line, sizeof(line) - 1, "Window %s: the picture %s is missing", window, name);
    line[sizeof(line) - 1] = 0;
    report(line);
    return false;
}

namespace {
int localColor()
{
    return gpGame->GetLocalPlayerGamePos();
}

// ------------------------------------------------------- rows with a mark, IF:G

// +------------------------------+
// |           caption            |
// | +--------------------------+ |
// | |(o) first row             | |   27 pixels for each row
// | +--------------------------+ |
// | |( ) second row            | |
// |            [ OK ]            |
// +------------------------------+
class RowsWindow : public FrameWindow {
    enum { RowHeight = 27 };
    BoxResult& m_result;
    int m_count;
    bool m_radio;

    static int widthFor(const Box& box)
    {
        font* face = ResourceManager::GetFont("smalfont.fnt");
        int widest = 415;
        for (int i = 0; i < box.count; ++i)
            widest = max(widest, face->LongestLineWidth(box.rows[i]));
        ResourceManager::Dispose(face);
        return min(widest + 22, 760);
    }

    void draw(int row)
    {
        const char* sheet = m_radio ? "radiobttn.def" : "checkbox.def";
        const int mark = m_result.marks[row] ? 2 : 0;
        append(new button(22, 80 + row * RowHeight, width - 44, 18, RowMark + row, sheet, mark, mark + 1));
    }

public:
    RowsWindow(const Box& box, BoxResult& result)
        : FrameWindow(-1, -1, widthFor(box), 134 + RowHeight * box.count), m_result(result),
          m_count(box.count), m_radio(box.kind == BoxRadio)
    {
        int i;
        for (i = 0; i < m_count; ++i)
            result.marks[i] = m_radio ? box.start == i : box.marks[i];
        frame(localColor(), false);
        okay(width / 2 - 32, height - 52, 1, "iOkay.def", KEYCODE_ENTER);
        append(new textWidget(20, 20, width - 40, 56, box.text, "medfont.fnt", font::HEADING, 3,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        for (i = 0; i < m_count; ++i) {
            const int top = 76 + i * RowHeight;
            outline(18, top, width - 36, 24, RowFrame + i, dull());
            append(new textWidget(44, top + 4, width - 66, 16, box.rows[i], "smalfont.fnt", font::PRIMARY,
                                  RowText + i, font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
            draw(i);
        }
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT)
            return MESSAGE_DISPATCH_CONSUME;
        if (msg.codeY == 1)
            return finish(msg, DIALOG_RETURN_OK);
        const int row = msg.codeY - RowMark;
        if (unsigned(row) >= unsigned(m_count))
            return MESSAGE_DISPATCH_CONSUME;
        int i;
        for (i = 0; i < m_count; ++i) {
            if (m_radio)
                m_result.marks[i] = i == row;
            else if (i == row)
                m_result.marks[i] = !m_result.marks[i];
            static_cast<button*>(GetWidget(RowMark + i))->SetFrames(m_result.marks[i] ? 2 : 0,
                                                                  m_result.marks[i] ? 3 : 1);
        }
        DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }

    void run() { show(); }
};

// A picture that is a file of its own. The original shows it in 16 bits.
class FilePicture : public bitmapBorder {
    const ModPicture& m_picture;

public:
    FilePicture(int left, int top, int id, const ModPicture& picture)
        : bitmapBorder(left, top, picture.width, picture.height, id, static_cast<const char*>(NULL), BITMAP_BORDER),
          m_picture(picture) {}
    virtual void Draw() const
    {
        m_picture.Draw(gpWindowManager->screenBitmap, parentWindow->x + x, parentWindow->y + y);
    }
};

// ----------------------------------------------- a line of text and buttons, IF:D

// +------------------------------------+
// |               text                 |
// |          picture  picture          |
// |      title            title        |
// |   [__________]      [ button ]     |
// |                     [ button ]     |
// |          [ OK ]  [Cancel]          |
// |hint                                |
// +------------------------------------+
class LineWindow : public FrameWindow {
    int m_chosen;
    int m_buttons;
    textEntryWidget* m_field;

    static int textHeight(const Box& box)
    {
        if (!*box.text)
            return 0;
        font* face = ResourceManager::GetFont("medfont.fnt");
        const int lines = face->LineLength(box.text, Width - 40);
        ResourceManager::Dispose(face);
        return lines * 16 + 15;
    }

    // Buttons and the words above them stand beside the line or in its place.
    static bool hasButtons(const Box& box) { return *box.caption || box.count; }

    static int fullHeight(const Box& box)
    {
        int size = 120 + textHeight(box);
        if (*box.title)
            size += 16 + 26;
        else if (hasButtons(box))
            size += 16;
        if (*box.images[0])
            size += FileHeight;
        size += 27 * box.count;
        if (*box.title && box.count > 1)
            size -= 32;
        return size;
    }

    static int heightFor(const Box& box) { return min(fullHeight(box), int(Highest)); }

    void pictures(const Box& box, int top)
    {
        int count = 0;
        while (count < BoxImages && *box.images[count])
            ++count;
        for (int i = 0; i < count; ++i) {
            if (!havePicture("with a line of text", box.images[i], false))
                continue;
            const int middle = Width / (count + 1) * (i + 1);
            m_hints[i] = box.hints[i];
            const ModPicture* file = ResourceManager::GetFilePicture(box.images[i], FileWidth / count, FileHeight);
            if (file) {
                append(new FilePicture(middle - file->width / 2, top + 50 - file->height / 2, PictureId + i, *file));
                continue;
            }
            Bitmap816* image = ResourceManager::GetBitmap816(box.images[i]);
            const int w = image->GetWidth();
            const int h = image->GetHeight();
            ResourceManager::Dispose(image);
            append(new bitmapBorder(middle - w / 2, top + 50 - h / 2, w, h, PictureId + i, box.images[i],
                                    widget::BITMAP_BORDER));
        }
    }

    void hint(const char* text)
    {
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, HintBar, reinterpret_cast<int>(text));
        DrawWindow(true, HintBar, HintBar);
    }

    enum { Width = 540, Highest = 580, BoxImages = 4 };
    std::string m_title;
    std::string m_hints[BoxImages];

public:

    LineWindow(const Box& box)
        : FrameWindow(-1, -1, Width, heightFor(box)), m_chosen(0), m_buttons(box.count), m_field(NULL),
          m_title(box.title)
    {
        const bool both = *box.title && hasButtons(box);
        const unsigned middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
        // A window that would be too high loses the space from its text.
        const int text = textHeight(box) - max(0, fullHeight(box) - int(Highest));
        const int imageHeight = *box.images[0] ? int(FileHeight) : 0;
        const int row = 30 + text + imageHeight;

        frame(localColor(), true);
        if (*box.text)
            append(new textWidget(24, 20, Width - 48, text, box.text, "medfont.fnt", font::PRIMARY, 4, middle));
        pictures(box, 24 + text);
        if (*box.title) {
            const int left = both ? 36 : 24;
            const int span = both ? Width / 2 - 48 : Width - 48;
            append(new textWidget(left, row, span, 16, box.title, "medfont.fnt", font::HEADING, 5, middle));
            const int fieldWidth = span > 250 ? 220 : span;
            const int fieldLeft = span > 250 ? Width / 2 - 110 : left;
            outline(fieldLeft, row + 26, fieldWidth + 1, 20, 8, dull());
            m_field = new textEntryWidget(fieldLeft + 2, row + 27, fieldWidth - 2, 18, 64, box.line, "medfont.fnt",
                                          font::PRIMARY, font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                                          "WoGTextEdit.pcx", 0, FieldId, 0, textEntryWidget::READ_TYPE_INSET, 0, 0);
            append(m_field);
        }
        if (hasButtons(box)) {
            const int left = both ? Width / 2 + 12 : 24;
            const int span = both ? Width / 2 - 48 : Width - 48;
            append(new textWidget(left, row, span, 16, box.caption, "medfont.fnt", font::HEADING, 6, middle));
            for (int i = 0; i < box.count; ++i) {
                const int top = row + 26 + 25 * i;
                append(new bitmapBackedTextWidget(left + 1, top + 1, span - 2, 20, box.rows[i], "smalfont.fnt",
                                                  "AdRollvr.pcx", font::PRIMARY, ButtonText + i, middle,
                                                  widget::TEXT_WIDGET));
                outline(left - 1, top - 1, span + 2, 23, ButtonMark + i, yellow());
                GetWidget(ButtonMark + i)->set_visible(false);
                outline(left, top, span, 21, ButtonBase + i, dull());
            }
        }
        int center = Width / 2;
        if (box.cancel && (*box.title || hasButtons(box))) {
            okay(center + 17, height - 73, DIALOG_RETURN_CANCEL, "iCancel.def", KEYCODE_ESCAPE);
            center -= 47;
        }
        okay(center - 32, height - 73, DIALOG_RETURN_OK, "iOkay.def", KEYCODE_ENTER);
        if (box.count)
            GetWidget(DIALOG_RETURN_OK)->enable(false);
        append(new bitmapBackedTextWidget(8, height - 26, Width - 16, 18, "", "smalfont.fnt", "AdRollvr.pcx",
                                          font::PRIMARY, HintBar, middle, widget::TEXT_WIDGET));
        if (m_field) {
            SetFocus(FieldId);
            m_field->SetAutoDraw(true);
        }
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_MOUSE_MOVE) {
            const int item = findWidget(msg.mouseX, msg.mouseY);
            const int picture = item - PictureId;
            if (item != NO_WIDGET_ID)
                hint(item == FieldId ? m_title.c_str()
                     : unsigned(picture) < BoxImages ? m_hints[picture].c_str() : "");
            return MESSAGE_DISPATCH_CONSUME;
        }
        if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT)
            return MESSAGE_DISPATCH_CONSUME;
        if (msg.codeY == DIALOG_RETURN_OK || msg.codeY == DIALOG_RETURN_CANCEL)
            return finish(msg, msg.codeY);
        const int row = msg.codeY - ButtonBase;
        if (unsigned(row) >= unsigned(m_buttons))
            return MESSAGE_DISPATCH_CONSUME;
        m_chosen = row + 1;
        for (int i = 0; i < m_buttons; ++i) {
            GetWidget(ButtonMark + i)->set_visible(i == row);
            static_cast<textWidget*>(GetWidget(ButtonText + i))->SetColor(i == row ? font::HEADING : font::PRIMARY);
        }
        GetWidget(DIALOG_RETURN_OK)->enable(true);
        DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }

    // Cancel gives -1, a plain OK 5 and OK with a chosen button its number.
    int run(BoxResult& result)
    {
        show();
        if (m_field) {
            strncpy(result.line, m_field->GetText(), sizeof(result.line) - 1);
            result.line[sizeof(result.line) - 1] = 0;
        }
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
            return -1;
        return m_chosen ? m_chosen : 5;
    }
};

// ------------------------------------------------------ one picture, IF:B and IF:P

// +------------+
// | +--------+ |
// | |picture | |
// | +--------+ |
// |   [ OK ]   |
// +------------+
class PictureWindow : public FrameWindow {
    static int side(const char* name, bool high)
    {
        if (const ModPicture* picture = ResourceManager::GetModPicture(name))
            return high ? picture->height : picture->width;
        Bitmap816* image = ResourceManager::GetBitmap816(name);
        const int size = high ? image->GetHeight() : image->GetWidth();
        ResourceManager::Dispose(image);
        return size;
    }

public:
    PictureWindow(const char* name)
        : FrameWindow(-1, -1, side(name, false) + 30, side(name, true) + 70)
    {
        frame(localColor(), false);
        append(new PictureItem(15, 16, width - 30, height - 70, 2, name, widget::BITMAP_BORDER));
        okay(width / 2 - 32, height - 49, DIALOG_RETURN_OK, "iOkay.def", KEYCODE_ENTER);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT && msg.codeY == DIALOG_RETURN_OK)
            return finish(msg, msg.codeY);
        return MESSAGE_DISPATCH_CONSUME;
    }

    void run() { show(); }
};
}

// ------------------------------------------------- a frame of a .def with a text

// b_MsgBoxAndDef of "wog native dialogs.era".
//
//   +-------------+
//   |   [frame]   |   26 pixels below the edge
//   |    text     |   14 pixels below the frame
//   +-------------+
namespace {
class FramePopup : public FrameWindow {
    // VC6 does not let the inner class see private names.
public:
    enum { Row = 16, Least = 280, Most = 440, Tallest = 220, MostRows = 5 };

    struct Size {
        int width;
        int height;
        int picture;
        Size(const char* def, const std::string& text)
        {
            // 0x1000316F measures with the active font. The actual
            // text widget below keeps medfont2.fnt at 0x100032EE.
            font* face = ResourceManager::GetFont(dialogFont(MediumFont));
            width = int(text.size()) * 6;
            for (int lines = Row; width > 4 * lines; lines *= 2)
                width >>= 1;
            width = max(width, int(Least));
            int rows = face->LineLength(text.c_str(), width);
            if ((rows + 1) * Row > Tallest || rows > MostRows) {
                width = Most;
                rows = face->LineLength(text.c_str(), width);
            }
            ResourceManager::Dispose(face);
            height = max((rows + 1) * Row, 20);
            CSprite* sprite = ResourceManager::GetSprite(def);
            picture = sprite->GetHeight();
            ResourceManager::Dispose(sprite);
        }
    };

private:
    FramePopup(const Size& size, const char* def, int number, const std::string& text)
        : FrameWindow(-1, -1, size.width + 40, size.height + size.picture + 52)
    {
        frame(localColor(), false);
        iconWidget* picture = new iconWidget(0, 26, 0, 0, 1, def, number);
        picture->width = short(picture->GetRealWidth());
        picture->height = short(picture->GetRealHeight());
        picture->x = short(width / 2 - picture->width / 2);
        append(picture);
        append(new textWidget(18, size.picture + 40, width - 36, height - size.picture - 40, text.c_str(),
                              "medfont2.fnt", font::PRIMARY, 2, font::CENTER_JUSTIFIED));
    }

public:
    static void open(const char* def, int number, const std::string& text)
    {
        FramePopup window(Size(def, text), def, number, text);
        gpWindowManager->DoQuickView(&window);
    }
};
}

void showFrame(const char* def, int frame, const std::string& text)
{
    if (havePicture("with a frame", def, true))
        FramePopup::open(def, frame, text);
}

// ------------------------------------------------------ the box with pictures

namespace {
PictureBox* s_pictures;  // the box that is on the screen
int s_firstPicture = -1; // the default choice requested by the script
enum { DoubleClick = 300 };

void mark(PictureBox& box, int& chosen, int id)
{
    chosen = id;
    for (int i = 0; i < box.count; ++i)
        box.window->GetWidget(DIALOG_RETURN_CHOICE_1 + i)
            ->set_visible(DIALOG_RETURN_CHOICE_1 + i == id);
    box.window->GetWidget(DIALOG_RETURN_OK)->enable(true);
}
}

// Y_New_MsgBox_Proc (0x10005220). With two pictures the arrows stop
// at the ends. With more they go around. Tab acts like Right.
int PictureBox::keyChoice(int at, int key) const
{
    if (count < 1)
        return -1;
    if (key >= KEYCODE_1 && key <= KEYCODE_8)
        return key - KEYCODE_1 < count ? key - KEYCODE_1 : -1;
    if (key != KEYCODE_LEFT && key != KEYCODE_RIGHT && key != KEYCODE_TAB)
        return -1;
    const int way = key == KEYCODE_LEFT ? -1 : 1;
    if (at < 0)
        return way > 0 ? (count == 2 ? 1 : 0) : (count == 2 ? 0 : count - 1);
    const int next = at + way;
    if (count == 2 && unsigned(next) >= 2)
        return -1;
    return (next + count) % count;
}

PictureBox* enterPictures(PictureBox& box, int type, int& chosen)
{
    PictureBox* previous = s_pictures;
    const bool choose = type == NORMAL_DIALOG_CHOOSE || type == NORMAL_DIALOG_CHOOSE_OPTIONAL;
    s_pictures = choose && box.count && plugins() ? &box : NULL;
    if (s_pictures && unsigned(s_firstPicture) < unsigned(box.count))
        mark(box, chosen, DIALOG_RETURN_CHOICE_1 + s_firstPicture);
    s_firstPicture = -1;
    return previous;
}

void leavePictures(PictureBox* previous)
{
    s_pictures = previous;
}

// Zero when the game's own handler has to look at the message.
int pictureInput(message& msg, int& chosen)
{
    if (!s_pictures)
        return 0;
    PictureBox& box = *s_pictures;
    if (msg.id == MESSAGE_KEY_DOWN) {
        const int at = chosen < 0 ? -1 : chosen - DIALOG_RETURN_CHOICE_1;
        const int next = box.keyChoice(at, msg.codeX);
        if (next < 0)
            return 0;
        mark(box, chosen, DIALOG_RETURN_CHOICE_1 + next);
        box.window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.id != MESSAGE_WIDGET || unsigned(msg.codeY - DIALOG_RETURN_CHOICE_1) >= unsigned(box.count))
        return 0;
    if (msg.codeX == widget::WIDGET_DESELECT) {
        mark(box, chosen, msg.codeY);
        box.window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_SELECT) {
        const u32 now = GameTime::Get();
        if (msg.codeY == chosen && now - box.clicked < DoubleClick) {
            // wog native dialogs.era 0x1000563C uses the current button sample.
            clickSound();
            gpWindowManager->dialogReturn = chosen;
            giDialogTimeout = 0;
            msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        box.clicked = now;
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

void beginBox(Box& box, int kind, const char* text)
{
    memset(&box, 0, sizeof(box));
    box.kind = kind;
    box.start = -1;
    for (int i = 0; i < sizeof(box.pictures) / sizeof(box.pictures[0]); ++i)
        box.pictures[i].kind = const_no_resource;
    strncpy(box.text, text, sizeof(box.text) - 1);
}

void boxPicture(Box& box, int kind, int number)
{
    for (int i = 0; i < sizeof(box.pictures) / sizeof(box.pictures[0]); ++i) {
        if (box.pictures[i].kind == const_no_resource) {
            box.pictures[i].kind = kind;
            box.pictures[i].number = number;
            return;
        }
    }
    report("A box has more than eight pictures");
}

// Tweaks.Hook_Dlg_SendMsg (0x473110) saves these events before any widget
// handles them. Hook_Show3PicDlg_PrepareDialogStruct (0x4731CA) uses their
// coordinates. MouseCoords() rounds the screen x down to an even pixel.
static int s_dialogMouseX, s_dialogMouseY;

void rememberDialogMouse(const message& msg)
{
    switch (msg.id) {
    case MESSAGE_LEFT_BUTTON_DOWN:
    case MESSAGE_LEFT_BUTTON_UP:
    case MESSAGE_RIGHT_BUTTON_DOWN:
    case MESSAGE_RIGHT_BUTTON_UP:
    case MESSAGE_WIDGET:
        s_dialogMouseX = msg.mouseX;
        s_dialogMouseY = msg.mouseY;
        break;
    }
}

// ERA 3.9.1 opens a popup around the mouse and keeps it eight pixels inside the
// window below it, or inside the screen over the adventure map. A high one
// starts 65 pixels above the mouse.
//
//    +-- window below ---------+
//    |  8                      |
//    |   +-----------+         |
//    |   |     x     |         |     x = mouse
//    |   +-----------+         |
//    +-------------------------+
static int placed(int mouse, int above, int size, int low, int high, int screen)
{
    int at = mouse - above;
    if (at < low + 8)
        at = low + 8;
    if (at + size > high)
        at = high - (size + 8);
    return low > at ? (screen - size) / 2 : at;
}

void placePopup(TNormalDialogInfo& popup)
{
    // The menu already has ERA's popup hook before any scenario scripts
    // start. Generation Settings and the in-game panels use the same bounds.
    if (popup.iMBType != NORMAL_DIALOG_POPUP ||
        (!running() && (!ResourceManager::ModsOpen() || network())))
        return;
    int left = 0, top = 0, right = SCREEN_WIDTH, bottom = SCREEN_HEIGHT;
    const heroWindow* below = gpWindowManager->TopWindow();
    if (below && !(gpAdvManager && below == gpAdvManager->advWindow)) {
        left = (SCREEN_WIDTH - below->width) / 2;
        top = (SCREEN_HEIGHT - below->height) / 2;
        right = left + below->width;
        bottom = top + below->height;
    }
    popup.x = placed(s_dialogMouseX, popup.width / 2, popup.width, left, right, SCREEN_WIDTH);
    popup.y = placed(s_dialogMouseY, popup.height > 256 ? 65 : popup.height / 2, popup.height, top, bottom, SCREEN_HEIGHT);
}

void placeAtMouse(int width, int height, int& x, int& y)
{
    gpMouseManager->MouseCoords(x, y);
    x = max(0, min(x - width / 2, SCREEN_WIDTH - width));
    y = max(0, min(y - height / 2, SCREEN_HEIGHT - height));
}

// gem_GetRectCenter (gem_functions.erm 65-80) uses CM:A, the click itself.
// Only the Black Market then calls DL_Coords, which also fits the shadow.
void placeObjectPreview(int kind, int width, int height, int& x, int& y)
{
    x = min(max(8, s_dialogMouseX - width / 2), SCREEN_WIDTH - width);
    y = min(max(8, s_dialogMouseY - height / 2), SCREEN_HEIGHT - height);
    if (kind == PreviewMarket) {
        x = max(0, min(x, SCREEN_WIDTH - width - 8));
        y = max(0, min(y, SCREEN_HEIGHT - height - 8));
    }
}

typedef std::map<std::pair<int, int>, std::pair<std::string, std::string> > Words;
static Words s_words;

PictureWords::PictureWords() { s_words.clear(); }
PictureWords::~PictureWords() { s_words.clear(); }
void PictureWords::add(int kind, int number, const char* name, const char* text)
{
    s_words[std::make_pair(kind, number)] = std::make_pair(std::string(name), std::string(text));
}

static bool s_zeros;

const char* pictureName(int kind, int number, const char* name)
{
    if (s_zeros && kind == RES_MONSTER) {
        static std::string s_none;
        s_none = std::string("0 ") + GetArmyName(TCreatureType(number), 0);
        return s_none.c_str();
    }
    Words::const_iterator it = s_words.find(std::make_pair(kind, number));
    return it != s_words.end() ? it->second.first.c_str() : name;
}

const char* pictureText(int kind, int number, const char* text)
{
    Words::const_iterator it = s_words.find(std::make_pair(kind, number));
    return it != s_words.end() && !it->second.second.empty() ? it->second.second.c_str() : text;
}

static int nativeBox(const Box& box, int type)
{
    TNormalDialogInfo info;
    info.dialog_text = expandNames(box.text);
    info.timeout = 0;
    info.x = info.y = DIALOG_CENTER;
    info.width = 256;
    info.height = 128;
    // IF:N has its own copy of the game's function, with the text further right.
    info.text_widget_x = box.wide || type >= NORMAL_DIALOG_CHOOSE ? 25 : 20;
    info.text_widget_y = 30;
    info.iMBType = type;
    info.iSpecial = NORMAL_DIALOG_NO_SPECIAL;
    int count = 0;
    int i;
    for (i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; ++i) {
        info.icons[i].set(const_no_resource, -1);
        if (box.pictures[i].kind == const_no_resource)
            continue;
        s_zeros = box.zeros;
        info.icons[count++].set(EGameResource(box.pictures[i].kind), box.pictures[i].number);
        s_zeros = false;
    }
    CalculateNormalDialogSize(info);
    if (box.pinned)
        placeObjectPreview(PreviewGuards, info.width, info.height, info.x, info.y);
    else if (box.kind == BoxPopup && !box.wide)
        placePopup(info);
    const bool choose = type == NORMAL_DIALOG_CHOOSE || type == NORMAL_DIALOG_CHOOSE_OPTIONAL;
    s_firstPicture = choose ? box.start : -1;
    DoNormalDialog(info);
    s_firstPicture = -1;
    const int answer = gpWindowManager->dialogReturn;
    if (choose)
        return unsigned(answer - DIALOG_RETURN_CHOICE_1) < unsigned(count) ? answer - DIALOG_RETURN_CHOICE_1 + 1 : 0;
    return answer == DIALOG_RETURN_ACCEPT;
}

// A row without a text is not drawn and keeps its number.
void rowsBox(const Box& box, BoxResult& result)
{
    std::auto_ptr<Box> shown(new Box(box));
    int numbers[sizeof(box.rows) / sizeof(box.rows[0])];
    int i;
    shown->count = 0;
    shown->start = -1;
    for (i = 0; i < box.count; ++i) {
        if (!*box.rows[i])
            continue;
        const int row = shown->count++;
        numbers[row] = i;
        strcpy(shown->rows[row], box.rows[i]);
        shown->marks[row] = box.marks[i];
        if (box.start == i)
            shown->start = row;
    }
    // The original opens no window without rows.
    if (!shown->count)
        return;
    BoxResult marked;
    memset(&marked, 0, sizeof(marked));
    RowsWindow window(*shown, marked);
    window.run();
    for (i = shown->count; i-- > 0;)
        if (marked.marks[i]) {
            result.marks[numbers[i]] = true;
            result.reply = numbers[i] + 1;
        }
}

int showBox(const Box& box, BoxResult& result)
{
    memset(&result, 0, sizeof(result));
    switch (box.kind) {
    case BoxMessage:
        result.reply = nativeBox(box, NORMAL_DIALOG_DEFAULT);
        break;
    case BoxQuestion:
        result.reply = nativeBox(box, NORMAL_DIALOG_YESNO);
        break;
    case BoxPopup:
        result.reply = nativeBox(box, NORMAL_DIALOG_POPUP);
        break;
    case BoxCreature: {
        TViewArmyWindow window(TCreatureType(box.pictures[0].number), 119, 32, false);
        window.QuickView();
        break;
    }
    case BoxChoose:
        result.reply = nativeBox(box, NORMAL_DIALOG_CHOOSE);
        break;
    case BoxChooseOrCancel:
        result.reply = nativeBox(box, NORMAL_DIALOG_CHOOSE_OPTIONAL);
        break;
    case BoxRadio:
    case BoxCheck:
        rowsBox(box, result);
        break;
    case BoxLine: {
        LineWindow window(box);
        result.reply = window.run(result);
        break;
    }
    case BoxImage: {
        if (havePicture("with one picture", box.images[0], false)) {
            PictureWindow window(box.images[0]);
            window.run();
        }
        break;
    }
    }
    return result.reply;
}

int showBox(const Box& box)
{
    BoxResult result;
    return showBox(box, result);
}

void showPopup(const char* text, int kind, int number)
{
    Box box;
    beginBox(box, BoxPopup, text);
    boxPicture(box, kind, number);
    showBox(box);
}

void showPopup(const char* text) { showPopup(text, const_no_resource, -1); }

int askRadio(const char* caption, const char* const* rows, int count, int start)
{
    Box box;
    beginBox(box, BoxRadio, caption);
    box.count = min(count, int(sizeof(box.rows) / sizeof(box.rows[0])));
    if (box.count < count)
        report("A window with rows has more than twelve");
    box.start = start;
    for (int i = 0; i < box.count; ++i)
        strncpy(box.rows[i], rows[i], sizeof(box.rows[i]) - 1);
    return showBox(box) - 1;
}

bool askText(const char* text, const char* title, char* line, int capacity, bool cancel)
{
    Box box;
    BoxResult result;
    beginBox(box, BoxLine, text);
    strncpy(box.title, title, sizeof(box.title) - 1);
    box.cancel = cancel;
    const bool answered = showBox(box, result) >= 0;
    strncpy(line, result.line, capacity - 1);
    line[capacity - 1] = 0;
    return answered;
}

int askFlag(const char* text, const int* colors, int count, const char* neutral)
{
    int players[kNumPlayers + 1], n = 0;
    Box box;
    PictureWords words;
    beginBox(box, BoxChooseOrCancel, text);
    box.wide = true;
    if (neutral) {
        words.add(RES_COLOR, kNumPlayers, neutral);
        boxPicture(box, RES_COLOR, kNumPlayers);
        players[n++] = -1;
    }
    for (int i = 0; i < count && n < kNumPlayers; ++i) {
        boxPicture(box, RES_COLOR, colors[i]);
        players[n++] = colors[i];
    }
    const int answer = showBox(box);
    return answer > 0 ? players[answer - 1] : -2;
}

int askPlayer(const char* text, int me, int which)
{
    int colors[kNumPlayers], n = 0;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (i == me || gpGame->playerDead[i])
            continue;
        const bool friendly = gpGame->sMapHeader.teamInfo[i] == gpGame->sMapHeader.teamInfo[me];
        if (which && friendly != (which == FriendlyFlags))
            continue;
        colors[n++] = i;
    }
    const int answer = askFlag(text, colors, n, NULL);
    return answer >= 0 ? answer : me;
}

// ------------------------------------------------------------ colours in a text

std::string colorTags(const char* text)
{
    // The order of font.cpp.
    static const char* const names[] = {
        "red", "gold", "limegreen", "dodgerblue", "orange", "white", "cyan", "lime", "d6d6d6", "green",
        "goldenrod", "c9c9c9", "grey", "violet", "f20202", "yellow", "blue", "darkgrey", "dffffd",
        "r", "g", "mediumpurple", "maroon", "chartreuse", "purple", "lightgreen"};
    std::string result;
    for (const char* at = text; *at; ++at) {
        const char* end = at[0] == '{' && at[1] == '~' ? strchr(at, '}') : NULL;
        if (!end) {
            result += *at;
            continue;
        }
        static const char* const shorts[][2] = {
            {"o", "orange"}, {"w", "white"}, {"a", "cyan"}, {"aqua", "cyan"}, {"gray", "grey"}, {"y", "yellow"},
            {"b", "blue"}, {"darkgray", "darkgrey"}, {"p", "purple"}};
        std::string name(at + 2, end);
        at = end;
        for (int i = 0; i < sizeof(shorts) / sizeof(shorts[0]); ++i)
            if (!_stricmp(shorts[i][0], name.c_str()))
                name = shorts[i][1];
        if (name.empty()) {
            result += '\x1f';
            continue;
        }
        // An alignment is no colour. It holds for the lines that begin before its end.
        if (!strncmp(name.c_str(), "text align=", 11)) {
            const char* const side = name.c_str() + 11;
            const int place = !strcmp(side, "center") ? 1 : !strcmp(side, "right") ? 2 : 0;
            if (!place && strcmp(side, "left"))
                report(("A text has the unknown alignment " + name).c_str());
            result += "\3\x8\x8\x8";
            result += char(7 + place / 2);
            result += char(7 + place % 2);
            continue;
        }
        int color = 0;
        while (color < sizeof(names) / sizeof(names[0]) && _stricmp(names[color], name.c_str()))
            ++color;
        if (color == sizeof(names) / sizeof(names[0])) {
            report(("A text has the unknown colour " + name).c_str());
            color = 5;
        }
        if (color < 17)
            result += char(14 + color);
        else if (color < 19)
            result += char(color - 16);
        else {
            const int rest = color - 19;
            result += '\3';
            result += char(7 + rest / 4);
            result += char(7 + rest / 2 % 2);
            result += char(7 + rest % 2);
        }
    }
    return result;
}

// ------------------------------------------------------------ names in a text

static std::string nameOf(char kind, int id)
{
    switch (kind) {
    case 'c':
    case 'C':
        if (unitAvailable(id))
            return GetArmyName(TCreatureType(id), kind == 'C' ? 2 : 1);
        break;
    case 'h':
        if (unsigned(id) < kNumHeroes)
            return gpGame->GetHero(THeroID(id))->name;
        break;
    case 't':
        if (unsigned(id) < gpGame->townPool.size())
            return gpGame->GetTown(id)->cName;
        break;
    case 'a':
        if (unsigned(id) < kNumArtifacts)
            return akArtifactTraits[id].m_name;
        break;
    case 's':
        if (unsigned(id) < kNumSpells)
            return akSpellTraits[id].m_name;
        break;
    case 'k':
        if (unsigned(id) < kNumSecSkills)
            return akSSkillTraits[id].m_name;
        break;
    case 'g':
        return (*GameText)[id];
    case 'o':
        if (unsigned(id) < ADVENTURE_OBJECT_TRAIT_COUNT)
            return akAdvObjectTypeTraits[id].m_name;
        break;
    }
    char line[64];
    _snprintf(line, sizeof(line) - 1, "A text asks for the unknown name %c%d", kind, id);
    line[sizeof(line) - 1] = 0;
    report(line);
    return "";
}

std::string expandNames(const char* text)
{
    std::string out;
    while (*text) {
        if (*text != '\v') {
            out += *text++;
            continue;
        }
        const char kind = *++text;
        if (kind)
            ++text;
        char* end;
        const int id = strtol(text, &end, 10);
        text = end;
        if (*text == '\f')
            ++text;
        out += nameOf(kind, id);
    }
    return out;
}

// ---------------------------------------------------------------- mouse wheel

static int s_wheel;
enum { WheelStep = 120 };

void turnWheel(int delta)
{
    s_wheel += delta;
}

int takeWheel()
{
    const int steps = s_wheel / WheelStep;
    s_wheel -= steps * WheelStep;
    return steps;
}

// ------------------------------------------------ windows from the mods' files

// Resolve duplicate widget numbers before building the controls and their hints.
int templateItemId(int window,char kind,int item,const char* resource)
{
    if (kind=='D') {
        // Custom_BF.pac assigns 38 to both the Fiery Fields frame and Random.
        // Keep the button and move the nine surrounding frames together.
        if (window==WindowKindBattlefield && item>=32 && item<=40)
            return item+10;
        // ACM_Arts.txt uses 25 for both the title background and a portrait.
        // Put the decoration next to the heading (500) outside the artifact range.
        if (window==WindowKindArtifactSets && item==25 && !_stricmp(resource,"classttl.def"))
            return 501;
    }
    return item;
}

namespace {
// Popup: stays while the right button is down, its middle at the mouse.
// Flat: without the shadow. Placed: at x, y of a screen of 800 by 600 that
// stands in the middle of the real one, whatever the template says. Follows:
// hears of every move of the mouse. Greets: hears when it is on the screen.
struct Template {
    enum { Popup = 1, Flat = 2, Placed = 4, Follows = 8, Greets = 16 };
    const char* sheet;
    int id;
    int style;
    int x;
    int y;
};

// In the order of windowKind in era/schema.py.
const Template s_templates[] = {
    { "diff_set.txt", 13 },
    { "diff_neu.txt", 44 },
    { "diff_her.txt", 45 },
    { "mix_neu.txt", 47 },
    { "hen_set.txt", 168 },
    { "mixneutr.txt", 1313909032, Template::Popup },
    { "gem_sttngs.txt", 505 },
    { "gem_town_menu", 500, Template::Flat | Template::Placed | Template::Follows, 0, 222 },
    { "srm_gm_rebuild", 506, Template::Flat | Template::Greets },
    { "srm_gm_ask", 507 },
    { "srm_gm_choice", 508 },
    { "gavspdlg.txt", 509 },
    { "gem_blmr.txt", 510, Template::Popup },
    { "trainer.txt", 550 },
    { "trainer.txt", 551 },
    { "custom_bf.txt", 448 },
    { "opt760_1.txt", 79 },
    { "opt760_2.txt", 79 },
    { "opt725b.txt", 76 },
    { "opt725f.txt", 76 },
    { "opt725r.txt", 76 },
    { "opt725r2.txt", 76 },
    { "adv_clas.txt", 266 },
    { "her_scre.txt", 667, Template::Flat },
    { "her_scre2.txt", 667, Template::Flat },
    { "class_table.txt", 270 },
    { "opt733.txt", 78 },
    { "opt795_2.txt", 77 },
    { "opt795_3.txt", 77 },
    { "acmlist.txt", 89 },
    { "com_class.txt", 275 },
    { "bonusinfo.txt", 181 },
    { "bonusinfo2.txt", 182 },
    { "com_opt.txt", 274 },
    { "com_opt2.txt", 276 },
    { "com_spell.txt", 278 },
    { "wm_upg_d.txt", 50 },
    { "goblindl.txt", 122 },
    { "sptr.txt", 88 },
    { "ss_popup.txt", 233 },
    { "acm_arts.txt", 570 },
    { "gameop.txt", 271 }
};

// A template is one block of rows in a tab separated sheet:
//
//   note  #       id  x  y  w  h  items  color/hint  back.pcx  hint item
//   note  Pcx     id  x  y  w  h  file  style                          hint
//   note  Def     id  x  y  w  h  file  frame  style                   hint
//   note  Button  id  x  y  w  h  file  hot key                        hint
//   note  Text    id  x  y  w  h  text  font  color  back  align style hint
//   note  Scroll  id  x  y  w  h  text  font  color  bar               hint
//   note  Edit    id  x  y  w  h  text  font                           hint
//
// Only the first letter of the kind counts. A block ends at the next #.
class SheetRow {
    const TSpreadsheetResource* m_sheet;
    int m_row;

public:
    SheetRow(const TSpreadsheetResource* sheet, int row) : m_sheet(sheet), m_row(row) {}
    const char* text(int column) const
    {
        const char* cell = column < m_sheet->GetNumberOfColumns(m_row) ? m_sheet->GetSpreadsheet(m_row, column) : NULL;
        return cell ? cell : "";
    }
    int number(int column) const { return atoi(text(column)); }
};

class TemplateWindow : public FrameWindow {
    struct Hint {
        int item;
        std::string text;
    };
    const Template& m_template;
    WindowState& m_state;
    std::vector<Hint> m_hints;
    WindowDriver* m_driver;
    int m_hintItem;
    int m_hovered;
    bool m_closing;
    bool m_accepted;
    bool m_changed;
    bool m_greeted;
    Window m_event;
    WindowResult* m_result;

    void setHint(int item, const char* text)
    {
        for (int i = 0; i < m_hints.size(); ++i) {
            if (m_hints[i].item == item) {
                m_hints[i].text = text;
                return;
            }
        }
        Hint one;
        one.item = item;
        one.text = text;
        m_hints.push_back(one);
    }

    const char* hintOf(int item) const
    {
        for (int i = 0; i < m_hints.size(); ++i)
            if (m_hints[i].item == item)
                return m_hints[i].text.c_str();
        return "";
    }

    // Column after the last one of the row, which holds the hint.
    int build(const SheetRow& row, int id)
    {
        const int left = row.number(3);
        const int top = row.number(4);
        const int w = row.number(5);
        const int h = row.number(6);
        const char* name = row.text(7);
        switch (*row.text(1)) {
        case 'P':
            if (havePicture(m_template.sheet, name, false))
                append(new PictureItem(left, top, w, h, id, name, row.number(8)));
            return 9;
        case 'D':
            if (havePicture(m_template.sheet, name, true))
                append(new iconWidget(left, top, w, h, id, name, row.number(8), 0, false, 0, row.number(9)));
            return 10;
        case 'B':
            if (havePicture(m_template.sheet, name, true))
                append(new button(left, top, w, h, id, name, button::eButtonNormal, button::eButtonSelected, false, row.number(8)));
            return 9;
        case 'T':
            append(new textWidget(left, top, w, h, name, row.text(8), font::TColor(row.number(9)), id,
                                  row.number(11), row.number(10), row.number(12)));
            return 13;
        case 'S':
            append(new type_text_scroller(name, left, top, w, h, row.text(8), font::TColor(row.number(9)),
                                          slider::EGraphics(row.number(10))));
            return 11;
        case 'E':
            append(new textEntryWidget(left, top, w, h, 10, name, row.text(8), 4, 5, NULL, 0, id, 0,
                                       textEntryWidget::READ_TYPE_INSET, 0, 0));
            return 9;
        }
        return 0;
    }

    void apply(const WindowChange& change)
    {
        std::string text;
        int command = 0;
        int extra = change.value;
        switch (change.op) {
        case WindowChangeText:
            text = expandNames(change.text);
            command = widget::WIDGET_SET_TEXT;
            extra = reinterpret_cast<int>(text.c_str());
            break;
        case WindowChangeFrame: command = widget::WIDGET_SET_ICON_FRAME; break;
        case WindowChangeSet: command = widget::WIDGET_SET_STATUS; break;
        case WindowChangeClear: command = widget::WIDGET_CLEAR_STATUS; break;
        case WindowChangeColor: command = widget::WIDGET_SET_COLOR; break;
        case WindowChangeSprite:
            if (!havePicture(m_template.sheet, change.text, true))
                return;
            command = widget::WIDGET_SET_ICON_NAME;
            extra = reinterpret_cast<int>(change.text);
            break;
        case WindowChangePicture:
            if (!havePicture(m_template.sheet, change.text, false))
                return;
            command = widget::WIDGET_SET_IMAGE;
            extra = reinterpret_cast<int>(change.text);
            break;
        case WindowChangePlayer: command = widget::WIDGET_SET_PLAYER_PALETTE_COLORS; break;
        case WindowChangeX: command = widget::WIDGET_SET_X; break;
        case WindowChangeY: command = widget::WIDGET_SET_Y; break;
        case WindowChangeWidth: command = widget::WIDGET_SET_WIDTH; break;
        case WindowChangeHeight: {
            // gem_DlgItem_Size (gem_functions.erm 760-765) writes the
            // widget's height directly. Its message handler ignores
            // WIDGET_SET_HEIGHT, leaving a tall button clickable only at the top.
            widget* item = GetWidget(change.item);
            if (item)
                item->height = short(change.value);
            return;
        }
        case WindowChangeEnable: {
            widget* item = GetWidget(change.item);
            if (item)
                item->enable(change.value != 0);
            return;
        }
        case WindowChangeHotkey: {
            widget* item = GetWidget(change.item);
            if (item)
                static_cast<button*>(item)->set_hotkey(change.value);
            return;
        }
        case WindowChangeHint:
            setHint(change.item, expandNames(change.text).c_str());
            return;
        }
        BroadcastMessage(MESSAGE_WIDGET, command, change.item, extra);
    }

    // One question of the script, answered with the next event.
    void ask(const WindowResult& r)
    {
        if (r.box.kind == BoxWindow) {
            WindowState next;
            next.player = m_state.player;
            next.subject = r.subject;
            next.name = m_state.name;
            memcpy(next.values, m_state.values, sizeof(next.values));
            m_event.reply = showWindow(r.next, next);
            // A nested window hands back what it kept, also after Cancel: its
            // script has put the old values there.
            memcpy(m_state.values, next.values, sizeof(next.values));
            return;
        }
        BoxResult answer;
        m_event.reply = showBox(r.box, answer);
        memcpy(m_event.line, answer.line, sizeof(m_event.line));
        memcpy(m_event.marks, answer.marks, sizeof(m_event.marks));
    }

public:
    // The window whose driver is answering.
    static TemplateWindow* s_driven;

    TemplateWindow(int kind, WindowState& state, WindowDriver* driver, int x, int y, int w, int h)
        : FrameWindow(x, y, w, h, !(s_templates[kind].style & Template::Flat)), m_template(s_templates[kind]),
          m_state(state), m_driver(driver), m_hintItem(0),
          m_hovered(NO_WIDGET_ID), m_closing(false), m_accepted(false), m_changed(false),
          m_greeted(!(s_templates[kind].style & Template::Greets)), m_result(new WindowResult)
    {
        if (m_driver)
            m_driver->window = this;
        memset(&m_event, 0, sizeof(m_event));
        m_event.window = kind;
        m_event.player = state.player;
        m_event.subject = state.subject;
        strncpy(m_event.name, state.name.c_str(), sizeof(m_event.name) - 1);
    }
    virtual ~TemplateWindow() { delete m_result; }

    void load(const TSpreadsheetResource* sheet, int at)
    {
        const SheetRow head(sheet, at);
        const char* back = head.text(9);
        if (!*back) {
            oldFrame(head.number(8) != 0);
        } else if (havePicture(m_template.sheet, back, false)) {
            PictureItem* picture = new PictureItem(0, 0, width, height, 0, back, widget::BITMAP_BORDER);
            const int color = head.number(8);
            if (picture->borderBitmap)
                picture->SetPlayerPaletteColors(color < 0 ? max(0, int(giCurPlayer)) : color);
            append(picture);
        } else {
            oldFrame(false);
        }
        m_hintItem = head.number(10);
        for (int i = at + 1; i < sheet->GetNumberOfRows(); ++i) {
            const SheetRow row(sheet, i);
            if (*row.text(1) == '#')
                break;
            const int id = templateItemId(m_event.window, *row.text(1), row.number(2), row.text(7));
            const int column = build(row, id);
            if (column && *row.text(column))
                setHint(id, row.text(column));
            // Below the end of a window that was cut at the height of the screen.
            if (column && row.number(4) + row.number(6) > height && height == SCREEN_HEIGHT)
                Widgets.back()->set_visible(false);
        }
    }

    void applyAll(WindowResult& r)
    {
        for (int i = 0; i < r.count; ++i)
            apply(r.changes[i]);
        m_changed = m_changed || r.count;
        r.count = 0;
    }

    // Tells the script what happened and does what it answers, until it has
    // no more questions.
    void tell(int action, int item, int steps)
    {
        const int quals = gpInputManager->GetCurrQuals();
        m_event.action = action;
        m_event.item = item;
        m_event.steps = steps;
        gpMouseManager->MouseCoords(m_event.x, m_event.y);
        m_event.x -= x;
        m_event.y -= y;
        m_event.shift = (quals & MESSAGE_MODIFIER_SHIFT) != 0;
        m_event.ctrl = (quals & MESSAGE_MODIFIER_CONTROL) != 0;
        m_event.alt = (quals & MESSAGE_MODIFIER_ALT) != 0;
        while (!m_closing) {
            memcpy(m_event.values, m_state.values, sizeof(m_event.values));
            WindowResult& r = *m_result;
            memset(&r, 0, sizeof(r));
            beginBox(r.box, BoxNone, "");
            memcpy(r.values, m_state.values, sizeof(r.values));
            if (m_driver) {
                TemplateWindow* outer = s_driven;
                s_driven = this;
                m_driver->answer(m_event, r);
                s_driven = outer;
            } else if (!emit(m_event, r)) {
                m_closing = true;
                return;
            }
            memcpy(m_state.values, r.values, sizeof(r.values));
            applyAll(r);
            if (m_changed && status == VISIBLE)
                DrawWindow(true);
            m_changed = false;
            if (r.sound[0]) {
                launch_sample(r.sound);
                // gem_spell_research.erm 144-145. The guild sounds BUILDTWN
                // only after a paid choice or confirmation (UN:R6/500).
                if (m_driver && m_event.window == WindowKindGuild && !strcmp(r.sound, "BUILDTWN.wav"))
                    GameTime::Delay(500);
            }
            if (r.close != WindowCloseStay) {
                m_closing = true;
                m_accepted = r.close == WindowCloseAccept;
                return;
            }
            if (r.box.kind == BoxNone)
                return;
            m_event.mark = r.mark;
            ask(r);
            m_event.action = WindowActionAnswer;
        }
    }

    void hover(int mouseX, int mouseY)
    {
        const int item = findWidget(mouseX, mouseY);
        if (item == m_hovered)
            return;
        m_hovered = item;
        if (m_hintItem < 1)
            return;
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, m_hintItem, reinterpret_cast<int>(hintOf(item)));
        DrawWindow(true);
    }

    virtual int handle_message(message& msg)
    {
        // WoG's DL windows repaint before dispatching the event, even with no
        // animated icons (0x72947F to 0x7295E0). A popup can have recolored the
        // shared dialgbox.def since the last frame.
        u32& next = glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        const u32 now = GameTime::Get();
        if (!next) {
            next = now + 100;
            return MESSAGE_DISPATCH_CONSUME;
        }
        const i32 late = GameTime::Elapsed(now, next);
        if (late > 0) {
            next += max(100L, late);
            DrawWindow(true);
        }

        const int steps = takeWheel();
        if (!m_greeted) {
            m_greeted = true;
            tell(WindowActionShown, 0, 0);
        } else if (steps) {
            int mouseX;
            int mouseY;
            gpMouseManager->MouseCoords(mouseX, mouseY);
            tell(WindowActionWheel, findWidget(mouseX, mouseY), steps);
        } else if (msg.id == MESSAGE_MOUSE_MOVE) {
            hover(msg.mouseX, msg.mouseY);
            if (m_template.style & Template::Follows)
                tell(WindowActionMove, m_hovered, 0);
        } else if (msg.id == MESSAGE_LEFT_BUTTON_DOWN && (msg.mouseX < x || msg.mouseX >= x + width
                                                          || msg.mouseY < y || msg.mouseY >= y + height)) {
            tell(WindowActionOutside, 0, 0);
        } else if (msg.id == MESSAGE_KEY_DOWN) {
            tell(WindowActionKey, msg.codeX, 0);
        } else if (msg.id == MESSAGE_WIDGET) {
            const int item = msg.codeY;
            if (msg.codeX == widget::WIDGET_SELECT)
                tell(WindowActionPress, item, 0);
            else if (msg.codeX == widget::WIDGET_DESELECT)
                tell(WindowActionRelease, item, 0);
            else if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
                tell(WindowActionRight, item, 0);
        }
        if (!m_closing)
            return MESSAGE_DISPATCH_CONSUME;
        return finish(msg, m_accepted ? DIALOG_RETURN_OK : DIALOG_RETURN_CANCEL);
    }

    bool run()
    {
        takeWheel();
        s_wheel = 0;
        tell(WindowActionOpen, 0, 0);
        if (m_closing)
            return m_accepted;
        if ((m_template.style & Template::Popup) || m_state.popup) {
            gpWindowManager->DoQuickView(this);
        } else {
            // Advanced Classes 1081-82, UN:R7/1/0 R5/1/0. The loading
            // hourglass changes to the adventure arrow before window 271.
            // The modal shows the default arrow and restores the saved
            // pointer when it closes (0x7291D5 to 0x729232).
            if (m_event.window == WindowKindClassOptions && gpMouseManager &&
                gpMouseManager->status == baseManager::STATUS_ACTIVE) {
                gpMouseManager->HidePointer();
                gpMouseManager->bNoChangePointer = 0;
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            }
            show();
        }
        return m_accepted;
    }
};
}

TemplateWindow* TemplateWindow::s_driven;

void change(WindowResult& r, int op, int item, int value, const char* text)
{
    if (r.count >= sizeof(r.changes) / sizeof(r.changes[0]))
        TemplateWindow::s_driven->applyAll(r);
    WindowChange& one = r.changes[r.count++];
    one.op = op;
    one.item = item;
    one.value = value;
    strncpy(one.text, text, sizeof(one.text) - 1);
    if (strlen(text) >= sizeof(one.text))
        report("A text for a window is too long");
}

void setText(WindowResult& r, int item, const char* text) { change(r, WindowChangeText, item, 0, text); }
void setHint(WindowResult& r, int item, const char* text) { change(r, WindowChangeHint, item, 0, text); }
void setFrame(WindowResult& r, int item, int frame) { change(r, WindowChangeFrame, item, frame); }

void setVisible(WindowResult& r, int item, bool shown)
{
    change(r, shown ? WindowChangeSet : WindowChangeClear, item, widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
}

void setPlace(WindowResult& r, int item, int x, int y, int w, int h)
{
    change(r, WindowChangeX, item, x);
    change(r, WindowChangeY, item, y);
    change(r, WindowChangeWidth, item, w);
    change(r, WindowChangeHeight, item, h);
}

void setSpot(WindowResult& r, int item, int x, int y)
{
    change(r, WindowChangeX, item, x);
    change(r, WindowChangeY, item, y);
}

void setSprite(WindowResult& r, int item, const char* name, int frame)
{
    change(r, WindowChangeSprite, item, 0, name);
    setFrame(r, item, frame);
}

void enableItem(WindowResult& r, int item, bool on) { change(r, WindowChangeEnable, item, on); }
void setOwner(WindowResult& r, int player) { change(r, WindowChangePlayer, WindowDriver::Frame, player); }

std::string amountText(int amount)
{
    char digits[16];
    if (amount < 10000) {
        sprintf(digits, "%d", amount);
        return digits;
    }
    if (amount < 1000000) {
        sprintf(digits, "%d %03d", amount / 1000, amount % 1000);
        return digits;
    }
    // Four digits with the point after the units, without zeros alone.
    static const char suffix[] = "MG";
    const int scale = amount >= 1000000000;
    const int base = scale ? 1000000000 : 1000000;
    const int units = amount / base;
    sprintf(digits, "%d", units);
    std::string text = digits;
    const int room = 4 - int(text.size());
    if (room > 0) {
        int rest = (amount - units * base) / (base / 1000);
        for (int i = room; i < 3; ++i)
            rest /= 10;
        if (rest) {
            sprintf(digits, ".%0*d", min(room, 3), rest);
            text += digits;
        }
    }
    return text + suffix[scale];
}

bool haveWindow(int kind)
{
    if (unsigned(kind) >= sizeof(s_templates) / sizeof(s_templates[0]))
        return false;
    if (ResourceManager::PointToBitmapResource(s_templates[kind].sheet))
        return true;
    char line[160];
    _snprintf(line, sizeof(line) - 1, "Window %s is missing: its mod's archive is not installed",
              s_templates[kind].sheet);
    line[sizeof(line) - 1] = 0;
    report(line);
    return false;
}

widget* newPicture(int x, int y, int w, int h, int id, const char* name)
{
    return havePicture("in battle", name, false) ? new PictureItem(x, y, w, h, id, name, widget::BITMAP_BORDER) : NULL;
}

bool showWindow(int kind, WindowState& state, WindowDriver* driver)
{
    if ((!driver && !handles(onWindow)) || !haveWindow(kind))
        return false;
    const Template& one = s_templates[kind];
    char line[160];
    TSpreadsheetResource* sheet = ResourceManager::GetSpreadsheet(one.sheet);
    int at = 0;
    while (at < sheet->GetNumberOfRows()) {
        const SheetRow row(sheet, at);
        if (*row.text(1) == '#' && row.number(2) == one.id)
            break;
        ++at;
    }
    bool accepted = false;
    if (at < sheet->GetNumberOfRows()) {
        const SheetRow row(sheet, at);
        const int w = row.number(5);
        // "advanced classes skills.erm" 36046: no window is higher than the screen.
        const int h = min(row.number(6), int(SCREEN_HEIGHT));
        int x = row.number(3);
        int y = row.number(4);
        if (one.style & Template::Placed) {
            x = (SCREEN_WIDTH - 800) / 2 + one.x;
            y = (SCREEN_HEIGHT - 600) / 2 + one.y;
        } else if (kind == WindowKindMarket) {
            placeObjectPreview(PreviewMarket, w, h, x, y);
        } else if (one.style & Template::Popup) {
            // Its middle is under the mouse, moved so that all of it is on the screen.
            placeAtMouse(w, h, x, y);
        }
        std::auto_ptr<TemplateWindow> window(new TemplateWindow(kind, state, driver, x, y, w, h));
        window->load(sheet, at);
        accepted = window->run();
    } else {
        _snprintf(line, sizeof(line) - 1, "%s has no window %d", one.sheet, one.id);
        line[sizeof(line) - 1] = 0;
        report(line);
    }
    ResourceManager::Dispose(sheet);
    return accepted;
}

class TextWindow : public WindowDriver {
    const char* const* m_texts;
    int m_first;
    int m_count;

public:
    TextWindow(const char* const* texts, int first, int count) : m_texts(texts), m_first(first), m_count(count) {}
    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action == WindowActionOpen) {
            for (int i = 0; i < m_count; ++i)
                setText(r, m_first + i, m_texts[i]);
        } else if (e.action == WindowActionRelease && e.item == DIALOG_RETURN_OK) {
            r.close = WindowCloseAccept;
        }
    }
};

bool showTexts(int kind, const char* const* texts, int first, int count, bool popup)
{
    TextWindow driver(texts, first, count);
    WindowState state;
    state.popup = popup;
    return showWindow(kind, state, &driver);
}
}
