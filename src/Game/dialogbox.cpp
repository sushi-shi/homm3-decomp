#include "va.h"

#include "dialogbox.h"

#include "border.h"
#include "font.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

TDialogBox::TDialogBox(int winX, int winY, int winWidth,
                       int winHeight, unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    Setup(winX, winY, winWidth, winHeight);
}

TDialogBox::TDialogBox(unsigned winType)
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, winType)
{
}

TDialogBox::~TDialogBox()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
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
bool TDialogBox::Setup(int winX, int winY,
                                int winWidth, int winHeight)
{
    int i;
    int j;
    int id = 200;
    x = winX;
    y = winY;

    int tilesWide = winWidth / TILE_SIZE;
    int tilesHigh = winHeight / TILE_SIZE;
    const int tilesWide2 = (winWidth + EDGE_SIZE - 1) / EDGE_SIZE;
    const int tilesHigh2 = (winHeight + EDGE_SIZE - 1) / EDGE_SIZE;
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

    const int moreWidth = width - tilesWide * TILE_SIZE;
    if (moreWidth > 0) {
        for (j = 0; j < tilesHigh; ++j) {
            Widgets.push_back(new bitmapBorder(
                tilesWide * TILE_SIZE, j * TILE_SIZE,
                moreWidth, TILE_SIZE, id++, "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    const int moreHeight = height - tilesHigh * TILE_SIZE;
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
        0, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        0, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        width - EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        1, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        0, height - EDGE_SIZE, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        2, 0, false, 0, widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(
        width - EDGE_SIZE, height - EDGE_SIZE,
        EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        3, 0, false, 0, widget::ICON_WIDGET));

    for (i = 1; i < tilesWide2 - 1; ++i) {
        Widgets.push_back(new iconWidget(
            i * EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 6, 0, false, 0,
            widget::ICON_WIDGET));
        Widgets.push_back(new iconWidget(
            i * EDGE_SIZE, height - EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            7, 0, false, 0, widget::ICON_WIDGET));
    }

    for (i = 1; i < tilesHigh2 - 1; ++i) {
        Widgets.push_back(new iconWidget(
            0, i * EDGE_SIZE, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 4, 0, false, 0,
            widget::ICON_WIDGET));
        Widgets.push_back(new iconWidget(
            width - EDGE_SIZE, i * EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            5, 0, false, 0, widget::ICON_WIDGET));
    }

    endID = id - 1;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    return true;
}

// Never called.
// Callers construct an empty text dialog and supply its contents later.
CTextDialog::CTextDialog(const char* cText, font* pFont, unsigned winType)
    : TDialogBox(winType)
{
    pTextWidget = NULL;
    Setup(cText, pFont);
}

CTextDialog::CTextDialog(unsigned winType)
    : TDialogBox(winType)
{
    pTextWidget = NULL;
}

bool CTextDialog::Setup(const char* cText, font* pFont)
{
    int winX;
    int winY;
    int winWidth;
    int winHeight;

    CalcDimensions(cText, pFont, winX, winY, winWidth, winHeight);
    x = winX;
    y = winY;
    width = winWidth;
    height = winHeight;
    TDialogBox::Setup(winX, winY, winWidth, winHeight);

    pTextWidget = new textWidget(
        20, 40, winWidth - 40, winHeight - 40,
        cText, pFont->get_Name(), font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
    Widgets.push_back(pTextWidget);
    AddWidget(pTextWidget, -1);
    return true;
}

void CTextDialog::CalcDimensions(const char* cText, font* pFont,
                                 int& winX, int& winY,
                                 int& winWidth, int& winHeight)
{
    int lines = pFont->LineLength(cText, 344);
    winHeight = lines * pFont->fs.height;
    winWidth = pFont->LongestLineWidth(cText);
    if (winWidth > 344)
        winWidth = pFont->LongestWrappedLineWidth(cText, 344);

    winWidth = (winWidth + EDGE_SIZE - 1) & ~(EDGE_SIZE - 1);
    winWidth += 40;
    winHeight += 40;
    winX = (SCREEN_WIDTH - winWidth) / 2;
    winY = (SCREEN_HEIGHT - winHeight) / 2;
}

int CTextDialog::ExitDialog(message& msg)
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
