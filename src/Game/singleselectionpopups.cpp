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
#include "screengeometry.h"

// The popups' sizes; the list of teams is as tall as its rows.
enum EPopupSize {
    BONUS_POPUP_WIDTH = 200,
    BONUS_POPUP_HEIGHT = 150,
    HERO_POPUP_WIDTH = 300,
    HERO_POPUP_HEIGHT = 256,
    TOWN_POPUP_WIDTH = 256,
    TOWN_POPUP_HEIGHT = 320,
    TEAM_POPUP_WIDTH = 256
};

// The popup borrows both kinds of artwork from the selection
// window. Each widget draws relative to its parent.
class CSpriteWidget : public widget {
public:
    CSprite* m_sprite;
    i32 m_frame;

    CSpriteWidget(i32 xPos, i32 yPos, CSprite* pSprite, i32 frame)
    {
        m_sprite = pSprite;
        m_frame = frame;
        x = xPos;
        y = yPos;
        width = pSprite->GetWidth();
        height = pSprite->GetHeight();
        m_frame = frame % pSprite->GetNumFrames();
    }

    virtual i32 Main(message& msg)
    {
        return widget::Main(msg);
    }

    virtual void zBufferDraw(u16* zBuffer, i32 id) const
    {
    }

    virtual void Draw() const
    {
        m_sprite->Draw(0, m_frame, 0, 0, width, height,
            gpWindowManager->screenBitmap, parentWindow->x + x,
            parentWindow->y + y, false, true);
    }
};

class CBitmapWidget : public widget {
public:
    Bitmap816* m_image;

    CBitmapWidget(i32 xPos, i32 yPos, Bitmap816* pImage)
    {
        m_image = pImage;
        x = xPos;
        y = yPos;
        width = pImage->GetWidth();
        height = pImage->GetHeight();
    }

    virtual i32 Main(message& msg)
    {
        return widget::Main(msg);
    }

    virtual void zBufferDraw(u16* zBuffer, i32 id) const
    {
    }

    virtual void Draw() const
    {
        m_image->Draw(0, 0, m_image->GetWidth(), m_image->GetHeight(),
            gpWindowManager->screenBitmap, parentWindow->x + x,
            parentWindow->y + y, true);
    }
};

CHotspotWidget::CHotspotWidget(i32 xPos, i32 yPos, i32 w, i32 h, i32 widgetId)
{
    x = xPos;
    y = yPos;
    width = w;
    height = h;
    id = widgetId;
}

// A disabled hotspot still accepts right clicks for information.
// Only the left button sets the selected bit.
i32 CHotspotWidget::Main(message& msg)
{
    if (is_asleep())
        return 0;

    if (!(status & WIDGET_ACTIVE))
        return widget::Main(msg);

    i32 mouseX;
    i32 mouseY;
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

CBonusDlg::CBonusDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
}

