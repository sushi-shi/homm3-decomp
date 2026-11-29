// Popup-dialog family. Three widget subclasses of widget (CHotspotWidget,
// CSpriteWidget, CBitmapWidget) and four TDialogBox-derived single-selection
// dialogs (CBonusDlg, CHeroDlg, CTownDlg, CTeamAlignmentDlg) whose common
// base CSingleSelPopup's header-defined ctor/Add/ExitDialog expand into the
// derived ctors. The base is never directly instantiated and has no own vtable.
// The whole order-map is vtable-proven: every class ctor stores its own vtable.
// The overridden slots name the retail address directly (address-take
// proof). Vtables read straight from the hash-verified image:
//   CHotspotWidget  0x6419a4   (widget subclass, 13 slots)
//   CSpriteWidget   0x641a00   (widget subclass, 13 slots)
//   CBitmapWidget   0x641a34   (widget subclass, 13 slots)
//   CBonusDlg       0x6419d8   (TDialogBox subclass, 10 slots)
//   CHeroDlg        0x641a68   (TDialogBox subclass, 10 slots)
//   CTownDlg        0x641a90   (TDialogBox subclass, 10 slots)
//   CTeamAlignmentDlg 0x641ab8 (TDialogBox subclass, 10 slots)
// ICF folds several bodies: CBitmapWidget::Main and its scalar deleting
// destructor onto CSpriteWidget's (0x575a10 / 0x5757b0), and the CTownDlg /
// CTeamAlignmentDlg scalar deleting destructors onto CHeroDlg's (0x575e30);
// only one source body claims each shared retail address.
// Widget/CSingleSelPopup ctors and the trivial zBufferDraw/Draw stubs are
// inlined or ICF-folded out of this TU (0x404140 / 0x404df0 shared empties).
// All three widget non-deleting dtors fold to 0x575a60 (jmp ~widget), whose
// exact source-order bracket selects CBitmapWidget as the canonical claim.
// All four dialog non-deleting dtors fold to 0x576530 (jmp ~TDialogBox),
// similarly bracketed by CTeamAlignmentDlg's ctor and CreateWin.

// The five DC CreateWin bodies additionally construct a 16x16 iGPCrDiv.def
// button at (10,10): 0x12e0f0/0x12e28e/0x12e668/0x12e890/0x12ec0a.
// Complete's Mac bodies 0x16bcb0/0x16bf54/0x16c204/0x16c63c/0x16cbcc
// contain only the authored text/image/icon widgets; that extra button and
// its Add are absent. Their initial virtual calls are the existing setup
// calls (DC vtable+0x24, Mac vtable+0x2c), with the same dialog dimensions.
#include "va.h"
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
VA(0x00575220, 0x40)
DC_ADDRESS(0x12de28, 0x80)
MAC_ADDRESS(0x16ba44, 0x74)
CHotspotWidget::CHotspotWidget(int xPos, int yPos, int w, int h, int widgetId)
{
    m_x = xPos;
    m_y = yPos;
    m_width = w;
    m_height = h;
    m_id = widgetId;
}

VA_COMPGEN(0x00575260, 0x21, SCALAR_DELETING_DTOR, CHotspotWidget)  // vtbl 0x6419a4 slot0, dc 0x12f2b8

// E:\gamedcs\singleselectionpopups.cpp:124 - the same hotspot mouse handler
// border::Main runs one file over: a field_2C asleep guard, a not-active
// bail to widget::Main, and a switch on msg->id with the disabled DOWN/UP
// arms falling through to their right-button twins. mouseX/mouseY are int
// (heroWindow::x/y are int).

