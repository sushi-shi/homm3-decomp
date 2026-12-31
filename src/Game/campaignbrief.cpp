#include "prefs.h"
#include "terrain.h"
#include "text.h"

#include <stdio.h>
#include <string.h>

#include "message.h"
#include "widget.h"
#include "resourcemanager.h"
#include "kb.h"
#include "victorylossconditions.h"
#include "customcampaign.h"
#include "game.h"
#include "campaignbrief.h"
#include "era_maps.h"
#include "era.h"

#include "advmgr.h"
#include "border.h"
#include "button.h"
#include "campaignmap.h"
#include "canvas.h"
#include "difficulty.h"
#include "font.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "palette.h"
#include "playercount.h"
#include "screengeometry.h"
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
void TCampaignBrief::Select(i32 which)
{
    if (m_scenarios[which].m_available) {
        ClearSelected();
        GetWidget(MAP_SELECTED_1_ID + which)->show();
        m_selectedScenario = which;
        ResetMapAndDescription(which);

        if (!g_campaignBriefViewFromGame) {
            // Retail bug: a click on the region already chosen also puts
            // the difficulty back to the map's own.
            gpGame->sSetup = m_scenarios[which].m_gameSetup;
            gpGame->sMapHeader = m_scenarios[which];
        }

        message msg;
        msg.id = MESSAGE_WIDGET;
        msg.codeY = WHICHMAP_ID;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        switch (m_scenarios[which].Size) {
        case MAP_DIMENSION_SMALL:
            msg.extra = MAP_SIZE_SMALL;
            break;
        case MAP_DIMENSION_MEDIUM:
            msg.extra = MAP_SIZE_MEDIUM;
            break;
        case MAP_DIMENSION_LARGE:
            msg.extra = MAP_SIZE_LARGE;
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            msg.extra = MAP_SIZE_EXTRA_LARGE;
            break;
        default: {
            const iconWidget* icon = static_cast<iconWidget*>(GetWidget(WHICHMAP_ID));
            msg.extra = Era::sizeFrame(m_scenarios[which].Size, Era::sizeFrames(icon ? icon->Sprite : NULL));
            break;
        }
        }
        BroadcastMessage(msg);

        // Retail bug: the bonus chosen for another region stays chosen, and
        // Begin stays enabled. If this region has fewer bonuses, none of
        // them is given. In a list of starting heroes or earlier maps, the
        // game reads past the end.
        const i32 choices = m_campaign->get_scenario(which)->get_bonus_count();
        if (!choices) {
            widget* ok = GetWidget(DIALOG_RETURN_OK);
            if (ok)
                ok->enable(true);
        } else if (!g_campaignBriefViewFromGame &&
                   u32(gpGame->sCampaign.get_bonus_choice()) >= u32(choices) && Era::installed()) {
            // Another region can have fewer choices, or none at all.
            gpGame->sCampaign.set_bonus_choice(t_campaign_state::BRIEFING_CHOICE_NONE);
            GetWidget(DIALOG_RETURN_OK)->enable(false);
        }
        UpdateBonusIcons();
        update_difficulty();
        UpdateAllyEnemyFlags();
        DrawWindow(true);
    }
}

