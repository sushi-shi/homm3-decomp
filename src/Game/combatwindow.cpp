#include "text.h"
#include "va.h"

#include "combatwindow.h"

#include "bitmap16.h"
#include "border.h"
#include "cmbtmgr.h"
#include "combatcontrolsubwindow.h"
#include "combatwindowchatedit.h"
#include "font.h"
#include "customcampaign.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "remote.h"
#include "subwindow.h"
#include "terrain.h"
#include "textntry.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Retail .bss 0x695000. The constructor publishes itself here for the chat
// edit callbacks and the destructor clears the slot. The Dreamcast image has
// the corresponding compiland-local pointer at 0x1bf12c.
// Defined with a zero: retail lays it out behind combatwindow's
// walk-ordered .bss (docs/vc6/data-layout.md).
DATA(0x00695000) static TCombatWindow* g_combatWindow = NULL;

// DC records only the TCheatCode local, and DC line93 records text-resource
// indexing followed by string assignment; the cheater flags follow the
// assignment (SoD 3.1 /Od 0x4c9720: the campaign's through set_cheated).
VA(0x00472010, 0x1C0)
DC_ADDRESS(0x069638, 0x218)
MAC_ADDRESS(0x07fef4, 0x198)  // anchor-caller SendChat + three cheat arms
DC_LOC(42, 59)
void CheckCombatCheatCode(std::string& chatString)
{
    // Every cheat code is its own array in source order (the combat copies
    // of shared codes are separate objects).
    DATA(0x0063d490) static const char bluePillCode[] = "ajpoyhrcvyy";
    DATA(0x0063d49c) static const char redPillCode[] = "ajperqcvyy";
    DATA(0x0063d4a8) static const char allSpellsCode[] = "ajpgurervfabfcbba";
    hero* currentHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    int spell;
    bool recognized = false;
    TCheatCode code(chatString.c_str());

    if (code.compare(bluePillCode)) {
        recognized = true;
        gpCombatManager->kill_side(gpCombatManager->currControl);
    } else if (code.compare(redPillCode)) {
        recognized = true;
        gpCombatManager->kill_side(1 - gpCombatManager->currControl);
    } else if (code.compare(allSpellsCode)
               && currentHero) {
        recognized = true;
        currentHero->mana = 999;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            // DC line82 constructs the artifact in the GiveArtifact call.
            currentHero->GiveArtifact(type_artifact(eArtifactSpellbook), true, true);
        }
        for (spell = 0; spell < kNumSpells; spell++) {
            currentHero->AddSpell(spell);
        }
    }

    if (recognized) {
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
    }
}

// DC139 calls CGameChatEdit's constructor. The vtable has 27 slots; slots
// 25/26 are CGameChatEdit::SendChatCleanup and activate. The base owns
// activated at +0x70 and its alignment.

VA(0x00472600, 0xA5)
DC_ADDRESS(0x06a484, 0x4)
MAC_ADDRESS(0x08146c, 0x118)
OD_ADDRESS(0x4ca070, 0xcf)
DC_LOC(143, 24)  // DC stub
inline int CCombatChatEdit::OnKeyPress(message& msg)
{
    if (activated)
        return CGameChatEdit::OnKeyPress(msg);

    if (GetCharPressed(msg) == KEYCODE_TAB) {
        g_combatWindow->OnChatActivate(true);
        activated = true;
        SetFocus(true);
        parentWindow->SetFocus(id);
        Draw();
        gpWindowManager->UpdateScreen(
            x + parentWindow->x, y + parentWindow->y, width, height);
        return 1;
    }
    return 0;
}

VA(0x004726b0, 0x131)
DC_ADDRESS(0x06a488, 0xb8)
MAC_ADDRESS(0x081584, 0xb0)  // vtable slot + SendChat/IsMultiplayer
DC_LOC(171, 20)
inline void CCombatChatEdit::SendChat(const char* sChat, int toWho)
{
    // Chinese SoD 3.1 scans for cheat codes without the multiplayer test
    // (docs/versions/sod-3.1-chs.md, combat chat).
    std::string chatString(sChat);
    if (!gpGame->IsMultiplayer()) {
        CheckCombatCheatCode(chatString);
    }

    activated = false;
    ::SendChat(chatString.c_str(), toWho);
    parentWindow->SetFocus(-1);
    SetFocus(false);

    g_combatWindow->OnChatActivate(false);
}

