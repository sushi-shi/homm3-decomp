#include "prefs.h"

#include <stdio.h>
#include <string.h>
class message;
static int CampaignBriefHandler(message& msg);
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
#include "soundmgr.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Temporary game snapshot made by the campaign-brief constructor.
game* saveHeader;

// The constructor saves its mode separately from bSetupFlash. The handler
// consumes the latter to start its flash timer on the first update.
static bool g_campaignBriefViewFromGame;
static bool bSetupFlash;

void BackupGameHeaders(game* dest, game* src);

// AddBonusIcons uses rows 7..11 of gSingleSelectionHelp.
// InitializeHelpText fills that shared table.

int decreaseCampaignDifficulty(message& msg);
int increaseCampaignDifficulty(message& msg);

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

        if (!m_campaign->m_scenarios[which]->getStartOptionCount()) {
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

void TCampaignBrief::ClearSelected()
{
    for (int i = 0; i < m_campaign->getScenarioCount(); i++) {
        if (m_scenarios[i].m_available)
            GetWidget(MAP_SELECTED_1_ID + i)->hide();
    }
}

void TCampaignBrief::SetupCurrentTerritory()
{
    if (g_campaignBriefViewFromGame) {
        m_selectedScenario = gpGame->sCampaign.iCurMap;
    } else {
        for (int selectedIndex = 0;
             selectedIndex < m_campaign->getScenarioCount();
             ++selectedIndex) {
            if (m_scenarios[selectedIndex].m_available) {
                m_selectedScenario = selectedIndex;
                gpGame->sSetup = m_scenarios[selectedIndex].m_gameSetup;
                break;
            }
        }
    }
}

int playerSlot;

// Lay the eight player flags out as allies (ALLY_FLAG1_ID..) and enemies
// (ENEMY_FLAG1_ID..) of the local player's slot, hiding every flag first and skipping
// the positions the scenario leaves empty.

// The player-slot query is one expression: the header's scenario accessor,
// then the scenario's forwarding player query with the briefing choice as its
// argument.
void TCampaignBrief::UpdateAllyEnemyFlags()
{
    playerSlot =
        m_campaign->getStartOptionPlayer(m_selectedScenario,
            gpGame->sCampaign.briefing_choice);
    int enemyFlag = 0;
    int allyFlag = 0;
    int i = 0;
    for (; i < kNumPlayers; i++) {
        GetWidget(i + ENEMY_FLAG1_ID)->hide();
        GetWidget(i + ALLY_FLAG1_ID)->hide();
        if (gpGame->sSetup.playerPos[i] >= 0) {
            if (gpGame->OnSameTeam(i, playerSlot)) {
                int id = ALLY_FLAG1_ID + allyFlag;
                GetWidget(id)->show();
                GetWidget(id)->send_message(widget::WIDGET_SET_ICON_FRAME, i);
                allyFlag++;
            } else {
                int id = ENEMY_FLAG1_ID + enemyFlag;
                GetWidget(id)->show();
                GetWidget(id)->send_message(widget::WIDGET_SET_ICON_FRAME, i);
                enemyFlag++;
            }
        }
    }
}

// The two release checks are the receivers each widget loop configures
// first: a bonus frame and a difficulty button allocated above. They emit no
// code. One check alone gives 1602; all three bonus arrays 1632 and three
// plus the button 1647 overshoot. The cost is not a fact.
void TCampaignBrief::AddBonusIcons()
{
    int i;

    Widgets.push_back(new textWidget(
        476, 425, 194, 30, (*GameText)[GENERAL_TEXT_CAMPAIGN_CHOOSE_BONUS],
        "medfont.fnt",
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
        static_cast<void>(m_startBonusBorders[i] != NULL);
        m_startBonusBorders[i]->set_visible(false);
        Widgets.push_back(m_startBonusBorders[i]);
        m_bitmapBonusImages[i]->set_visible(false);
        Widgets.push_back(m_bitmapBonusImages[i]);
        m_spriteBonusImages[i]->set_visible(false);
        Widgets.push_back(m_spriteBonusImages[i]);
    }

    m_difficultyButtons[0] = new button(
        710, 455, 30, 46, DIFFICULTY_EASY_ID,
        "gspbut3.def",
        0, 1, false, 0, 2);
    m_difficultyButtons[1] = new button(
        710, 455, 30, 46, DIFFICULTY_NORMAL_ID,
        "gspbut4.def",
        0, 1, false, 0, 2);
    m_difficultyButtons[2] = new button(
        710, 455, 30, 46, DIFFICULTY_HARD_ID,
        "gspbut5.def",
        0, 1, false, 0, 2);
    m_difficultyButtons[3] = new button(
        710, 455, 30, 46, DIFFICULTY_EXPERT_ID,
        "gspbut6.def",
        0, 1, false, 0, 2);
    m_difficultyButtons[4] = new button(
        710, 455, 30, 46, DIFFICULTY_IMPOSSIBLE_ID,
        "gspbut7.def",
        0, 1, false, 0, 2);

    for (i = 0; i < 5; ++i) {
        static_cast<void>(m_difficultyButtons[i] != NULL);
        m_difficultyButtons[i]->set_help_text(
            gSingleSelectionHelp[i + 7].Rollover,
            gSingleSelectionHelp[i + 7].RightClick, false);
        m_difficultyButtons[i]->hide();
        Widgets.push_back(m_difficultyButtons[i]);
    }

    Widgets.push_back(new textWidget(
        680, 425, 90, 30, GameText->GetText(GENERAL_TEXT_DIFFICULTY_LEVEL),
        "medfont.fnt",
        font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (g_campaignBriefViewFromGame) {
        m_difficultyDecrButton = NULL;
        m_difficultyIncrButton = NULL;
        return;
    }

    m_difficultyDecrButton = new type_func_button(
        704, 506, 16, 16, DIFFICULTY_DECREASE_ID,
        "SlideBuH.def",
        decreaseCampaignDifficulty, 0, 1);
    m_difficultyIncrButton = new type_func_button(
        730, 506, 16, 16, DIFFICULTY_INCREASE_ID,
        "SlideBuH.def",
        increaseCampaignDifficulty, 2, 3);
    Widgets.push_back(m_difficultyDecrButton);
    Widgets.push_back(m_difficultyIncrButton);
}

// The selected scenario index is snapshotted before the vector lookup,
// the border receivers are branch-local, and the live campaign pointer
// is snapshotted at the following virtual call.
void TCampaignBrief::UpdateBonusIcons()
{
    int selectedScenario = m_selectedScenario;
    ScenarioStruct* scenario = m_campaign->m_scenarios[selectedScenario];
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
        if (i == gpGame->sCampaign.briefing_choice) {
            coloredBorderFrame* border = m_startBonusBorders[i];
            border->set_visible(true);
        } else {
            coloredBorderFrame* border = m_startBonusBorders[i];
            border->set_visible(false);
        }
        SCampaign* activeCampaign = &gpGame->sCampaign;
        const char* name = scenario->getStartOptions()->getIconResourceName(activeCampaign, i);
        if (scenario->getStartOptions()->usesBitmapIcon(i)) {
            m_bitmapBonusImages[i]->show();
            m_bitmapBonusImages[i]->SetImage(name);
            m_spriteBonusImages[i]->hide();
        } else {
            m_spriteBonusImages[i]->show();
            m_spriteBonusImages[i]->SetSprite(name);
            m_spriteBonusImages[i]->SetIconFrame(scenario->getStartOptions()->getIconIndex(i));
            m_bitmapBonusImages[i]->hide();
        }
        std::string text;
        text = scenario->getBonusText(m_campaign, i);
        m_bitmapBonusImages[i]->set_help_text("", text.c_str(), true);
        m_spriteBonusImages[i]->set_help_text("", text.c_str(), true);
    }
    for (; i < 3; i++) {
        m_startBonusBorders[i]->hide();
        m_bitmapBonusImages[i]->hide();
        m_spriteBonusImages[i]->hide();
    }
}

std::string TCampaignBrief::ScenarioStruct::getBonusText(
    CampaignHeaderStruct* campaign, int option)
{
    return getStartOptions()->getText(campaign, option);
}

void TCampaignBrief::updateDifficultyButtons()
{
    for (int i = 0; i < 5; i++) {
        if (i == gpGame->sSetup.difficulty)
            m_difficultyButtons[i]->show();
        else
            m_difficultyButtons[i]->hide();
    }
    if (!g_campaignBriefViewFromGame && m_difficultyDecrButton) {
        if (gpGame->sSetup.difficulty > 0 && m_campaign->m_variableDifficulty)
            m_difficultyDecrButton->show();
        else
            m_difficultyDecrButton->hide();
        if (gpGame->sSetup.difficulty < 4 && m_campaign->m_variableDifficulty)
            m_difficultyIncrButton->show();
        else
            m_difficultyIncrButton->hide();
    }
}

TCampaignBrief::TCampaignBrief(bool newCampaign, bool bViewFromGame)
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    ResourceManager::del_Spr_from_Cache();
    unsigned char bitMask[MAP_SELECTED_32_ID - MAP_SELECTED_1_ID + 1];
    int numPreReqs;
    int mx;
    int my;
    widget* w;

    g_campaignBriefViewFromGame = bViewFromGame;

    if (bViewFromGame) {
        saveHeader = new game;
        BackupGameHeaders(saveHeader, gpGame);
        m_selectedScenario = gpGame->sCampaign.iCurMap;
    } else {
        for (int i = 0; i < kNumPlayers; ++i)
            gpGame->player[i].Init();
        gpGame->sCampaign.briefing_choice = -1;
    }

    zBuffer = new unsigned short[width * height];
    memset(zBuffer, 0, width * height * sizeof(*zBuffer));
    Widgets.reserve(NWIDGETS);

    const char* campaignFilename =
        gpGame->sCampaign.getCampaignFileName().c_str();
    m_campaign = new CampaignHeaderStruct(campaignFilename);
    if (!m_campaign->load()) {
        switch (m_campaign->m_fileError) {
        case CampaignHeaderStruct::CAMPAIGN_FILE_OPEN_FAILED:
            NormalDialog(
                format_string(GameText->GetText(GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT), campaignFilename).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                0);
            break;
        case CampaignHeaderStruct::CAMPAIGN_FILE_VERSION_UNSUPPORTED:
            NormalDialog(
                format_string(GameText->GetText(GENERAL_TEXT_CAMPAIGN_FILE_PARSE_ERROR_FORMAT), campaignFilename).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                0);
            break;
        }
        delete m_campaign;
        m_campaign = NULL;
        return;
    }

    if (bViewFromGame) {
        CampaignScenarioPreview preview;
        static_cast<NewSMapHeader&>(preview) = gpGame->sMapHeader;
        preview.m_gameSetup = gpGame->sSetup;
        for (int i = 0;
             i < m_campaign->getScenarioCount(); ++i) {
            m_scenarios.push_back(preview);
        }
    } else {
        NewSMapHeader mapHeader;
        for (int i = 0;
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

    m_campaign->getAvailableScenarios(bitMask);
    for (unsigned int availableIndex = 0;
         availableIndex < m_scenarios.size(); ++availableIndex) {
        m_scenarios[availableIndex].m_available = bitMask[availableIndex];
    }

    const TCampaignMapTraits& mapTraits =
        akCampaignMapTraits[m_campaign->getRegionMap()];
    Widgets.push_back(new bitmapBorder16(
                    0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, BACKGROUND_ID,
                    mapTraits.m_imageName, 0x800));

    for (int regionIndex = 0;
         regionIndex < mapTraits.m_numRegions; ++regionIndex) {
        const TCampaignMapTraits::TRegionTraits& region =
            mapTraits.m_akRegionTraits[regionIndex];
        int regionX = region.m_offsetX;
        int regionY = region.m_offsetY;
        if (m_campaign->getScenario(regionIndex)->hasMap()) {
            int color = m_campaign->getScenario(regionIndex)->getRegionColor();
            if (gpGame->sCampaign.m_mapScores[regionIndex].m_completed) {
                Widgets.push_back(new bitmapBorder(
                                regionX, regionY, 20, 20,
                                MAP_CONQUERED_1_ID + regionIndex,
                                region.m_conqueredImageName[color],
                                0x800));
                m_scenarios[regionIndex].m_available = 0;
            }
            if (m_scenarios[regionIndex].isAvailable()) {
                Widgets.push_back(new bitmapBorder(
                                regionX, regionY, 20, 20,
                                MAP_ENABLED_1_ID + regionIndex,
                                region.m_enabledImageName[color],
                                0x800));
                Widgets.push_back(new bitmapBorder(
                                regionX, regionY, 20, 20,
                                MAP_SELECTED_1_ID + regionIndex,
                                region.m_selectedImageName[color],
                                0x800));
            }
        } else {
            m_scenarios[regionIndex].m_available = 0;
        }
    }

    Widgets.push_back(new bitmapBorder(
                    456, 6, 330, 585, BACKGROUND_ID,
                    "campbrf.pcx",
                    0x800));

    if (bViewFromGame) {
        Widgets.push_back(new button(
                        476, 536, 146, 40, RESTART_ID,
                        "CBRESTB.DEF",
                        0, 1, false, 19, 2));
        Widgets.push_back(new button(
                        705, 214, 64, 30, VIDEO_ID,
                        "CBVIDEB.DEF",
                        0, 1, false, KEYCODE_V, 2));
    } else {
        Widgets.push_back(new button(
                        476, 536, 146, 40, DIALOG_RETURN_OK,
                        "CBBEGIB.DEF",
                        0, 1, false, KEYCODE_ENTER, 2));
        Widgets.back()->enable(false);
    }
    Widgets.push_back(new button(
                    624, 536, 146, 40, DIALOG_RETURN_CANCEL,
                    "CBCANCB.DEF",
                    0, 1, false, KEYCODE_ESCAPE, 2));

    if (m_campaign->getCampaignName().length() > 0) {
        Widgets.push_back(new textWidget(
                        481, 22, 246, 32, m_campaign->getCampaignName().c_str(),
                        "bigfont.fnt",
                        font::HEADING_HIGHLIGHT, CAMPAIGN_NAME_ID,
                        font::VERT_CENTER_JUSTIFIED, 0, 8));
    }
    Widgets.push_back(new textWidget(
                    481, 63, 270, 108, GameText->GetText(GENERAL_TEXT_CAMPAIGN_DESCRIPTION),
                    "smalfont.fnt",
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID,
                    font::LEFT_JUSTIFIED, 0, 8));
    if (m_campaign->getCampaignDescription().length() > 0) {
        Widgets.push_back(new textWidget(
                        481, 86, 277, 120,
                        m_campaign->getCampaignDescription().c_str(),
                        "smalfont.fnt",
                        font::WHITE, CAMPAIGN_DESCRIPTION_ID,
                        font::LEFT_JUSTIFIED, 0, 8));
    }

    SetupCurrentTerritory();

    Widgets.push_back(new textWidget(
                    481, 213, 281 - (bViewFromGame ? 64 : 0), 32,
                    m_scenarios[m_selectedScenario].Name.c_str(),
                    "bigfont.fnt",
                    font::HEADING_HIGHLIGHT, MAP_NAME_ID,
                    font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
                    481, 253, 270, 108, GameText->GetText(GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL),
                    "smalfont.fnt",
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID,
                    font::LEFT_JUSTIFIED, 0, 8));
    m_scroller = new type_text_scroller(
        m_scenarios[m_selectedScenario].Description.c_str(),
        481, 278, 277, 108,
        "smalfont.fnt",
        font::WHITE, slider::BLUE);
    Widgets.push_back(m_scroller);

    Widgets.push_back(new iconWidget(
                    735, 26, 29, 23, WHICHMAP_ID,
                    "scnrmpsz.def",
                    0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    sprintf(gText,
            "%s:",
            GameText->GetText(GENERAL_TEXT_ALLIES));
    Widgets.push_back(new textWidget(
                    480, 404, 44, 23, gText,
                    "smalfont.fnt",
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(gText,
            "%s:",
            GameText->GetText(GENERAL_TEXT_ENEMIES));
    Widgets.push_back(new textWidget(
                    612, 404, 58, 23, gText,
                    "smalfont.fnt",
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    for (int flagIndex = 0; flagIndex < kNumPlayers; ++flagIndex) {
        widget* flag = new iconWidget(
            526 + flagIndex * 15, 406, 15, 20,
            ALLY_FLAG1_ID + flagIndex,
            "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        flag->hide();
        Widgets.push_back(flag);

        flag = new iconWidget(
            673 + flagIndex * 15, 406, 15, 20,
            ENEMY_FLAG1_ID + flagIndex,
            "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        flag->hide();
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
            w = GetWidget(FIRST_BONUS_BORDER_ID + buttonIndex);
            if (w)
                w->set_visible(buttonIndex == gpGame->sCampaign.briefing_choice);
        }
    }

    for (int drawIndex = 0;
         drawIndex < m_campaign->getScenarioCount();
         ++drawIndex) {
        if (m_campaign->getScenario(drawIndex)->hasMap()) {
            if (gpGame->sCampaign.m_mapScores[drawIndex].m_completed) {
                w = GetWidget(MAP_CONQUERED_1_ID + drawIndex);
                mx = w->GetRealWidth();
                w->width = mx;
                my = w->GetRealHeight();
                w->height = my;
                w->zBufferDraw(zBuffer,
                               MAP_CONQUERED_1_ID + drawIndex);
            }
            if (m_scenarios[drawIndex].isAvailable()) {
                w = GetWidget(MAP_SELECTED_1_ID + drawIndex);
                mx = w->GetRealWidth();
                w->width = mx;
                my = w->GetRealHeight();
                w->height = my;
                // Complete sends CLEAR_STATUS with ACTIVE|DRAWN here (6,
                // 6); set_visible(0) sends DRAWN alone (4, 6).
                w->hide();

                w = GetWidget(MAP_ENABLED_1_ID + drawIndex);
                mx = w->GetRealWidth();
                w->width = mx;
                my = w->GetRealHeight();
                w->height = my;
                w->zBufferDraw(zBuffer, MAP_ENABLED_1_ID + drawIndex);
            }
        }
    }

    Select(m_selectedScenario);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    bSetupFlash = true;
}

std::string SCampaign::getCampaignFileName() const
{
    return CampaignFilename;
}

std::string TCampaignBrief::CampaignHeaderStruct::getCampaignName() const
{
    return m_campaignName;
}

std::string TCampaignBrief::CampaignHeaderStruct::getCampaignDescription() const
{
    return m_campaignDesc;
}

// The same map's two-argument constructor - `map(const key_compare&, const
// allocator_type&)`, the form the copy path builds through.

// The scenario vector's own teardown.

// type_map_hero_identity's implicit copy-assign, the element operation the
// map's node copy drives.

// The vector copy-assignment above and both TPlayerSlotAttributes
// assignment loops invoke this wrapper on hero-identity elements.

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

    delete m_campaign;
    if (zBuffer)
        delete[] zBuffer;

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        delete *it;
    }
}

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

void TCampaignBrief::DoModal()
{
    if (!m_campaign) {
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        return;
    }
    gpWindowManager->DoDialog(this, CampaignBriefHandler, 0);
}

static int CampaignBriefHandler(message& msg)
{
    // No Windows code reads the two hover ids (-1 in both builds).
    static int lastIzHoverID = -1;
    static int lastIMHoverID = -1;
    static int flashLeft;
    static unsigned long flashTime;
    TCampaignBrief* brief = static_cast<TCampaignBrief*>(msg.window);
    int exitFlag = 0;

    if (bSetupFlash) {
        flashLeft = 6;
        bSetupFlash = false;
        flashTime =
            GameTime::NextFrameTime(GameTime::Get(), 125);
    }

    if (flashLeft) {
        if (GameTime::IsPast(flashTime)) {
            flashTime =
                GameTime::NextFrameTime(flashTime, 125);
            --flashLeft;

            for (int i = 0;
                 i < brief->m_campaign->getScenarioCount();
                ++i) {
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
        int id = msg.codeY;
        if (id == TCampaignBrief::CHOICE_1_ID
            || id == TCampaignBrief::CHOICE_2_ID
            || id == TCampaignBrief::CHOICE_3_ID
            || id == TCampaignBrief::CHOICE_1_HIGHLIGHT_ID
            || id == TCampaignBrief::CHOICE_2_HIGHLIGHT_ID
            || id == TCampaignBrief::CHOICE_3_HIGHLIGHT_ID
            || (id >= TCampaignBrief::DIFFICULTY_EASY_ID
                && id <= TCampaignBrief::DIFFICULTY_IMPOSSIBLE_ID)) {
            widget* w = brief->GetWidget(id);
            if (w) {
                NormalDialog(w->get_rclick_text(), NORMAL_DIALOG_POPUP, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            }
        } else {
            id = brief->zBuffer[msg.mouseY * brief->width + msg.mouseX];
            if (id && id > TCampaignBrief::BACKGROUND_ID
                && id < TCampaignBrief::WIDGET_ID_END) {
                int helpID = brief->convertID2HelpID(id);
                if (helpID >= 0) {
                    if (helpID < 100) {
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
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.id != MESSAGE_WIDGET
        || msg.codeX != widget::WIDGET_DESELECT)
        return MESSAGE_DISPATCH_CONSUME;

    switch (msg.codeY) {
    case TCampaignBrief::RESTART_ID:
        exitFlag = 1;
        break;

    case DIALOG_RETURN_CANCEL:
        exitFlag = 1;
        break;

    case DIALOG_RETURN_OK: {
        int selected = brief->m_selectedScenario;
        int choice = gpGame->sCampaign.briefing_choice;
        int difficulty = gpGame->sSetup.difficulty;

        gpGame->sCampaign.iCurMap = static_cast<signed char>(selected);
        ResourceManager::del_Spr_from_Cache();
        if (gpGame->sCampaign.iCurrentCampaign != CAMPAIGN_NEUTRAL1
            || selected != GAME_SCENARIO_2)
            gpGame->sCampaign.playScenarioPrologue(brief->m_campaign);

        ShowProgressBar();
        IncProgressBar(true);

        NewSMapHeader mapHeader;
        brief->m_campaign->loadScenario(selected, &mapHeader);
        gpGame->ResetGame(difficulty, selected, &mapHeader);
        gpGame->sCampaign.applyBriefingChoice(choice);
        memset(ArtifactGoldResource, NEW_MAP_BONUS_RANDOM, sizeof(ArtifactGoldResource));
        IncProgressBar(true);

        int gamePos = brief->m_campaign->getStartOptionPlayer(selected, choice);
        strcpy(gpGame->player[gamePos].cName, gConfig.cNetName);
        giThisGamePos = gamePos;
        brief->m_campaign->startScenario(selected, choice);
        IncProgressBar(true);
        gpSoundManager->StopMP3();
        IncProgressBar(true);
        exitFlag = 1;
        break;
    }

    case TCampaignBrief::VIDEO_ID:
        gpSoundManager->StopAllSamples(1);
        gpGame->sCampaign.playScenarioPrologue(brief->m_campaign);
        brief->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                          heroWindow::MAX_WIDGET_ID);
        gpSoundManager->StopAllSamples(1);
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

    case TCampaignBrief::CHOICE_1_ID:
    case TCampaignBrief::CHOICE_2_ID:
    case TCampaignBrief::CHOICE_3_ID:
    case TCampaignBrief::CHOICE_1_HIGHLIGHT_ID:
    case TCampaignBrief::CHOICE_2_HIGHLIGHT_ID:
    case TCampaignBrief::CHOICE_3_HIGHLIGHT_ID:
        if (!g_campaignBriefViewFromGame) {
            int choice = msg.codeY < TCampaignBrief::CHOICE_1_HIGHLIGHT_ID
                             ? msg.codeY - TCampaignBrief::CHOICE_1_ID
                             : msg.codeY
                                   - TCampaignBrief::CHOICE_1_HIGHLIGHT_ID;
            gpGame->sCampaign.briefing_choice = choice;
            for (int i = 0; i < 3; ++i) {
                brief->getStartBonusBorder(i)->set_visible(i == choice);
            }
            widget* ok = brief->GetWidget(DIALOG_RETURN_OK);
            if (ok)
                ok->enable(true);
            brief->UpdateAllyEnemyFlags();
            brief->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                              heroWindow::MAX_WIDGET_ID);
        }
        break;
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

std::string TCampaignBrief::ScenarioStruct::getRegionDescription() const
{
    return m_regionDesc;
}

// Retail bug: the header is never deleted, so each call leaks one
// CampaignHeaderStruct.
std::string get_campaign_name()
{
    const char* fileName = gpGame->sCampaign.getCampaignFileName().c_str();
    TCampaignBrief::CampaignHeaderStruct* header =
        new TCampaignBrief::CampaignHeaderStruct(fileName);

    header->load();
    return header->getCampaignName();
}

// The emitted _Refcnt reads the reference-count byte preceding the characters.