// The right-button-up arm tests the selected state positively, performs
// deselection inside that arm, then returns zero if unselected.
VA(0x00575290, 0x179)
DC_ADDRESS(0x12dea8, 0x100)
MAC_ADDRESS(0x16bab8, 0x1a4)  // anchor-vtable CHotspotWidget vtbl 0x6419a4 slot2 (Main override), ret 4
int CHotspotWidget::main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;

    if (!(m_status & WIDGET_ACTIVE))
        return widget::main(msg);

    unsigned char isDisabled = 0;
    if (m_status & WIDGET_DISABLED)
        isDisabled = 1;

    switch (msg.m_id) {
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN: {
        int mouseX = msg.m_codeX - m_parentWindow->m_x;
        int mouseY = msg.m_codeY - m_parentWindow->m_y;
        if (mouseX < m_x || mouseY < m_y || mouseX >= m_x + m_width
            || mouseY >= m_y + m_height)
            return 0;
        if (msg.m_id == MESSAGE_RIGHT_BUTTON_DOWN) {
            msg.m_qualifier = MESSAGE_MODIFIER_RIGHT;
            msg.m_codeX = WIDGET_RIGHT_SELECT;
        } else {
            m_status |= WIDGET_SELECTED;
            msg.m_codeX = WIDGET_SELECT;
        }
        msg.m_id = MESSAGE_WIDGET;
        msg.m_codeY = m_id;
        return 2;
    }

    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_UP:
        if (m_status & WIDGET_SELECTED) {
            m_status &= ~WIDGET_SELECTED;
            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = WIDGET_DESELECT;
            msg.m_codeY = m_id;
            return 2;
        }
        return 0;
    }
    return widget::main(msg);
}

// ============================================================================
// CBonusDlg - the two-CreateWin bonus dialog.
// ============================================================================
VA(0x00575410, 0x20)
DC_ADDRESS(0x12dfa8, 0x48)
MAC_ADDRESS(0x16bc5c, 0x54)
CBonusDlg::CBonusDlg(bool newGameMode)
    : CSingleSelPopup(WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED,
                      newGameMode)
{
}

VA_COMPGEN(0x005754c0, 0x21, SCALAR_DELETING_DTOR, CBonusDlg)  // dc 0x12f304

