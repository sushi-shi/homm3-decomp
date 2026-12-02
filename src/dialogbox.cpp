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

VA(0x0048fdc0, 0x6F)
DC_ADDRESS(0x081748, 0x68)
MAC_ADDRESS(0x0a1500, 0x74)
TDialogBox::TDialogBox(int winX, int winY, int winWidth,
                       int winHeight, unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    setup(winX, winY, winWidth, winHeight);
}

VA_COMPGEN(0x0048fe30, 0x21, SCALAR_DELETING_DTOR, TDialogBox)

VA(0x0048fe60, 0x2A)
DC_ADDRESS(0x0817b0, 0x48)
MAC_ADDRESS(0x0a1574, 0x4c)
TDialogBox::TDialogBox(unsigned winType)
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, winType)
{
}

VA(0x0048fe90, 0x6B)
DC_ADDRESS(0x0817f8, 0x62)
MAC_ADDRESS(0x0a15c0, 0xac)
TDialogBox::~TDialogBox()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA(0x0048ff00, 0x833)
DC_ADDRESS(0x08185c, 0x52e)
MAC_ADDRESS(0x0a166c, 0xa48)
unsigned char TDialogBox::setup(int winX, int winY,
                                int winWidth, int winHeight)
{
    m_x = winX;
    m_y = winY;

    int id = 200;
    int tilesWide = winWidth / TILE_SIZE;
    int tilesHigh = winHeight / TILE_SIZE;
    const int tilesWide2 = (winWidth + EDGE_SIZE - 1) / EDGE_SIZE;
    const int tilesHigh2 = (winHeight + EDGE_SIZE - 1) / EDGE_SIZE;
    m_width = tilesWide2 * EDGE_SIZE;
    m_height = tilesHigh2 * EDGE_SIZE;

    m_widgets.reserve(tilesWide * tilesHigh + tilesWide2 * tilesHigh2);

    int row;
    int column;
    for (row = 0; row < tilesHigh; ++row) {
        for (column = 0; column < tilesWide; ++column) {
            m_widgets.push_back(new bitmapBorder(
                column * TILE_SIZE, row * TILE_SIZE,
                TILE_SIZE, TILE_SIZE, id++, "diboxbck.pcx", 0x800));
        }
    }

    const int moreWidth = m_width - tilesWide * TILE_SIZE;
    if (moreWidth > 0 && tilesHigh > 0) {
        for (row = 0; row < tilesHigh; ++row) {
            m_widgets.push_back(new bitmapBorder(
                tilesWide * TILE_SIZE, row * TILE_SIZE,
                moreWidth, TILE_SIZE, id++, "diboxbck.pcx", 0x800));
        }
    }

    const int moreHeight = m_height - tilesHigh * TILE_SIZE;
    if (moreHeight > 0 && tilesWide > 0) {
        for (column = 0; column < tilesWide; ++column) {
            m_widgets.push_back(new bitmapBorder(
                column * TILE_SIZE, tilesHigh * TILE_SIZE,
                TILE_SIZE, moreHeight, id++, "diboxbck.pcx", 0x800));
        }
    }

    if (moreWidth > 0 && moreHeight > 0) {
        m_widgets.push_back(new bitmapBorder(
            tilesWide * TILE_SIZE, tilesHigh * TILE_SIZE,
            moreWidth, moreHeight, id++, "diboxbck.pcx", 0x800));
    }

    m_beginId = id;

    m_widgets.push_back(new iconWidget(
        0, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        m_width - EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        1, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        0, m_height - EDGE_SIZE, EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    m_widgets.push_back(new iconWidget(
        m_width - EDGE_SIZE, m_height - EDGE_SIZE,
        EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
        3, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    int edge;
    for (edge = 1; edge < tilesWide2 - 1; ++edge) {
        m_widgets.push_back(new iconWidget(
            edge * EDGE_SIZE, 0, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 6, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN));
        m_widgets.push_back(new iconWidget(
            edge * EDGE_SIZE, m_height - EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            7, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    for (edge = 1; edge < tilesHigh2 - 1; ++edge) {
        m_widgets.push_back(new iconWidget(
            0, edge * EDGE_SIZE, EDGE_SIZE, EDGE_SIZE,
            id++, "dialgbox.def", 4, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN));
        m_widgets.push_back(new iconWidget(
            m_width - EDGE_SIZE, edge * EDGE_SIZE,
            EDGE_SIZE, EDGE_SIZE, id++, "dialgbox.def",
            5, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    m_endId = id - 1;
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }

    return 1;
}

VA_COMPGEN(0x00490740, 0x21, SCALAR_DELETING_DTOR, CTextDialog)

VA_COMPGEN(0x00490770, 0x6B, IMPLICIT_DTOR, CTextDialog)
MAC_COMPGEN_ADDRESS(0x0a23a8, 0x60, IMPLICIT_DTOR, CTextDialog)

// Original: CTextDialog::CTextDialog; dialogbox.cpp:139
DC_ADDRESS(0x081d8c, 0x74)
CTextDialog::CTextDialog(const char* text, font* currentFont, unsigned winType)
    : TDialogBox(winType), m_textWidget(NULL)
{
    setup(text, currentFont);
}

VA(0x004907e0, 0x31)
DC_ADDRESS(0x081e00, 0x38)
MAC_ADDRESS(0x0a20b4, 0x40)
CTextDialog::CTextDialog(unsigned winType)
    : TDialogBox(winType)
{
    m_textWidget = NULL;
}

VA(0x00490820, 0x26B)
DC_ADDRESS(0x081e38, 0xc8)
MAC_ADDRESS(0x0a20f4, 0x17c)
unsigned char CTextDialog::setup(const char* text, font* currentFont)
{
    int winX;
    int winY;
    int winWidth;
    int winHeight;

    calcDimensions(text, currentFont, winX, winY, winWidth, winHeight);
    m_x = winX;
    m_y = winY;
    m_width = winWidth;
    m_height = winHeight;
    TDialogBox::setup(winX, winY, winWidth, winHeight);

    m_textWidget = new textWidget(
        20, 40, winWidth - 40, winHeight - 40,
        text, currentFont->get_Name(), font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_textWidget);
    addWidget(m_textWidget, -1);
    return 1;
}

VA(0x00490a90, 0x8C)
DC_ADDRESS(0x081f00, 0x98)
MAC_ADDRESS(0x0a2270, 0xd4)
void CTextDialog::calcDimensions(const char* text, font* currentFont,
                                 int& winX, int& winY,
                                 int& winWidth, int& winHeight)
{
    int lines = currentFont->LineLength(text, 344);
    winHeight = currentFont->fs.height;
    winHeight *= lines;
    winWidth = currentFont->LongestLineWidth(text);
    if (winWidth > 344)
        winWidth = currentFont->LongestWrappedLineWidth(text, 344);

    winWidth = ((winWidth + EDGE_SIZE - 1) & ~(EDGE_SIZE - 1)) + 40;
    winHeight += 40;
    winX = (WINDOW_SCREEN_WIDTH - winWidth) / 2;
    winY = (WINDOW_SCREEN_HEIGHT - winHeight) / 2;
}

VA(0x00490b20, 0x2C)
DC_ADDRESS(0x081f98, 0x16)
MAC_ADDRESS(0x0a2344, 0x2c)
int CTextDialog::exitDialog(message& msg)
{
    msg.m_id = MESSAGE_WIDGET;
    gpWindowManager->m_dialogReturn = msg.m_codeY;
    msg.m_codeY = widget::WIDGET_END_DIALOG;
    msg.m_codeX = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x00490b50, 0x17)
DC_ADDRESS(0x081fb0, 0x50)
MAC_ADDRESS(0x0a2370, 0x38)
void CTextDialog::updateText(const char* newText)
{
    if (m_textWidget)
        m_textWidget->setText(newText);
}
