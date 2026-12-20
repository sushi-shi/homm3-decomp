#include "prefs.h"
#include "terrain.h"
#include "text.h"
#include "va.h"

#include <stdio.h>
#include <string.h>

#include "message.h"
#include "widget.h"
#include "resourcemanager.h"
#include "kb.h"
#include "victorylossconditions.h"
#include "campaignmusic.h"
#include "customcampaign.h"
#include "game.h"
#include "campaignbrief.h"

#include "advmgr.h"
#include "border.h"
#include "button.h"
#include "campaignmap.h"
#include "difficulty.h"
#include "font.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "palette.h"
#include "playercount.h"
#include "singleselectionpopups.h"
#include "singleselectionwindow.h"
#include "slider.h"
#include "soundmgr.h"
#include "textresource.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "winmgr.h"

struct TCampaignBrief::t_scenario_info : public NewSMapHeader {
    SGameSetupOptions m_gameSetup;
    bool m_available;
};

// The view mode persists for the dialog. The first update consumes
// bSetupFlash to start the region animation.
static bool g_campaignBriefViewFromGame = false;
bool bSetupFlash;

// Selection changes the live setup only when starting a campaign.
// With no bonus choice to make, the scenario is ready to start.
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

        if (!m_campaign->get_scenario(which)->get_bonus_count()) {
            widget* ok = GetWidget(DIALOG_RETURN_OK);
            if (ok)
                ok->enable(true);
        }
        UpdateBonusIcons();
        update_difficulty();
        UpdateAllyEnemyFlags();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
}