VA(0x005754f0, 0x254)
DC_ADDRESS(0x12dff0, 0x1dc)
MAC_ADDRESS(0x16bcb0, 0x2a4)
bool CBonusDlg::createWin(const char* title, CSprite* sprite, int frame, const char* botTitle, const char* description)
{
    if (!setup(300, 225, 200, 150))
        return false;
    add(new textWidget(10, 26, m_width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new CSpriteWidget((m_width - sprite->GetWidth()) / 2, 60, sprite, frame));
    add(new textWidget(10, 95, m_width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new textWidget(15, 120, m_width - 30, m_height - 120, description,
        "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    return true;
}

// ============================================================================
// CSpriteWidget - a widget wrapping a CSprite.
// ============================================================================
VA(0x00575750, 0x54)
DC_ADDRESS(0x12f0c8, 0x54)
MAC_ADDRESS(0x16d230, 0x9c)
void CSpriteWidget::draw() const
{
    m_sprite->Draw(0, m_frame, 0, 0, m_width, m_height,
        g_windowManager->m_screenBitmap, m_x + m_parentWindow->m_x,
        m_y + m_parentWindow->m_y, false, true);
}

// E:\gamedcs\singleselectionpopups.cpp:47 - inlined into every CreateWin
// that builds a sprite icon. Stores the sprite/frame past the widget base
// and normalises frame against sequence 0's count.
DC_ADDRESS(0x12f018, 0x94)
CSpriteWidget::CSpriteWidget(int xPos, int yPos, CSprite* sprite, int frameArg)
{
    m_sprite = sprite;
    m_frame = frameArg;
    m_x = xPos;
    m_y = yPos;
    m_width = sprite->GetWidth();
    m_height = sprite->GetHeight();
    m_frame %= sprite->GetNumFrames(0);
}

// Original: CSpriteWidget::zBufferDraw; singleselectionpopups.cpp:67
// Shares the empty two-argument body.
DC_ADDRESS(0x12f0c4, 0x4)
void CSpriteWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

VA_COMPGEN(0x005757b0, 0x21, SCALAR_DELETING_DTOR, CSpriteWidget)  // dc 0x12f11c

VA(0x005757e0, 0x226)
DC_ADDRESS(0x12e1cc, 0x1d4)
MAC_ADDRESS(0x16bf54, 0x25c)
bool CBonusDlg::createWin(const char* title, Bitmap816* image, const char* botTitle, const char* description)
{
    if (!setup(300, 225, 200, 150))
        return false;
    add(new textWidget(10, 26, m_width - 20, 36, title, "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new CBitmapWidget((m_width - image->GetWidth()) / 2, 60, image));
    add(new textWidget(10, 95, m_width - 20, 18, botTitle, "smalfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new textWidget(15, 120, m_width - 30, m_height - 120, description,
        "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
    return true;
}

VA(0x00575a10, 0x10)
DC_ADDRESS(0x12f0ac, 0x18)
MAC_ADDRESS(0x16d20c, 0x20)
int CSpriteWidget::main(message& msg)
{
    return widget::main(msg);
}

// ============================================================================
// CBitmapWidget - a widget wrapping a Bitmap816.
// ============================================================================
VA(0x00575a20, 0x3e)
DC_ADDRESS(0x12f1fc, 0x70)
MAC_ADDRESS(0x16d144, 0x68)
void CBitmapWidget::draw() const
{
    m_image->Draw(0, 0, m_image->GetWidth(), m_image->GetHeight(),
        g_windowManager->m_screenBitmap, m_x + m_parentWindow->m_x,
        m_y + m_parentWindow->m_y, true);
}

// E:\gamedcs\singleselectionpopups.cpp:82 - inlined into the bitmap
// CreateWin callers. Stores the image past the widget base with the
// bitmap's own extent.
DC_ADDRESS(0x12f168, 0x78)
CBitmapWidget::CBitmapWidget(int xPos, int yPos, Bitmap816* image)
{
    m_image = image;
    m_x = xPos;
    m_y = yPos;
    m_width = image->GetWidth();
    m_height = image->GetHeight();
}

// E:\gamedcs\singleselectionpopups.cpp:121
// Original: CBitmapWidget::Main; singleselectionpopups.cpp:93
// Shares CSpriteWidget::main's body.
DC_ADDRESS(0x12f1e0, 0x18)
int CBitmapWidget::main(message& msg)
{
    return widget::main(msg);
}

// Original: CBitmapWidget::zBufferDraw; singleselectionpopups.cpp:99
DC_ADDRESS(0x12f1f8, 0x4)
void CBitmapWidget::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

VA_COMPGEN(0x00575a60, 0x5, IMPLICIT_DTOR, CBitmapWidget)  // dc 0x12f2a0

// ============================================================================
// CHeroDlg
// ============================================================================
VA(0x00575a70, 0x20)
DC_ADDRESS(0x12e3a0, 0x50)
MAC_ADDRESS(0x16c1b0, 0x54)
CHeroDlg::CHeroDlg(bool newGameMode)
    : CSingleSelPopup(WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED,
                      newGameMode)
{
}

VA(0x00575a90, 0x380)
DC_ADDRESS(0x12e3f0, 0x29e)
MAC_ADDRESS(0x16c204, 0x3e4)
bool CHeroDlg::createWin(Bitmap816* heroPick, const char* heroName, CSprite* specialtyIcon, int frame, const char* specialtyName, const char* desc)
{
    char tempText[256];

    if (!setup(250, 172, 300, 256))
        return false;

    add(new textWidget(30, 26, m_width - 60, 36,
        g_generalText->GetText(GENERAL_TEXT_SCENARIO_STARTING_HERO_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new CBitmapWidget((m_width - heroPick->GetWidth()) / 2, 56, heroPick));

    sprintf(tempText, DATA_COMPGEN(
        0x0066033c, rolloverOwnedObjectFormat, "%s - %s"), heroName, desc);
    add(new textWidget(30, 91, m_width - 60, 18, tempText,
        "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));

    add(new textWidget(30, 122, m_width - 60, 36,
        g_generalText->GetText(GENERAL_TEXT_SCENARIO_HERO_SPECIALTY_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new CSpriteWidget((m_width - specialtyIcon->GetWidth()) / 2, 149,
        specialtyIcon, frame));
    add(new textWidget(30, specialtyIcon->GetHeight() + 151, m_width - 60, 36,
        specialtyName, "smalfont.fnt", font::PRIMARY, -1,
        font::CENTER_JUSTIFIED, 0, 8));
    return true;
}

// ============================================================================
// CTownDlg
// ============================================================================
VA(0x00575e10, 0x20)
DC_ADDRESS(0x12e690, 0x78)
MAC_ADDRESS(0x16c5e8, 0x54)
CTownDlg::CTownDlg(bool newGameMode)
    : CSingleSelPopup(WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED,
                      newGameMode)
{
}

VA_COMPGEN(0x00575e30, 0x21, SCALAR_DELETING_DTOR, CHeroDlg)  // vtbl 0x641a68/0x641a90/0x641ab8 slot0; ICF folds CTownDlg (dc 0x12f36c) + CTeamAlignmentDlg (dc 0x12f3a0) dtors, dc 0x12f338

// E:\gamedcs\singleselectionpopups.cpp:302. DC lines 304/311 use
// text lookups for both captions and GetTownTypeName for the label.
// Complete keeps its getText calls and the town-name helper. The two
// GetBaseCreature calls survive as expanded Complete lookups; only the
// extra button constructor belongs to the older popup.
// DC 0x12e976/0x12e97a and Mac 0x16c9dc derive the caption position from
// the icon position. Keeping a second running text coordinate reproduced
// the flow but gave the wrong stack homes. The direct expression fixes
// those homes and the helper fixes the town-row byte offset. The two row
// bands advance named icon/caption y coordinates (159/193 then 235/267);
// the constants fold to immediates while their IL keeps the nested size()
// of the final expanded Add inline, as retail does.
VA(0x00575e60, 0x670)
DC_ADDRESS(0x12e708, 0x3be)
MAC_ADDRESS(0x16c63c, 0x52c)  // anchor-vtable CTownDlg::CreateWin inlines CSpriteWidget ctor (stores vtbl 0x641a00), ret 0xc (3 args)
bool CTownDlg::createWin(CSprite* town, int frame, TTownType townType)
{
    if (!setup(272, 140, 256, 320))
        return false;

    add(new textWidget(10, 26, m_width - 20, 36,
        g_generalText->GetText(GENERAL_TEXT_SCENARIO_TOWN_ALIGNMENT_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new CSpriteWidget((m_width - town->GetWidth()) / 2, 60, town, frame));
    add(new textWidget(10, 95, m_width - 20, 18,
        townManager::getTownTypeName(townType), "smalfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));
    add(new textWidget(10, 127, m_width - 20, 36,
        g_generalText->GetText(GENERAL_TEXT_SCENARIO_ASSOCIATED_CREATURES_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));

    int centerX = m_width / 2;
    int iconX = centerX - 68;
    int iconY = 159;
    int textY = 193;
    int slot;
    for (slot = 0; slot < 3; ++slot) {
        TCreatureType creature = GetBaseCreature(townType, slot);
        iconWidget* portrait = new iconWidget(
            iconX, iconY, 32, 32, slot, "cprsmall.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        add(portrait);
        portrait->setIconFrame(creature + 2);
        add(new textWidget(iconX - 10, textY, 52, 32,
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
        add(portrait);
        portrait->setIconFrame(creature + 2);
        add(new textWidget(iconX - 10, textY, 52, 32,
            akCreatureTypeTraits[creature].m_name, "tiny.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));
        iconX += 52;
    }
    return true;
}

// ============================================================================
// CTeamAlignmentDlg
// ============================================================================
VA(0x005764d0, 0x53)
DC_ADDRESS(0x12eac8, 0x5c)
MAC_ADDRESS(0x16cb68, 0x64)
CTeamAlignmentDlg::CTeamAlignmentDlg(bool newGameMode)
    : CSingleSelPopup(WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED,
                      newGameMode)
{
    getTeams();
}

VA_COMPGEN(0x00576530, 0x5, IMPLICIT_DTOR, CTeamAlignmentDlg)  // dc 0x12b038

// E:\gamedcs\singleselectionpopups.cpp:365. DC lines 376/383 use
// text lookups for the heading and team-number format; Complete keeps getText.
// Dreamcast names xStart as T_INT4 and sTemp as char[256], in this
// declaration order; retail keeps xStart in one stack slot.
VA(0x00576540, 0x3e8)
DC_ADDRESS(0x12eb24, 0x256)
MAC_ADDRESS(0x16cbcc, 0x2b0)  // anchor-vtable
bool CTeamAlignmentDlg::createWin()
{
    int xStart;
    char tempText[256];
    int dialogHeight = ((m_numTeams * 50 + 56) / 64 + 1) * 64;
    if (!setup(272, (WINDOW_SCREEN_HEIGHT - dialogHeight) / 2, 256,
               dialogHeight))
        return false;

    add(new textWidget(10, 20, m_width - 20, 36,
        g_generalText->GetText(GENERAL_TEXT_TEAM_ALIGNMENTS_CAPTION), "medfont.fnt", font::PRIMARY,
        -1, font::CENTER_JUSTIFIED, 0, 8));

    for (int team = 0; team < m_numTeams; ++team) {
        int y = team * 50 + 56;
        sprintf(tempText, g_generalText->GetText(GENERAL_TEXT_TEAM_NUMBER_FORMAT), team + 1);
        add(new textWidget(10, y, m_width - 20, 18, tempText,
            "smalfont.fnt", font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8));

        int rowWidth = countNumPlayers(team) * 18 - 3;
        xStart = (m_width - rowWidth) / 2;
        int xOffset = 0;
        for (int player = 0; player < NUM_PLAYERS; ++player) {
            if (m_teamMasks[team] & (1 << player)) {
                iconWidget* flag = new iconWidget(
                    xStart + xOffset * 18, y + 20, 15, 20, -1, "itgflags.def",
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                flag->sendMessage(widget::WIDGET_SET_ICON_FRAME, player);
                add(flag);
                ++xOffset;
            }
        }
    }
    return true;
}

DC_ADDRESS(0x12ed7c, 0x58)
MAC_ADDRESS(0x16ce7c, 0xd4)
int CTeamAlignmentDlg::countNumPlayers(int teamNbr)
{
    int count = 0;
    for (int player = 0; player < NUM_PLAYERS; ++player) {
        if (m_teamMasks[teamNbr] & (1 << player))
            ++count;
    }
    return count;
}

VA(0x00576930, 0xd1)
DC_ADDRESS(0x12edd4, 0xd8)
MAC_ADDRESS(0x16cf50, 0x170)
void CTeamAlignmentDlg::getTeams()
{
    unsigned char assigned[NUM_PLAYERS] = { 0 };
    int player;

    memset(m_teamMasks, 0, sizeof(m_teamMasks));
    m_numTeams = 0;
    for (player = 0; player < NUM_PLAYERS; ++player) {
        if (g_game->m_setup.m_playerPos[player] < 0)
            continue;
        if (assigned[player])
            continue;
        assigned[player] = 1;
        m_teamMasks[m_numTeams] = 1 << player;
        for (int other = player + 1; other < NUM_PLAYERS; ++other) {
            if (g_game->m_setup.m_playerPos[other] < 0)
                continue;
            if (g_game->onSameTeam(player, other)) {
                assigned[other] = 1;
                m_teamMasks[m_numTeams] |= 1 << other;
            }
        }
        ++m_numTeams;
    }
}

// ============================================================================
// TRandomMapProgress - the modal progress bar around the generator run.
// ============================================================================

// Complete adds this random-map generation window. The Dreamcast popup
// procedure inventory ends with the team-alignment dialog, and its full
// CodeView class field lists contain no RMG/progress class. The five
// Windows-only method identities are reviewed in config/source/win_only.tsv.
// The base's own constructor sits in the quicktownwindow..recruit span and
// is left unclaimed.
VA(0x00576F00, 0x190)
MAC_ADDRESS(0x16d654, 0x21c)
TRandomMapProgress::TRandomMapProgress(int totalSteps)
    : type_progress_bar(totalSteps)
{
    m_barSprite = ResourceManager::GetSprite(
        DATA_COMPGEN(0x0067F5AC, progressBarSpriteName, "loadprog.def"));
    m_drawnPosition = 0;
    m_window = new TDialogBox(240, 236, 320, 128,
        WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED);

    const char* caption = g_generalText->GetText(GENERAL_TEXT_CREATING_MAP);
    int captionWidth = g_mediumFont->get_string_width(caption);
    int captionX = (m_window->m_width - captionWidth) / 2;
    textWidget* captionWidget = new textWidget(
        captionX, 30, captionWidth, 20, caption,
        DATA_COMPGEN(0x0065F2EC, progressBarFontName, "medfont.fnt"),
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(captionWidget);

    for (unsigned int i = 0; i < m_widgets.size(); i++)
        m_window->addWidget(m_widgets[i], -1);
    g_windowManager->addWindow(m_window, -1, true);
    updateProgressBar();
    g_windowManager->updateScreen();
}

// Slot 0 of the progress vtable.
VA_COMPGEN(0x00577090, 0x21, SCALAR_DELETING_DTOR, TRandomMapProgress)

VA(0x005770C0, 0xBE)
MAC_ADDRESS(0x16d870, 0x118)
TRandomMapProgress::~TRandomMapProgress()
{
    g_windowManager->removeWindow(m_window);
    delete m_window;
    if (m_barSprite)
        ResourceManager::Dispose(m_barSprite);
    for (unsigned int i = 0; i < m_widgets.size(); i++)
        delete m_widgets[i];
}

VA(0x00577180, 0x17F)
MAC_ADDRESS(0x16d988, 0x1fc) // MAC_ABSTRACTION_FROM(tokens1:adf3e602a908,33.7891): restore both CSprite bitmap-overload calls; native 0x16da90/0x16db18 expands the same map/width/height/pitch forwarding.
void TRandomMapProgress::updateProgressBar()
{
    if (!m_barSprite)
        return;
    if (m_steps <= 0)
        return;

    int position = m_done * 256 / m_steps;
    int fullRow = position / 16;
    if (position == m_drawnPosition)
        return;
    m_drawnPosition = position;
    int partialRow = position % 16;
    m_window->drawWindow(false,
        WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);

    for (int i = 0; i < fullRow; i++) {
        m_barSprite->Draw(0, i, 0, 0, m_barSprite->GetWidth(), m_barSprite->GetHeight(),
                        g_windowManager->m_screenBitmap,
                        m_window->m_x + i * 18 + 16, m_window->m_y + 0x3c,
                        false, false);
    }
    for (int j = 0; j < partialRow; j++) {
        m_barSprite->Draw(0, j, 0, 0, m_barSprite->GetWidth(), m_barSprite->GetHeight(),
                        g_windowManager->m_screenBitmap,
                        m_window->m_x + j * 18 + 16, m_window->m_y + 0x50,
                        false, false);
    }

    g_windowManager->updateScreen(m_window->m_x + 16, m_window->m_y + 0x3c, 0x120, 16);
    g_windowManager->updateScreen(m_window->m_x + 16, m_window->m_y + 0x50, 0x120, 16);
}

// The base's SetTotal override.
VA(0x00577300, 0x12)
MAC_ADDRESS(0x16db84, 0x24)
void TRandomMapProgress::setTotal(int totalSteps)
{
    m_steps = totalSteps;
    updateProgressBar();
}

// COMDAT pairing: vector<widget*>::_Ucopy, reached from several units.
VA_COMPGEN(0x00574ce0, 0x2F, VECTOR_UCOPY, widget)
