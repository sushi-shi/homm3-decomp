// Evidence: all five Dreamcast CreateWin methods add a close button
// at (10,10). The Windows and Mac dialogs use the shared mouse
// handler without that button.
#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string.h>

#include "singleselectionpopups.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "creaturetype.h"
#include "font.h"
#include "game.h"
#include "iconwdgt.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "winmgr.h"

// The popup borrows both kinds of artwork from the selection
// window. Each widget draws relative to its parent.
//
// Evidence: the two Main methods fold at 0x575a10. All three
// control destructors share 0x575a60.
class CSpriteWidget : public widget {
public:
    CSprite* m_sprite;
    int m_frame;

    DC_ADDRESS(0x12f018, 0x94)
    DC_LOC(47, 12)
    CSpriteWidget(int xPos, int yPos, CSprite* pSprite, int frame)
    {
        m_sprite = pSprite;
        // Evidence: both the original and wrapped indices are
        // stored at 0x5755f1 and 0x575627. SoD does the same.
        m_frame = frame;
        x = xPos;
        y = yPos;
        width = pSprite->GetWidth();
        height = pSprite->GetHeight();
        m_frame = frame % pSprite->GetNumFrames(0);
    }

    VA(0x00575a10, 0x10)
    DC_ADDRESS(0x12f0ac, 0x18)
    MAC_ADDRESS(0x16d20c, 0x20)
    DC_LOC(61, 2)
    virtual int Main(message& msg)
    {
        return widget::Main(msg);
    }

    DC_ADDRESS(0x12f0c4, 0x4)
    DC_LOC(67, 2)  // DC stub
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const
    {
    }

    VA(0x00575750, 0x54)
    DC_ADDRESS(0x12f0c8, 0x54)
    MAC_ADDRESS(0x16d230, 0x9c)
    DC_LOC(71, 3)
    virtual void Draw() const
    {
        m_sprite->Draw(0, m_frame, 0, 0, width, height,
            gpWindowManager->screenBitmap, parentWindow->x + x,
            parentWindow->y + y, false, true);
    }
};
SIZE(CSpriteWidget, 0x38);

class CBitmapWidget : public widget {
public:
    Bitmap816* m_image;

    DC_ADDRESS(0x12f168, 0x78)
    DC_LOC(82, 9)
    CBitmapWidget(int xPos, int yPos, Bitmap816* pImage)
    {
        m_image = pImage;
        x = xPos;
        y = yPos;
        width = pImage->GetWidth();
        height = pImage->GetHeight();
    }

    DC_ADDRESS(0x12f1e0, 0x18)
    MAC_ADDRESS(0x16d120, 0x20)
    DC_LOC(93, 2)
    virtual int Main(message& msg)
    {
        return widget::Main(msg);
    }

    DC_ADDRESS(0x12f1f8, 0x4)
    DC_LOC(99, 2)  // DC stub
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const
    {
    }

    VA(0x00575a20, 0x3e)
    DC_ADDRESS(0x12f1fc, 0x70)
    MAC_ADDRESS(0x16d144, 0x68)
    OD_ADDRESS(0x6673e0, 0x6c)
    DC_LOC(103, 4)
    virtual void Draw() const
    {
        m_image->Draw(0, 0, m_image->GetWidth(), m_image->GetHeight(),
            gpWindowManager->screenBitmap, parentWindow->x + x,
            parentWindow->y + y, true);
    }
};
SIZE(CBitmapWidget, 0x34);

VA(0x00575220, 0x40)
DC_ADDRESS(0x12de28, 0x80)
MAC_ADDRESS(0x16ba44, 0x74)
OD_ADDRESS(0x6664b0, 0x60)
DC_LOC(114, 8)
CHotspotWidget::CHotspotWidget(int xPos, int yPos, int w, int h, int widgetId)
{
    x = xPos;
    y = yPos;
    width = w;
    height = h;
    id = widgetId;
}

VA_COMPGEN(0x00575260, 0x21, SCALAR_DELETING_DTOR, CHotspotWidget)
MAC_COMPGEN_ADDRESS(0x16d2cc, 0x60, SCALAR_DELETING_DTOR, CHotspotWidget)

