// Popup-dialog family.

#include "includes.h"

#include "singleselectionpopups.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "csprite.h"
#include "creaturetype.h"
#include "font.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "remote.h"
#include "resourcemanager.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "winmgr.h"

// ============================================================================
// CHotspotWidget - a bare rectangular click target.
// ============================================================================
CHotspotWidget::CHotspotWidget(int xPos, int yPos, int w, int h, int widgetId)
{
    x = xPos;
    y = yPos;
    width = w;
    height = h;
    id = widgetId;
}

// The right-button-up arm tests the selected state positively, performs
// deselection inside that arm, then returns zero if unselected.
int CHotspotWidget::Main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;

    if (!(status & WIDGET_ACTIVE))
        return widget::Main(msg);

    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    switch (msg.id) {
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN: {
        int mouseX = msg.codeX - parentWindow->x;
        int mouseY = msg.codeY - parentWindow->y;
        if (mouseX < x || mouseY < y || mouseX >= x + width
            || mouseY >= y + height)
            return 0;
        if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
            msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            msg.codeX = WIDGET_RIGHT_SELECT;
        } else {
            status |= WIDGET_SELECTED;
            msg.codeX = WIDGET_SELECT;
        }
        msg.id = MESSAGE_WIDGET;
        msg.codeY = id;
        return 2;
    }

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
            return 2;
        }
        return 0;
    }
    return widget::Main(msg);
}

// ============================================================================
// CBonusDlg - the two-CreateWin bonus dialog.
// ============================================================================
CBonusDlg::CBonusDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW,
                      newGameMode)
{
}

