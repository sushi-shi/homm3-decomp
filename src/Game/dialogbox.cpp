#include "includes.h"

#include "dialogbox.h"

#include "border.h"
#include "font.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "screengeometry.h"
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
    : heroWindow(0, 0, gScreen.width, gScreen.height, winType)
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
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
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
        cText, pFont->get_Name(), font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
    Widgets.push_back(pTextWidget);
    AddWidget(pTextWidget, APPEND_PRIORITY);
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
    winX = (gScreen.width - winWidth) / 2;
    winY = (gScreen.height - winHeight) / 2;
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

// Edge pieces sit every 64 pixels from the corners; on a side that is
// not a multiple of 64 the last piece is drawn against the far corner.
//
//     0 6 6 6 6 1     corners at the four ends,
//     4         5     the frame numbers of TDialogBox::Setup
//     2 7 7 7 7 3
static void AddFramePiece(heroWindow& window, int x, int y, int& id, int frame,
                          int player)
{
    iconWidget* piece = new iconWidget(x, y, TDialogBox::EDGE_SIZE,
                                       TDialogBox::EDGE_SIZE, id++,
                                       "dialgbox.def", frame);
    window.Widgets.push_back(piece);
    window.AddWidget(piece, APPEND_PRIORITY);
    window.BroadcastMessage(MESSAGE_WIDGET,
                            widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
                            piece->id, player);
}

int AddDialogBoxFrame(heroWindow& window, int firstId, int player)
{
    const int edge = TDialogBox::EDGE_SIZE;
    const int tile = TDialogBox::TILE_SIZE;
    const int width = window.width;
    const int height = window.height;
    int id = firstId;
    int x;
    int y;
    for (y = 0; y < height; y += tile) {
        for (x = 0; x < width; x += tile) {
            bitmapBorder* back = new bitmapBorder(
                x, y, min(tile, width - x), min(tile, height - y), id++,
                "diboxbck.pcx", widget::BITMAP_BORDER);
            window.Widgets.push_back(back);
            window.AddWidget(back, APPEND_PRIORITY);
        }
    }
    for (x = edge; x < width - edge; x += edge) {
        const int pieceX = min(x, width - 2 * edge);
        AddFramePiece(window, pieceX, 0, id, 6, player);
        AddFramePiece(window, pieceX, height - edge, id, 7, player);
    }
    for (y = edge; y < height - edge; y += edge) {
        const int pieceY = min(y, height - 2 * edge);
        AddFramePiece(window, 0, pieceY, id, 4, player);
        AddFramePiece(window, width - edge, pieceY, id, 5, player);
    }
    AddFramePiece(window, 0, 0, id, 0, player);
    AddFramePiece(window, width - edge, 0, id, 1, player);
    AddFramePiece(window, 0, height - edge, id, 2, player);
    AddFramePiece(window, width - edge, height - edge, id, 3, player);
    return id;
}

textWidget* AddStatusLine(heroWindow& window, int x, int y, int width, int id)
{
    bitmapBorder* bar = new bitmapBorder(x, y, width, 18, id, "HD_TStat.pcx",
                                         widget::BITMAP_BORDER);
    window.Widgets.push_back(bar);
    window.AddWidget(bar, APPEND_PRIORITY);
    textWidget* text = new textWidget(
        x, y, width, 18, "", "smalfont.fnt", font::PRIMARY, id,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    window.Widgets.push_back(text);
    window.AddWidget(text, APPEND_PRIORITY);
    return text;
}

// The dialog texture under the dialog frame's corners and sides, in a
// player's colours; the corners are drawn last and overlap on a box
// smaller than two frame pieces.
void AddPlayerFrame(std::vector<widget*>& widgets, int boxWidth,
                    int boxHeight, int player, int firstId, bool buttonsBelow)
{
    const int bottomEdge = buttonsBelow ? 10 : 7;
    const int bottomLeft = buttonsBelow ? 8 : 2;
    const int bottomRight = buttonsBelow ? 9 : 3;
    const int edge = TDialogBox::EDGE_SIZE;
    int id = firstId;
    // The texture is one tile; larger boxes repeat it.
    const int tile = TDialogBox::TILE_SIZE;
    for (int y = 0; y < boxHeight; y += tile) {
        for (int x = 0; x < boxWidth; x += tile) {
            widgets.push_back(new bitmapBorder(x, y,
                boxWidth - x < tile ? boxWidth - x : tile,
                boxHeight - y < tile ? boxHeight - y : tile, id++,
                "diboxbck.pcx", widget::BITMAP_BORDER));
        }
    }

    std::vector<iconWidget*> frame;
    int i;
    for (i = edge; i < boxWidth - edge; i += edge) {
        frame.push_back(new iconWidget(i, 0, edge, edge, id++, "dialgbox.def", 6));
        frame.push_back(new iconWidget(i, boxHeight - edge, edge, edge, id++,
                                       "dialgbox.def", bottomEdge));
    }
    for (i = edge; i < boxHeight - edge; i += edge) {
        frame.push_back(new iconWidget(0, i, edge, edge, id++, "dialgbox.def", 4));
        frame.push_back(new iconWidget(boxWidth - edge, i, edge, edge, id++,
                                       "dialgbox.def", 5));
    }
    frame.push_back(new iconWidget(0, 0, edge, edge, id++, "dialgbox.def", 0));
    frame.push_back(new iconWidget(boxWidth - edge, 0, edge, edge, id++,
                                   "dialgbox.def", 1));
    frame.push_back(new iconWidget(0, boxHeight - edge, edge, edge, id++,
                                   "dialgbox.def", bottomLeft));
    frame.push_back(new iconWidget(boxWidth - edge, boxHeight - edge,
                                   edge, edge, id++, "dialgbox.def", bottomRight));
    for (i = 0; i < static_cast<int>(frame.size()); ++i) {
        frame[i]->SetPlayerPaletteColors(player);
        widgets.push_back(frame[i]);
    }
}