// A disabled hotspot still accepts right clicks for information.
// Only the left button sets the selected bit.
VA(0x00575290, 0x179)
DC_ADDRESS(0x12dea8, 0x100)
MAC_ADDRESS(0x16bab8, 0x1a4)
DC_LOC(124, 81)
int CHotspotWidget::Main(message& msg)
{
    if (is_asleep())
        return 0;

    if (!(status & WIDGET_ACTIVE))
        return widget::Main(msg);

    int mouseX;
    int mouseY;
    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    switch (msg.id) {
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        mouseX = msg.codeX - parentWindow->x;
        mouseY = msg.codeY - parentWindow->y;
        if (mouseX >= x && mouseY >= y && mouseX < x + width
            && mouseY < y + height) {
            if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
                msg.qualifier = MESSAGE_MODIFIER_RIGHT;
                msg.codeX = WIDGET_RIGHT_SELECT;
            } else {
                status |= WIDGET_SELECTED;
                msg.codeX = WIDGET_SELECT;
            }
            msg.id = MESSAGE_WIDGET;
            msg.codeY = id;
            return MESSAGE_DISPATCH_FORWARD;
        }
        return 0;

    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_UP:
        if (status & WIDGET_SELECTED) {
            status &= ~WIDGET_SELECTED;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = WIDGET_DESELECT;
            msg.codeY = id;
            // Retail bug: changing msg.id above prevents this test
            // from setting the right-button modifier.
            if (msg.id == MESSAGE_RIGHT_BUTTON_UP)
                msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            return MESSAGE_DISPATCH_FORWARD;
        }
        return 0;
    }
    return widget::Main(msg);
}

VA(0x00575410, 0x20)
DC_ADDRESS(0x12dfa8, 0x48)
MAC_ADDRESS(0x16bc5c, 0x54)
DC_LOC(214, 2)
CBonusDlg::CBonusDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
}

VA_COMPGEN(0x005754c0, 0x21, SCALAR_DELETING_DTOR, CBonusDlg)
MAC_COMPGEN_ADDRESS(0x160a30, 0x6c, SCALAR_DELETING_DTOR, CBonusDlg)