int TCampaignBrief::decrease_difficulty(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCampaignBrief* window = static_cast<TCampaignBrief*>(msg.window);
        --gpGame->sSetup.difficulty;
        window->update_difficulty();
        window->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int TCampaignBrief::increase_difficulty(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCampaignBrief* window = static_cast<TCampaignBrief*>(msg.window);
        ++gpGame->sSetup.difficulty;
        window->update_difficulty();
        window->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Send the name to the title widget and replace the text in the
// description scroller.
void TCampaignBrief::ResetMapAndDescription(int which)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MAP_NAME_ID;
    msg.extra = reinterpret_cast<int>(m_scenarios[which].Name.c_str());
    BroadcastMessage(msg);
    m_scroller->set_text(m_scenarios[which].Description.c_str());
}

void TCampaignBrief::ClearSelected()
{
    for (int i = 0; i < m_campaign->get_region_count(); i++) {
        if (m_scenarios[i].m_available)
            GetWidget(MAP_SELECTED_1_ID + i)->hide();
    }
}

// In-game, show the current territory. During setup, start on the
// first available region and copy its player settings.
void TCampaignBrief::SetupCurrentTerritory()
{
    if (g_campaignBriefViewFromGame) {
        m_selectedScenario = gpGame->sCampaign.get_scenario_id();
    } else {
        for (int selectedIndex = 0;
             selectedIndex < m_campaign->get_region_count();
             ++selectedIndex) {
            if (m_scenarios[selectedIndex].m_available) {
                m_selectedScenario = selectedIndex;
                gpGame->sSetup = m_scenarios[selectedIndex].m_gameSetup;
                break;
            }
        }
    }
}

// The local player's slot in the selected scenario.
int playerSlot;

// Pack the occupied positions into separate rows of ally and enemy
// flags. Each row starts hidden.
void TCampaignBrief::UpdateAllyEnemyFlags()
{
    playerSlot =
        m_campaign->get_starting_position(m_selectedScenario,
            gpGame->sCampaign.get_bonus_choice());
    int enemyFlag = 0;
    int allyFlag = 0;
    for (int i = 0; i < kNumPlayers; i++) {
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

// In-game, display the difficulty without the two adjustment arrows.
void TCampaignBrief::AddBonusIcons()
{
    Widgets.push_back(new textWidget(
        476, 425, 194, 30, (*GameText)[GENERAL_TEXT_CAMPAIGN_CHOOSE_BONUS],
        "medfont.fnt",
        font::WHITE, CHOOSE_BONUS_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    // Unused. Neither snapshot has a reader.
    const int currentCampaign = gpGame->sCampaign.getCurrentCampaign();
    const int selectedScenario = m_selectedScenario;

    m_startBonusBorders[0] = new coloredBorderFrame(
        475, 454, 60, 66, FIRST_BONUS_BORDER_ID, gGamePalette->Palette[45], widget::COLORED_BORDER);
    m_startBonusBorders[1] = new coloredBorderFrame(
        543, 454, 60, 66, SECOND_BONUS_BORDER_ID,
        gGamePalette->Palette[45], widget::COLORED_BORDER);
    m_startBonusBorders[2] = new coloredBorderFrame(
        611, 454, 60, 66, LAST_BONUS_BORDER_ID, gGamePalette->Palette[45], widget::COLORED_BORDER);

    m_bitmapBonusImages[0] = new bitmapBorder(
        476, 455, 58, 64, CHOICE_1_ID, NULL, widget::BITMAP_BORDER);
    m_bitmapBonusImages[1] = new bitmapBorder(
        544, 455, 58, 64, CHOICE_2_ID, NULL, widget::BITMAP_BORDER);
    m_bitmapBonusImages[2] = new bitmapBorder(
        612, 455, 58, 64, CHOICE_3_ID, NULL, widget::BITMAP_BORDER);

    m_spriteBonusImages[0] = new iconWidget(
        476, 455, 58, 64, CHOICE_1_HIGHLIGHT_ID, NULL, 0, 0, false, 0,
        widget::ICON_WIDGET);
    m_spriteBonusImages[1] = new iconWidget(
        544, 455, 58, 64, CHOICE_2_HIGHLIGHT_ID, NULL, 0, 0, false, 0,
        widget::ICON_WIDGET);
    m_spriteBonusImages[2] = new iconWidget(
        612, 455, 58, 64, CHOICE_3_HIGHLIGHT_ID, NULL, 0, 0, false, 0,
        widget::ICON_WIDGET);

    int i;
    for (i = 0; i < 3; ++i) {
        m_startBonusBorders[i]->set_visible(false);
        Widgets.push_back(m_startBonusBorders[i]);
        m_bitmapBonusImages[i]->set_visible(false);
        Widgets.push_back(m_bitmapBonusImages[i]);
        m_spriteBonusImages[i]->set_visible(false);
        Widgets.push_back(m_spriteBonusImages[i]);
    }

    m_difficultyButtons[GAME_DIFFICULTY_EASY] = new button(
        710, 455, 30, 46, DIFFICULTY_EASY_ID,
        "gspbut3.def",
        0, 1, false, 0, widget::BUTTON);
    m_difficultyButtons[GAME_DIFFICULTY_NORMAL] = new button(
        710, 455, 30, 46, DIFFICULTY_NORMAL_ID,
        "gspbut4.def",
        0, 1, false, 0, widget::BUTTON);
    m_difficultyButtons[GAME_DIFFICULTY_HARD] = new button(
        710, 455, 30, 46, DIFFICULTY_HARD_ID,
        "gspbut5.def",
        0, 1, false, 0, widget::BUTTON);
    m_difficultyButtons[GAME_DIFFICULTY_EXPERT] = new button(
        710, 455, 30, 46, DIFFICULTY_EXPERT_ID,
        "gspbut6.def",
        0, 1, false, 0, widget::BUTTON);
    m_difficultyButtons[GAME_DIFFICULTY_IMPOSSIBLE] = new button(
        710, 455, 30, 46, DIFFICULTY_IMPOSSIBLE_ID,
        "gspbut7.def",
        0, 1, false, 0, widget::BUTTON);

    for (i = 0; i < GAME_DIFFICULTY_COUNT; ++i) {
        const THelpText& help = gSingleSelectionHelp[i + 7];
        m_difficultyButtons[i]->set_help_text(help.Rollover, help.RightClick,
                                              false);
        m_difficultyButtons[i]->hide();
        Widgets.push_back(m_difficultyButtons[i]);
    }

    Widgets.push_back(new textWidget(
        680, 425, 90, 30, (*GameText)[GENERAL_TEXT_DIFFICULTY_LEVEL],
        "medfont.fnt",
        font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    if (g_campaignBriefViewFromGame) {
        m_difficultyDecrButton = NULL;
        m_difficultyIncrButton = NULL;
    } else {
        m_difficultyDecrButton = new type_func_button(
            704, 506, 16, 16, DIFFICULTY_DECREASE_ID,
            "SlideBuH.def",
            decrease_difficulty, 0, 1);
        m_difficultyIncrButton = new type_func_button(
            730, 506, 16, 16, DIFFICULTY_INCREASE_ID,
            "SlideBuH.def",
            increase_difficulty, 2, 3);
        Widgets.push_back(m_difficultyDecrButton);
        Widgets.push_back(m_difficultyIncrButton);
    }
}

// Center a pair of bonus choices between the usual three positions.
// Hide any unused choices. The bitmap and sprite for a choice share
// one help message.
//
//   Left edge of each 60-pixel border at y = 454, in pixels
//
//   Three choices      [475]        [543]        [611]
//   Two choices               [509]        [577]
void TCampaignBrief::UpdateBonusIcons()
{
    // Never read. The current campaign index.
    int currentCampaign = gpGame->sCampaign.getCurrentCampaign();
    int selectedScenario = m_selectedScenario;
    t_scenario* scenario = m_campaign->get_scenario(selectedScenario);
    int i;

    if (scenario->get_bonus_count() == t_scenario_start_options::CHOICE_COUNT_PAIR) {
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

    for (i = 0; i < scenario->get_bonus_count(); i++) {
        m_startBonusBorders[i]->show();
        m_startBonusBorders[i]->set_visible(
            i == gpGame->sCampaign.get_bonus_choice());
        const char* name =
            scenario->get_bonus_image_name(gpGame->sCampaign, i);
        if (scenario->bonus_is_bitmap(i)) {
            m_bitmapBonusImages[i]->show();
            m_bitmapBonusImages[i]->SetImage(name);
            m_spriteBonusImages[i]->hide();
        } else {
            m_spriteBonusImages[i]->show();
            m_spriteBonusImages[i]->SetSprite(name);
            m_spriteBonusImages[i]->SetIconFrame(scenario->get_bonus_frame(i));
            m_bitmapBonusImages[i]->hide();
        }
        std::string text;
        text = scenario->get_right_click_text(*m_campaign, i);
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

std::string t_scenario::get_right_click_text(
    t_campaign_header& campaign, int option) const
{
    return m_options->get_right_click_text(campaign, option);
}

// Never read.
// Neither the selected scenario index nor the fetched scenario is
// used by the difficulty buttons.
void TCampaignBrief::update_difficulty()
{
    int selected = m_selectedScenario;
    t_scenario* scenario = m_campaign->get_scenario(selected);
    for (int i = 0; i < GAME_DIFFICULTY_COUNT; i++) {
        if (i == gpGame->sSetup.difficulty)
            m_difficultyButtons[i]->show();
        else
            m_difficultyButtons[i]->hide();
    }
    if (g_campaignBriefViewFromGame)
        return;
    if (!m_difficultyDecrButton)
        return;
    if (gpGame->sSetup.difficulty > GAME_DIFFICULTY_EASY
        && m_campaign->can_change_difficulty())
        m_difficultyDecrButton->show();
    else
        m_difficultyDecrButton->hide();
    if (gpGame->sSetup.difficulty < GAME_DIFFICULTY_IMPOSSIBLE
        && m_campaign->can_change_difficulty())
        m_difficultyIncrButton->show();
    else
        m_difficultyIncrButton->hide();
}

// Starting a campaign builds a setup preview for every playable map.
// Opening the briefing during play saves the current headers and uses
// the same game state for every preview.
TCampaignBrief::TCampaignBrief(bool newCampaign, bool bViewFromGame)
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    int i;

    g_campaignBriefViewFromGame = bViewFromGame;

    if (bViewFromGame) {
        saveHeader = new game;
        BackupGameHeaders(saveHeader, gpGame);
        m_selectedScenario = gpGame->sCampaign.get_scenario_id();
    } else {
        for (i = 0; i < kNumPlayers; ++i)
            gpGame->player[i].Init();
        gpGame->sCampaign.set_bonus_choice(t_campaign_state::BRIEFING_CHOICE_NONE);
    }

    zBuffer = new unsigned short[width * height];
    memset(zBuffer, 0, width * height * sizeof(*zBuffer));
    Widgets.reserve(NWIDGETS);

    const char* campaignFilename =
        gpGame->sCampaign.get_file_name().c_str();
    m_campaign = new t_campaign_header(campaignFilename);
    if (!m_campaign->open()) {
        switch (m_campaign->get_error()) {
        case t_campaign_header::CAMPAIGN_FILE_OPEN_FAILED:
            NormalDialog(
                format_string((*GameText)[GENERAL_TEXT_FILE_OPEN_ERROR_FORMAT], campaignFilename).c_str(),
                NORMAL_DIALOG_DEFAULT);
            break;
        case t_campaign_header::CAMPAIGN_FILE_VERSION_UNSUPPORTED:
            NormalDialog(
                format_string((*GameText)[GENERAL_TEXT_CAMPAIGN_FILE_PARSE_ERROR_FORMAT], campaignFilename).c_str(),
                NORMAL_DIALOG_DEFAULT);
            break;
        }
        delete m_campaign;
        m_campaign = NULL;
        return;
    }

    // Never read. This snapshot of the current scenario.
    int currentMap = gpGame->sCampaign.get_scenario_id();
    if (bViewFromGame) {
        t_scenario_info preview;
        static_cast<NewSMapHeader&>(preview) = gpGame->sMapHeader;
        preview.m_gameSetup = gpGame->sSetup;
        for (i = 0; i < m_campaign->get_region_count(); ++i) {
            m_scenarios.push_back(preview);
        }
    } else {
        NewSMapHeader mapHeader;
        for (i = 0; i < m_campaign->get_region_count(); ++i) {
            t_scenario_info preview;
            t_scenario* scenario = m_campaign->get_scenario(i);
            gpGame->sSetup.bThisFileInitialized = 0;
            if (scenario->valid()) {
                m_campaign->get_map_header(i, mapHeader);
                gpGame->SetupOrigData();
                gpGame->initialize_new_game(
                    scenario->get_difficulty(), i, &mapHeader, NULL);
            }
            static_cast<NewSMapHeader&>(preview) = gpGame->sMapHeader;
            preview.m_gameSetup = gpGame->sSetup;
            m_scenarios.push_back(preview);
        }
    }

    bool bitMask[MAP_SELECTED_32_ID - MAP_SELECTED_1_ID + 1];
    m_campaign->compute_scenario_flags(bitMask);
    for (i = 0; i < m_scenarios.size(); ++i) {
        m_scenarios[i].m_available = bitMask[i];
    }

    int regionMap = m_campaign->getRegionMap();
    const TCampaignMapTraits& mapTraits = akCampaignMapTraits[regionMap];
    Widgets.push_back(new bitmapBorder16(
                    0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BACKGROUND_ID,
                    mapTraits.m_imageName, widget::BITMAP_BORDER));

    for (i = 0; i < mapTraits.m_numRegions; ++i) {
        const TCampaignMapTraits::TRegionTraits& region =
            mapTraits.m_akRegionTraits[i];
        int mx = region.m_offsetX;
        int my = region.m_offsetY;
        if (m_campaign->get_scenario(i)->valid()) {
            int color = m_campaign->get_scenario(i)->get_color();
            if (gpGame->sCampaign.get_scenario(i).m_completed) {
                Widgets.push_back(new bitmapBorder(
                                mx, my, 20, 20,
                                MAP_CONQUERED_1_ID + i,
                                region.m_conqueredImageName[color],
                                widget::BITMAP_BORDER));
                m_scenarios[i].m_available = false;
            }
            if (m_scenarios[i].m_available) {
                Widgets.push_back(new bitmapBorder(
                                mx, my, 20, 20,
                                MAP_ENABLED_1_ID + i,
                                region.m_enabledImageName[color],
                                widget::BITMAP_BORDER));
                Widgets.push_back(new bitmapBorder(
                                mx, my, 20, 20,
                                MAP_SELECTED_1_ID + i,
                                region.m_selectedImageName[color],
                                widget::BITMAP_BORDER));
            }
        } else {
            m_scenarios[i].m_available = false;
        }
    }

    Widgets.push_back(new bitmapBorder(
                    456, 6, 330, 585, BACKGROUND_ID,
                    "campbrf.pcx",
                    widget::BITMAP_BORDER));

    if (bViewFromGame) {
        Widgets.push_back(new button(
                        476, 536, 146, 40, RESTART_ID,
                        "CBRESTB.DEF",
                        0, 1, false, KEYCODE_R, widget::BUTTON));
        Widgets.push_back(new button(
                        705, 214, 64, 30, VIDEO_ID,
                        "CBVIDEB.DEF",
                        0, 1, false, KEYCODE_V, widget::BUTTON));
    } else {
        Widgets.push_back(new button(
                        476, 536, 146, 40, DIALOG_RETURN_OK,
                        "CBBEGIB.DEF",
                        0, 1, false, KEYCODE_ENTER, widget::BUTTON));
        Widgets.back()->enable(false);
    }
    Widgets.push_back(new button(
                    624, 536, 146, 40, DIALOG_RETURN_CANCEL,
                    "CBCANCB.DEF",
                    0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));

    if (m_campaign->get_name().length() > 0) {
        Widgets.push_back(new textWidget(
                        481, 22, 246, 32, m_campaign->get_name().c_str(),
                        "bigfont.fnt",
                        font::HEADING_HIGHLIGHT, CAMPAIGN_NAME_ID,
                        font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    }
    Widgets.push_back(new textWidget(
                    481, 63, 270, 108, (*GameText)[GENERAL_TEXT_CAMPAIGN_DESCRIPTION],
                    "smalfont.fnt",
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID,
                    font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    if (m_campaign->get_description().length() > 0) {
        Widgets.push_back(new textWidget(
                        481, 86, 277, 120,
                        m_campaign->get_description().c_str(),
                        "smalfont.fnt",
                        font::WHITE, CAMPAIGN_DESCRIPTION_ID,
                        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    }

    SetupCurrentTerritory();

    Widgets.push_back(new textWidget(
                    481, 213, 281 - (bViewFromGame ? 64 : 0), 32,
                    m_scenarios[m_selectedScenario].Name.c_str(),
                    "bigfont.fnt",
                    font::HEADING_HIGHLIGHT, MAP_NAME_ID,
                    font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
                    481, 253, 270, 108, (*GameText)[GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL],
                    "smalfont.fnt",
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID,
                    font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_scroller = new type_text_scroller(
        m_scenarios[m_selectedScenario].Description.c_str(),
        481, 278, 277, 108,
        "smalfont.fnt",
        font::WHITE, slider::BLUE);
    Widgets.push_back(m_scroller);

    Widgets.push_back(new iconWidget(
                    735, 26, 29, 23, WHICHMAP_ID,
                    "scnrmpsz.def",
                    0, 0, false, 0, widget::ICON_WIDGET));

    sprintf(gText,
            "%s:",
            (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(
                    480, 404, 44, 23, gText,
                    "smalfont.fnt",
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    sprintf(gText,
            "%s:",
            (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(
                    612, 404, 58, 23, gText,
                    "smalfont.fnt",
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    for (i = 0; i < kNumPlayers; ++i) {
        widget* w = new iconWidget(
            526 + i * 15, 406, 15, 20,
            ALLY_FLAG1_ID + i,
            "itgflags.def",
            0, 0, false, 0, widget::ICON_WIDGET);
        w->hide();
        Widgets.push_back(w);

        w = new iconWidget(
            673 + i * 15, 406, 15, 20,
            ENEMY_FLAG1_ID + i,
            "itgflags.def",
            0, 0, false, 0, widget::ICON_WIDGET);
        w->hide();
        Widgets.push_back(w);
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
            if (w) {
                int choice = gpGame->sCampaign.get_bonus_choice();
                w->set_visible(buttonIndex == choice);
            }
        }
    }

    widget* w;
    for (i = 0; i < m_campaign->get_region_count(); ++i) {
        if (m_campaign->get_scenario(i)->valid()) {
            if (gpGame->sCampaign.get_scenario(i).m_completed) {
                w = GetWidget(MAP_CONQUERED_1_ID + i);
                w->width = w->GetRealWidth();
                w->height = w->GetRealHeight();
                w->zBufferDraw(zBuffer, MAP_CONQUERED_1_ID + i);
            }
            if (m_scenarios[i].m_available) {
                w = GetWidget(MAP_SELECTED_1_ID + i);
                w->width = w->GetRealWidth();
                w->height = w->GetRealHeight();
                // Clear both active and drawn flags. set_visible(false)
                // would leave the selected overlay active.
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

// Retail bug: if the in-game briefing cannot open the campaign,
// saveHeader is set but oldVolume is still uninitialized. This
// destructor checks only saveHeader before restoring the volume.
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

// All three region overlays share one help index per map.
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
    gpWindowManager->DoDialog(this, message_handler, 0);
}

// Flash available regions for six frames before accepting input. Right-click
// uses the pixel map for regions and the widget's help for bonuses.
int TCampaignBrief::message_handler(message& msg)
{
    // Never read. The two
    // hover IDs are initialized but the handler never consults them.
    static int lastIzHoverID = -1;
    static int lastIMHoverID = -1;
    static int flashLeft = 0;
    static unsigned long flashTime;
    // Unused. X and q.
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

            int i;
            for (i = 0; i < brief->m_campaign->get_region_count(); ++i) {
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
            if (w)
                NormalDialog(w->get_rclick_text(), NORMAL_DIALOG_POPUP);
        } else {
            int regionId = brief->zBuffer[brief->width * msg.mouseY + msg.mouseX];
            if (regionId) {
                int helpID = brief->convertID2HelpID(regionId);
                if (helpID >= 0) {
                    if (helpID < 100) {
                        std::string text;
                        text = brief->m_campaign->get_scenario(helpID)
                                ->get_right_click_text();
                        NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP);
                    } else
                        NormalDialog(gCampaignBriefHelp[helpID].RightClick,
                                     NORMAL_DIALOG_POPUP);
                }
            }
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_OK: {
                int selected = brief->m_selectedScenario;
                int choice = gpGame->sCampaign.get_bonus_choice();
                int difficulty = gpGame->sSetup.difficulty;

                gpGame->sCampaign.set_scenario(selected);
                if (gpGame->sCampaign.getCurrentCampaign() != CAMPAIGN_NEUTRAL1
                    || selected != GAME_SCENARIO_2)
                    gpGame->sCampaign.show_prolog(*brief->m_campaign);

                ShowProgressBar();
                IncProgressBar(true);

                NewSMapHeader mapHeader;
                brief->m_campaign->get_map_header(selected, mapHeader);
                gpGame->ResetGame(difficulty, selected, &mapHeader);
                gpGame->sCampaign.start_scenario(choice);
                memset(ArtifactGoldResource, NEW_MAP_BONUS_RANDOM,
                       sizeof(ArtifactGoldResource));
                IncProgressBar(true);

                int gamePos =
                    brief->m_campaign->get_starting_position(selected, choice);
                strcpy(gpGame->player[gamePos].cName, gConfig.cNetName);
                giThisGamePos = gamePos;
                brief->m_campaign->start_scenario(selected, choice);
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
                gpGame->sCampaign.show_prolog(*brief->m_campaign);
                brief->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                  heroWindow::MAX_WIDGET_ID);
                gpSoundManager->StopAllSamples(1);
                break;

            case TCampaignBrief::MAP_SELECTED_1_ID:
            case TCampaignBrief::MAP_SELECTED_2_ID:
            case TCampaignBrief::MAP_SELECTED_3_ID:
            case TCampaignBrief::MAP_SELECTED_4_ID:
            case TCampaignBrief::MAP_SELECTED_5_ID:
            case TCampaignBrief::MAP_SELECTED_6_ID:
            case TCampaignBrief::MAP_SELECTED_7_ID:
            case TCampaignBrief::MAP_SELECTED_8_ID:
            case TCampaignBrief::MAP_SELECTED_9_ID:
            case TCampaignBrief::MAP_SELECTED_10_ID:
            case TCampaignBrief::MAP_SELECTED_11_ID:
            case TCampaignBrief::MAP_SELECTED_12_ID:
            case TCampaignBrief::MAP_SELECTED_13_ID:
            case TCampaignBrief::MAP_SELECTED_14_ID:
            case TCampaignBrief::MAP_SELECTED_15_ID:
            case TCampaignBrief::MAP_SELECTED_16_ID:
            case TCampaignBrief::MAP_SELECTED_17_ID:
            case TCampaignBrief::MAP_SELECTED_18_ID:
            case TCampaignBrief::MAP_SELECTED_19_ID:
            case TCampaignBrief::MAP_SELECTED_20_ID:
            case TCampaignBrief::MAP_SELECTED_21_ID:
            case TCampaignBrief::MAP_SELECTED_22_ID:
            case TCampaignBrief::MAP_SELECTED_23_ID:
            case TCampaignBrief::MAP_SELECTED_24_ID:
            case TCampaignBrief::MAP_SELECTED_25_ID:
            case TCampaignBrief::MAP_SELECTED_26_ID:
            case TCampaignBrief::MAP_SELECTED_27_ID:
            case TCampaignBrief::MAP_SELECTED_28_ID:
            case TCampaignBrief::MAP_SELECTED_29_ID:
            case TCampaignBrief::MAP_SELECTED_30_ID:
            case TCampaignBrief::MAP_SELECTED_31_ID:
            case TCampaignBrief::MAP_SELECTED_32_ID:
                if (!g_campaignBriefViewFromGame)
                    brief->Select(msg.codeY - TCampaignBrief::MAP_SELECTED_1_ID);
                break;

            case TCampaignBrief::MAP_ENABLED_1_ID:
            case TCampaignBrief::MAP_ENABLED_2_ID:
            case TCampaignBrief::MAP_ENABLED_3_ID:
            case TCampaignBrief::MAP_ENABLED_4_ID:
            case TCampaignBrief::MAP_ENABLED_5_ID:
            case TCampaignBrief::MAP_ENABLED_6_ID:
            case TCampaignBrief::MAP_ENABLED_7_ID:
            case TCampaignBrief::MAP_ENABLED_8_ID:
            case TCampaignBrief::MAP_ENABLED_9_ID:
            case TCampaignBrief::MAP_ENABLED_10_ID:
            case TCampaignBrief::MAP_ENABLED_11_ID:
            case TCampaignBrief::MAP_ENABLED_12_ID:
            case TCampaignBrief::MAP_ENABLED_13_ID:
            case TCampaignBrief::MAP_ENABLED_14_ID:
            case TCampaignBrief::MAP_ENABLED_15_ID:
            case TCampaignBrief::MAP_ENABLED_16_ID:
            case TCampaignBrief::MAP_ENABLED_17_ID:
            case TCampaignBrief::MAP_ENABLED_18_ID:
            case TCampaignBrief::MAP_ENABLED_19_ID:
            case TCampaignBrief::MAP_ENABLED_20_ID:
            case TCampaignBrief::MAP_ENABLED_21_ID:
            case TCampaignBrief::MAP_ENABLED_22_ID:
            case TCampaignBrief::MAP_ENABLED_23_ID:
            case TCampaignBrief::MAP_ENABLED_24_ID:
            case TCampaignBrief::MAP_ENABLED_25_ID:
            case TCampaignBrief::MAP_ENABLED_26_ID:
            case TCampaignBrief::MAP_ENABLED_27_ID:
            case TCampaignBrief::MAP_ENABLED_28_ID:
            case TCampaignBrief::MAP_ENABLED_29_ID:
            case TCampaignBrief::MAP_ENABLED_30_ID:
            case TCampaignBrief::MAP_ENABLED_31_ID:
            case TCampaignBrief::MAP_ENABLED_32_ID:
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
                gpGame->sCampaign.set_bonus_choice(choice);
                int i;
                for (i = 0; i < 3; ++i)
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

// Retail bug: the header is never deleted, so each call leaks one
// t_campaign_header.
std::string get_campaign_name()
{
    const char* fileName = gpGame->sCampaign.get_file_name().c_str();
    t_campaign_header* header =
        new t_campaign_header(fileName);

    header->open();
    return header->get_name();
}
