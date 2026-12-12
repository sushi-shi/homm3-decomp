#include "prefs.h"
#include "va.h"

#include <stdio.h>
#include <string.h>
struct message;
static int CampaignBriefHandler(message& msg);
// FLAGGED FOR CLEANUP (accepted for 100%), 2026-12-11 (lane OT3): this
// prototype's only effect is its two front-end handles ahead of kb.h's
// gText, the one handle the constructor's register choice reads (`this`
// reloaded in the region loop's two predecessors): exact only at gText
// mod 64 == 40 (`vc6 states 0x4590c0 --knob handles --positions 10`). The
// name is native - Dreamcast's file-scope ShowTerritorySmacker
// (campaignbrief.cpp:365) and HD's global ShowTerritorySmacker(bool),
// defined between CampaignWait and ResetMapAndDescription - but neither
// SoD 3.1 /Od nor Complete has a body, and its place here is chosen for
// the count. Units reading campaignbrief.h after kb.h (sacrifice_window's
// create_artifact_widgets, CEnterNameEdit::OnKillFocus) are exact only up
// to +9 there, so the two handles cannot sit in a shared header.
void ShowTerritorySmacker(bool evilPost);
#include "campaignbrief.h"
#include "game.h"

#include "advmgr.h"
#include "border.h"
#include "button.h"
#include "campaignmap.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "multiplayerwindow.h"
#include "palette.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// The constructor saves its mode separately from bSetupFlash. The handler
// consumes the latter to start its flash timer on the first update.
// Dreamcast publishes bSetupFlash as a global (?bSetupFlash@@3_NA).
DATA(0x00694de8) static bool g_campaignBriefViewFromGame;
DATA(0x00694de0) bool bSetupFlash;

void BackupGameHeaders(game* dest, game* src);

// AddBonusIcons uses rows 7..11 of gSingleSelectionHelp (0x6a6cb8).
// InitializeHelpText fills that shared table at 0x6a6c80.

// Complete-only arrow callbacks. AddBonusIcons takes 0x457f70 for the
// left arrow and 0x457fc0 for the right; each responds to left release.
// Both have external linkage: retail links them in source order between
// select and UpdateAllyEnemyFlags (as Mac does), where a file-static body
// would follow its first address-taker, AddBonusIcons.
int decreaseCampaignDifficulty(message& msg);
int increaseCampaignDifficulty(message& msg);

// Complete adds the game-setup / map-header copy into gpGame (skipped in
// the in-game view), the WHICHMAP frame chosen by the map's Size, the OK
// button enable when the scenario's options record has no choice to
// make, and the difficulty-button refresh. Both native builds store the
// WHICHMAP target before its SET_ICON_FRAME action. DC keeps the whole
// available-scenario path inside its 0x587e8..0x5892a lexical scope; the
// positive guard is byte-flat to the former early return in VC6.
// 2026-12-05 (flat 97.87): getScenario(which)->getStartOptionCount(), its
// m_options->getCount() form, and a named ScenarioStruct* local.
// 2026-12-06 (flat 97.87): isAvailable() at the guard, a header-level count
// query, a (const) preview reference bound at the top, in every
// combination. Copying the map header before the setup 92.14; a preview
// reference at the copies 93.61. The count query reading m_options itself
// (customcampaign.h) gives retail's registers here: 97.87 -> 100.
VA(0x00457990, 0x319)
DC_ADDRESS(0x0587c4, 0x174)
MAC_ADDRESS(0x063db4, 0x290)  // anchor-caller(TCampaignBrief ctor)
DC_LOC(392, 42)
void TCampaignBrief::Select(int which)
{
    if (m_scenarios[which].m_available) {
        ClearSelected();
        GetWidget(MAP_SELECTED_1_ID + which)->show();
        m_selectedScenario = which;
        ResetMapAndDescription(which);

        if (!g_campaignBriefViewFromGame) {
            gpGame->sSetup = m_scenarios[which].m_gameSetup;
            gpGame->sMapHeader = m_scenarios[which];
        }

        message msg;
        msg.id = MESSAGE_WIDGET;
        msg.codeY = WHICHMAP_ID;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        switch (m_scenarios[which].Size) {
        case MAP_DIMENSION_SMALL:
            msg.extra = 0;
            break;
        case MAP_DIMENSION_MEDIUM:
            msg.extra = 1;
            break;
        case MAP_DIMENSION_LARGE:
            msg.extra = 2;
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            msg.extra = 3;
            break;
        default:
            msg.extra = 4;
            break;
        }
        BroadcastMessage(msg);

        if (!m_campaign->getScenario(which)->getStartOptionCount()) {
            widget* ok = GetWidget(DIALOG_RETURN_OK);
            if (ok)
                ok->enable(true);
        }
        UpdateBonusIcons();
        updateDifficultyButtons();
        UpdateAllyEnemyFlags();
        DrawWindow(true, 0xffff0001, 0xffff);
    }
}