bool CBonusDlg::CreateWin(const char* title, CSprite* sprite, int frame, const char* botTitle, const char* description)
{
    if (!Setup(300, 225, 200, 150))
        return false;
    Add(new textWidget(10, 26, width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new CSpriteWidget((width - sprite->GetWidth()) / 2, 60, sprite, frame));
    Add(new textWidget(10, 95, width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new textWidget(15, 120, width - 30, height - 120, description,
        "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    return true;
}

// ============================================================================
// CSpriteWidget - a widget wrapping a CSprite.
// ============================================================================
void CSpriteWidget::Draw() const
{
    m_sprite->Draw(0, m_frame, 0, 0, width, height,
        gpWindowManager->screenBitmap, x + parentWindow->x,
        y + parentWindow->y, false, true);
}

// Stores the sprite/frame past the widget base and normalises frame
// against sequence 0's count.
CSpriteWidget::CSpriteWidget(int xPos, int yPos, CSprite* pSprite, int frame)
{
    m_sprite = pSprite;
    m_frame = frame;
    x = xPos;
    y = yPos;
    width = pSprite->GetWidth();
    height = pSprite->GetHeight();
    m_frame %= pSprite->GetNumFrames(0);
}

// Shares the empty two-argument body.
void CSpriteWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

bool CBonusDlg::CreateWin(const char* title, Bitmap816* pImage, const char* botTitle, const char* description)
{
    if (!Setup(300, 225, 200, 150))
        return false;
    Add(new textWidget(10, 26, width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new CBitmapWidget((width - pImage->GetWidth()) / 2, 60, pImage));
    Add(new textWidget(10, 95, width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new textWidget(15, 120, width - 30, height - 120, description,
        "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    return true;
}

int CSpriteWidget::Main(message& msg)
{
    return widget::Main(msg);
}

// ============================================================================
// CBitmapWidget - a widget wrapping a Bitmap816.
// ============================================================================
void CBitmapWidget::Draw() const
{
    m_image->Draw(0, 0, m_image->GetWidth(), m_image->GetHeight(),
        gpWindowManager->screenBitmap, x + parentWindow->x,
        y + parentWindow->y, true);
}

// Stores the image past the widget base with the bitmap's own extent.
CBitmapWidget::CBitmapWidget(int xPos, int yPos, Bitmap816* pImage)
{
    m_image = pImage;
    x = xPos;
    y = yPos;
    width = pImage->GetWidth();
    height = pImage->GetHeight();
}

// Shares CSpriteWidget::Main's body.
int CBitmapWidget::Main(message& msg)
{
    return widget::Main(msg);
}

void CBitmapWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

// ============================================================================
// CHeroDlg
// ============================================================================
CHeroDlg::CHeroDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW,
                      newGameMode)
{
}

bool CHeroDlg::CreateWin(Bitmap816* heroPick, const char* heroName, CSprite* specialtyIcon, int frame, const char* specialtyName, const char* desc)
{
    char sTemp[256];

    if (!Setup(250, 172, 300, 256))
        return false;

    Add(new textWidget(30, 26, width - 60, 36,
        GameText->GetText(GENERAL_TEXT_SCENARIO_STARTING_HERO_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new CBitmapWidget((width - heroPick->GetWidth()) / 2, 56, heroPick));

    sprintf(sTemp, "%s - %s", heroName, desc);
    Add(new textWidget(30, 91, width - 60, 18, sTemp,
        "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));

    Add(new textWidget(30, 122, width - 60, 36,
        GameText->GetText(GENERAL_TEXT_SCENARIO_HERO_SPECIALTY_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new CSpriteWidget((width - specialtyIcon->GetWidth()) / 2, 149,
        specialtyIcon, frame));
    Add(new textWidget(30, specialtyIcon->GetHeight() + 151, width - 60, 36,
        specialtyName, "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, 8));
    return true;
}

// ============================================================================
// CTownDlg
// ============================================================================
CTownDlg::CTownDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW,
                      newGameMode)
{
}

bool CTownDlg::CreateWin(CSprite* town, int frame, TTownType townType)
{
    if (!Setup(272, 140, 256, 320))
        return false;

    Add(new textWidget(10, 26, width - 20, 36,
        GameText->GetText(GENERAL_TEXT_SCENARIO_TOWN_ALIGNMENT_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new CSpriteWidget((width - town->GetWidth()) / 2, 60, town, frame));
    Add(new textWidget(10, 95, width - 20, 18,
        townManager::GetTownTypeName(townType), "smalfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    Add(new textWidget(10, 127, width - 20, 36,
        GameText->GetText(GENERAL_TEXT_SCENARIO_ASSOCIATED_CREATURES_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));

    int centerX = width / 2;
    int iconX = centerX - 68;
    int iconY = 159;
    int textY = 193;
    int slot;
    for (slot = 0; slot < 3; ++slot) {
        TCreatureType creature = GetBaseCreature(townType, slot);
        iconWidget* portrait = new iconWidget(
            iconX, iconY, 32, 32, slot, "cprsmall.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        Add(portrait);
        portrait->SetIconFrame(creature + 2);
        Add(new textWidget(iconX - 10, textY, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
        iconX += 52;
    }

    iconX = centerX - 88;
    iconY = 235;
    textY = 267;
    for (slot = 3; slot < TOWN_DWELLING_COUNT; ++slot) {
        TCreatureType creature = GetBaseCreature(townType, slot);
        iconWidget* portrait = new iconWidget(
            iconX, iconY, 32, 32, slot, "cprsmall.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        Add(portrait);
        portrait->SetIconFrame(creature + 2);
        Add(new textWidget(iconX - 10, textY, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
        iconX += 52;
    }
    return true;
}

// ============================================================================
// CTeamAlignmentDlg
// ============================================================================
CTeamAlignmentDlg::CTeamAlignmentDlg(bool newGameMode)
    : CSingleSelPopup(SAVEBACK | DROP_SHADOW,
                      newGameMode)
{
    GetTeams();
}

bool CTeamAlignmentDlg::CreateWin()
{
    int xStart;
    char sTemp[256];
    int dialogHeight = ((teamCount * 50 + 56) / 64 + 1) * 64;
    if (!Setup(272, (WINDOW_SCREEN_HEIGHT - dialogHeight) / 2, 256,
               dialogHeight))
        return false;

    Add(new textWidget(10, 20, width - 20, 36,
        GameText->GetText(GENERAL_TEXT_TEAM_ALIGNMENTS_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));

    for (int team = 0; team < teamCount; ++team) {
        int rowY = team * 50 + 56;
        sprintf(sTemp, GameText->GetText(GENERAL_TEXT_TEAM_NUMBER_FORMAT), team + 1);
        Add(new textWidget(10, rowY, width - 20, 18, sTemp,
            "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));

        int rowWidth = CountNumPlayers(team) * 18 - 3;
        xStart = (width - rowWidth) / 2;
        int xOffset = 0;
        for (int player = 0; player < kNumPlayers; ++player) {
            if (teams[team] & (1 << player)) {
                iconWidget* flag = new iconWidget(
                    xStart + xOffset * 18, rowY + 20, 15, 20, -1, "itgflags.def",
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                flag->send_message(widget::WIDGET_SET_ICON_FRAME, player);
                Add(flag);
                ++xOffset;
            }
        }
    }
    return true;
}

int CTeamAlignmentDlg::CountNumPlayers(int teamNbr)
{
    int count = 0;
    for (int player = 0; player < kNumPlayers; ++player) {
        if (teams[teamNbr] & (1 << player))
            ++count;
    }
    return count;
}

void CTeamAlignmentDlg::GetTeams()
{
    unsigned char assigned[kNumPlayers] = { 0 };
    int player;

    memset(teams, 0, sizeof(teams));
    teamCount = 0;
    for (player = 0; player < kNumPlayers; ++player) {
        if (gpGame->sSetup.playerPos[player] < 0)
            continue;
        if (assigned[player])
            continue;
        assigned[player] = 1;
        teams[teamCount] = 1 << player;
        for (int other = player + 1; other < kNumPlayers; ++other) {
            if (gpGame->sSetup.playerPos[other] < 0)
                continue;
            if (gpGame->OnSameTeam(player, other)) {
                assigned[other] = 1;
                teams[teamCount] |= 1 << other;
            }
        }
        ++teamCount;
    }
}