VA(0x005754f0, 0x254)
DC_ADDRESS(0x12dff0, 0x1dc)
MAC_ADDRESS(0x16bcb0, 0x2a4)
OD_ADDRESS(0x666b00, 0x214)
DC_LOC(218, 13)
bool CBonusDlg::CreateWin(const char* title, CSprite* sprite, int frame,
                          const char* botTitle, const char* description)
{
    if (!Setup((SCREEN_WIDTH - 200) / 2, (SCREEN_HEIGHT - 150) / 2,
               200, 150))
        return false;
    Add(new textWidget(10, 26, width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new CSpriteWidget((width - sprite->GetWidth()) / 2, 60, sprite, frame));
    Add(new textWidget(10, 95, width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new textWidget(15, 120, width - 30, height - 120, description,
        "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    return true;
}

VA_COMPGEN(0x005757b0, 0x21, SCALAR_DELETING_DTOR, CSpriteWidget)
MAC_COMPGEN_ADDRESS(0x16d1ac, 0x60, SCALAR_DELETING_DTOR, CSpriteWidget)

VA(0x005757e0, 0x226)
DC_ADDRESS(0x12e1cc, 0x1d4)
MAC_ADDRESS(0x16bf54, 0x25c)
OD_ADDRESS(0x667030, 0x210)
DC_LOC(234, 12)
bool CBonusDlg::CreateWin(const char* title, Bitmap816* pImage,
                          const char* botTitle, const char* description)
{
    if (!Setup((SCREEN_WIDTH - 200) / 2, (SCREEN_HEIGHT - 150) / 2,
               200, 150))
        return false;
    Add(new textWidget(10, 26, width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new CBitmapWidget((width - pImage->GetWidth()) / 2, 60, pImage));
    Add(new textWidget(10, 95, width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new textWidget(15, 120, width - 30, height - 120, description,
        "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    return true;
}

VA_COMPGEN(0x00575a60, 0x5, IMPLICIT_DTOR, CBitmapWidget)
MAC_COMPGEN_ADDRESS(0x16d0c0, 0x60, IMPLICIT_DTOR, CBitmapWidget)

VA(0x00575a70, 0x20)
DC_ADDRESS(0x12e3a0, 0x50)
MAC_ADDRESS(0x16c1b0, 0x54)
DC_LOC(255, 2)
CHeroDlg::CHeroDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
}

VA(0x00575a90, 0x380)
DC_ADDRESS(0x12e3f0, 0x29e)
MAC_ADDRESS(0x16c204, 0x3e4)
OD_ADDRESS(0x667580, 0x3b0)
DC_LOC(260, 23)
bool CHeroDlg::CreateWin(Bitmap816* heroPick, const char* heroName,
                         CSprite* specialtyIcon, int frame,
                         const char* specialtyName, const char* desc)
{
    char sTemp[256];

    if (!Setup((SCREEN_WIDTH - 300) / 2, (SCREEN_HEIGHT - 256) / 2,
               300, 256))
        return false;

    Add(new textWidget(30, 26, width - 60, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_STARTING_HERO_CAPTION], "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new CBitmapWidget((width - heroPick->GetWidth()) / 2, 56, heroPick));

    sprintf(sTemp, DATA_COMPGEN(
        0x0066033c, rolloverOwnedObjectFormat, "%s - %s"), heroName, desc);
    Add(new textWidget(30, 91, width - 60, 18, sTemp,
        "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Add(new textWidget(30, 122, width - 60, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_HERO_SPECIALTY_CAPTION], "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new CSpriteWidget((width - specialtyIcon->GetWidth()) / 2, 149,
        specialtyIcon, frame));
    Add(new textWidget(30, specialtyIcon->GetHeight() + 151, width - 60, 36,
        specialtyName, "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    return true;
}

VA(0x00575e10, 0x20)
DC_ADDRESS(0x12e690, 0x78)
MAC_ADDRESS(0x16c5e8, 0x54)
DC_LOC(298, 2)
CTownDlg::CTownDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
}

VA_COMPGEN(0x00575e30, 0x21, SCALAR_DELETING_DTOR, CHeroDlg)
MAC_COMPGEN_ADDRESS(0x160a9c, 0x6c, SCALAR_DELETING_DTOR, CHeroDlg)

// Town creatures in dwelling order. Each portrait occupies 32 by
// 32 pixels. Positions are relative to the 256-pixel-wide popup.
//
//   y=159          [0]       [1]       [2]
//   y=193         name      name      name
//              x=60       112       164
//
//   y=235      [3]       [4]       [5]       [6]
//   y=267     name      name      name      name
//          x=40        92       144       196
//
// The labels start 10 pixels left of each picture and span 52 pixels.
//
// Evidence: SoD 0x667ab0 and Mac use the base half of gDwellingType
// directly. Dreamcast calls GetBaseCreature. Deriving each label
// from iconX agrees with Mac 0x16c9dc. A second running coordinate
// changes the Windows frame.
VA(0x00575e60, 0x670)
DC_ADDRESS(0x12e708, 0x3be)
MAC_ADDRESS(0x16c63c, 0x52c)
DC_LOC(302, 53)
bool CTownDlg::CreateWin(CSprite* town, int frame, TTownType townType)
{
    if (!Setup((SCREEN_WIDTH - 256) / 2, (SCREEN_HEIGHT - 320) / 2,
               256, 320))
        return false;

    Add(new textWidget(10, 26, width - 20, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_TOWN_ALIGNMENT_CAPTION], "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new CSpriteWidget((width - town->GetWidth()) / 2, 60, town, frame));
    Add(new textWidget(10, 95, width - 20, 18,
        townManager::GetTownTypeName(townType), "smalfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Add(new textWidget(10, 127, width - 20, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_ASSOCIATED_CREATURES_CAPTION], "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    // Dead in retail (redundant; SoD 3.1 /Od 0x667cc7, unconfirmed in Complete):
    // The first row replaces 35 with an offset from the center.
    int iconX = 35;
    int spacing;
    int centerX = width / 2;
    iconWidget* portrait;
    TCreatureType creature;
    int slot;
    iconX = centerX - 68;
    spacing = 52;
    for (slot = 0; slot < 3; ++slot) {
        creature = gDwellingType[townType][slot];
        portrait = new iconWidget(
            iconX, 159, 32, 32, slot, "cprsmall.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        Add(portrait);
        portrait->SetIconFrame(creature + 2);
        Add(new textWidget(iconX - 10, 193, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        iconX += spacing;
    }

    iconX = centerX - 88;
    spacing = 52;
    for (slot = 3; slot < kNumCreatureTypesPerTown; ++slot) {
        creature = gDwellingType[townType][slot];
        portrait = new iconWidget(
            iconX, 235, 32, 32, slot, "cprsmall.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        Add(portrait);
        portrait->SetIconFrame(creature + 2);
        Add(new textWidget(iconX - 10, 267, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        iconX += spacing;
    }
    return true;
}

MAC_COMPGEN_ADDRESS(0x160b08, 0x6c, IMPLICIT_DTOR, CTownDlg)

VA(0x005764d0, 0x53)
DC_ADDRESS(0x12eac8, 0x5c)
MAC_ADDRESS(0x16cb68, 0x64)
OD_ADDRESS(0x6680c0, 0x64)
DC_LOC(359, 3)
CTeamAlignmentDlg::CTeamAlignmentDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
    GetTeams();
}

VA_COMPGEN(0x00576530, 0x5, IMPLICIT_DTOR, CTeamAlignmentDlg)
MAC_COMPGEN_ADDRESS(0x160b74, 0x6c, IMPLICIT_DTOR, CTeamAlignmentDlg)

// A team occupies 50 pixels. Center its flags as a single strip,
// leaving three pixels between adjacent flags. A row for colors
// 0, 3 and 7 uses the mask 10001001 (bit 7 on the left).
//
//       +---------------+   +---------------+   +---------------+
//       |    color 0    |   |    color 3    |   |    color 7    |
//       +---------------+   +---------------+   +---------------+
//          15 pixels      3     15 pixels     3     15 pixels
//
// The frame height goes to the next 64-pixel boundary.
VA(0x00576540, 0x3e8)
DC_ADDRESS(0x12eb24, 0x256)
MAC_ADDRESS(0x16cbcc, 0x2b0)
DC_LOC(365, 43)
bool CTeamAlignmentDlg::CreateWin()
{
    int dialogHeight = ((teamCount * 50 + 56) / EDGE_SIZE + 1) * EDGE_SIZE;
    if (!Setup((SCREEN_WIDTH - 256) / 2, (SCREEN_HEIGHT - dialogHeight) / 2,
               256, dialogHeight))
        return false;

    Add(new textWidget(10, 20, width - 20, 36,
        (*GameText)[GENERAL_TEXT_TEAM_ALIGNMENTS_CAPTION], "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    char sTemp[256];
    int numPlayers;
    int rowWidth;
    int xStart;
    int yStart = 56;
    int xOffset;
    for (int team = 0; team < teamCount; ++team) {
        sprintf(sTemp, (*GameText)[GENERAL_TEXT_TEAM_NUMBER_FORMAT], team + 1);
        Add(new textWidget(10, yStart + team * 50, width - 20, 18, sTemp,
            "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

        numPlayers = CountNumPlayers(team);
        rowWidth = numPlayers * 15 + (numPlayers - 1) * 3;
        xStart = (width - rowWidth) / 2;
        xOffset = 0;
        for (int player = 0; player < kNumPlayers; ++player) {
            if (teams[team] & (1 << player)) {
                iconWidget* flag = new iconWidget(
                    xStart + xOffset * 18, yStart + team * 50 + 20, 15, 20,
                    -1, "itgflags.def",
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                flag->send_message(widget::WIDGET_SET_ICON_FRAME, player);
                Add(flag);
                ++xOffset;
            }
        }
    }
    return true;
}

DC_ADDRESS(0x12ed7c, 0x58)
MAC_ADDRESS(0x16ce7c, 0xd4)
DC_LOC(411, 9)
int CTeamAlignmentDlg::CountNumPlayers(int teamNbr)
{
    int count = 0;
    for (int player = 0; player < kNumPlayers; ++player) {
        if (teams[teamNbr] & (1 << player))
            ++count;
    }
    return count;
}

VA(0x00576930, 0xd1)
DC_ADDRESS(0x12edd4, 0xd8)
MAC_ADDRESS(0x16cf50, 0x170)
DC_LOC(424, 31)
void CTeamAlignmentDlg::GetTeams()
{
    unsigned char playerTeamed[kNumPlayers] = { 0 };
    int player;

    memset(teams, 0, sizeof(teams));
    teamCount = 0;
    for (player = 0; player < kNumPlayers; ++player) {
        if (gpGame->sSetup.playerPos[player] < 0)
            continue;
        if (playerTeamed[player])
            continue;
        teams[teamCount] = 1 << player;
        playerTeamed[player] = 1;
        for (int other = player + 1; other < kNumPlayers; ++other) {
            if (gpGame->sSetup.playerPos[other] < 0)
                continue;
            if (gpGame->OnSameTeam(player, other)) {
                playerTeamed[other] = 1;
                teams[teamCount] |= 1 << other;
            }
        }
        ++teamCount;
    }
}

VA_COMPGEN(0x00574ce0, 0x2F, VECTOR_UCOPY, widget)