// Complete-only.
VA(0x00457f70, 0x49)
MAC_ADDRESS(0x064274, 0x94)
int decreaseCampaignDifficulty(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCampaignBrief* window = static_cast<TCampaignBrief*>(msg.window);
        --gpGame->sSetup.difficulty;
        window->updateDifficultyButtons();
        window->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Complete-only.
VA(0x00457fc0, 0x49)
MAC_ADDRESS(0x064308, 0x94)
int increaseCampaignDifficulty(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCampaignBrief* window = static_cast<TCampaignBrief*>(msg.window);
        ++gpGame->sSetup.difficulty;
        window->updateDifficultyButtons();
        window->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA_COMPGEN(0x00457cb0, 0x2B8, IMPLICIT_COPY_ASSIGN, CMapHeaderData)
MAC_COMPGEN_ADDRESS(0x064044, 0x228, IMPLICIT_COPY_ASSIGN, CMapHeaderData)

VA_COMPGEN(0x0054DEB0, 0x13, VECTOR_CAPACITY, THeroID)

// Both native Mac body order and DC lines 392/437/452 put these helpers
// after Select; both inlined.
// The Dreamcast broadcasts the map
// description as a second widget message; Complete hands it to the
// scroller (type_text_scroller::SetText) instead.
DC_ADDRESS(0x058938, 0x6a)
MAC_ADDRESS(0x06439c, 0xb0)
DC_LOC(437, 13)
void TCampaignBrief::ResetMapAndDescription(int which)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MAP_NAME_ID;
    msg.extra = reinterpret_cast<int>(m_scenarios[which].Name.c_str());
    BroadcastMessage(msg);
    m_scroller->setText(m_scenarios[which].Description.c_str());
}

// Inlined in Select, as is
// ResetMapAndDescription.
DC_ADDRESS(0x0589a4, 0x84)
MAC_ADDRESS(0x06444c, 0x88)
DC_LOC(452, 6)
void TCampaignBrief::ClearSelected()
{
    for (int i = 0; i < m_campaign->getScenarioCount(); i++) {
        if (m_scenarios[i].m_available)
            GetWidget(MAP_SELECTED_1_ID + i)->hide();
    }
}

// Complete moves currentTerritory into the window and availability/setup into
// CampaignScenarioPreview. The constructor still inlines this ordinary
// helper between the campaign description and selected-map controls (DC
// line 913).
DC_ADDRESS(0x058a28, 0x74)
MAC_ADDRESS(0x0644d4, 0xb0)
DC_LOC(462, 14)
void TCampaignBrief::SetupCurrentTerritory()
{
    if (g_campaignBriefViewFromGame) {
        m_selectedScenario = gpGame->sCampaign.getCurrentMap();
    } else {
        for (int selectedIndex = 0;
             selectedIndex < m_campaign->getScenarioCount();
             ++selectedIndex) {
            // Read directly: the constructor expands this helper, and the
            // isAvailable() site here gives the constructor 97.61%.
            if (m_scenarios[selectedIndex].m_available) {
                m_selectedScenario = selectedIndex;
                gpGame->sSetup = m_scenarios[selectedIndex].m_gameSetup;
                break;
            }
        }
    }
}

// The local player's slot in the selected scenario, retail .bss 0x694dcc.
// External linkage gives the retained Mac indirect TOC access while VC6
// still writes the same retail storage.
DATA(0x00694dcc)
int playerSlot;

// E:\gamedcs\campaignbrief.cpp:481. Complete retains the same source helper
// immediately after Select; CampaignBriefHandler calls it at retail +0x4f9.

// Lay the eight player flags out as allies (ALLY_FLAG1_ID..) and enemies
// (ENEMY_FLAG1_ID..) of the local player's slot, hiding every flag first and skipping
// the positions the scenario leaves empty.

// The player-slot query is one expression: the header's scenario accessor,
// then the scenario's forwarding player query with the briefing choice as its
// argument. Mac 0x645b8 retains the vector storage call that one accessor
// level leaves behind (direct m_scenarios[] expands it: Mac 20.63%), and
// 0x6468c/0x646c8 compute each widget ID once (r25) before the two GetWidget
// calls, which the two branch locals reproduce. Mac 24.03 -> 99.27% (the
// rest is the frame size); Windows 99.7917 -> 99.8958 because the forwarding
// query evaluates the briefing choice before the scenario lookup and keeps
// the scenario pointer in ECX. The Mac loop keeps separate zero-based enemy
// and ally counters in that declaration order.
// 2026-12-06: the forwarding query reads the scenario's option pointer
// itself (customcampaign.h); through getStartOptions() the extra inline
// level rotated the scenario pointer into EDX where retail keeps ECX
// (regalloc.md 3a-1). 99.8958 -> 100.
// 2026-12-11 (lane OT2): written as the /Od SoD 3.1 body (0x4a29d0) has it:
// the choice through getBriefingChoice, an empty position skipped with
// `continue`, and each flag id computed at both GetWidget calls (no id local;
// Mac's single r25 is CodeWarrior's common subexpression). Retail stays 100.
VA(0x00458010, 0x10F)
DC_ADDRESS(0x058a9c, 0x162)
MAC_ADDRESS(0x064584, 0x19c)  // handler caller + DC source identity
DC_LOC(481, 36)
void TCampaignBrief::UpdateAllyEnemyFlags()
{
    playerSlot =
        m_campaign->getStartOptionPlayer(m_selectedScenario,
            gpGame->sCampaign.getBriefingChoice());
    int enemyFlag = 0;
    int allyFlag = 0;
    int i = 0;
    for (; i < kNumPlayers; i++) {
        GetWidget(i + ENEMY_FLAG1_ID)->hide();
        GetWidget(i + ALLY_FLAG1_ID)->hide();
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (gpGame->OnSameTeam(i, playerSlot)) {
            GetWidget(ALLY_FLAG1_ID + allyFlag)->show();
            GetWidget(ALLY_FLAG1_ID + allyFlag)
                ->send_message(widget::WIDGET_SET_ICON_FRAME, i);
            allyFlag++;
        } else {
            GetWidget(ENEMY_FLAG1_ID + enemyFlag)->show();
            GetWidget(ENEMY_FLAG1_ID + enemyFlag)
                ->send_message(widget::WIDGET_SET_ICON_FRAME, i);
            enemyFlag++;
        }
    }
}

// The two release checks are the receivers each widget loop configures
// first: a bonus frame and a difficulty button allocated above. They emit
// no code; their tuples (15 each) raise the body from 1587 to 1617, inside
// the 1615..1621 window in which the last push_back's _Destroy is expanded
// as retail does (98.83 -> 100%). One check alone gives 1602; all
// three bonus arrays 1632 and three plus the button 1647 overshoot (98.25%).
// Evidence: retail's inline decisions only. Dreamcast's body
// (campaignbrief.cpp:584..640, 27 unrecorded lines) is the older
// push_back/back() version and cannot place or refute a check; Mac
// 0x064720 is release code and shows none. The cost is not a recovered fact.
// The unoptimized SoD 3.1 body (0x4a2c10) cannot show a discarded check, but
// it shows the source around them: after the first push_back two unused
// locals, `int currentCampaign = gpGame->sCampaign.getCurrentCampaign()` and
// `int selectedScenario = m_selectedScenario`, the counter declared by the
// first loop (`for (int i = 0; ...)`) and the second loop reading
// `THelpText& help = gSingleSelectionHelp[i + 7]`. That form, without the
// checks, is exact at /ZI but 97.04% in retail (98.83% without the two
// locals; with the checks added 97.04%), so the checks stay.
// FLAGGED FOR CLEANUP (accepted for 100%): two HOMM3_RELEASE_VERIFY
// pointer checks, one at the top of each widget loop.
VA(0x00458120, 0xC1C)
DC_ADDRESS(0x058dac, 0x554)
MAC_ADDRESS(0x064720, 0x984)  // anchor-caller(TCampaignBrief ctor)
DC_LOC(584, 57)
void TCampaignBrief::AddBonusIcons()
{
    int i;

    Widgets.push_back(new textWidget(
        476, 425, 194, 30, (*GameText)[GENERAL_TEXT_CAMPAIGN_CHOOSE_BONUS],
        DATA_COMPGEN(0x0065f2ec, campaignBonusMediumFont, "medfont.fnt"),
        font::WHITE, CHOOSE_BONUS_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    m_startBonusBorders[0] = new coloredBorderFrame(
        475, 454, 60, 66, FIRST_BONUS_BORDER_ID, gGamePalette->Palette[45], 0x400);
    m_startBonusBorders[1] = new coloredBorderFrame(
        543, 454, 60, 66, SECOND_BONUS_BORDER_ID, gGamePalette->Palette[45], 0x400);
    m_startBonusBorders[2] = new coloredBorderFrame(
        611, 454, 60, 66, LAST_BONUS_BORDER_ID, gGamePalette->Palette[45], 0x400);

    m_bitmapBonusImages[0] = new bitmapBorder(
        476, 455, 58, 64, CHOICE_1_ID, NULL, 0x800);
    m_bitmapBonusImages[1] = new bitmapBorder(
        544, 455, 58, 64, CHOICE_2_ID, NULL, 0x800);
    m_bitmapBonusImages[2] = new bitmapBorder(
        612, 455, 58, 64, CHOICE_3_ID, NULL, 0x800);

    m_spriteBonusImages[0] = new iconWidget(
        476, 455, 58, 64, CHOICE_1_HIGHLIGHT_ID, NULL, 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    m_spriteBonusImages[1] = new iconWidget(
        544, 455, 58, 64, CHOICE_2_HIGHLIGHT_ID, NULL, 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    m_spriteBonusImages[2] = new iconWidget(
        612, 455, 58, 64, CHOICE_3_HIGHLIGHT_ID, NULL, 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);

    for (i = 0; i < 3; ++i) {
        HOMM3_RELEASE_VERIFY(m_startBonusBorders[i] != NULL);
        m_startBonusBorders[i]->set_visible(false);
        Widgets.push_back(m_startBonusBorders[i]);
        m_bitmapBonusImages[i]->set_visible(false);
        Widgets.push_back(m_bitmapBonusImages[i]);
        m_spriteBonusImages[i]->set_visible(false);
        Widgets.push_back(m_spriteBonusImages[i]);
    }

    m_difficultyButtons[0] = new button(
        710, 455, 30, 46, DIFFICULTY_EASY_ID,
        DATA_COMPGEN(0x00660e5c, campaignDifficultyButton3, "gspbut3.def"),
        0, 1, false, 0, 2);
    m_difficultyButtons[1] = new button(
        710, 455, 30, 46, DIFFICULTY_NORMAL_ID,
        DATA_COMPGEN(0x00660e50, campaignDifficultyButton4, "gspbut4.def"),
        0, 1, false, 0, 2);
    m_difficultyButtons[2] = new button(
        710, 455, 30, 46, DIFFICULTY_HARD_ID,
        DATA_COMPGEN(0x00660e44, campaignDifficultyButton5, "gspbut5.def"),
        0, 1, false, 0, 2);
    m_difficultyButtons[3] = new button(
        710, 455, 30, 46, DIFFICULTY_EXPERT_ID,
        DATA_COMPGEN(0x00660e38, campaignDifficultyButton6, "gspbut6.def"),
        0, 1, false, 0, 2);
    m_difficultyButtons[4] = new button(
        710, 455, 30, 46, DIFFICULTY_IMPOSSIBLE_ID,
        DATA_COMPGEN(0x00660e2c, campaignDifficultyButton7, "gspbut7.def"),
        0, 1, false, 0, 2);

    for (i = 0; i < 5; ++i) {
        HOMM3_RELEASE_VERIFY(m_difficultyButtons[i] != NULL);
        m_difficultyButtons[i]->set_help_text(
            gSingleSelectionHelp[i + 7].Rollover,
            gSingleSelectionHelp[i + 7].RightClick, false);
        m_difficultyButtons[i]->hide();
        Widgets.push_back(m_difficultyButtons[i]);
    }

    Widgets.push_back(new textWidget(
        680, 425, 90, 30, (*GameText)[GENERAL_TEXT_DIFFICULTY_LEVEL],
        DATA_COMPGEN(0x0065f2ec, campaignDifficultyMediumFont, "medfont.fnt"),
        font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (g_campaignBriefViewFromGame) {
        m_difficultyDecrButton = NULL;
        m_difficultyIncrButton = NULL;
        return;
    }

    m_difficultyDecrButton = new type_func_button(
        704, 506, 16, 16, DIFFICULTY_DECREASE_ID,
        DATA_COMPGEN(0x00660e1c, campaignDifficultyArrowSprite, "SlideBuH.def"),
        decreaseCampaignDifficulty, 0, 1);
    m_difficultyIncrButton = new type_func_button(
        730, 506, 16, 16, DIFFICULTY_INCREASE_ID,
        DATA_COMPGEN(0x00660e1c, campaignDifficultyArrowSprite, "SlideBuH.def"),
        increaseCampaignDifficulty, 2, 3);
    Widgets.push_back(m_difficultyDecrButton);
    Widgets.push_back(m_difficultyIncrButton);
}

// E:\gamedcs\campaignbrief.cpp:520. Complete widens the Dreamcast's
// three fixed slots into the options record's own count: a two-choice
// scenario centres its frames, every shown frame carries either the
// bitmap or the sprite form of the bonus with its help text, and the
// frames past the count are hidden.

// Dreamcast's named `bmapNames` and `help_id` locals serve its fixed
// three-slot GetWidget path; Complete directly owns the widened widget
// arrays instead. The selected scenario index is snapshotted before the
// vector lookup, the border receivers are branch-local, and the live
// campaign pointer is snapshotted at the following virtual call.
VA(0x00458d40, 0x297)
DC_ADDRESS(0x058c00, 0x1ac)
MAC_ADDRESS(0x0650a4, 0x2f0)  // Select callee, dc-order-map after AddBonusIcons
DC_LOC(520, 62)
void TCampaignBrief::UpdateBonusIcons()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x4a3940, unconfirmed in
    // Complete): the /Od body reads the current campaign into its first
    // local and never uses it.
    int currentCampaign = gpGame->sCampaign.getCurrentCampaign();
    int selectedScenario = m_selectedScenario;
    ScenarioStruct* scenario = m_campaign->getScenario(selectedScenario);
    int i;

    if (scenario->getStartOptionCount() == t_scenario_start_options::CHOICE_COUNT_PAIR) {
        m_startBonusBorders[0]->x = 509;
        m_startBonusBorders[1]->x = 577;
    } else {
        m_startBonusBorders[0]->x = 475;
        m_startBonusBorders[1]->x = 543;
    }
    for (i = 0; i < 2; i++) {
        m_bitmapBonusImages[i]->x = m_startBonusBorders[i]->x + 1;
        m_spriteBonusImages[i]->x = m_startBonusBorders[i]->x + 1;
    }

    for (i = 0; i < scenario->getStartOptionCount(); i++) {
        m_startBonusBorders[i]->show();
        m_startBonusBorders[i]->set_visible(
            i == gpGame->sCampaign.getBriefingChoice());
        const char* name =
            scenario->getIconResourceName(&gpGame->sCampaign, i);
        if (scenario->usesBitmapIcon(i)) {
            m_bitmapBonusImages[i]->show();
            m_bitmapBonusImages[i]->SetImage(name);
            m_spriteBonusImages[i]->hide();
        } else {
            m_spriteBonusImages[i]->show();
            m_spriteBonusImages[i]->SetSprite(name);
            m_spriteBonusImages[i]->SetIconFrame(scenario->getIconIndex(i));
            m_bitmapBonusImages[i]->hide();
        }
        std::string text;
        text = scenario->getBonusText(m_campaign, i);
        m_bitmapBonusImages[i]->set_help_text("", text.c_str(), true);
        m_spriteBonusImages[i]->set_help_text("", text.c_str(), true);
    }
    while (i < 3) {
        m_startBonusBorders[i]->hide();
        m_bitmapBonusImages[i]->hide();
        m_spriteBonusImages[i]->hide();
        i++;
    }
}

VA(0x00458fe0, 0x2C)
MAC_ADDRESS(0x065394, 0x3c)
std::string TCampaignBrief::ScenarioStruct::getBonusText(
    CampaignHeaderStruct* campaign, int option)
{
    return m_options->getText(campaign, option);
}

// Complete-only; see campaignbrief.h.
// Dead in retail (never read; SoD 3.1 /Od 0x4a3e30, unconfirmed in Complete):
// the selected scenario's index and getScenario result, both unread. The early
// returns and the hasVariableDifficulty getter are /Od's form.
VA(0x00459010, 0xB0)
MAC_ADDRESS(0x0653d0, 0x148)
void TCampaignBrief::updateDifficultyButtons()
{
    int selected = m_selectedScenario;
    ScenarioStruct* scenario = m_campaign->getScenario(selected);
    for (int i = 0; i < 5; i++) {
        if (i == gpGame->sSetup.difficulty)
            m_difficultyButtons[i]->show();
        else
            m_difficultyButtons[i]->hide();
    }
    if (g_campaignBriefViewFromGame)
        return;
    if (!m_difficultyDecrButton)
        return;
    if (gpGame->sSetup.difficulty > 0 && m_campaign->hasVariableDifficulty())
        m_difficultyDecrButton->show();
    else
        m_difficultyDecrButton->hide();
    if (gpGame->sSetup.difficulty < 4 && m_campaign->hasVariableDifficulty())
        m_difficultyIncrButton->show();
    else
        m_difficultyIncrButton->hide();
}

// Dreamcast supplies the original helper, local, scope, and statement order;
// Complete independently fixes the PC-only campaign preview layout, widget
// constructors, campaign-header ABI, and every branch below. DC's unused
// numPreReqs local is gone by SoD 3.1: the /Od frame has no slot for it.
// Older insert(end(), value) experiments changed VC6's inline depth, but
// did not establish original source spelling. Keep ordinary push_back
// appends, as in the DC widget-construction sequence.
// Loop-counter signedness follows each retail compare: the preview append,
// territory scan, flag and button loops test with jge/jl, and only the
// availability copy against m_scenarios.size() is unsigned. Mac's expanded
// SetupCurrentTerritory bounds its scan by the campaign's signed scenario
// count, as ClearSelected does. Retail copies the availability byte without
// a bool normalization and sign-extends the region colour. Together these
// raise the constructor from 90.39% to 92.71%.
// Region loop: retail (0x459f20..) and Mac (0x65cb0..) both read the
// region's x/y offsets before the hasMap test, read the region colour once
// after it, and re-index m_scenarios for each access rather than holding a
// scenario pointer; the source follows that form (94.32% -> 93.90%).
// The widgets are appended to Widgets directly; DC lists no reference
// alias (its only widget local is `w`), and the former alias kept EBX on the
// vector where retail has `this`. Mac computes the map-name width as
// 281 - (bViewFromGame ? 64 : 0) (subfic 0x119), the shape retail's and/sub
// emits. 93.90% -> 95.02%.
// The flag loop keeps its own widget pointer. Retail gives that pointer no
// home of its own: it shares [ebp-0x20] with the push_back temporaries,
// while a function-scope `w` costs a separate slot. Mac agrees: the flag
// pointer lives at 0x2a4(r1), touched only by this loop, while the later
// GetWidget results stay in registers, so CodeWarrior sees two variables
// (DC's older body reuses `w`). The availability mask is 32 bytes, one per
// MAP_*_1_ID..MAP_*_32_ID region (DC's RoE record has 8): retail places
// it between the map header (ebp-0x38c) and the file-name temporary
// (ebp-0x68), which completes retail's 0xa24-byte frame. Together with
// the two accessor reads below: 97.85 -> 99.82%. Residual: the z-buffer
// size multiplies m_width by m_height in the opposite operand order (the
// source order of the factors is byte-flat), and `this` is reloaded at the
// region-loop head rather than in its two predecessors.
// 2026-11-28: the one call difference is NewSMapHeader's second string
// constructor, which retail leaves out of line: the replay prices it at
// budget 49 against cost 44, and its best fit is 5..12 more free inline
// sites between `NewSMapHeader mapHeader;` and the campaign-description
// test. Those three accessors alone give 95.15% (budget 45); adding a
// completed-map accessor on SCampaign 97.02% with the call still expanded,
// and a scenario accessor on the header nothing further. Not adopted.
// 2026-11-28 (after the scenario/difficulty/region-map accessors): a
// getRegionColor() read is byte-flat and leaves two free sites wanted
// anywhere after the map header; reading both m_available tests through a
// TU-local accessor makes all 149 calls agree with retail but scores
// 97.21%; the allocation difference was the frame above. The region loop
// reads the colour through ScenarioStruct::getRegionColor() and both
// availability tests through CampaignScenarioPreview::isAvailable(), the
// two free sites the replay asks for (each alone: 99.57%). The other
// availability reads stay direct: the accessor is byte-neutral in select,
// ClearSelected and the handler on Windows, but lowers Mac select
// (16.45 -> 14.94%), so CodeWarrior's body reads the field there.
// Measured and rejected: offsets/colour with a scenario local (94.28),
// offsets only (93.85), colour only (93.55), no colour local (87.85),
// scenario before offsets (94.24), const or signed-char locals; pointer
// rather than reference forms of mapTraits/region and swapped id operands
// (no change); `!bViewFromGame ? 281 : 217` and reading the global flag (no
// gain).
// 2026-12-06: the zBuffer product's operand order is TU state, not
// spelling. Here VC6 loads width (+0x20) first for `width * height` and for
// `height * width`; retail loads height. In townmgr the same two spellings
// both give TTownScreenWindow retail's height-first order.
// 2026-12-10: written as the /Od SoD 3.1 body (0x4a3fd0) has it - one
// function-scope i for every index loop but the bonus buttons, the
// campaign read through getCurrentMap/setBriefingChoice/getBriefingChoice/
// getMapScore and the load error through getFileError, a dead current-map
// read after the load, the region map in a local, the availability flags
// and widget sizes stored directly, bitMask declared at its fill - the
// zBuffer product takes retail's order; the score holds at 99.82 with
// `this` still loaded ahead of the region loop where retail reloads it at
// the loop head.
// 2026-12-11 (lane FA): three more /Od facts, all flat here (99.82): the
// briefing choice is read into a local inside the border test, and
// numPreReqs and w are declared after bitMask (the /Od frame; only w's own
// slot still differs). The residue is not an /Od-shape difference: the
// constructor is /Od-equal but for that slot.
// 2026-12-11 (lane OG2): `vc6 states --knob handles` now asks +47 (= -17)
// mod 64 handles anywhere from the top of the unit up to saveHeader
// (0x4ffe): saveHeader, the vtable, gText, gpGame and akCampaignMapTraits
// must move together, gConfig, the file statics, npos and the empty literal
// are inert. No source fact found for it: prefs.h after palette.h (-60) is
// flat, and the /Od object emits the same functions before the constructor
// as ours (UpdateAllyEnemyFlags and UpdateBonusIcons included, unpaired
// only by their bodies).
// 2026-12-11 (lane OT): the constructor is now /Od-equal. The bonus-border
// loop declares its own `widget* w` (after buttonIndex, before choice) and
// the scenario loop a second one declared after it, the /Od frame's two
// slots where DC's numPreReqs and one function-scope w stood; hasMap, the
// only expanded callee that was not /Od-equal, reads the field. Both flat
// here (99.82): the residue is the handle window above, not an /Od shape.
// 2026-12-11 (lane OT3): the window is gText's handle alone (positional
// sweep: any shift ahead of gText, none after it), exact at gText mod 64 ==
// 40. kb.h's invented constant enums, now macros, were 56 handles ahead of
// it; the flagged ShowTerritorySmacker prototype at the top of this file
// supplies the last two: 100%.
// 2026-12-12 (lane OW, open): 99.82 since border::initialize lost the
// `focusable` parameter SoD 3.1 does not have (one handle fewer ahead of
// gText). With struct.h's third CNetPlayerInfo argument and widget's
// EQualifiers (SoD and Dreamcast facts, +4) `vc6 states` asks +41..+44 (mod
// 64) handles before gText, uniformly from the top: no natural record found
// covers it (widget::ETypes +19 and the three Dreamcast enum aliases +3 fall
// short and ETypes breaks hero::GiveArtifact and CEnterNameEdit::OnKillFocus),
// and moving one include ahead of game.h or to the top (17 headers each, with
// and without the prototype above) does not reach it. MAX stays 100.
VA(0x004590c0, 0x1319)
DC_ADDRESS(0x0594b8, 0xc64)
MAC_ADDRESS(0x065518, 0x1b5c)  // anchor-caller/callee/string/vtable
DC_LOC(764, 244)
TCampaignBrief::TCampaignBrief(bool newCampaign, bool bViewFromGame)
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    int i;

    g_campaignBriefViewFromGame = bViewFromGame;

    if (bViewFromGame) {
        saveHeader = new game;
        BackupGameHeaders(saveHeader, gpGame);
        m_selectedScenario = gpGame->sCampaign.getCurrentMap();
    } else {
        for (i = 0; i < kNumPlayers; ++i)
            gpGame->player[i].Init();
        gpGame->sCampaign.setBriefingChoice(-1);
    }

    zBuffer = new unsigned short[width * height];
    memset(zBuffer, 0, width * height * sizeof(*zBuffer));
    Widgets.reserve(NWIDGETS);

    const char* campaignFilename =
        gpGame->sCampaign.getCampaignFileName().c_str();
    m_campaign = new CampaignHeaderStruct(campaignFilename);
    if (!m_campaign->load()) {
        // Retail's dec/je/dec/jne dispatch proves a sparse switch rather
        // than an if-chain; VC6 sinks these two arms ahead of the shared
        // campaign teardown in reverse case order.
        switch (m_campaign->getFileError()) {
        case CampaignHeaderStruct::CAMPAIGN_FILE_OPEN_FAILED:
            NormalDialog(
                format_string((*GameText)[GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT], campaignFilename).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                0);
            break;
        case CampaignHeaderStruct::CAMPAIGN_FILE_VERSION_UNSUPPORTED:
            NormalDialog(
                format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_FILE_PARSE_ERROR_FORMAT], campaignFilename).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                0);
            break;
        }
        delete m_campaign;
        m_campaign = NULL;
        return;
    }

    // The /Od SoD 3.1 body (0x4a3fd0) reads the current map here and never
    // uses it.
    int currentMap = gpGame->sCampaign.getCurrentMap();
    if (bViewFromGame) {
        CampaignScenarioPreview preview;
        static_cast<NewSMapHeader&>(preview) = gpGame->sMapHeader;
        preview.m_gameSetup = gpGame->sSetup;
        for (i = 0;
             i < m_campaign->getScenarioCount(); ++i) {
            m_scenarios.push_back(preview);
        }
    } else {
        NewSMapHeader mapHeader;
        for (i = 0;
             i < m_campaign->getScenarioCount(); ++i) {
            CampaignScenarioPreview preview;
            ScenarioStruct* scenario = m_campaign->getScenario(i);
            gpGame->sSetup.bThisFileInitialized = 0;
            if (scenario->hasMap()) {
                m_campaign->loadScenario(i, &mapHeader);
                gpGame->SetupOrigData();
                gpGame->InitNewGame(
                    scenario->getDifficulty(), i, &mapHeader, NULL);
            }
            static_cast<NewSMapHeader&>(preview) = gpGame->sMapHeader;
            preview.m_gameSetup = gpGame->sSetup;
            m_scenarios.push_back(preview);
        }
    }

    unsigned char bitMask[MAP_SELECTED_32_ID - MAP_SELECTED_1_ID + 1];
    m_campaign->getAvailableScenarios(bitMask);
    for (i = 0; i < m_scenarios.size(); ++i) {
        m_scenarios[i].m_available = bitMask[i];
    }

    int regionMap = m_campaign->getRegionMap();
    const TCampaignMapTraits& mapTraits = akCampaignMapTraits[regionMap];
    Widgets.push_back(new bitmapBorder16(
                    0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, BACKGROUND_ID,
                    mapTraits.m_imageName, 0x800));

    for (i = 0;
         i < mapTraits.m_numRegions; ++i) {
        const TCampaignMapTraits::TRegionTraits& region =
            mapTraits.m_akRegionTraits[i];
        int regionX = region.m_offsetX;
        int regionY = region.m_offsetY;
        if (m_campaign->getScenario(i)->hasMap()) {
            int color = m_campaign->getScenario(i)->getRegionColor();
            if (gpGame->sCampaign.getMapScore(i).m_completed) {
                Widgets.push_back(new bitmapBorder(
                                regionX, regionY, 20, 20,
                                MAP_CONQUERED_1_ID + i,
                                region.m_conqueredImageName[color],
                                0x800));
                m_scenarios[i].m_available = 0;
            }
            if (m_scenarios[i].m_available) {
                Widgets.push_back(new bitmapBorder(
                                regionX, regionY, 20, 20,
                                MAP_ENABLED_1_ID + i,
                                region.m_enabledImageName[color],
                                0x800));
                Widgets.push_back(new bitmapBorder(
                                regionX, regionY, 20, 20,
                                MAP_SELECTED_1_ID + i,
                                region.m_selectedImageName[color],
                                0x800));
            }
        } else {
            m_scenarios[i].m_available = 0;
        }
    }

    Widgets.push_back(new bitmapBorder(
                    456, 6, 330, 585, BACKGROUND_ID,
                    DATA_COMPGEN(0x00660ea8, campaignBriefPanel, "campbrf.pcx"),
                    0x800));

    if (bViewFromGame) {
        Widgets.push_back(new button(
                        476, 536, 146, 40, RESTART_ID,
                        DATA_COMPGEN(0x00660e9c, campaignBriefRestartButton,
                                     "CBRESTB.DEF"),
                        0, 1, false, 19, 2));
        Widgets.push_back(new button(
                        705, 214, 64, 30, VIDEO_ID,
                        DATA_COMPGEN(0x00660e90, campaignBriefVideoButton,
                                     "CBVIDEB.DEF"),
                        0, 1, false, KEYCODE_V, 2));
    } else {
        Widgets.push_back(new button(
                        476, 536, 146, 40, DIALOG_RETURN_OK,
                        DATA_COMPGEN(0x00660e84, campaignBriefBeginButton,
                                     "CBBEGIB.DEF"),
                        0, 1, false, KEYCODE_ENTER, 2));
        Widgets.back()->enable(false);
    }
    Widgets.push_back(new button(
                    624, 536, 146, 40, DIALOG_RETURN_CANCEL,
                    DATA_COMPGEN(0x00660e78, campaignBriefCancelButton,
                                 "CBCANCB.DEF"),
                    0, 1, false, KEYCODE_ESCAPE, 2));

    if (m_campaign->getCampaignName().length() > 0) {
        Widgets.push_back(new textWidget(
                        481, 22, 246, 32, m_campaign->getCampaignName().c_str(),
                        DATA_COMPGEN(0x00660b24, campaignBriefBigFont, "bigfont.fnt"),
                        font::HEADING_HIGHLIGHT, CAMPAIGN_NAME_ID,
                        font::VERT_CENTER_JUSTIFIED, 0, 8));
    }
    Widgets.push_back(new textWidget(
                    481, 63, 270, 108, (*GameText)[GENERAL_TEXT_CAMPAIGN_DESCRIPTION],
                    DATA_COMPGEN(0x0065f2f8, campaignBriefSmallFont, "smalfont.fnt"),
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID,
                    font::LEFT_JUSTIFIED, 0, 8));
    if (m_campaign->getCampaignDescription().length() > 0) {
        Widgets.push_back(new textWidget(
                        481, 86, 277, 120,
                        m_campaign->getCampaignDescription().c_str(),
                        DATA_COMPGEN(0x0065f2f8, campaignBriefSmallFont,
                                     "smalfont.fnt"),
                        font::WHITE, CAMPAIGN_DESCRIPTION_ID,
                        font::LEFT_JUSTIFIED, 0, 8));
    }

    SetupCurrentTerritory();

    Widgets.push_back(new textWidget(
                    481, 213, 281 - (bViewFromGame ? 64 : 0), 32,
                    m_scenarios[m_selectedScenario].Name.c_str(),
                    DATA_COMPGEN(0x00660b24, campaignBriefBigFont, "bigfont.fnt"),
                    font::HEADING_HIGHLIGHT, MAP_NAME_ID,
                    font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
                    481, 253, 270, 108, (*GameText)[GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL],
                    DATA_COMPGEN(0x0065f2f8, campaignBriefSmallFont, "smalfont.fnt"),
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID,
                    font::LEFT_JUSTIFIED, 0, 8));
    m_scroller = new type_text_scroller(
        m_scenarios[m_selectedScenario].Description.c_str(),
        481, 278, 277, 108,
        DATA_COMPGEN(0x0065f2f8, campaignBriefSmallFont, "smalfont.fnt"),
        font::WHITE, slider::BLUE);
    Widgets.push_back(m_scroller);

    Widgets.push_back(new iconWidget(
                    735, 26, 29, 23, WHICHMAP_ID,
                    DATA_COMPGEN(0x00660e68, campaignBriefScenarioMapSize,
                                 "scnrmpsz.def"),
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    sprintf(gText,
            DATA_COMPGEN(0x00660d28, campaignBriefLabelFormat, "%s:"),
            (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(
                    480, 404, 44, 23, gText,
                    DATA_COMPGEN(0x0065f2f8, campaignBriefSmallFont, "smalfont.fnt"),
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(gText,
            DATA_COMPGEN(0x00660d28, campaignBriefLabelFormat, "%s:"),
            (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(
                    612, 404, 58, 23, gText,
                    DATA_COMPGEN(0x0065f2f8, campaignBriefSmallFont, "smalfont.fnt"),
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    for (i = 0; i < kNumPlayers; ++i) {
        widget* flag = new iconWidget(
            526 + i * 15, 406, 15, 20,
            ALLY_FLAG1_ID + i,
            DATA_COMPGEN(0x00660d18, campaignBriefFlagSprites,
                         "itgflags.def"),
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        flag->hide();
        // Dreamcast proves the canonical widget-vector append here.
        Widgets.push_back(flag);

        flag = new iconWidget(
            673 + i * 15, 406, 15, 20,
            ENEMY_FLAG1_ID + i,
            DATA_COMPGEN(0x00660d18, campaignBriefFlagSprites,
                         "itgflags.def"),
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        flag->hide();
        // The second DC append has the same source operation.
        Widgets.push_back(flag);
    }

    AddBonusIcons();

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    oldVolume = gConfig.musicOn;
    if (bViewFromGame)
        gConfig.musicOn /= 2;
    m_campaign->startMusic();

    if (bViewFromGame) {
        for (int buttonIndex = 0; buttonIndex < 3; ++buttonIndex) {
            widget* w = GetWidget(FIRST_BONUS_BORDER_ID + buttonIndex);
            // DC 970 calls widget::set_visible here.
            if (w) {
                int choice = gpGame->sCampaign.getBriefingChoice();
                w->set_visible(buttonIndex == choice);
            }
        }
    }

    widget* w;
    for (i = 0;
         i < m_campaign->getScenarioCount();
         ++i) {
        if (m_campaign->getScenario(i)->hasMap()) {
            if (gpGame->sCampaign.getMapScore(i).m_completed) {
                w = GetWidget(MAP_CONQUERED_1_ID + i);
                w->width = w->GetRealWidth();
                w->height = w->GetRealHeight();
                w->zBufferDraw(zBuffer,
                               MAP_CONQUERED_1_ID + i);
            }
            if (m_scenarios[i].m_available) {
                w = GetWidget(MAP_SELECTED_1_ID + i);
                w->width = w->GetRealWidth();
                w->height = w->GetRealHeight();
                // DC line 970 names set_visible in the older UI. Complete
                // sends CLEAR_STATUS with ACTIVE|DRAWN here (6, 6);
                // set_visible(0) sends DRAWN alone (4, 6).
                w->hide();

                w = GetWidget(MAP_ENABLED_1_ID + i);
                w->width = w->GetRealWidth();
                w->height = w->GetRealHeight();
                w->zBufferDraw(zBuffer, MAP_ENABLED_1_ID + i);
            }
        }
    }

    Select(m_selectedScenario);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    bSetupFlash = true;
}

// Complete retains SCampaign::getCampaignFileName (customcampaign.h) and
// the header's getCampaignName and getCampaignDescription (campaignbrief.h)
// out of line here, adjacent to the campaign constructor.

// Canonical body and VA: include/Game/game.h.
VA_COMPGEN(0x0045a990, 0x119, CLASS_CTOR, CMapHeaderData)

VA_COMPGEN(0x0045aab0, 0xCC, IMPLICIT_DTOR, CMapHeaderData)
MAC_COMPGEN_ADDRESS(0x0672e4, 0xa0, IMPLICIT_DTOR, CMapHeaderData)

// Default construction, destruction, copy construction and copy assignment
// each have their own claim.
VA_COMPGEN(0x0045ab80, 0x9B, IMPLICIT_DTOR, TPlayerSlotAttributes)

// Canonical body and VA: include/Game/game.h.
VA_COMPGEN(0x0045ad00, 0x13E, IMPLICIT_DTOR, NewSMapHeader)
MAC_COMPGEN_ADDRESS(0x067384, 0xac, IMPLICIT_DTOR, NewSMapHeader)

VA_COMPGEN(0x0045ae40, 0x21, SCALAR_DELETING_DTOR, TCampaignBrief)

VA_COMPGEN(0x0045ae70, 0x13E, IMPLICIT_DTOR, CampaignScenarioPreview)
MAC_COMPGEN_ADDRESS(0x067598, 0xb0, IMPLICIT_DTOR, CampaignScenarioPreview)

VA_COMPGEN(0x0045b140, 0x6E, IMPLICIT_DTOR, map)
MAC_COMPGEN_ADDRESS(0x0670cc, 0x60, IMPLICIT_DTOR, map)

// Canonical body and VA: include/Game/victorylossconditions.h.

// COMDAT pairing: vector<type_map_hero_identity>'s copy assignment.
VA_COMPGEN(0x0045bcd0, 0x295, VECTOR_COPY_ASSIGN, type_map_hero_identity)

// The same map's two-argument constructor - `map(const key_compare&, const
// allocator_type&)`, the form the copy path builds through.
VA_COMPGEN(0x0045bf70, 0xBE, CLASS_CTOR, map)

VA_COMPGEN(0x0045c740, 0x165, TREE_COPY, type_map_hero_info)

// The scenario vector's own teardown, and the sole caller of the preview
// destructor claimed above.
VA_COMPGEN(0x0045c030, 0x3B, VECTOR_DTOR, CampaignScenarioPreview)

// push_back on the layout-proven 0x4d4-byte preview retains Dinkumware's
// three-argument vector::insert specialization in campaignbrief.obj.
VA_COMPGEN(0x0045c960, 0x3AD, VECTOR_INSERT, CampaignScenarioPreview)

VA_COMPGEN(0x0045cf70, 0x2BE, IMPLICIT_COPY_ASSIGN, TPlayerSlotAttributes)

VA_COMPGEN(0x0045cd10, 0x25A, IMPLICIT_COPY_ASSIGN, NewSMapHeader)

VA_COMPGEN(0x0045d270, 0xFF, TREE_COPY_NODE, type_map_hero_info)

VA_COMPGEN(0x0045D370, 0xA3, TREE_CONST_ITERATOR_INC, type_map_hero_info)

// type_map_hero_identity's implicit copy-assign, the element operation the
// map's node copy drives.
VA_COMPGEN(0x0045d8e0, 0x157, IMPLICIT_COPY_ASSIGN, type_map_hero_identity)

// The vector copy-assignment above and both TPlayerSlotAttributes
// assignment loops invoke this wrapper on hero-identity elements.
VA_COMPGEN(0x0045DA40, 0x21, SCALAR_DELETING_DTOR,
           type_map_hero_identity)

VA(0x0045afb0, 0x18F)
DC_ADDRESS(0x05a11c, 0x198)
MAC_ADDRESS(0x0677d4, 0x164)
DC_LOC(1011, 40)
TCampaignBrief::~TCampaignBrief()
{
    if (saveHeader) {
        gConfig.musicOn = oldVolume;
        gpSoundManager->SwitchAmbientMusic(
            giTerrainToMusicTrack[gpAdvManager->lastTerrain]);
        BackupGameHeaders(gpGame, saveHeader);
        delete saveHeader;
        saveHeader = NULL;
        gpAdvManager->RedrawAdvScreen(true, false);
    }

    if (m_campaign)
        delete m_campaign;
    if (zBuffer)
        delete[] zBuffer;

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        delete *it;
    }
}

// Dreamcast proves this ordinary private helper and its four source-level
// id groups; inlined in CampaignBriefHandler.
DC_ADDRESS(0x05a2b4, 0x54)
MAC_ADDRESS(0x067938, 0x68)
DC_LOC(1054, 12)
int TCampaignBrief::convertID2HelpID(int id) const
{
    if (id <= BACKGROUND_ID || id >= WIDGET_ID_END)
        return -1;
    if (id >= MAP_CONQUERED_1_ID && id <= MAP_CONQUERED_32_ID)
        return id - MAP_CONQUERED_1_ID;
    if (id >= MAP_ENABLED_1_ID && id <= MAP_ENABLED_32_ID)
        return id - MAP_ENABLED_1_ID;
    if (id >= MAP_SELECTED_1_ID && id <= MAP_SELECTED_32_ID)
        return id - MAP_SELECTED_1_ID;
    return id - BACKGROUND_ID;
}

VA(0x0045b1b0, 0x28)
DC_ADDRESS(0x05a308, 0x1a)
MAC_ADDRESS(0x0679a0, 0x50)
DC_LOC(1071, 3)
void TCampaignBrief::DoModal()
{
    if (!m_campaign) {
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        return;
    }
    gpWindowManager->DoDialog(this, CampaignBriefHandler, 0);
}

// Dreamcast supplies the original statement groups, helper boundaries and
// six-frame flash loop. Complete's retail body removes the old hero-popup
// arm and replaces the launch sequence with its streamed campaign format.
// 2026-12-11 (lane OT2): written as the /Od SoD 3.1 body (0x4a6a80) has it,
// which it now equals: a bool exit flag declared first, the right-click ids
// tested on msg.codeY, the zBuffer index as width * mouseY, every branch
// falling to the one exit test, a switch on codeX holding the switch on
// codeY, the OK arm first, the briefing choice and current map read and set
// through SCampaign's accessors, the selected-map arm before the enabled-map
// arm, and the start-bonus frames indexed directly (the fitted
// getStartBonusBorder accessor is gone). Retail 100% as it stands. With
// GameTime::NextFrameTime's /Od forms see struct.h.
VA(0x0045b1e0, 0x8DB)
DC_ADDRESS(0x05a324, 0x824)
MAC_ADDRESS(0x0679f0, 0x838)  // DoModal address-take + full retail CFG
DC_LOC(1076, 316)
static int CampaignBriefHandler(message& msg)
{
    // Dreamcast's local statics, in its order. No Windows code reads the
    // two hover ids (-1 in both builds); retail keeps them directly before
    // this TU's difficulty-arrow sprite name (0x660e1c). flashLeft and
    // flashTime drive the six-frame region flash; Dreamcast proves the same
    // six/125 sequence and the GameTime helper boundary independently.
    DATA(0x00660e14) static int lastIzHoverID = -1;
    DATA(0x00660e18) static int lastIMHoverID = -1;
    DATA(0x00694dec) static int flashLeft = 0;
    DATA(0x00694db0) static unsigned long flashTime;
    // Dead in retail (never used; confirmed in Complete): Dreamcast's
    // handler declares two more statics (bss 0x2976c, 0x2977c beside
    // flashTime) that no Dreamcast or retail instruction reads; retail's
    // campaignbrief .bss keeps two unreferenced cells (0x694dc0, 0x694dd0).
    static int q;
    static int x;
    bool exitFlag = false;
    TCampaignBrief* brief = static_cast<TCampaignBrief*>(msg.window);

    if (bSetupFlash) {
        flashLeft = 6;
        bSetupFlash = false;
        flashTime = GameTime::NextFrameTime(GameTime::Get(), 125);
    }

    if (flashLeft) {
        if (GameTime::IsPast(flashTime)) {
            flashTime = GameTime::NextFrameTime(flashTime, 125);
            --flashLeft;

            for (int i = 0; i < brief->m_campaign->getScenarioCount(); ++i) {
                if (brief->m_scenarios[i].m_available) {
                    if (flashLeft & 1) {
                        brief->GetWidget(
                            TCampaignBrief::MAP_SELECTED_1_ID + i)->hide();
                        brief->GetWidget(
                            TCampaignBrief::MAP_ENABLED_1_ID + i)->hide();
                    } else {
                        brief->GetWidget(
                            TCampaignBrief::MAP_SELECTED_1_ID + i)->show();
                        brief->GetWidget(
                            TCampaignBrief::MAP_ENABLED_1_ID + i)->show();
                    }
                }
            }

            if (!flashLeft)
                brief->Select(brief->m_selectedScenario);
            else
                brief->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                  heroWindow::MAX_WIDGET_ID);
        }
        return 0;
    }

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (msg.codeY == TCampaignBrief::CHOICE_1_ID
            || msg.codeY == TCampaignBrief::CHOICE_2_ID
            || msg.codeY == TCampaignBrief::CHOICE_3_ID
            || msg.codeY == TCampaignBrief::CHOICE_1_HIGHLIGHT_ID
            || msg.codeY == TCampaignBrief::CHOICE_2_HIGHLIGHT_ID
            || msg.codeY == TCampaignBrief::CHOICE_3_HIGHLIGHT_ID
            || (msg.codeY >= TCampaignBrief::DIFFICULTY_EASY_ID
                && msg.codeY <= TCampaignBrief::DIFFICULTY_IMPOSSIBLE_ID)) {
            widget* w = brief->GetWidget(msg.codeY);
            if (w) {
                NormalDialog(w->get_rclick_text(), NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            }
        } else {
            int id = brief->zBuffer[brief->width * msg.mouseY + msg.mouseX];
            if (id) {
                int helpID = brief->convertID2HelpID(id);
                if (helpID >= 0) {
                    if (helpID < 100) {
                        // Retail FuncInfo 0x64a5e0 and Mac 0x67ccc..0x67d5c
                        // prove default text construction, assignment from the
                        // returned region-description temporary, then its dtor.
                        std::string text;
                        text = brief->m_campaign->getScenario(helpID)
                                ->getRegionDescription();
                        NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP, -1,
                                     -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        NormalDialog(gCampaignBriefHelp[helpID].RightClick,
                                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0,
                                     -1, 0, -1, 0, -1, 0);
                    }
                }
            }
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_OK: {
                int selected = brief->m_selectedScenario;
                int choice = gpGame->sCampaign.getBriefingChoice();
                int difficulty = gpGame->sSetup.difficulty;

                gpGame->sCampaign.setCurrentMap(selected);
                if (gpGame->sCampaign.getCurrentCampaign() != CAMPAIGN_NEUTRAL1
                    || selected != GAME_SCENARIO_2)
                    gpGame->sCampaign.playScenarioPrologue(brief->m_campaign);

                ShowProgressBar();
                IncProgressBar(true);

                NewSMapHeader mapHeader;
                brief->m_campaign->loadScenario(selected, &mapHeader);
                gpGame->ResetGame(difficulty, selected, &mapHeader);
                gpGame->sCampaign.applyBriefingChoice(choice);
                memset(ArtifactGoldResource, NEW_MAP_BONUS_RANDOM,
                       sizeof(ArtifactGoldResource));
                IncProgressBar(true);

                int gamePos =
                    brief->m_campaign->getStartOptionPlayer(selected, choice);
                strcpy(gpGame->player[gamePos].cName, gConfig.cNetName);
                giThisGamePos = gamePos;
                brief->m_campaign->startScenario(selected, choice);
                IncProgressBar(true);
                gpSoundManager->StopMP3();
                IncProgressBar(true);
                exitFlag = true;
                break;
            }

            case DIALOG_RETURN_CANCEL:
                exitFlag = true;
                break;

            case TCampaignBrief::RESTART_ID:
                exitFlag = true;
                break;

            case TCampaignBrief::VIDEO_ID:
                gpSoundManager->StopAllSamples(1);
                gpGame->sCampaign.playScenarioPrologue(brief->m_campaign);
                brief->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                  heroWindow::MAX_WIDGET_ID);
                gpSoundManager->StopAllSamples(1);
                break;

        case TCampaignBrief::MAP_SELECTED_1_ID + 0:
        case TCampaignBrief::MAP_SELECTED_1_ID + 1:
        case TCampaignBrief::MAP_SELECTED_1_ID + 2:
        case TCampaignBrief::MAP_SELECTED_1_ID + 3:
        case TCampaignBrief::MAP_SELECTED_1_ID + 4:
        case TCampaignBrief::MAP_SELECTED_1_ID + 5:
        case TCampaignBrief::MAP_SELECTED_1_ID + 6:
        case TCampaignBrief::MAP_SELECTED_1_ID + 7:
        case TCampaignBrief::MAP_SELECTED_1_ID + 8:
        case TCampaignBrief::MAP_SELECTED_1_ID + 9:
        case TCampaignBrief::MAP_SELECTED_1_ID + 10:
        case TCampaignBrief::MAP_SELECTED_1_ID + 11:
        case TCampaignBrief::MAP_SELECTED_1_ID + 12:
        case TCampaignBrief::MAP_SELECTED_1_ID + 13:
        case TCampaignBrief::MAP_SELECTED_1_ID + 14:
        case TCampaignBrief::MAP_SELECTED_1_ID + 15:
        case TCampaignBrief::MAP_SELECTED_1_ID + 16:
        case TCampaignBrief::MAP_SELECTED_1_ID + 17:
        case TCampaignBrief::MAP_SELECTED_1_ID + 18:
        case TCampaignBrief::MAP_SELECTED_1_ID + 19:
        case TCampaignBrief::MAP_SELECTED_1_ID + 20:
        case TCampaignBrief::MAP_SELECTED_1_ID + 21:
        case TCampaignBrief::MAP_SELECTED_1_ID + 22:
        case TCampaignBrief::MAP_SELECTED_1_ID + 23:
        case TCampaignBrief::MAP_SELECTED_1_ID + 24:
        case TCampaignBrief::MAP_SELECTED_1_ID + 25:
        case TCampaignBrief::MAP_SELECTED_1_ID + 26:
        case TCampaignBrief::MAP_SELECTED_1_ID + 27:
        case TCampaignBrief::MAP_SELECTED_1_ID + 28:
        case TCampaignBrief::MAP_SELECTED_1_ID + 29:
        case TCampaignBrief::MAP_SELECTED_1_ID + 30:
        case TCampaignBrief::MAP_SELECTED_1_ID + 31:
                if (!g_campaignBriefViewFromGame)
                    brief->Select(msg.codeY - TCampaignBrief::MAP_SELECTED_1_ID);
                break;

        case TCampaignBrief::MAP_ENABLED_1_ID + 0:
        case TCampaignBrief::MAP_ENABLED_1_ID + 1:
        case TCampaignBrief::MAP_ENABLED_1_ID + 2:
        case TCampaignBrief::MAP_ENABLED_1_ID + 3:
        case TCampaignBrief::MAP_ENABLED_1_ID + 4:
        case TCampaignBrief::MAP_ENABLED_1_ID + 5:
        case TCampaignBrief::MAP_ENABLED_1_ID + 6:
        case TCampaignBrief::MAP_ENABLED_1_ID + 7:
        case TCampaignBrief::MAP_ENABLED_1_ID + 8:
        case TCampaignBrief::MAP_ENABLED_1_ID + 9:
        case TCampaignBrief::MAP_ENABLED_1_ID + 10:
        case TCampaignBrief::MAP_ENABLED_1_ID + 11:
        case TCampaignBrief::MAP_ENABLED_1_ID + 12:
        case TCampaignBrief::MAP_ENABLED_1_ID + 13:
        case TCampaignBrief::MAP_ENABLED_1_ID + 14:
        case TCampaignBrief::MAP_ENABLED_1_ID + 15:
        case TCampaignBrief::MAP_ENABLED_1_ID + 16:
        case TCampaignBrief::MAP_ENABLED_1_ID + 17:
        case TCampaignBrief::MAP_ENABLED_1_ID + 18:
        case TCampaignBrief::MAP_ENABLED_1_ID + 19:
        case TCampaignBrief::MAP_ENABLED_1_ID + 20:
        case TCampaignBrief::MAP_ENABLED_1_ID + 21:
        case TCampaignBrief::MAP_ENABLED_1_ID + 22:
        case TCampaignBrief::MAP_ENABLED_1_ID + 23:
        case TCampaignBrief::MAP_ENABLED_1_ID + 24:
        case TCampaignBrief::MAP_ENABLED_1_ID + 25:
        case TCampaignBrief::MAP_ENABLED_1_ID + 26:
        case TCampaignBrief::MAP_ENABLED_1_ID + 27:
        case TCampaignBrief::MAP_ENABLED_1_ID + 28:
        case TCampaignBrief::MAP_ENABLED_1_ID + 29:
        case TCampaignBrief::MAP_ENABLED_1_ID + 30:
        case TCampaignBrief::MAP_ENABLED_1_ID + 31:
                if (!g_campaignBriefViewFromGame)
                    brief->Select(msg.codeY - TCampaignBrief::MAP_ENABLED_1_ID);
                break;

            case TCampaignBrief::CHOICE_1_ID:
            case TCampaignBrief::CHOICE_2_ID:
            case TCampaignBrief::CHOICE_3_ID:
            case TCampaignBrief::CHOICE_1_HIGHLIGHT_ID:
            case TCampaignBrief::CHOICE_2_HIGHLIGHT_ID:
            case TCampaignBrief::CHOICE_3_HIGHLIGHT_ID: {
                if (g_campaignBriefViewFromGame)
                    break;
                int choice;
                if (msg.codeY < TCampaignBrief::CHOICE_1_HIGHLIGHT_ID)
                    choice = msg.codeY - TCampaignBrief::CHOICE_1_ID;
                else
                    choice = msg.codeY - TCampaignBrief::CHOICE_1_HIGHLIGHT_ID;
                gpGame->sCampaign.setBriefingChoice(choice);
                for (int i = 0; i < 3; ++i)
                    brief->m_startBonusBorders[i]->set_visible(i == choice);
                widget* ok = brief->GetWidget(DIALOG_RETURN_OK);
                if (ok)
                    ok->enable(true);
                brief->UpdateAllyEnemyFlags();
                brief->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                  heroWindow::MAX_WIDGET_ID);
                break;
            }
            }
            break;
        }
    }

    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x0045bad0, 0x134)
MAC_ADDRESS(0x068228, 0x24)  // sole caller CampaignBriefHandler + member offset
std::string TCampaignBrief::ScenarioStruct::getRegionDescription() const
{
    return m_regionDesc;
}

// Retail bug: the header is never deleted, so each call leaks one
// CampaignHeaderStruct.
VA(0x0045bc10, 0xC0)
DC_ADDRESS(0x05ab48, 0x3a)
MAC_ADDRESS(0x06824c, 0x94)
DC_LOC(1401, 5)
std::string get_campaign_name()
{
    const char* fileName = gpGame->sCampaign.getCampaignFileName().c_str();
    TCampaignBrief::CampaignHeaderStruct* header =
        new TCampaignBrief::CampaignHeaderStruct(fileName);

    header->load();
    return header->getCampaignName();
}

// COMDAT pairing: std::_Construct<type_map_hero_identity>.
VA_COMPGEN(0x0045d420, 0x170, STD_CONSTRUCT, type_map_hero_identity)

VA_COMPGEN(0x0045d700, 0x1D6, STD_CONSTRUCT, CampaignScenarioPreview)

// COMDAT pairing: _Tree<int, type_map_hero_info>::erase(first, last).
VA_COMPGEN(0x0045c070, 0x12B, TREE_ERASE_RANGE, type_map_hero_info)

// COMDAT pairing: std::_Construct<pair<const int, type_map_hero_info>>.
VA_COMPGEN(0x0045d590, 0x16E, STD_CONSTRUCT, type_map_hero_info_pair)

// The emitted _Refcnt reads the reference-count byte preceding the characters.
VA_COMPGEN(0x0045c1d0, 0xB, BASIC_STRING_REFCNT, char)

VA_COMPGEN(0x0045c1e0, 0x13, ALLOCATOR_DEALLOCATE, char)

VA_COMPGEN(0x0045dca0, 0x6, BASIC_STRING_NULLSTR, char)

VA_COMPGEN(0x0045da70, 0x21B, IMPLICIT_COPY_CTOR, TPlayerSlotAttributes)

VA_COMPGEN(0x0045dc90, 0xF, CHAR_TRAITS_ASSIGN, char)

// COMDAT pairing: map<int, type_map_hero_info>'s COPY constructor (it calls
// _Tree::_Copy and _Construct).
VA_COMPGEN(0x0045dcb0, 0x1E5, CLASS_CTOR, map)

// COMDAT pairing: _Tree<int, type_map_hero_info>::_Buynode.
VA_COMPGEN(0x0045dea0, 0x1D, TREE_BUYNODE, type_map_hero_info)

// COMDAT pairing: vector<type_map_hero_identity>::_Ucopy.
VA_COMPGEN(0x0045d230, 0x38, VECTOR_UCOPY, type_map_hero_identity)
