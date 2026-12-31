#include "includes.h"

#include "dialogbox.h"

#include "border.h"
#include "font.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "playercount.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

TDialogBox::TDialogBox(i32 winX, i32 winY, i32 winWidth,
                       i32 winHeight, u32 winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    Setup(winX, winY, winWidth, winHeight);
}

TDialogBox::TDialogBox(u32 winType)
    : heroWindow(0, 0, gScreen.width, gScreen.height, winType)
{
}

TDialogBox::~TDialogBox()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// Round the outside dimensions up to 64 pixels. Cover the area with
// 256-pixel background tiles, trimming the final column and row. Lay the
// dialgbox.def frames around the edge in 64-pixel steps.
//
//   Background tiles        Border frame numbers
//   +-------+---+            0 6 6 6 6 1
//   |       |   |            4         5
//   | full  | R |            4         5
//   |       |   |            4         5
//   +-------+---+            4         5
//   |   B   | C |            2 7 7 7 7 3
//   +-------+---+
//   R right strip, B bottom strip, C corner
bool TDialogBox::Setup(i32 winX, i32 winY,
                                i32 winWidth, i32 winHeight)
{
    i32 i;
    i32 j;
    i32 id = 200;
    x = winX;
    y = winY;

    i32 tilesWide = winWidth / TILE_SIZE;
    i32 tilesHigh = winHeight / TILE_SIZE;
    const i32 tilesWide2 = (winWidth + EDGE_SIZE - 1) / EDGE_SIZE;
    const i32 tilesHigh2 = (winHeight + EDGE_SIZE - 1) / EDGE_SIZE;
    width = tilesWide2 * EDGE_SIZE;
    height = tilesHigh2 * EDGE_SIZE;

    Widgets.reserve(tilesWide * tilesHigh + tilesWide2 * tilesHigh2);

    for (j = 0; j < tilesHigh; ++j) {
        for (i = 0; i < tilesWide; ++i) {
            Widgets.push_back(new bitmapBorder(
                i * TILE_SIZE, j * TILE_SIZE,
                TILE_SIZE, TILE_SIZE, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    const i32 moreWidth = width - tilesWide * TILE_SIZE;
    if (moreWidth > 0) {
        for (j = 0; j < tilesHigh; ++j) {
            Widgets.push_back(new bitmapBorder(
                tilesWide * TILE_SIZE, j * TILE_SIZE,
                moreWidth, TILE_SIZE, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    const i32 moreHeight = height - tilesHigh * TILE_SIZE;
    if (moreHeight > 0) {
        for (j = 0; j < tilesWide; ++j) {
            Widgets.push_back(new bitmapBorder(
                j * TILE_SIZE, tilesHigh * TILE_SIZE,
                TILE_SIZE, moreHeight, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    if (moreWidth > 0 && moreHeight > 0) {
        Widgets.push_back(new bitmapBorder(
            tilesWide * TILE_SIZE, tilesHigh * TILE_SIZE,
            moreWidth, moreHeight, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
    }

    beginID = id;

    Widgets.push_back(new iconWidget(
        0, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def"));
    Widgets.push_back(new iconWidget(
        width - EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        1));
    Widgets.push_back(new iconWidget(
        0, height - EDGE_SIZE, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        2));
    Widgets.push_back(new iconWidget(
        width - EDGE_SIZE, height - EDGE_SIZE,
        EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        3));

    for (i = 1; i < tilesWide2 - 1; ++i) {
        Widgets.push_back(new iconWidget(
            i * EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 6));
        Widgets.push_back(new iconWidget(
            i * EDGE_SIZE, height - EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            7));
    }

    for (i = 1; i < tilesHigh2 - 1; ++i) {
        Widgets.push_back(new iconWidget(
            0, i * EDGE_SIZE, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 4));
        Widgets.push_back(new iconWidget(
            width - EDGE_SIZE, i * EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            5));
    }

    endID = id - 1;
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    return true;
}

// Never called.
// Callers construct an empty text dialog and supply its contents later.
CTextDialog::CTextDialog(const char* cText, font* pFont, u32 winType)
    : TDialogBox(winType)
{
    pTextWidget = NULL;
    Setup(cText, pFont);
}

CTextDialog::CTextDialog(u32 winType)
    : TDialogBox(winType)
{
    pTextWidget = NULL;
}

bool CTextDialog::Setup(const char* cText, font* pFont)
{
    i32 winX;
    i32 winY;
    i32 winWidth;
    i32 winHeight;

    CalcDimensions(cText, pFont, winX, winY, winWidth, winHeight);
    x = winX;
    y = winY;
    width = winWidth;
    height = winHeight;
    TDialogBox::Setup(winX, winY, winWidth, winHeight);

    pTextWidget = new textWidget(
        20, 40, winWidth - 40, winHeight - 40,
        cText, pFont->get_Name(), font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
    Widgets.push_back(pTextWidget);
    AddWidget(pTextWidget, APPEND_PRIORITY);
    return true;
}

void CTextDialog::CalcDimensions(const char* cText, font* pFont,
                                 i32& winX, i32& winY,
                                 i32& winWidth, i32& winHeight)
{
    i32 lines = pFont->LineLength(cText, 344);
    winHeight = lines * pFont->fs.height;
    winWidth = pFont->LongestLineWidth(cText);
    if (winWidth > 344)
        winWidth = pFont->LongestWrappedLineWidth(cText, 344);

    winWidth = (winWidth + EDGE_SIZE - 1) & ~(EDGE_SIZE - 1);
    winWidth += 40;
    winHeight += 40;
    winX = (gScreen.width - winWidth) / 2;
    winY = (gScreen.height - winHeight) / 2;
}

i32 CTextDialog::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = msg.codeY;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

void CTextDialog::UpdateText(const char* cNewText)
{
    if (pTextWidget)
        pTextWidget->SetText(cNewText);
}

i32 CenteredPopupX(i32 width)
{
    return (gScreen.width - heroWindow::DropShadowXOffset - width) / 2;
}

i32 CenteredPopupY(i32 height)
{
    return (gScreen.height - heroWindow::DropShadowYOffset - height) / 2;
}

i32 AddDialogBoxFrame(heroWindow& window, i32 firstId, i32 player,
                      bool barBelow)
{
    const size_t first = window.Widgets.size();
    AddPlayerFrame(window.Widgets, window.width, window.height, player,
                   firstId, barBelow);
    for (size_t i = first; i < window.Widgets.size(); ++i)
        window.AddWidget(window.Widgets[i], APPEND_PRIORITY);
    return firstId + static_cast<i32>(window.Widgets.size() - first);
}

textWidget* AddStatusLine(heroWindow& window, i32 x, i32 y, i32 width, i32 id)
{
    bitmapBorder* bar = new bitmapBorder(x, y, width, STATUS_BAR_HEIGHT, id, "HD_TStat.pcx",
                                         widget::BITMAP_BORDER);
    window.Widgets.push_back(bar);
    window.AddWidget(bar, APPEND_PRIORITY);
    textWidget* text = new textWidget(
        x, y, width, STATUS_BAR_HEIGHT, "", "smalfont.fnt", font::PRIMARY, id,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    window.Widgets.push_back(text);
    window.AddWidget(text, APPEND_PRIORITY);
    return text;
}

// A 256-pixel texture under the corners and sides of a frame sprite, whose
// pieces are edge pixels square. The pieces of a side are laid from its
// far corner back, so that on a side that is not a multiple of their size
// the first corner overlaps the last piece. The corners are drawn last
// and overlap on a box smaller than two frame pieces. With NO_PLAYER the
// frame keeps the sprite's colours.
static void AddBox(std::vector<widget*>& widgets, i32 boxWidth, i32 boxHeight,
                   i32 firstId, const char* texture, const char* sprite,
                   i32 edge, i32 player, bool barBelow)
{
    const i32 bottomEdge = barBelow ? TDialogBox::FRAME_BAR : TDialogBox::FRAME_BOTTOM;
    const i32 bottomLeft = barBelow ? TDialogBox::FRAME_BAR_LEFT : TDialogBox::FRAME_BOTTOM_LEFT;
    const i32 bottomRight = barBelow ? TDialogBox::FRAME_BAR_RIGHT : TDialogBox::FRAME_BOTTOM_RIGHT;
    i32 id = firstId;
    // The texture is one tile; larger boxes repeat it.
    const i32 tile = TDialogBox::TILE_SIZE;
    for (i32 y = 0; y < boxHeight; y += tile) {
        for (i32 x = 0; x < boxWidth; x += tile) {
            widgets.push_back(new bitmapBorder(x, y,
                boxWidth - x < tile ? boxWidth - x : tile,
                boxHeight - y < tile ? boxHeight - y : tile, id++,
                texture, widget::BITMAP_BORDER));
        }
    }

    std::vector<iconWidget*> frame;
    i32 i;
    for (i = boxWidth - 2 * edge; i > 0; i -= edge) {
        frame.push_back(new iconWidget(i, 0, edge, edge, id++, sprite,
                                       TDialogBox::FRAME_TOP));
        frame.push_back(new iconWidget(i, boxHeight - edge, edge, edge, id++,
                                       sprite, bottomEdge));
    }
    for (i = boxHeight - 2 * edge; i > 0; i -= edge) {
        frame.push_back(new iconWidget(0, i, edge, edge, id++, sprite,
                                       TDialogBox::FRAME_LEFT));
        frame.push_back(new iconWidget(boxWidth - edge, i, edge, edge, id++,
                                       sprite, TDialogBox::FRAME_RIGHT));
    }
    frame.push_back(new iconWidget(0, 0, edge, edge, id++, sprite,
                                   TDialogBox::FRAME_TOP_LEFT));
    frame.push_back(new iconWidget(boxWidth - edge, 0, edge, edge, id++,
                                   sprite, TDialogBox::FRAME_TOP_RIGHT));
    frame.push_back(new iconWidget(0, boxHeight - edge, edge, edge, id++,
                                   sprite, bottomLeft));
    frame.push_back(new iconWidget(boxWidth - edge, boxHeight - edge,
                                   edge, edge, id++, sprite, bottomRight));
    for (i = 0; i < static_cast<i32>(frame.size()); ++i) {
        if (player >= 0)
            frame[i]->SetPlayerPaletteColors(player);
        widgets.push_back(frame[i]);
    }
}

void AddPlayerFrame(std::vector<widget*>& widgets, i32 boxWidth,
                    i32 boxHeight, i32 player, i32 firstId, bool barBelow)
{
    AddBox(widgets, boxWidth, boxHeight, firstId, "diboxbck.pcx",
           "dialgbox.def", TDialogBox::EDGE_SIZE, player, barBelow);
}

void AddBlueFrame(std::vector<widget*>& widgets, i32 boxWidth,
                  i32 boxHeight, i32 firstId)
{
    const i32 blueEdge = 42;
    const i32 firstPlayer = 0;
    if (ResourceManager::FindOverrideFile("DlgBluBk.bmp")
            && ResourceManager::FindOverrideFile("DlgBluBo.def"))
        AddBox(widgets, boxWidth, boxHeight, firstId, "DlgBluBk.pcx",
               "DlgBluBo.def", blueEdge, NO_PLAYER, false);
    else
        AddPlayerFrame(widgets, boxWidth, boxHeight, firstPlayer, firstId);
}