VA(0x004727f0, 0x5E)
DC_ADDRESS(0x06a540, 0x50)
MAC_ADDRESS(0x081634, 0x78)
OD_ADDRESS(0x4ca260, 0x53)
DC_LOC(193, 11)
inline int CCombatChatEdit::OnEscape(message msg)
{
    activated = false;
    parentWindow->SetFocus(-1);
    SetFocus(false);
    Draw();

    g_combatWindow->OnChatActivate(false);
    return 1;
}

VA(0x00472850, 0x3D)
DC_ADDRESS(0x06a590, 0x4c)
MAC_ADDRESS(0x0816ac, 0x78)
DC_LOC(207, 7)
inline void CCombatChatEdit::UpdateScreen()
{
    if (activated) {
        Draw();
        gpWindowManager->UpdateScreen(
            parentWindow->x + x, parentWindow->y + y, width, height);
    }
}

// Inlined into TCombatWindow. The canonical CGameChatEdit base owns the
// +0x70 clear.
// The chat edit's members are inline bodies of this source, defined ahead of
// the window's constructor in Dreamcast's order, with the constructor last:
// retail emits them behind the window's constructor when its expansion of
// this one needs the vtable (OnKeyPress 0x472600 .. UpdateScreen 0x472850),
// then the edit's implicit destructor (0x472890), written where this
// constructor is read, then the window's deleting destructor (0x4728a0).
// Ordinary definitions came out around the window's constructor instead.
DC_ADDRESS(0x06a3ec, 0x98)
DC_LOC(139, 2)
inline CCombatChatEdit::CCombatChatEdit(
    int textWidgetX, int textWidgetY,
    int textWidgetWidth, int textWidgetHeight,
    int textStringSize, char* textString, char* textFontName,
    int colorIndex, font::EJustify justification,
    char* backgroundIconName, int backgroundFrame,
    int textWidgetId, int textWidgetStyle, int iReadType,
    int textInsetX, int textInsetY)
    : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                    textStringSize, textString, textFontName, colorIndex,
                    justification, backgroundIconName, backgroundFrame,
                    textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
{
}

VA(0x004721d0, 0x42A)
DC_ADDRESS(0x069850, 0x2dc)
MAC_ADDRESS(0x08008c, 0x52c)
OD_ADDRESS(0x4c9910, 0x56d)
DC_LOC(221, 58)
TCombatWindow::TCombatWindow(bool do_placement)
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                 BACKDROP)
{
    g_combatWindow = this;
    m_chatWidget = NULL;
    m_chatEdit = NULL;

    Widgets.reserve(3);
    Widgets.push_back(new border(0, 0, WINDOW_SCREEN_WIDTH, 556, 0, 1));

    m_chatWidget = new textWidget(
        75, 100, 520, 440, NULL,
        DATA_COMPGEN(0x0065f2ec, combatWindowMedfont, "medfont.fnt"),
        font::CHAT, 1, font::BOTTOM_JUSTIFIED, 0, 8);
    m_chatEdit = new CCombatChatEdit(
        214, 563, 400, 32, 127,
        DATA_COMPGEN(0x00691210, combatChatEmptyText, ""),
        DATA_COMPGEN(0x0065f2f8, combatChatSmallFont, "smalfont.fnt"),
        font::WHITE, font::LEFT_JUSTIFIED,
        DATA_COMPGEN(0x00670020, combatChatBackground, "cRollovr.pcx"),
        0, 2, 0x100, textEntryWidget::READ_TYPE_INSET, 3, 0);
    Widgets.push_back(m_chatEdit);
    Widgets.push_back(m_chatWidget);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (do_placement) {
        m_controlSubWindow = new TCombatPlacementSubWindow(this);
        WidgetSetStatus(COMBAT_CAST_SPELL_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_WAIT_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_DEFEND_ID, widget::WIDGET_DIMMED);
    } else {
        m_controlSubWindow = new TCombatControlSubWindow(this);
    }

    m_heroSubWindows[0] = new TCombatHeroSubWindow(1, 135, 78, 202, this);
    m_heroSubWindows[1] = new TCombatHeroSubWindow(721, 135, 78, 202, this);
    m_creatureSubWindows[0] =
        new TCombatCreatureSubWindow(1, 267, 78, 288, this, 1);
    m_creatureSubWindows[1] =
        new TCombatCreatureSubWindow(721, 267, 78, 288, this, 1);
    m_creatureSubWindows[2] =
        new TCombatCreatureSubWindow(1, 429, 78, 126, this, 2);
    m_creatureSubWindows[3] =
        new TCombatCreatureSubWindow(721, 429, 78, 126, this, 2);

    m_recentMessageLines = 0;
    m_combatMessageStart = 0;
}

