#ifndef HOMM3_ERA_FRAME_H
#define HOMM3_ERA_FRAME_H
// The parts of which the windows of the mods are made: a window with the frame
// of the game and the pictures and buttons that go on it. Included by the
// sources that draw such a window, after the headers of the game.
#include "border.h"
#include "button.h"
#include "iconwdgt.h"
#include "message.h"
#include "modpicture.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

#include <map>
#include <string>

namespace Era {
// Whether the picture is there. A missing one is written to the log, "window"
// says where it was wanted.
bool havePicture(const char* window, const char* name, bool sprite);
// The sound of a button, for items that are none.
void clickSound();

// The arrow cursor of a window, and the cursor from before after it.
class ArrowCursor {
    mouseManager::EPointerSet m_set;
    int m_frame;

public:
    ArrowCursor() : m_set(gpMouseManager->GetSet()), m_frame(gpMouseManager->GetFrame())
    {
        gpMouseManager->ShowPointer(true);
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
    }
    ~ArrowCursor() { gpMouseManager->SetPointer(m_frame, m_set); }
};

// A window with the game's frame and exactly the asked size. TDialogBox rounds
// up to whole tiles; the original's windows do not: the last piece of an edge
// overlaps the piece before it.
//
//   dialgbox.def   0 6 6 1      with a line for hints   0 6 6 1
//                  4     5                              4     5
//                  2 7 7 3                              8 10 10 9
//
// The plugins (frame()) lay whole pieces from the left and from the top and the
// corners over them. WoG's own windows (oldFrame()) lay the corners first and
// push the last piece of an edge back, so that it ends at the corner:
//
//   frame()      [ 0 ]--6--|--6--|-[ 1 ]      pieces at 0, 64, 128 ...
//   oldFrame()   [ 0 ]--6--|-|--6--[ 1 ]      pieces at 64, 128 ... and at width - 128
class FrameWindow : public heroWindow {
public:
    FrameWindow(int x, int y, int w, int h, bool shadow = true)
        : heroWindow(x < 0 ? (SCREEN_WIDTH - w) / 2 : x, y < 0 ? (SCREEN_HEIGHT - h) / 2 : y, w, h,
                     shadow ? SAVEBACK | DROP_SHADOW : SAVEBACK) {}
    virtual ~FrameWindow() { delete_widgets(); }

protected:
    void append(widget* item)
    {
        Widgets.push_back(item);
        AddWidget(item, APPEND_PRIORITY);
    }

    void piece(int x, int y, int id, int frame)
    {
        iconWidget* one = new iconWidget(x, y, Edge, Edge, id, "dialgbox.def", frame);
        m_pieces.push_back(one);
        append(one);
    }

    // Give a frame() that was drawn without it a line for hints.
    void addHintFoot()
    {
        for (unsigned i = 0; i < m_pieces.size(); ++i) {
            iconWidget& one = *m_pieces[i];
            if (one.Frame == BottomLeftPiece || one.Frame == BottomRightPiece)
                one.Frame += HintLeftPiece - BottomLeftPiece;
            else if (one.Frame == BottomPiece)
                one.Frame = HintBottomPiece;
            else if (one.Frame == LeftPiece || one.Frame == RightPiece)
                one.y = min(int(one.y), height - HintLine - Edge);
        }
    }

    void leather()
    {
        for (int j = 0; j < height; j += Tile)
            for (int i = 0; i < width; i += Tile)
                append(new bitmapBorder(i, j, min(width - i, int(Tile)), min(height - j, int(Tile)),
                                        NO_WIDGET_ID, "diboxbck.pcx", widget::BITMAP_BORDER));
    }

    void corners(bool withHint)
    {
        piece(0, 0, FrameWidget, TopLeftPiece);
        piece(0, height - Edge, NO_WIDGET_ID, withHint ? HintLeftPiece : BottomLeftPiece);
        piece(width - Edge, 0, NO_WIDGET_ID, TopRightPiece);
        piece(width - Edge, height - Edge, NO_WIDGET_ID, withHint ? HintRightPiece : BottomRightPiece);
    }

    // In the colors of the player.
    void frame(int player, bool withHint)
    {
        leather();
        const int right = width - Edge;
        int i;
        for (i = 0; i < width / Edge; ++i) {
            piece(i * Edge, 0, NO_WIDGET_ID, TopPiece);
            piece(i * Edge, height - Edge, NO_WIDGET_ID, withHint ? HintBottomPiece : BottomPiece);
        }
        const int sides = withHint ? height - HintLine : height;
        for (i = 0; i < sides / Edge; ++i) {
            piece(0, i * Edge, NO_WIDGET_ID, LeftPiece);
            piece(right, i * Edge, NO_WIDGET_ID, RightPiece);
        }
        if (withHint) {
            piece(0, sides - Edge, NO_WIDGET_ID, LeftPiece);
            piece(right, sides - Edge, NO_WIDGET_ID, RightPiece);
        }
        corners(withHint);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS, FrameWidget, player);
    }