bool CBonusDlg::CreateWin(const char* title, CSprite* sprite, i32 frame,
                          const char* botTitle, const char* description)
{
    if (!Setup(gScreen.originX + (LAYOUT_WIDTH - BONUS_POPUP_WIDTH) / 2,
               gScreen.originY + (LAYOUT_HEIGHT - BONUS_POPUP_HEIGHT) / 2,
               200, 150))
        return false;
    Add(new textWidget(10, 26, width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new CSpriteWidget((width - sprite->GetWidth()) / 2, 60, sprite, frame));
    Add(new textWidget(10, 95, width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new textWidget(15, 120, width - 30, height - 120, description,
        "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    return true;
}

bool CBonusDlg::CreateWin(const char* title, Bitmap816* pImage,
                          const char* botTitle, const char* description)
{
    if (!Setup(gScreen.originX + (LAYOUT_WIDTH - BONUS_POPUP_WIDTH) / 2,
               gScreen.originY + (LAYOUT_HEIGHT - BONUS_POPUP_HEIGHT) / 2,
               200, 150))
        return false;
    Add(new textWidget(10, 26, width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new CBitmapWidget((width - pImage->GetWidth()) / 2, 60, pImage));
    Add(new textWidget(10, 95, width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new textWidget(15, 120, width - 30, height - 120, description,
        "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    return true;
}

CHeroDlg::CHeroDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
}

bool CHeroDlg::CreateWin(Bitmap816* heroPick, const char* heroName,
                         CSprite* specialtyIcon, i32 frame,
                         const char* specialtyName, const char* desc)
{
    char sTemp[256];

    if (!Setup(gScreen.originX + (LAYOUT_WIDTH - HERO_POPUP_WIDTH) / 2,
               gScreen.originY + (LAYOUT_HEIGHT - HERO_POPUP_HEIGHT) / 2,
               300, 256))
        return false;

    Add(new textWidget(30, 26, width - 60, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_STARTING_HERO_CAPTION], "medfont.fnt", font::PRIMARY,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new CBitmapWidget((width - heroPick->GetWidth()) / 2, 56, heroPick));

    sprintf(sTemp, "%s - %s", heroName, desc);
    Add(new textWidget(30, 91, width - 60, 18, sTemp,
        "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));

    Add(new textWidget(30, 122, width - 60, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_HERO_SPECIALTY_CAPTION], "medfont.fnt", font::PRIMARY,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new CSpriteWidget((width - specialtyIcon->GetWidth()) / 2, 149,
        specialtyIcon, frame));
    Add(new textWidget(30, specialtyIcon->GetHeight() + 151, width - 60, 36,
        specialtyName, "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    return true;
}

CTownDlg::CTownDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
}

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
bool CTownDlg::CreateWin(CSprite* town, i32 frame, TTownType townType)
{
    if (!Setup(gScreen.originX + (LAYOUT_WIDTH - TOWN_POPUP_WIDTH) / 2,
               gScreen.originY + (LAYOUT_HEIGHT - TOWN_POPUP_HEIGHT) / 2,
               256, 320))
        return false;

    Add(new textWidget(10, 26, width - 20, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_TOWN_ALIGNMENT_CAPTION], "medfont.fnt", font::PRIMARY,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new CSpriteWidget((width - town->GetWidth()) / 2, 60, town, frame));
    Add(new textWidget(10, 95, width - 20, 18,
        townManager::GetTownTypeName(townType), "smalfont.fnt", font::PRIMARY,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Add(new textWidget(10, 127, width - 20, 36,
        (*GameText)[GENERAL_TEXT_SCENARIO_ASSOCIATED_CREATURES_CAPTION], "medfont.fnt", font::PRIMARY,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));

    // Redundant.
    // The first row replaces 35 with an offset from the center.
    i32 iconX = 35;
    i32 spacing;
    i32 centerX = width / 2;
    iconWidget* portrait;
    TCreatureType creature;
    i32 slot;
    iconX = centerX - 68;
    spacing = 52;
    for (slot = 0; slot < 3; ++slot) {
        creature = gDwellingType[townType][slot];
        portrait = new iconWidget(
            iconX, 159, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
            slot, "cprsmall.def");
        Add(portrait);
        portrait->SetIconFrame(creature + CREATURE_PORTRAIT_FIRST_FRAME);
        Add(new textWidget(iconX - 10, 193, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
        iconX += spacing;
    }

    iconX = centerX - 88;
    spacing = 52;
    for (slot = 3; slot < kNumCreatureTypesPerTown; ++slot) {
        creature = gDwellingType[townType][slot];
        portrait = new iconWidget(
            iconX, 235, SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
            slot, "cprsmall.def");
        Add(portrait);
        portrait->SetIconFrame(creature + CREATURE_PORTRAIT_FIRST_FRAME);
        Add(new textWidget(iconX - 10, 267, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
        iconX += spacing;
    }
    return true;
}

CTeamAlignmentDlg::CTeamAlignmentDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW, newGameMode)
{
    GetTeams();
}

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
bool CTeamAlignmentDlg::CreateWin()
{
    i32 dialogHeight = ((teamCount * 50 + 56) / EDGE_SIZE + 1) * EDGE_SIZE;
    if (!Setup(gScreen.originX + (LAYOUT_WIDTH - TEAM_POPUP_WIDTH) / 2,
               gScreen.originY + (LAYOUT_HEIGHT - dialogHeight) / 2,
               256, dialogHeight))
        return false;

    Add(new textWidget(10, 20, width - 20, 36,
        (*GameText)[GENERAL_TEXT_TEAM_ALIGNMENTS_CAPTION], "medfont.fnt", font::PRIMARY,
        NO_WIDGET_ID, font::CENTER_JUSTIFIED));

    char sTemp[256];
    i32 numPlayers;
    i32 rowWidth;
    i32 xStart;
    i32 yStart = 56;
    i32 xOffset;
    for (i32 team = 0; team < teamCount; ++team) {
        sprintf(sTemp, (*GameText)[GENERAL_TEXT_TEAM_NUMBER_FORMAT], team + 1);
        Add(new textWidget(10, yStart + team * 50, width - 20, 18, sTemp,
            "smalfont.fnt", font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));

        numPlayers = CountNumPlayers(team);
        rowWidth = numPlayers * FLAG_WIDTH + (numPlayers - 1) * 3;
        xStart = (width - rowWidth) / 2;
        xOffset = 0;
        for (i32 player = 0; player < kNumPlayers; ++player) {
            if (teams[team] & (1 << player)) {
                iconWidget* flag = new iconWidget(
                    xStart + xOffset * (FLAG_WIDTH + 3), yStart + team * 50 + 20,
                    FLAG_WIDTH, FLAG_HEIGHT, NO_WIDGET_ID, "itgflags.def");
                flag->send_message(widget::WIDGET_SET_ICON_FRAME, player);
                Add(flag);
                ++xOffset;
            }
        }
    }
    return true;
}

i32 CTeamAlignmentDlg::CountNumPlayers(i32 teamNbr)
{
    i32 count = 0;
    for (i32 player = 0; player < kNumPlayers; ++player) {
        if (teams[teamNbr] & (1 << player))
            ++count;
    }
    return count;
}

void CTeamAlignmentDlg::GetTeams()
{
    u8 playerTeamed[kNumPlayers] = { 0 };
    i32 player;

    memset(teams, 0, sizeof(teams));
    teamCount = 0;
    for (player = 0; player < kNumPlayers; ++player) {
        if (gpGame->sSetup.playerPos[player] < 0)
            continue;
        if (playerTeamed[player])
            continue;
        teams[teamCount] = 1 << player;
        playerTeamed[player] = 1;
        for (i32 other = player + 1; other < kNumPlayers; ++other) {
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