VA_COMPGEN(0x00472890, 0x05, IMPLICIT_DTOR, CCombatChatEdit)
MAC_COMPGEN_ADDRESS(0x0813f4, 0x78, IMPLICIT_DTOR, CCombatChatEdit)

// Vtable slot 0.
VA_COMPGEN(0x004728a0, 0x21, SCALAR_DELETING_DTOR, TCombatWindow)

VA(0x004728d0, 0x2A)
DC_ADDRESS(0x069b2c, 0x40)
MAC_ADDRESS(0x08063c, 0x6c)
OD_ADDRESS(0x4ca430, 0x61)
DC_LOC(281, 9)
void TCombatWindow::Close(bool update)
{
    if (m_controlSubWindow) {
        delete m_controlSubWindow;
        m_controlSubWindow = NULL;
    }
    heroWindow::Close(update);
}

VA(0x00472900, 0x14E)
DC_ADDRESS(0x069b6c, 0x104)
MAC_ADDRESS(0x0806a8, 0x1ec)
OD_ADDRESS(0x4ca4b0, 0x271)
DC_LOC(293, 21)
TCombatWindow::~TCombatWindow()
{
    if (m_controlSubWindow)
        delete m_controlSubWindow;

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it)
        delete *it;

    for (unsigned int i = 0; i < m_combatMessages.size(); ++i)
        delete m_combatMessages[i];

    delete m_heroSubWindows[0];
    delete m_heroSubWindows[1];
    delete m_creatureSubWindows[0];
    delete m_creatureSubWindows[1];
    delete m_creatureSubWindows[2];
    delete m_creatureSubWindows[3];

    g_combatWindow = NULL;
}

// The DC helper at combatwindow.cpp:322-346 is inlined into its only caller.
// The two scroll arrows deliberately share help row 5.
DC_ADDRESS(0x069c70, 0x6a)
MAC_ADDRESS(0x080894, 0xe0)
DC_LOC(322, 25)
int TCombatWindow::convertID2HelpID(int id)
{
    if (id < 0)
        return -1;

    int helpID;
    switch (id) {
    case COMBAT_SURRENDER_ID:
        helpID = 0;
        break;
    case COMBAT_RETREAT_ID:
        helpID = 1;
        break;
    case COMBAT_OPTIONS_ID:
        helpID = 2;
        break;
    case COMBAT_AUTO_COMBAT_ID:
        helpID = 3;
        break;
    case COMBAT_ROLLOVER_ID:
        helpID = 4;
        break;
    case COMBAT_LOG_SCROLL_UP_ID:
        helpID = 5;
        break;
    case COMBAT_LOG_SCROLL_DOWN_ID:
        helpID = 5;
        break;
    case COMBAT_CAST_SPELL_ID:
        helpID = 6;
        break;
    case COMBAT_WAIT_ID:
        helpID = 7;
        break;
    case COMBAT_DEFEND_ID:
        helpID = 8;
        break;
    case COMBAT_PLACEMENT_NEXT_ID:
        helpID = 9;
        break;
    case COMBAT_END_PLACEMENT_ID:
        helpID = 10;
        break;
    default:
        helpID = -1;
        break;
    }
    return helpID;
}

// DC combatwindow.cpp:356 (0x69cdc) proves const message&.
VA(0x00472a50, 0x124)
DC_ADDRESS(0x069cdc, 0x7e)
MAC_ADDRESS(0x080974, 0xb4)
DC_LOC(356, 19)
bool TCombatWindow::ProcessRightSelect(const message& msg)
{
    int helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0)
        return false;

    int width;
    int height;
    const char* text = gCombatWindowHelp[helpID].RightClick;
    get_quickview_size(text, &width, &height);
    int x = (WINDOW_SCREEN_WIDTH - width) / 2;
    int y = (WINDOW_SCREEN_HEIGHT - height) / 2;
    NormalDialog(text, NORMAL_DIALOG_POPUP, x, y,
        -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}

// Dreamcast keeps this source helper out of line; inlined at both call
// sites in handle_widget_hover. The control-bar vtable and the chat
// editor's +0x6d focus byte prove the two member types.
DC_ADDRESS(0x069d5c, 0x4c)
MAC_ADDRESS(0x080a28, 0x4c)
DC_LOC(382, 9)
void TCombatWindow::set_rollover(const char* new_text)
{
    if (!m_controlSubWindow)
        return;
    if (m_chatEdit->focus)
        return;
    m_controlSubWindow->set_rollover(new_text);
}