i32 TCampaignBrief::decrease_difficulty(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCampaignBrief* window = static_cast<TCampaignBrief*>(msg.window);
        --gpGame->sSetup.difficulty;
        window->update_difficulty();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 TCampaignBrief::increase_difficulty(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
            && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCampaignBrief* window = static_cast<TCampaignBrief*>(msg.window);
        ++gpGame->sSetup.difficulty;
        window->update_difficulty();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Send the name to the title widget and replace the text in the
// description scroller.
void TCampaignBrief::ResetMapAndDescription(i32 which)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = MAP_NAME_ID;
    TMapOfText map = m_campaign->get_map(which);
    msg.extra = reinterpret_cast<intptr_t>(
        m_scenarios[which].Name.shown(MAP_TEXT_NAME, map));
    BroadcastMessage(msg);
    m_scroller->setArticle(
        m_scenarios[which].Description.shown(MAP_TEXT_DESCRIPTION, map));
}

void TCampaignBrief::ClearSelected()
{
    for (i32 i = 0; i < m_campaign->get_region_count(); i++) {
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
        for (i32 selectedIndex = 0;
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
i32 playerSlot;

// Pack the occupied positions into separate rows of ally and enemy
// flags. Each row starts hidden.
void TCampaignBrief::UpdateAllyEnemyFlags()
{
    playerSlot =
        m_campaign->get_starting_position(m_selectedScenario,
            gpGame->sCampaign.get_bonus_choice());
    i32 enemyFlag = 0;
    i32 allyFlag = 0;
    for (i32 i = 0; i < kNumPlayers; i++) {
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
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    m_startBonusBorders[0] = new coloredBorderFrame(
        475, 454, 60, 66, FIRST_BONUS_BORDER_ID,
        gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR], widget::COLORED_BORDER);
    m_startBonusBorders[1] = new coloredBorderFrame(
        543, 454, 60, 66, SECOND_BONUS_BORDER_ID,
        gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR], widget::COLORED_BORDER);
    m_startBonusBorders[2] = new coloredBorderFrame(
        611, 454, 60, 66, LAST_BONUS_BORDER_ID,
        gGamePalette->Palette[coloredBorderFrame::SELECTION_COLOR], widget::COLORED_BORDER);

    m_bitmapBonusImages[0] = new bitmapBorder(
        476, 455, 58, 64, CHOICE_1_ID, NULL, widget::BITMAP_BORDER);
    m_bitmapBonusImages[1] = new bitmapBorder(
        544, 455, 58, 64, CHOICE_2_ID, NULL, widget::BITMAP_BORDER);
    m_bitmapBonusImages[2] = new bitmapBorder(
        612, 455, 58, 64, CHOICE_3_ID, NULL, widget::BITMAP_BORDER);

    m_spriteBonusImages[0] = new iconWidget(
        476, 455, 58, 64, CHOICE_1_HIGHLIGHT_ID, NULL);
    m_spriteBonusImages[1] = new iconWidget(
        544, 455, 58, 64, CHOICE_2_HIGHLIGHT_ID, NULL);
    m_spriteBonusImages[2] = new iconWidget(
        612, 455, 58, 64, CHOICE_3_HIGHLIGHT_ID, NULL);

    i32 i;
    for (i = 0; i < kMaxStartingChoices; ++i) {
        m_startBonusBorders[i]->set_visible(false);
        Widgets.push_back(m_startBonusBorders[i]);
        m_bitmapBonusImages[i]->set_visible(false);
        Widgets.push_back(m_bitmapBonusImages[i]);
        m_spriteBonusImages[i]->set_visible(false);
        Widgets.push_back(m_spriteBonusImages[i]);
    }

    m_difficultyButtons[GAME_DIFFICULTY_EASY] = new button(
        710, 455, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, DIFFICULTY_EASY_ID,
        "gspbut3.def");
    m_difficultyButtons[GAME_DIFFICULTY_NORMAL] = new button(
        710, 455, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, DIFFICULTY_NORMAL_ID,
        "gspbut4.def");
    m_difficultyButtons[GAME_DIFFICULTY_HARD] = new button(
        710, 455, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, DIFFICULTY_HARD_ID,
        "gspbut5.def");
    m_difficultyButtons[GAME_DIFFICULTY_EXPERT] = new button(
        710, 455, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, DIFFICULTY_EXPERT_ID,
        "gspbut6.def");
    m_difficultyButtons[GAME_DIFFICULTY_IMPOSSIBLE] = new button(
        710, 455, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, DIFFICULTY_IMPOSSIBLE_ID,
        "gspbut7.def");

    for (i = 0; i < GAME_DIFFICULTY_COUNT; ++i) {
        const THelpText& help = gSingleSelectionHelp[
            i + (TSingleSelectionWindow::EASY_ID - TSingleSelectionWindow::HELP_START)];
        m_difficultyButtons[i]->set_help_text(help.Rollover, help.RightClick,
                                              false);
        m_difficultyButtons[i]->hide();
        Widgets.push_back(m_difficultyButtons[i]);
    }

    Widgets.push_back(new textWidget(
        680, 425, 90, 30, (*GameText)[GENERAL_TEXT_DIFFICULTY_LEVEL],
        "medfont.fnt",
        font::WHITE, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    if (g_campaignBriefViewFromGame) {
        m_difficultyDecrButton = NULL;
        m_difficultyIncrButton = NULL;
    } else {
        m_difficultyDecrButton = new type_func_button(
            704, 506, SLIDER_FRAME_SIZE, SLIDER_FRAME_SIZE, DIFFICULTY_DECREASE_ID,
            "SlideBuH.def",
            decrease_difficulty,
            SLIDER_DECREASE_FRAME, SLIDER_DECREASE_PRESSED);
        m_difficultyIncrButton = new type_func_button(
            730, 506, SLIDER_FRAME_SIZE, SLIDER_FRAME_SIZE, DIFFICULTY_INCREASE_ID,
            "SlideBuH.def",
            increase_difficulty,
            SLIDER_INCREASE_FRAME, SLIDER_INCREASE_PRESSED);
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
    i32 selectedScenario = m_selectedScenario;
    t_scenario* scenario = m_campaign->get_scenario(selectedScenario);
    i32 i;

    if (scenario->get_bonus_count() == t_scenario_start_options::CHOICE_COUNT_PAIR) {
        m_startBonusBorders[0]->x = 509;
        m_startBonusBorders[1]->x = 577;
    } else {
        m_startBonusBorders[0]->x = 475;
        m_startBonusBorders[1]->x = 543;
    }
    for (i = 0; i < t_scenario_start_options::CHOICE_COUNT_PAIR; i++) {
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
    while (i < kMaxStartingChoices) {
        m_startBonusBorders[i]->hide();
        m_bitmapBonusImages[i]->hide();
        m_spriteBonusImages[i]->hide();
        i++;
    }
}

std::string t_scenario::get_right_click_text(
    t_campaign_header& campaign, i32 option) const
{
    return m_options->get_right_click_text(campaign, option);
}

void TCampaignBrief::update_difficulty()
{
    for (i32 i = 0; i < GAME_DIFFICULTY_COUNT; i++) {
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

// The high-resolution interface shows the briefing as a popup of its own
// shape. Its text panel fills the right side from top to bottom, and
// three pieces close the frame round the region map, which is cut under
// the panel's edge:
//
//     0      18                456   512        791
//   0 +-------- CampBr_u ------+-----:----------+
//  18 |      +                 |     :          |
//     | Cam  |   region map    |  CampBr_r      |
//     | pBr_l|                 |                |
// 582 |      +                 |                |
// 600 +-------- CampBr_d ------+----------------+
enum EBriefingLayout {
    BRIEFING_PANEL_X = 456,
    FRAMED_BRIEFING_WIDTH = 791,
    FRAMED_MAP_WIDTH = 512,
    FRAME_PIECE_WIDTH = 466,
    FRAME_PIECE_THICKNESS = 18
};

// The region map's picture of the regions holds this outside all of them.
static const i32 NO_REGION = 0;

static bool HasFramedBriefingArt()
{
    return gScreen.highResolutionLayout && HasInterfaceArt("CampBr_u.pcx")
        && HasInterfaceArt("CampBr_l.pcx") && HasInterfaceArt("CampBr_d.pcx")
        && HasInterfaceArt("CampBr_r.pcx");
}

// Starting a campaign builds a setup preview for every playable map.
// Opening the briefing during play saves the current headers and uses
// the same game state for every preview.
TCampaignBrief::TCampaignBrief(bool newCampaign, bool bViewFromGame)
    : heroWindow(gScreen.popupX, gScreen.popupY, LAYOUT_WIDTH, LAYOUT_HEIGHT,
                 gScreen.highResolutionLayout ? DROP_SHADOW | NO_CLOSE_UPDATE
                                              : NORMAL)
{
    i32 i;
    const bool framedArt = HasFramedBriefingArt();
    if (framedArt)
        width = FRAMED_BRIEFING_WIDTH;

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

    // The region map keeps the canvas's pitch, whatever the window's width.
    zBuffer = new u16[LAYOUT_WIDTH * LAYOUT_HEIGHT];
    memset(zBuffer, 0, LAYOUT_WIDTH * LAYOUT_HEIGHT * sizeof(*zBuffer));
    Widgets.reserve(NWIDGETS);

    const std::string filename = gpGame->sCampaign.get_file_name();
    const char* campaignFilename = filename.c_str();
    m_campaign = new t_campaign_header(campaignFilename);
    if (!(newCampaign ? m_campaign->open() : m_campaign->openForProgress(gpGame->sCampaign, bViewFromGame))) {
        if (bViewFromGame && Era::installed())
            oldVolume = gConfig.musicOn;
        m_campaign->showError();
        delete m_campaign;
        m_campaign = NULL;
        return;
    }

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

    i32 regionMap = m_campaign->getRegionMap();
    const TCampaignMapTraits& mapTraits = akCampaignMapTraits[regionMap];
    Widgets.push_back(new bitmapBorder16(
                    0, 0, framedArt ? i32(FRAMED_MAP_WIDTH) : i32(LAYOUT_WIDTH), LAYOUT_HEIGHT,
                    BACKGROUND_ID,
                    mapTraits.m_imageName, widget::BITMAP_BORDER));

    for (i = 0; i < mapTraits.m_numRegions; ++i) {
        const TCampaignMapTraits::TRegionTraits& region =
            mapTraits.m_akRegionTraits[i];
        i32 mx = region.m_offsetX;
        i32 my = region.m_offsetY;
        if (m_campaign->get_scenario(i)->valid()) {
            i32 color = m_campaign->get_scenario(i)->get_color();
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

    if (framedArt)
        Widgets.push_back(new bitmapBorder(
                        BRIEFING_PANEL_X, 0, FRAMED_BRIEFING_WIDTH - BRIEFING_PANEL_X,
                        LAYOUT_HEIGHT, BACKGROUND_ID, "CampBr_r.pcx",
                        widget::BITMAP_BORDER));
    else
        Widgets.push_back(new bitmapBorder(
                        BRIEFING_PANEL_X, 6, 330, 585, BACKGROUND_ID,
                        "campbrf.pcx",
                        widget::BITMAP_BORDER));

    if (bViewFromGame) {
        Widgets.push_back(new button(
                        476, 536, 146, 40, RESTART_ID,
                        "CBRESTB.DEF",
                        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_R));
        Widgets.push_back(new button(
                        705, 214, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, VIDEO_ID,
                        "CBVIDEB.DEF",
                        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_V));
    } else {
        Widgets.push_back(new button(
                        476, 536, 146, 40, DIALOG_RETURN_OK,
                        "CBBEGIB.DEF",
                        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER));
        Widgets.back()->enable(false);
    }
    Widgets.push_back(new button(
                    624, 536, 146, 40, DIALOG_RETURN_CANCEL,
                    "CBCANCB.DEF",
                    button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));

    if (!m_campaign->m_campaignName.empty()) {
        Widgets.push_back(new textWidget(
                        481, 22, 246, 32, m_campaign->get_name().c_str(),
                        "bigfont.fnt",
                        font::HEADING_HIGHLIGHT, CAMPAIGN_NAME_ID, font::VERT_CENTER_JUSTIFIED));
    }
    Widgets.push_back(new textWidget(
                    481, 63, 270, 108, (*GameText)[GENERAL_TEXT_CAMPAIGN_DESCRIPTION],
                    "smalfont.fnt",
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID, font::LEFT_JUSTIFIED));
    if (!m_campaign->m_campaignDesc.empty()) {
        Widgets.push_back(new textWidget(
                        481, 86, 277, 120,
                        m_campaign->get_description().c_str(),
                        "smalfont.fnt",
                        font::WHITE, CAMPAIGN_DESCRIPTION_ID, font::LEFT_JUSTIFIED));
    }

    SetupCurrentTerritory();

    TMapOfText map = m_campaign->get_map(m_selectedScenario);
    Widgets.push_back(new textWidget(
                    481, 213, 281 - (bViewFromGame ? 64 : 0), 32,
                    m_scenarios[m_selectedScenario].Name.shown(MAP_TEXT_NAME, map),
                    "bigfont.fnt",
                    font::HEADING_HIGHLIGHT, MAP_NAME_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
                    481, 253, 270, 108, (*GameText)[GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL],
                    "smalfont.fnt",
                    font::PRIMARY_HIGHLIGHT, CAMPAIGN_DESCRIPTION_ID, font::LEFT_JUSTIFIED));
    m_scroller = new type_text_scroller("",
        481, 278, 277, 108,
        "smalfont.fnt",
        font::WHITE, slider::BLUE);
    m_scroller->setArticle(
        m_scenarios[m_selectedScenario].Description.shown(MAP_TEXT_DESCRIPTION, map));
    Widgets.push_back(m_scroller);

    Widgets.push_back(new iconWidget(
                    735, 26, MAP_SIZE_ICON_WIDTH, MAP_SIZE_ICON_HEIGHT, WHICHMAP_ID,
                    "scnrmpsz.def"));

    sprintf(gText,
            "%s:",
            (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(
                    480, 404, 44, 23, gText,
                    "smalfont.fnt",
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    sprintf(gText,
            "%s:",
            (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(
                    612, 404, 58, 23, gText,
                    "smalfont.fnt",
                    font::WHITE, BACKGROUND_ID,
                    font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    for (i = 0; i < kNumPlayers; ++i) {
        widget* w = new iconWidget(
            526 + i * FLAG_WIDTH, 406, FLAG_WIDTH, FLAG_HEIGHT,
            ALLY_FLAG1_ID + i,
            "itgflags.def");
        w->hide();
        Widgets.push_back(w);

        w = new iconWidget(
            673 + i * FLAG_WIDTH, 406, FLAG_WIDTH, FLAG_HEIGHT,
            ENEMY_FLAG1_ID + i,
            "itgflags.def");
        w->hide();
        Widgets.push_back(w);
    }

    AddBonusIcons();

    if (framedArt) {
        Widgets.push_back(new bitmapBorder(
                        0, 0, FRAME_PIECE_WIDTH, FRAME_PIECE_THICKNESS, BACKGROUND_ID,
                        "CampBr_u.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new bitmapBorder(
                        0, 0, FRAME_PIECE_THICKNESS, LAYOUT_HEIGHT, BACKGROUND_ID,
                        "CampBr_l.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new bitmapBorder(
                        0, LAYOUT_HEIGHT - FRAME_PIECE_THICKNESS, FRAME_PIECE_WIDTH,
                        FRAME_PIECE_THICKNESS, BACKGROUND_ID, "CampBr_d.pcx",
                        widget::BITMAP_BORDER));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    oldVolume = gConfig.musicOn;
    if (bViewFromGame)
        gConfig.musicOn /= 2;
    m_campaign->startMusic();

    if (bViewFromGame) {
        const i32 borderCount = LAST_BONUS_BORDER_ID - FIRST_BONUS_BORDER_ID + 1;
        for (i32 buttonIndex = 0; buttonIndex < borderCount; ++buttonIndex) {
            widget* w = GetWidget(FIRST_BONUS_BORDER_ID + buttonIndex);
            if (w) {
                i32 choice = gpGame->sCampaign.get_bonus_choice();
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
        gpAdvManager->RedrawAdvScreen();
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
i32 TCampaignBrief::convertID2HelpID(i32 id) const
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
    // HD's framed picture is nine columns short of an 800 x 600 screen, which
    // would keep what was there before.
    if (width < LAYOUT_WIDTH && gScreen.width == LAYOUT_WIDTH) {
        gpWindowManager->screenBitmap->FillRect(width, 0, LAYOUT_WIDTH - width, gScreen.height,
                                                kBlackPixel);
        gpWindowManager->UpdateScreen(width, 0, LAYOUT_WIDTH - width, gScreen.height);
    }
    gpWindowManager->DoDialog(this, message_handler);
}

// Flash available regions for six frames before accepting input. Right-click
// uses the pixel map for regions and the widget's help for bonuses.
i32 TCampaignBrief::message_handler(message& msg)
{
    static i32 flashLeft = 0;
    static u32 flashTime;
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

            i32 i;
            for (i = 0; i < brief->m_campaign->get_region_count(); ++i) {
                if (brief->m_scenarios[i].m_available) {
                    if (flashLeft & 1) {
                        brief->GetWidget(MAP_SELECTED_1_ID + i)->hide();
                        brief->GetWidget(MAP_ENABLED_1_ID + i)->hide();
                    } else {
                        brief->GetWidget(MAP_SELECTED_1_ID + i)->show();
                        brief->GetWidget(MAP_ENABLED_1_ID + i)->show();
                    }
                }
            }

            if (!flashLeft)
                brief->Select(brief->m_selectedScenario);
            else
                brief->DrawWindow(true);
        }
        return 0;
    }

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        const i32 widgetId = msg.codeY;
        if (widgetId == CHOICE_1_ID
            || widgetId == CHOICE_2_ID
            || widgetId == CHOICE_3_ID
            || widgetId == CHOICE_1_HIGHLIGHT_ID
            || widgetId == CHOICE_2_HIGHLIGHT_ID
            || widgetId == CHOICE_3_HIGHLIGHT_ID
            || (widgetId >= DIFFICULTY_EASY_ID
                && widgetId <= DIFFICULTY_IMPOSSIBLE_ID)) {
            widget* w = brief->GetWidget(widgetId);
            if (w)
                NormalDialog(w->get_rclick_text(), NORMAL_DIALOG_POPUP);
        } else {
            // The region map covers the window; the pointer may be
            // outside it on a larger screen.
            const i32 mapX = msg.mouseX - brief->x;
            const i32 mapY = msg.mouseY - brief->y;
            i32 regionId = NO_REGION;
            if (mapX >= 0 && mapX < brief->width && mapY >= 0
                && mapY < brief->height)
                regionId = brief->zBuffer[LAYOUT_WIDTH * mapY + mapX];
            if (regionId) {
                i32 helpID = brief->convertID2HelpID(regionId);
                if (helpID >= 0) {
                    if (helpID < 100) {
                        std::string text;
                        text = brief->m_campaign->get_scenario(helpID)
                                ->get_right_click_text(brief->m_campaign->get_map(helpID));
                        NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP);
                    } else
                        // Unreachable. Only conquered and enabled regions
                        // write to zBuffer. Both give a help index in 0..31.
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
                i32 selected = brief->m_selectedScenario;
                i32 choice = gpGame->sCampaign.get_bonus_choice();
                i32 difficulty = gpGame->sSetup.difficulty;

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

                i32 gamePos =
                    brief->m_campaign->get_starting_position(selected, choice);
                strcpy(gpGame->player[gamePos].cName, gConfig.cNetName);
                giThisGamePos = gamePos;
                if (!brief->m_campaign->start_scenario(selected, choice)) {
                    UnloadProgressBar();
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    Era::showMapStartError();
                    msg.codeY = DIALOG_RETURN_CANCEL;
                    exitFlag = true;
                    break;
                }
                IncProgressBar(true);
                gpSoundManager->StopMP3();
                IncProgressBar(true);
                exitFlag = true;
                break;
            }

            case DIALOG_RETURN_CANCEL:
                exitFlag = true;
                break;

            case RESTART_ID:
                exitFlag = true;
                break;

            case VIDEO_ID:
                gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
                gpGame->sCampaign.show_prolog(*brief->m_campaign);
                // On a larger screen the film has painted over the
                // window's shadow.
                if (gScreen.HasRoomForBackdrop())
                    brief->DrawDropShadow();
                brief->DrawWindow(true);
                // Retail bug: the campaign music is not started again.
                // After the film this screen stays silent.
                gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
                break;

            case MAP_SELECTED_1_ID:
            case MAP_SELECTED_2_ID:
            case MAP_SELECTED_3_ID:
            case MAP_SELECTED_4_ID:
            case MAP_SELECTED_5_ID:
            case MAP_SELECTED_6_ID:
            case MAP_SELECTED_7_ID:
            case MAP_SELECTED_8_ID:
            case MAP_SELECTED_9_ID:
            case MAP_SELECTED_10_ID:
            case MAP_SELECTED_11_ID:
            case MAP_SELECTED_12_ID:
            case MAP_SELECTED_13_ID:
            case MAP_SELECTED_14_ID:
            case MAP_SELECTED_15_ID:
            case MAP_SELECTED_16_ID:
            case MAP_SELECTED_17_ID:
            case MAP_SELECTED_18_ID:
            case MAP_SELECTED_19_ID:
            case MAP_SELECTED_20_ID:
            case MAP_SELECTED_21_ID:
            case MAP_SELECTED_22_ID:
            case MAP_SELECTED_23_ID:
            case MAP_SELECTED_24_ID:
            case MAP_SELECTED_25_ID:
            case MAP_SELECTED_26_ID:
            case MAP_SELECTED_27_ID:
            case MAP_SELECTED_28_ID:
            case MAP_SELECTED_29_ID:
            case MAP_SELECTED_30_ID:
            case MAP_SELECTED_31_ID:
            case MAP_SELECTED_32_ID:
                if (!g_campaignBriefViewFromGame)
                    brief->Select(msg.codeY - MAP_SELECTED_1_ID);
                break;

            case MAP_ENABLED_1_ID:
            case MAP_ENABLED_2_ID:
            case MAP_ENABLED_3_ID:
            case MAP_ENABLED_4_ID:
            case MAP_ENABLED_5_ID:
            case MAP_ENABLED_6_ID:
            case MAP_ENABLED_7_ID:
            case MAP_ENABLED_8_ID:
            case MAP_ENABLED_9_ID:
            case MAP_ENABLED_10_ID:
            case MAP_ENABLED_11_ID:
            case MAP_ENABLED_12_ID:
            case MAP_ENABLED_13_ID:
            case MAP_ENABLED_14_ID:
            case MAP_ENABLED_15_ID:
            case MAP_ENABLED_16_ID:
            case MAP_ENABLED_17_ID:
            case MAP_ENABLED_18_ID:
            case MAP_ENABLED_19_ID:
            case MAP_ENABLED_20_ID:
            case MAP_ENABLED_21_ID:
            case MAP_ENABLED_22_ID:
            case MAP_ENABLED_23_ID:
            case MAP_ENABLED_24_ID:
            case MAP_ENABLED_25_ID:
            case MAP_ENABLED_26_ID:
            case MAP_ENABLED_27_ID:
            case MAP_ENABLED_28_ID:
            case MAP_ENABLED_29_ID:
            case MAP_ENABLED_30_ID:
            case MAP_ENABLED_31_ID:
            case MAP_ENABLED_32_ID:
                if (!g_campaignBriefViewFromGame)
                    brief->Select(msg.codeY - MAP_ENABLED_1_ID);
                break;

            case CHOICE_1_ID:
            case CHOICE_2_ID:
            case CHOICE_3_ID:
            case CHOICE_1_HIGHLIGHT_ID:
            case CHOICE_2_HIGHLIGHT_ID:
            case CHOICE_3_HIGHLIGHT_ID: {
                if (g_campaignBriefViewFromGame)
                    break;
                i32 choice;
                if (msg.codeY < CHOICE_1_HIGHLIGHT_ID)
                    choice = msg.codeY - CHOICE_1_ID;
                else
                    choice = msg.codeY - CHOICE_1_HIGHLIGHT_ID;
                gpGame->sCampaign.set_bonus_choice(choice);
                i32 i;
                for (i = 0; i < kMaxStartingChoices; ++i)
                    brief->m_startBonusBorders[i]->set_visible(i == choice);
                widget* ok = brief->GetWidget(DIALOG_RETURN_OK);
                if (ok)
                    ok->enable(true);
                brief->UpdateAllyEnemyFlags();
                brief->DrawWindow(true);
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
// t_campaign_header. The score list keeps the name that the file has.
std::string get_campaign_name()
{
    const std::string fileName = gpGame->sCampaign.get_file_name();
    t_campaign_header* header = new t_campaign_header(fileName.c_str());

    header->open();
    return header->m_campaignName.original();
}
