#include "va.h"

#include "combatoptionswindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "iconwdgt.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "prefs.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Source-private in the Dreamcast compiland. Retail's constructor stores the
// active dialog here and its destructor clears it before widget teardown.
// Name fits retail's .bss order; no native spelling.
DATA(0x00694f90) static TCombatOptionsWindow* g_combatOptionsScreen;

// The shared Help.txt table is owned and filled by text.cpp; column 1
// (right-click) is read.
VA(0x0046e3b0, 0x1320)
DC_ADDRESS(0x066c48, 0xd64)
MAC_ADDRESS(0x07b3b0, 0x2068)
DC_LOC(60, 112)
TCombatOptionsWindow::TCombatOptionsWindow()
    : heroWindow(159, 84, 481, 431,
                 SAVEBACK | DROP_SHADOW)
{
    bPrefsChanged = false;
    g_combatOptionsScreen = this;
    Widgets.reserve(46);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 481, 431, BACKGROUND_ID, "comopbck.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(
        gpCombatManager->iPlayer[gpCombatManager->currControl]);
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new button(
        246, 359, 100, 48, DEFAULT_ID, "codefaul.def", 1, 0, false, 0, 2));

    button* accept = new button(
        357, 359, 100, 48, DIALOG_RETURN_OK, "soretrn.def",
        1, 0, false, 28, 2);
    accept->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(accept);

    for (int musicSlot = 0; musicSlot < 10; ++musicSlot)
        Widgets.push_back(new iconWidget(
            29 + musicSlot * 19, 303, 18, 36,
            musicSlot + MUSIC_VOLUME_0_ID, "syslb.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN));

    for (int effectsSlot = 0; effectsSlot < 10; ++effectsSlot)
        Widgets.push_back(new iconWidget(
            29 + effectsSlot * 19, 369, 18, 36,
            effectsSlot + EFFECTS_VOLUME_0_ID, "syslb.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new button(
        28, 225, 62, 32, ANIMATION_SPEED_0_ID, "sysopb9.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        92, 225, 62, 32, ANIMATION_SPEED_1_ID, "sysob10.def",
        0, 1, false, 0, 2));
    Widgets.push_back(new button(
        156, 225, 62, 32, ANIMATION_SPEED_2_ID, "sysob11.def", 0, 1, false, 0, 2));

    Widgets.push_back(new iconWidget(
        246, 84, 32, 24, AUTO_CREATURES_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 114, 32, 24, AUTO_SPELLS_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 144, 32, 24, AUTO_CATAPULT_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 174, 32, 24, AUTO_BALLISTA_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 204, 32, 24, AUTO_FIRST_AID_TENT_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 283, 32, 24, CREATURE_INFO_STATS_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        246, 313, 32, 24, CREATURE_INFO_SPELLS_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        24, 55, 32, 24, VIEW_HEX_ID, "sysopchk.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        24, 88, 32, 24, MOVEMENT_SHADOW_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        24, 122, 32, 24, SHADOW_CURSOR_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(
        24, 154, 32, 24, ANIMATE_SPELLBOOK_ID, "sysopchk.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        26, 19, 432, 28, GameText->GetText(GENERAL_TEXT_COMBAT_OPTIONS), "bigfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        26, 204, 193, 20, GameText->GetText(GENERAL_TEXT_ANIMATION_SPEED), "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        26, 283, 193, 20, GameText->GetText(GENERAL_TEXT_MUSIC_VOLUME), "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        26, 349, 193, 20, GameText->GetText(GENERAL_TEXT_EFFECTS_VOLUME), "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        248, 56, 211, 20, GameText->GetText(GENERAL_TEXT_AUTO_COMBAT_OPTIONS), "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        248, 255, 211, 20, GameText->GetText(GENERAL_TEXT_CREATURE_INFO), "medfont.fnt",
        font::HEADING, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(
        283, 84, 182, 24, GameText->GetText(GENERAL_TEXT_CREATURES), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        283, 114, 182, 24, GameText->GetText(GENERAL_TEXT_SPELLS), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        283, 144, 182, 24, GameText->GetText(GENERAL_TEXT_CATAPULT), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        283, 174, 182, 24, GameText->GetText(GENERAL_TEXT_COMBAT_BALLISTA_OPTION), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        283, 204, 182, 24, GameText->GetText(GENERAL_TEXT_FIRST_AID_TENT), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        283, 283, 182, 24, GameText->GetText(GENERAL_TEXT_ALL_STATISTICS), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        283, 313, 182, 24, GameText->GetText(GENERAL_TEXT_SPELLS_ONLY), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new textWidget(
        61, 55, 168, 24, GameText->GetText(GENERAL_TEXT_VIEW_HEX_GRID), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        61, 88, 168, 24, GameText->GetText(GENERAL_TEXT_MOVEMENT_SHADOW), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        61, 122, 168, 24, GameText->GetText(GENERAL_TEXT_CURSOR_SHADOW), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        61, 154, 168, 24, GameText->GetText(GENERAL_TEXT_SPELL_BOOK_ANIMATION), "medfont.fnt",
        font::PRIMARY, -1, font::VERT_CENTER_JUSTIFIED, 0, 8));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    // As in systemoptionswindow.cpp, DC calls send_message directly for the
    // slider highlight (set_visible is always an out-of-line call there).
    for (int music = MUSIC_VOLUME_0_ID; music <= MUSIC_VOLUME_9_ID; ++music)
        GetWidget(music)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.musicOn + MUSIC_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.musicOn);

    for (int effects = EFFECTS_VOLUME_0_ID; effects <= EFFECTS_VOLUME_9_ID;
         ++effects)
        GetWidget(effects)->send_message(
            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
    GetWidget(gConfig.soundOn + EFFECTS_VOLUME_0_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.soundOn);

    HighlightCombatSpeed();
    HighlightGrid();
    HighlightMovementShadow();
    HighlightMouseShadow();
    GetWidget(AUTO_CREATURES_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoCreatures);
    GetWidget(AUTO_SPELLS_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoSpells);
    GetWidget(AUTO_CATAPULT_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoCatapult);
    GetWidget(AUTO_BALLISTA_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.AutoBallista);
    GetWidget(AUTO_FIRST_AID_TENT_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.AutoFirstAidTent);
    GetWidget(CREATURE_INFO_STATS_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME,
        gConfig.iCombatViewArmy == CREATURE_INFO_LEVEL_VERBOSE);
    GetWidget(CREATURE_INFO_SPELLS_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME,
        gConfig.iCombatViewArmy == CREATURE_INFO_LEVEL_COMPACT);
    GetWidget(ANIMATE_SPELLBOOK_ID)->send_message(
        widget::WIDGET_SET_ICON_FRAME, gConfig.AnimateSpellBook);

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
}

VA_COMPGEN(0x0046f6d0, 0x21, SCALAR_DELETING_DTOR, TCombatOptionsWindow)

VA(0x0046f700, 0x75)
DC_ADDRESS(0x0679ac, 0x68)
MAC_ADDRESS(0x07d418, 0xb4)
DC_LOC(180, 5)
TCombatOptionsWindow::~TCombatOptionsWindow()
{
    g_combatOptionsScreen = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// Inlined into CombatOptionsWindowHandler.
DC_ADDRESS(0x067a14, 0x2c)
MAC_ADDRESS(0x07d4cc, 0x40)
DC_LOC(194, 9)
int TCombatOptionsWindow::convertID2HelpID(int id) const
{
    if (id == DIALOG_RETURN_OK)
        return 0;
    if (id >= DEFAULT_ID && id <= ANIMATE_SPELLBOOK_ID)
        return id - BACKGROUND_ID;
    return -1;
}

static void UpdateCombatOptions(int bFirstUpdate);

VA(0x0046f780, 0x28)
DC_ADDRESS(0x067a40, 0x38)
MAC_ADDRESS(0x07d50c, 0x60)
DC_LOC(214, 9)
void TCombatOptionsWindow::DoModal()
{
    bPrefsChanged = false;
    UpdateCombatOptions(1);
    gpWindowManager->DoDialog(this, CombatOptionsWindowHandler, 0);
    if (bPrefsChanged)
        WritePrefs();
}

// The four highlight helpers are present out of line on Dreamcast and
// inlined at every Complete use; they are real source, not open-coded
// loops.
DC_ADDRESS(0x067a78, 0x52)
MAC_ADDRESS(0x07d56c, 0x78)
DC_LOC(230, 6)
void TCombatOptionsWindow::HighlightCombatSpeed()
{
    for (int speed = ANIMATION_SPEED_0_ID; speed <= ANIMATION_SPEED_2_ID; ++speed)
        GetWidget(speed)->send_message(widget::WIDGET_CLEAR_STATUS,
            widget::WIDGET_DIMMED_NODRAW);
    GetWidget(gConfig.iCombatSpeed + ANIMATION_SPEED_0_ID)->send_message(
        widget::WIDGET_SET_STATUS, widget::WIDGET_DIMMED_NODRAW);
}

DC_ADDRESS(0x067acc, 0x22)
MAC_ADDRESS(0x07d5e4, 0x34)
DC_LOC(243, 3)
void TCombatOptionsWindow::HighlightGrid()
{
    GetWidget(VIEW_HEX_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.bCombatShowEntireGrid);
}

DC_ADDRESS(0x067af0, 0x22)
MAC_ADDRESS(0x07d618, 0x34)
DC_LOC(254, 3)
void TCombatOptionsWindow::HighlightMovementShadow()
{
    GetWidget(MOVEMENT_SHADOW_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.iCombatGridLevel);
}

DC_ADDRESS(0x067b14, 0x68)
MAC_ADDRESS(0x07d64c, 0x34)
DC_LOC(265, 3)
void TCombatOptionsWindow::HighlightMouseShadow()
{
    GetWidget(SHADOW_CURSOR_ID)->send_message(widget::WIDGET_SET_ICON_FRAME,
        gConfig.bCombatShowMouseHex);
}

// UpdateCombatOptions (DC 0x68098, combatoptionswindow.cpp:651..654), below
// the handler. The helper only redraws when firstUpdate
// is zero; preference-member writes belong to the individual handler cases.
// Its original source position is after the handler.
// E:\gamedcs\combatoptionswindow.cpp:278

// DC initializes an exit flag, records preference changes within the
// selected case, and tests both before the redraw/message tails (lines
// 627-639); the per-arm audio-error exits are retained.
VA(0x0046f7b0, 0x72A)
DC_ADDRESS(0x067b7c, 0x51c)
MAC_ADDRESS(0x07d680, 0x6f4)  // DoModal address-take + complete message CFG
DC_LOC(278, 362)
static int CombatOptionsWindowHandler(message& msg)
{
    // Dreamcast's local static; neither build reads it. Retail keeps its -1
    // cell at the head of this unit's .data, ahead of the unit's literals.
    DATA(0x006700ec) static int lastIMHoverID = -1;
    bool exitFlag = false;
    PollSound();

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeX == widget::WIDGET_SELECT
                || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            int id = msg.codeY;
            if (id >= 0) {
                int helpID = g_combatOptionsScreen->convertID2HelpID(id);
                if (helpID >= 0)
                    NormalDialog(gCombatOptionsHelp[helpID].RightClick,
                        NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
        }
    } else if (msg.id != MESSAGE_KEY_DOWN && msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_SELECT: {
            int id = g_combatOptionsScreen->findWidget(msg.mouseX, msg.mouseY);
            if (id >= TCombatOptionsWindow::AUTO_CREATURES_ID
                    && id <= TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID
                    && button::click_sample) {
                button::click_sample->memSample.memVolume = 0x40;
                button::click_sample->memSample.memLooping = 1;
                button::click_sample->memSample.memCindex = 3;
                gpSoundManager->MemorySample(button::click_sample);
            }
            return MESSAGE_DISPATCH_CONSUME;
        }
        case widget::WIDGET_DESELECT: {
            int id = msg.codeY;
            if (id == DIALOG_RETURN_OK) {
                exitFlag = true;
            } else {
                bool prefsChanged = false;
                switch (id) {
                case TCombatOptionsWindow::DEFAULT_ID: {
                    SetDefaultCombatOptions();
                    g_combatOptionsScreen->HighlightCombatSpeed();
                    g_combatOptionsScreen->HighlightGrid();
                    g_combatOptionsScreen->HighlightMovementShadow();
                    g_combatOptionsScreen->HighlightMouseShadow();
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CREATURES_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCreatures);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoSpells);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CATAPULT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCatapult);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_BALLISTA_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoBallista);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_FIRST_AID_TENT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoFirstAidTent);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_STATS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AnimateSpellBook);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::MUSIC_VOLUME_0_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_1_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_2_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_3_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_4_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_5_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_6_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_7_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_8_ID:
                case TCombatOptionsWindow::MUSIC_VOLUME_9_ID: {
                    if (!gConfig.musicOn && !gpSoundManager->ds) {
                        NormalDialog(
                            GameText->GetText(
                                GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE),
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                        break;
                    }
                    gConfig.musicOn = id - TCombatOptionsWindow::MUSIC_VOLUME_0_ID;
                    for (int music = TCombatOptionsWindow::MUSIC_VOLUME_0_ID;
                         music <= TCombatOptionsWindow::MUSIC_VOLUME_9_ID; ++music)
                        g_combatOptionsScreen->GetWidget(music)->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.musicOn
                            + TCombatOptionsWindow::MUSIC_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.musicOn
                            + TCombatOptionsWindow::MUSIC_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME, gConfig.musicOn);
                    gpSoundManager->AdjustMusicVolumes();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::EFFECTS_VOLUME_0_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_1_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_2_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_3_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_4_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_5_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_6_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_7_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_8_ID:
                case TCombatOptionsWindow::EFFECTS_VOLUME_9_ID: {
                    if (!gConfig.soundOn && !gpSoundManager->ds) {
                        NormalDialog(
                            GameText->GetText(
                                GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE),
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                        break;
                    }
                    gConfig.soundOn = id - TCombatOptionsWindow::EFFECTS_VOLUME_0_ID;
                    gConfig.lastSoundVolume = gConfig.soundOn;
                    for (int effects = TCombatOptionsWindow::EFFECTS_VOLUME_0_ID;
                         effects <= TCombatOptionsWindow::EFFECTS_VOLUME_9_ID;
                         ++effects)
                        g_combatOptionsScreen->GetWidget(effects)->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.soundOn
                            + TCombatOptionsWindow::EFFECTS_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_STATUS, widget::WIDGET_DRAWN);
                    g_combatOptionsScreen->GetWidget(gConfig.soundOn
                            + TCombatOptionsWindow::EFFECTS_VOLUME_0_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME, gConfig.soundOn);
                    gpSoundManager->AdjustSoundVolumes();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID:
                    gConfig.AnimateSpellBook ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::ANIMATE_SPELLBOOK_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AnimateSpellBook);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_CREATURES_ID:
                    gConfig.AutoCreatures ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CREATURES_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCreatures);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_SPELLS_ID:
                    gConfig.AutoSpells ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoSpells);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_CATAPULT_ID:
                    gConfig.AutoCatapult ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_CATAPULT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoCatapult);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_BALLISTA_ID:
                    gConfig.AutoBallista ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_BALLISTA_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoBallista);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::AUTO_FIRST_AID_TENT_ID:
                    gConfig.AutoFirstAidTent ^= 1;
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::AUTO_FIRST_AID_TENT_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.AutoFirstAidTent);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::ANIMATION_SPEED_0_ID:
                case TCombatOptionsWindow::ANIMATION_SPEED_1_ID:
                case TCombatOptionsWindow::ANIMATION_SPEED_2_ID: {
                    gConfig.iCombatSpeed =
                        id - TCombatOptionsWindow::ANIMATION_SPEED_0_ID;
                    g_combatOptionsScreen->HighlightCombatSpeed();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;
                }

                case TCombatOptionsWindow::CREATURE_INFO_STATS_ID:
                    if (gConfig.iCombatViewArmy
                            != TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE) {
                        gConfig.iCombatViewArmy =
                            TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE;
                        g_combatOptionsScreen->GetWidget(
                            TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID)
                            ->send_message(widget::WIDGET_SET_ICON_FRAME, 0);
                    } else {
                        gConfig.iCombatViewArmy = 0;
                    }
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_STATS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID:
                    if (gConfig.iCombatViewArmy
                            != TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT) {
                        gConfig.iCombatViewArmy =
                            TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT;
                        g_combatOptionsScreen->GetWidget(
                            TCombatOptionsWindow::CREATURE_INFO_STATS_ID)
                            ->send_message(widget::WIDGET_SET_ICON_FRAME, 0);
                    } else {
                        gConfig.iCombatViewArmy = 0;
                    }
                    g_combatOptionsScreen->GetWidget(
                        TCombatOptionsWindow::CREATURE_INFO_SPELLS_ID)->send_message(
                        widget::WIDGET_SET_ICON_FRAME,
                        gConfig.iCombatViewArmy
                            == TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::VIEW_HEX_ID:
                    gConfig.bCombatShowEntireGrid ^= 1;
                    g_combatOptionsScreen->HighlightGrid();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::MOVEMENT_SHADOW_ID:
                    gConfig.iCombatGridLevel ^= 1;
                    g_combatOptionsScreen->HighlightMovementShadow();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                case TCombatOptionsWindow::SHADOW_CURSOR_ID:
                    gConfig.bCombatShowMouseHex ^= 1;
                    g_combatOptionsScreen->HighlightMouseShadow();
                    prefsChanged = true;
                    g_combatOptionsScreen->bPrefsChanged = true;
                    break;

                default:
                    break;
                }
                if (prefsChanged)
                    UpdateCombatOptions(0);
            }

        }
        break;
        }
    }
    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// DC combatoptionswindow.cpp:651..654, source-private ordinary helper.
DC_ADDRESS(0x068098, 0x38)
MAC_ADDRESS(0x07dd74, 0x4c)
DC_LOC(651, 4)
static void UpdateCombatOptions(int bFirstUpdate)
{
    if (!bFirstUpdate) {
        g_combatOptionsScreen->DrawWindow(true,
            heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
}

// E:\gamedcs\combatoptionswindow.cpp:171