VA(0x00472b80, 0x67)
DC_ADDRESS(0x069da8, 0x56)
MAC_ADDRESS(0x080a74, 0x68)
OD_ADDRESS(0x4caa80, 0x70)
DC_LOC(393, 15)
void TCombatWindow::handle_widget_hover(widget* current_widget)
{
    const char* newText = current_widget->get_help_text();
    if (m_recentMessageLines > 0
        && (!newText || current_widget->id == COMBAT_LOG_SCROLL_UP_ID
            || current_widget->id == COMBAT_LOG_SCROLL_DOWN_ID))
        return;

    if (!newText)
        set_rollover(DATA_COMPGEN(
            0x00691210, combatHoverRolloverEmptyText, ""));
    else
        set_rollover(newText);
}

VA(0x00472bf0, 0x36)
DC_ADDRESS(0x069e00, 0x3a)
MAC_ADDRESS(0x080adc, 0x6c)
OD_ADDRESS(0x4cab30, 0x51)
DC_LOC(417, 9)
void TCombatWindow::ClearCombatMessages()
{
    if (!m_recentMessageLines)
        return;
    if (GameTime::ElapsedSince(m_combatMessageTime) < 3000)
        return;
    m_recentMessageLines = 0;
    combat_message(
        DATA_COMPGEN(0x00691210, combatRolloverEmptyText, ""), false, false);
}

VA(0x00472c30, 0x173)
DC_ADDRESS(0x069e3c, 0xe8)
MAC_ADDRESS(0x080b48, 0x110)
OD_ADDRESS(0x4caba0, 0x110)
DC_LOC(431, 20)
void TCombatWindow::show_messages(long start)
{
    if (start >= m_combatMessages.size())
        return;
    std::string result;
    m_combatMessageStart = start;
    result = *m_combatMessages[start];
    if (start + 1 < m_combatMessages.size()) {
        result += '\n';
        result += *m_combatMessages[start + 1];
    }
    if (m_controlSubWindow)
        m_controlSubWindow->set_rollover_buttons(
            start, m_combatMessages.size());
    set_rollover(result.c_str());
    m_combatMessageTime = GameTime::Get();
}

VA(0x00472db0, 0x40)
DC_ADDRESS(0x069f24, 0x46)
MAC_ADDRESS(0x080c58, 0x58)
OD_ADDRESS(0x4cad00, 0x6a)
DC_LOC(456, 14)
void TCombatWindow::scroll_rollover(long delta)
{
    if (!m_controlSubWindow)
        return;
    long start = m_combatMessageStart;
    long last = m_combatMessages.size() - 2;
    start += delta;
    if (start > last)
        start = last;
    if (start < 0)
        start = 0;
    show_messages(start);
}

VA(0x00472df0, 0x50)
DC_ADDRESS(0x069f6c, 0x26)
MAC_ADDRESS(0x080cb0, 0x4c)
DC_LOC(475, 8)
int TCombatWindow::scroll_up(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCombatWindow* window = static_cast<TCombatWindow*>(msg.window);
        window->scroll_rollover(-1);
        return 1;
    }
    return 0;
}

VA(0x00472e40, 0x50)
DC_ADDRESS(0x069f94, 0x26)
MAC_ADDRESS(0x080cfc, 0x4c)
DC_LOC(491, 8)
int TCombatWindow::scroll_down(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCombatWindow* window = static_cast<TCombatWindow*>(msg.window);
        window->scroll_rollover(1);
        return 1;
    }
    return 0;
}