    // In the colors that the last window gave to the pieces. The command for the teal player
    // (0x728D7F) finds no piece: it goes to number 100000, and a widget's number has 16 bits.
    void oldFrame(bool withHint)
    {
        leather();
        corners(withHint);
        const int right = width - Edge;
        const int bottom = height - Edge;
        int i;
        for (i = Edge; i < right; i += Edge) {
            const int x = min(i, right - Edge);
            piece(x, 0, NO_WIDGET_ID, TopPiece);
            piece(x, bottom, NO_WIDGET_ID, withHint ? HintBottomPiece : BottomPiece);
        }
        for (i = Edge; i < bottom; i += Edge) {
            const int y = min(i, bottom - Edge);
            piece(0, y, NO_WIDGET_ID, LeftPiece);
            piece(right, y, NO_WIDGET_ID, RightPiece);
        }
    }

    // Behind the items of a layout: a picture in the colors of a player, of
    // the one whose turn it is below 0, or without one the old frame, with a
    // line for hints unless `color` is 0.
    void background(const char* file, const char* picture, int color);

    void outline(int x, int y, int w, int h, int id, int color)
    {
        append(new coloredBorderFrame(x, y, w, h, id, color, widget::COLORED_BORDER));
    }

    static int yellow() { return gGamePalette->Palette[YellowLine]; }

    // game.pal has a black entry at 32 and a neutral gray at 63.
    // These are color indices, even in a 16-bit pixel mode.
    static int dark() { return gGamePalette->Palette[DarkLine]; }
    static int dull() { return gGamePalette->Palette[DullLine]; }

    void okay(int left, int top, int id, const char* picture, int key)
    {
        append(new bitmapBorder(left - 1, top - 1, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, NO_WIDGET_ID,
                                "Box64x30.pcx", widget::BITMAP_BORDER));
        append(new button(left, top, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, id, picture,
                          button::eButtonNormal, button::eButtonSelected, true, key));
    }

    int finish(message& msg, int result)
    {
        gpWindowManager->dialogReturn = result;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }

    void show()
    {
        ArrowCursor cursor;
        DoModal(false);
    }

    enum { Edge = 64, Tile = 256, HintLine = 26, FrameWidget = 30000 };
    // The places of these colors in game.pal.
    enum { DarkLine = 32, YellowLine = 45, DullLine = 63 };
    // The frames of dialgbox.def, as they are drawn above.
    enum {
        TopLeftPiece, TopRightPiece, BottomLeftPiece, BottomRightPiece, LeftPiece, RightPiece, TopPiece, BottomPiece,
        HintLeftPiece, HintRightPiece, HintBottomPiece
    };

private:
    std::vector<iconWidget*> m_pieces;
};

// A window that names the item under the mouse in the line at its bottom.
class HintWindow : public FrameWindow {
    std::map<int, std::string> m_hints;
    int m_line;
    int m_hovered;

protected:
    HintWindow(int w, int h, int line)
        : FrameWindow(DIALOG_CENTER, DIALOG_CENTER, w, h), m_line(line), m_hovered(NO_WIDGET_ID) {}

    void hint(int item, const std::string& text) { m_hints[item] = text; }

    void hover(int mouseX, int mouseY)
    {
        const int item = findWidget(mouseX, mouseY);
        if (item == m_hovered)
            return;
        m_hovered = item;
        const std::map<int, std::string>::const_iterator found = m_hints.find(item);
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, m_line,
                         reinterpret_cast<int>(found == m_hints.end() ? "" : found->second.c_str()));
        DrawWindow(true);
    }
};

// A picture of a template that may exist only in true colour.
class PictureItem : public bitmapBorder {
    const ModPicture* m_picture;

    static const char* bitmap(const char* name)
    {
        return ResourceManager::PointToBitmapResource(name) ? name : NULL;
    }

public:
    PictureItem(int x, int y, int w, int h, int id, const char* name, int style)
        : bitmapBorder(x, y, w, h, id, bitmap(name), style), m_picture(ResourceManager::GetModPicture(name)) {}
    virtual void Draw() const
    {
        if (m_picture)
            m_picture->Draw(gpWindowManager->screenBitmap, parentWindow->x + x, parentWindow->y + y, width, height);
        else
            bitmapBorder::Draw();
    }
    virtual int Main(message& msg)
    {
        if (msg.id == MESSAGE_WIDGET && msg.codeY == id) {
            if (msg.codeX == WIDGET_SET_IMAGE) {
                const char* name = reinterpret_cast<const char*>(msg.extra);
                m_picture = ResourceManager::GetModPicture(name);
                if (bitmap(name))
                    SetImage(name);
                return MESSAGE_DISPATCH_CONSUME;
            }
            if (msg.codeX == WIDGET_SET_PLAYER_PALETTE_COLORS && !borderBitmap)
                return MESSAGE_DISPATCH_CONSUME;
        }
        return bitmapBorder::Main(msg);
    }
};
}
#endif