VA(0x00472e90, 0x35E)
DC_ADDRESS(0x069fbc, 0x242)
MAC_ADDRESS(0x080d48, 0x400)
DC_LOC(508, 67)
void TCombatWindow::combat_message(const char* new_text,
                                   bool keep, bool priority)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (!m_controlSubWindow->m_rolloverWidget)
        return;
    if (!gpCombatManager->bCombatShowIt)
        return;
    if (gpCombatManager->bBattleOver)
        return;

    if (!keep) {
        if (m_recentMessageLines > 0
                && GameTime::ElapsedSince(m_combatMessageTime) < 3000
                && !priority)
            return;
        set_rollover(new_text);
        return;
    }

    std::string cTemp(new_text);
    unsigned int split = cTemp.find('\n');
    m_combatMessageTime = GameTime::Get();
    m_recentMessageLines++;

    if (split == std::string::npos) {
        m_combatMessages.push_back(new std::string(cTemp));
    } else {
        cTemp[split] = ' ';
        if (smallFont->LineLength(
                cTemp.c_str(), m_controlSubWindow->m_rolloverWidget->width) < 2) {
            m_combatMessages.push_back(new std::string(cTemp));
        } else {
            m_recentMessageLines++;
            m_combatMessages.push_back(new std::string(cTemp.substr(0, split)));
            m_combatMessages.push_back(new std::string(
                cTemp.substr(split + 1, std::string::npos)));
        }
    }

    if (m_recentMessageLines > 2)
        m_recentMessageLines = 2;
    if (!m_controlSubWindow)
        return;
    // SoD 3.1 (replaced in Complete): an unused local held the first line
    // of a two-line view here,
    //     int first = m_combatMessages.size() - 2;
    //     if (first < 0)
    //         first = 0;
    //
    // Evidence: SoD 0x4cb12c to 0x4cb13d store it at [ebp-0x28] and never
    // read it. With the statement Complete's body stops expanding the
    // early IsQuickCombat test (94.65%).
    show_messages(m_combatMessages.size() - m_recentMessageLines);
}

VA(0x004731f0, 0x99)
DC_ADDRESS(0x06a200, 0x62)
MAC_ADDRESS(0x081148, 0xc0)
OD_ADDRESS(0x4cb250, 0xea)
DC_LOC(583, 12)
void TCombatWindow::EndPlacementPhase()
{
    if (m_controlSubWindow) {
        delete m_controlSubWindow;
        m_controlSubWindow = NULL;
    }
    m_controlSubWindow = new TCombatControlSubWindow(this);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
}

VA(0x00473290, 0x52)
DC_ADDRESS(0x06a264, 0x5c)
MAC_ADDRESS(0x081208, 0x8c)
OD_ADDRESS(0x4cb380, 0x89)
DC_LOC(603, 10)
void TCombatWindow::DrawChatText(bool update)
{
    if (!m_chatWidget)
        return;
    chatMan.UpdateWidget(m_chatWidget, true, 20);
    m_chatWidget->Draw();
    if (update) {
        gpWindowManager->UpdateScreen(
            m_chatWidget->x, m_chatWidget->y,
            m_chatWidget->width, m_chatWidget->height);
    }
}

DC_ADDRESS(0x06a2c0, 0x50)
MAC_ADDRESS(0x081294, 0x84)
DC_LOC(615, 11)
void TCombatWindow::DrawChatEdit(bool update)
{
    if (!m_chatEdit)
        return;
    if (m_chatEdit->focus) {
        m_chatEdit->Draw();
        if (update) {
            gpWindowManager->UpdateScreen(
                m_chatEdit->x, m_chatEdit->y,
                m_chatEdit->width, m_chatEdit->height);
        }
    }
}

// DC calls this ordinary member from SendChat:189 and OnEscape:201; inlined.
DC_ADDRESS(0x06a310, 0xb0)
MAC_ADDRESS(0x081318, 0x98)
DC_LOC(633, 17)
void TCombatWindow::OnChatActivate(bool active)
{
    if (!active) {
        if (m_controlSubWindow) {
            if (m_controlSubWindow->m_rolloverWidget) {
                m_controlSubWindow->m_rolloverWidget->show();
            }
            m_controlSubWindow->Draw(true,
                heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
    } else {
        if (m_controlSubWindow && m_controlSubWindow->m_rolloverWidget) {
            m_controlSubWindow->m_rolloverWidget->hide();
        }
    }
}

VA(0x004732f0, 0x59)
DC_ADDRESS(0x06a3c0, 0x28)
MAC_ADDRESS(0x0813b0, 0x44)
OD_ADDRESS(0x4cb580, 0x35)
DC_LOC(652, 4)
void TCombatWindow::DrawWindow(bool update, int low, int high)
{
    heroWindow::DrawWindow(update, low, high);
    DrawChatEdit(update);
}

// COMDAT pairing: substr on the char instantiation.
VA_COMPGEN(0x00473350, 0x1A0, BASIC_STRING_SUBSTR, char)

// COMDAT pairing: find on the char instantiation.
VA_COMPGEN(0x004734f0, 0x87, BASIC_STRING_FIND, char)

// COMDAT pairing: _Freeze on the char instantiation.
VA_COMPGEN(0x00473580, 0x76, BASIC_STRING_FREEZE, char)

// COMDAT pairing: vector<std::string*>::insert, reached from
// TCombatWindow::combat_message and t_custom_campaign_window's read_headers.
VA_COMPGEN(0x00473600, 0x209, VECTOR_INSERT, string_ptr)
