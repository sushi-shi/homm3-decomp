#include "text.h"

#include <stdio.h>

#include "scenarioinfo.h"

#include "advmgr.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "csprite.h"
#include "font.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "singleselectionpopups.h"
#include "singleselectionwindow.h"
#include "era_maps.h"
#include "slider.h"
#include "terrain.h"
#include "textresource.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "townmgr.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

// Each active player gets one row. The three 48 by 32 pixel icons
// have separate right-click targets. Positions are in window pixels.
//
//    x    11      59                 173       249       325
//        +----+------------------+  +------+  +------+  +------+
//  y     |flag|   player name    |  | town |  | hero |  |bonus |
//  y+21  |    | type  | handicap |  |      |  |      |  |      |
//        +----+------------------+  +------+  +------+  +------+
//  y+32                               name      name     label
//
// The first flag starts at y=124. Row spacing is 50 pixels.
// The handicap appears only in multiplayer.
class CAdvancedOption : public widget {
public:
    enum { FIRST_ID = 390 };

    Bitmap816* m_panel;
    Bitmap816* m_flag;
    CSprite* m_townSprite;
    TTownType m_townType;
    const char* m_playerName;
    const char* m_handicapText;
    const char* m_playerTypeText;
    i32 m_rowIndex;
    i32 m_startingBonus;
    CSprite* m_bonusSprite;
    Bitmap816* m_heroPortrait;
    hero* m_startingHero;

    CAdvancedOption(CSprite* town, i32 widgetId)
    {
        m_townSprite = town;
        m_townType = eTownCastle;
        m_panel = NULL;
        m_flag = NULL;
        m_playerName = NULL;
        m_handicapText = NULL;
        m_playerTypeText = NULL;
        m_rowIndex = 0;
        m_bonusSprite = NULL;
        m_heroPortrait = NULL;
        m_startingBonus = NEW_MAP_BONUS_NONE;
        m_startingHero = NULL;
        id = widgetId;
    }

    void Setup(i32 rowIndex, const char* playerName,
               const char* handicapText, const char* playerTypeText,
               Bitmap816* panel, Bitmap816* flag, TTownType townType,
               CSprite* bonusSprite, hero* startingHero, i32 startingBonus)
    {
        m_rowIndex = rowIndex;
        m_playerName = playerName;
        m_handicapText = handicapText;
        m_playerTypeText = playerTypeText;
        m_panel = panel;
        m_flag = flag;
        m_townType = townType;
        m_startingBonus = startingBonus;
        m_bonusSprite = bonusSprite;
        m_startingHero = startingHero;
        if (m_startingHero)
            m_heroPortrait = ResourceManager::GetBitmap816(
                akHeroTraits[m_startingHero->portrait].m_small_portrait_name);
        else
            m_heroPortrait = ResourceManager::GetBitmap816("hpsrand6.pcx");
    }

    virtual void Draw() const
    {
        i32 windowX = parentWindow->x;
        i32 windowY = parentWindow->y;

        m_panel->Draw(0, 0, m_panel->GetWidth(), m_panel->GetHeight(),
                    gpWindowManager->screenBitmap,
                    windowX + 54, windowY + m_rowIndex * 50 + 122, true);
        m_flag->Draw(0, 0, m_flag->GetWidth(), m_flag->GetHeight(),
                   gpWindowManager->screenBitmap,
                   windowX + 11, windowY + m_rowIndex * 50 + 124, true);

        smallFont->DrawBoundedString(
            m_playerName, gpWindowManager->screenBitmap,
            windowX + 59, windowY + m_rowIndex * 50 + 124,
            97, 17, font::PRIMARY, font::CENTER_JUSTIFIED);
        tinyFont->DrawBoundedString(
            m_playerTypeText, gpWindowManager->screenBitmap,
            windowX + 59, windowY + m_rowIndex * 50 + 145,
            46, 24, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        if (gpGame->IsMultiplayer()) {
            tinyFont->DrawBoundedString(
                m_handicapText, gpWindowManager->screenBitmap,
                windowX + 107, windowY + m_rowIndex * 50 + 145,
                50, 24, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        }

        m_townSprite->Draw(0, m_townType * 2 + 2, 0, 0,
                         m_townSprite->GetWidth(), m_townSprite->GetHeight(),
                         gpWindowManager->screenBitmap,
                         windowX + 173, windowY + m_rowIndex * 50 + 124,
                         false, true);
        tinyFont->DrawBoundedString(
            townManager::GetTownTypeName(m_townType), gpWindowManager->screenBitmap,
            windowX + 161, windowY + m_rowIndex * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);

        if (m_heroPortrait) {
            m_heroPortrait->Draw(0, 0, m_heroPortrait->GetWidth(), m_heroPortrait->GetHeight(),
                               gpWindowManager->screenBitmap,
                               windowX + 249,
                               windowY + m_rowIndex * 50 + 124, false);
        }
        if (m_startingHero) {
            tinyFont->DrawBoundedString(
                m_startingHero->get_name(), gpWindowManager->screenBitmap,
                windowX + 237, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        } else {
            tinyFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_SETUP_NONE], gpWindowManager->screenBitmap,
                windowX + 237, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        }

        i32 bonusFrame = BONUS_FRAME_RANDOM;
        switch (m_startingBonus) {
        case NEW_MAP_BONUS_ARTIFACT:
            bonusFrame = BONUS_FRAME_ARTIFACT;
            break;
        case NEW_MAP_BONUS_GOLD:
            bonusFrame = BONUS_FRAME_GOLD;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (m_townType == eTownConflux)
                bonusFrame = eTownInferno;
            else
                bonusFrame = m_townType;
            break;
        case NEW_MAP_BONUS_RANDOM:
            bonusFrame = BONUS_FRAME_RANDOM;
            break;
        case NEW_MAP_BONUS_NONE:
            bonusFrame = BONUS_FRAME_RANDOM;
            break;
        }
        m_bonusSprite->Draw(0, bonusFrame, 0, 0,
                          m_bonusSprite->GetWidth(), m_bonusSprite->GetHeight(),
                          gpWindowManager->screenBitmap,
                          windowX + 325, windowY + m_rowIndex * 50 + 124,
                          false, true);

        // AGRText has three entries, so NEW_MAP_BONUS_NONE would read past
        // its end. No row is drawn with that value. Setup always replaces
        // this constructor default first.
        if (m_startingBonus == NEW_MAP_BONUS_RANDOM) {
            tinyFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_SETUP_RANDOM], gpWindowManager->screenBitmap,
                windowX + 313, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        } else {
            tinyFont->DrawBoundedString(
                AGRText[m_startingBonus], gpWindowManager->screenBitmap,
                windowX + 313, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        }
    }

    virtual i32 Main(message& msg) { return widget::Main(msg); }
    virtual void zBufferDraw(u16*, i32) const {}

    virtual ~CAdvancedOption()
    {
        if (m_heroPortrait)
            ResourceManager::Dispose(m_heroPortrait);
    }
};

// Reuse the scenario selection artwork, widget IDs and help. The
// backdrop shifts three pixels left and six up within this window.
CScenarioInfoDlg::CScenarioInfoDlg()
    : CAdvPopup(gScreen.originX + (LAYOUT_WIDTH - TSingleSelectionWindow::PICTURE_WIDTH) / 2,
                gScreen.originY + (LAYOUT_HEIGHT - TSingleSelectionWindow::PICTURE_HEIGHT) / 2,
                TSingleSelectionWindow::PICTURE_WIDTH, TSingleSelectionWindow::PICTURE_HEIGHT,
                gScreen.highResolutionLayout ? SAVEBACK | DROP_SHADOW : SAVEBACK)
{
    i32 i;
    char tempName[256];
    const char* colorChars = "rbygopts";
    font::TColor headerColor = font::PRIMARY_HIGHLIGHT;

    Widgets.reserve(100);

    // On the high-resolution interface the HD edition draws the panel on
    // its own picture, which also frames the left part.
    if (gScreen.highResolutionLayout && ResourceManager::FindOverrideFile("hd_gselp.bmp"))
        Widgets.push_back(new bitmapBorder(
            0, 0, TSingleSelectionWindow::PICTURE_WIDTH, TSingleSelectionWindow::PICTURE_HEIGHT,
            TSingleSelectionWindow::BACKGROUND_ID, "hd_gselp.pcx", widget::BITMAP_BORDER));
    else
        Widgets.push_back(new bitmapBorder(
            TSingleSelectionWindow::PICTURE_WIDTH - TSingleSelectionWindow::INFO_PANEL_WIDTH, 0,
            TSingleSelectionWindow::INFO_PANEL_WIDTH, TSingleSelectionWindow::PICTURE_HEIGHT,
            TSingleSelectionWindow::BACKGROUND_ID, "GSelPop1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        0, 0, 557, 585, TSingleSelectionWindow::ADVANCED_BACKGROUND_ID,
        "AdvOptBk.pcx", widget::BITMAP_BORDER));

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY]);
    Widgets.push_back(new textWidget(
        411, 429, 334, 19, gText, "smalfont.fnt",
        headerColor, TSingleSelectionWindow::MAP_DIFFICULTY_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_RATING]);
    Widgets.push_back(new textWidget(
        662, 429, 84, 19, gText, "smalfont.fnt",
        headerColor, TSingleSelectionWindow::RATING_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        411, 429, 90, 19, (*GameText)[GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::MAP_SIZE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        419, 21, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_NAME_LABEL], "smalfont.fnt",
        headerColor, 100, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        419, 131, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::SCENARIO_DESC_ID, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        419, 282, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL], "smalfont.fnt",
        headerColor, 100, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        419, 338, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL], "smalfont.fnt",
        headerColor, 100, font::VERT_CENTER_JUSTIFIED));

    iconWidget* mapSizeIcon = new iconWidget(
        711, 22, MAP_SIZE_ICON_WIDTH, MAP_SIZE_ICON_HEIGHT,
        TSingleSelectionWindow::WHICHMAP_ID,
        "scnrmpsz.def");
    Widgets.push_back(mapSizeIcon);
    const i32 sizeFrames = Era::sizeFrames(mapSizeIcon->Sprite);
    if (Era::moreSizes(sizeFrames))       // 0x10017540
        Widgets.push_back(new textWidget(
            709, 49, 35, 16, Era::sizeText(gpGame->sMapHeader.Size).c_str(), "tiny.fnt", font::WHITE, 100,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(
        411, 397, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED));
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(
        576, 397, 58, 23, gText, "smalfont.fnt", font::WHITE,
        TSingleSelectionWindow::ENEMY_TEXT_ID,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED));

    NewSMapHeader& mapHeader = gpGame->sMapHeader;
    VictoryConditionStruct* vc = &gpGame->sMapHeader.m_victoryCondition;
    LossConditionStruct* lc = &gpGame->sMapHeader.m_lossCondition;

    const i32 nameX = TSingleSelectionWindow::INFO_TEXT_X - TSingleSelectionWindow::PICTURE_X;
    // The HD edition writes the name in the medium font, a little lower.
    if (gHDOptions.active && (kHDScenarioWindowExtensions & HD_SCENARIO_CHOICES))
        Widgets.push_back(new textWidget(
            nameX, TSingleSelectionWindow::INFO_NAME_HD_Y - TSingleSelectionWindow::PICTURE_Y,
            TSingleSelectionWindow::INFO_NAME_WIDTH, TSingleSelectionWindow::INFO_NAME_HEIGHT,
            mapHeader.Name.shown(MAP_TEXT_NAME), "medfont.fnt", font::HEADING_HIGHLIGHT,
            TSingleSelectionWindow::BACKGROUND_ID, font::LEFT_JUSTIFIED));
    else
        Widgets.push_back(new textWidget(
            nameX, TSingleSelectionWindow::INFO_NAME_Y - TSingleSelectionWindow::PICTURE_Y,
            TSingleSelectionWindow::INFO_NAME_WIDTH, TSingleSelectionWindow::INFO_NAME_HEIGHT,
            mapHeader.Name.shown(MAP_TEXT_NAME), "bigfont.fnt", font::HEADING_HIGHLIGHT,
            TSingleSelectionWindow::BACKGROUND_ID, font::LEFT_JUSTIFIED));
    Widgets.push_back(new type_text_scroller(
        mapHeader.Description.shown(MAP_TEXT_DESCRIPTION), 419, 149, 319, 115,
        "smalfont.fnt", font::WHITE, slider::BLUE));

    Widgets.push_back(new textWidget(
        411, 448, 89, 48,
        cDifficulty[mapHeader.iDifficulty], "smalfont.fnt",
        font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    char sTemp[256];
    sprintf(sTemp, "%u%%",
            difficultyRating[gpGame->sSetup.difficulty]);
    Widgets.push_back(new textWidget(
        663, 448, 83, 48, sTemp, "smalfont.fnt", font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    char VictoryText[1024];
    char LossText[1024];
    gpGame->GetVictoryConditionText(VictoryText);
    gpGame->GetLossConditionText(LossText);
    Widgets.push_back(new textWidget(
        453, 299, 288, 32, VictoryText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        453, 358, 288, 32, LossText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED));

    for (i = 0; i < kNumPlayers; ++i) {
        Widgets.push_back(new iconWidget(
            457 + i * FLAG_WIDTH, 399, FLAG_WIDTH, FLAG_HEIGHT,
            TSingleSelectionWindow::ALLY_FLAG1_ID + i, "itgflags.def"));
        Widgets.push_back(new iconWidget(
            637 + i * FLAG_WIDTH, 399, FLAG_WIDTH, FLAG_HEIGHT,
            TSingleSelectionWindow::ENEMY_FLAG1_ID + i, "itgflags.def"));
    }

    Widgets.push_back(new CHotspotWidget(
        453, 396, 310, 25, TSingleSelectionWindow::FLAG_RCLICK_ID));
    Widgets.push_back(new textWidget(
        55, 84, 104, 36, (*GameText)[GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::PLAYER_HANDICAP_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    i32 townHeadingId = TSingleSelectionWindow::STARTING_TOWN_HEADER_ID;
    if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        townHeadingId = TSingleSelectionWindow::STARTING_TOWN_HEADER_W_CONFLUX_ID;
    Widgets.push_back(new textWidget(
        160, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_TOWN_HEADER], "smalfont.fnt",
        headerColor, townHeadingId,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        236, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_HERO_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::STARTING_HERO_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        312, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_BONUS_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::STARTING_BONUS_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        55, 528, 334, 20, (*GameText)[GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::TURN_DURATION_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new button(
        581, 529, 166, 40, TSingleSelectionWindow::BACK_ID, "scnrback.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));

    VictoryIcon = ResourceManager::GetSprite("scnrvict.def");
    LossIcon = ResourceManager::GetSprite("scnrloss.def");
    TownPix = ResourceManager::GetSprite("itpa.def");
    bonusSprite = ResourceManager::GetSprite("ScnrStar.def");

    for (i = 0; i < kNumPlayers; ++i) {
        sprintf(tempName, "adop%cpnl.pcx", colorChars[i]);
        Panels[i] = ResourceManager::GetBitmap816(tempName);
        sprintf(tempName, "adopflg%c.pcx", colorChars[i]);
        Flags[i] = ResourceManager::GetBitmap816(tempName);
    }

    slider* durationSlider = new slider(
        55, 551, 194, SLIDER_FRAME_SIZE, TSingleSelectionWindow::SLIDER_DURATION_ID,
        TURN_DURATION_COUNT, NULL, slider::BLUE);
    durationSlider->SetState(gpGame->sSetup.turnDuration);
    Widgets.push_back(durationSlider);

    Widgets.push_back(new textWidget(
        55, 18, 334, 59, (*GameText)[GENERAL_TEXT_SCENARIO_INFORMATION], "bigfont.fnt",
        font::HEADING_HIGHLIGHT, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        253, 550, 134, 18, TurnDurations[gpGame->sSetup.turnDuration],
        "smalfont.fnt", font::WHITE, NO_WIDGET_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    // Skip inactive slots without leaving gaps. The display row sets
    // the vertical position. The ID keeps the player index so that
    // right-clicking a hero can find the matching portrait.
    i32 rowPosition = 0;
    for (i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        i32 playerType;
        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman) {
            if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
                playerType = PLAYER_SLOT_HUMAN_OR_CPU;
            else
                playerType = PLAYER_SLOT_HUMAN_ONLY;
        } else if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
            playerType = PLAYER_SLOT_CPU_ONLY;
        else
            continue;

        CAdvancedOption* row;
        THeroID startingHeroId = gpGame->sSetup.startingHero[i];
        hero* startingHero = NULL;
        if (startingHeroId != eHeroNone)
            startingHero = gpGame->GetHero(startingHeroId);
        row = new CAdvancedOption(
            TownPix, i + CAdvancedOption::FIRST_ID);
        row->Setup(rowPosition, gpGame->player[i].get_shown_name(),
            HandiText[gpGame->sSetup.handicap[i]], HumanCPU[playerType],
            Panels[i], Flags[i], gpGame->sSetup.alignment[i],
            bonusSprite, startingHero, gpGame->sSetup.startingBonus[i]);
        Widgets.push_back(row);

        Widgets.push_back(new CHotspotWidget(
            173, 124 + rowPosition * 50, 48, 32,
            TSingleSelectionWindow::TOWN_ID_1 + i));
        Widgets.push_back(new CHotspotWidget(
            249, 124 + rowPosition * 50, 48, 32,
            TSingleSelectionWindow::FACE_ID_1 + i));
        Widgets.push_back(new CHotspotWidget(
            325, 124 + rowPosition * 50, 48, 32,
            TSingleSelectionWindow::BONUS_ID_1 + i));
        ++rowPosition;
    }

    iconWidget* conditionIcon = new iconWidget(
        417, 302, 32, 24, NO_WIDGET_ID, "scnrvict.def");
    if (vc->Type >= 0)
        conditionIcon->SetIconFrame(vc->Type);
    else
        conditionIcon->SetIconFrame(kNumVictoryConditionTypes);
    Widgets.push_back(conditionIcon);

    conditionIcon = new iconWidget(
        417, 359, 32, 24, NO_WIDGET_ID, "scnrloss.def");
    if (lc->Type >= 0)
        conditionIcon->SetIconFrame(lc->Type);
    else
        conditionIcon->SetIconFrame(kNumLossConditionTypes);
    Widgets.push_back(conditionIcon);

    Widgets.push_back(new button(
        503, 450, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT,
        TSingleSelectionWindow::EASY_ID,
        "gspbut3.def"));
    Widgets.push_back(new button(
        535, 450, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT,
        TSingleSelectionWindow::NORMAL_ID,
        "gspbut4.def"));
    Widgets.push_back(new button(
        567, 450, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT,
        TSingleSelectionWindow::HARD_ID,
        "gspbut5.def"));
    Widgets.push_back(new button(
        599, 450, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT,
        TSingleSelectionWindow::EXPERT_ID,
        "gspbut6.def"));
    Widgets.push_back(new button(
        631, 450, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT,
        TSingleSelectionWindow::IMPOSSIBLE_ID,
        "gspbut7.def"));

    AddWidgetsToMessageStream();
    UpdateAllyEnemyFlags();

    i32 mapSizeFrame = MAP_SIZE_SMALL;
    switch (gpGame->sMapHeader.Size) {
    case MAP_DIMENSION_SMALL:       mapSizeFrame = MAP_SIZE_SMALL; break;
    case MAP_DIMENSION_MEDIUM:      mapSizeFrame = MAP_SIZE_MEDIUM; break;
    case MAP_DIMENSION_LARGE:       mapSizeFrame = MAP_SIZE_LARGE; break;
    case MAP_DIMENSION_EXTRA_LARGE: mapSizeFrame = MAP_SIZE_EXTRA_LARGE; break;
    default:                        mapSizeFrame = Era::sizeFrame(gpGame->sMapHeader.Size, sizeFrames); break;
    }
    mapSizeIcon->SetIconFrame(mapSizeFrame);

    SetDifficultyHiLite();
    SetHelpText(gSingleSelectionHelp + SINGLE_SELECTION_BACKGROUNDS,
                TSingleSelectionWindow::HELP_START + SINGLE_SELECTION_BACKGROUNDS,
                TSingleSelectionWindow::HELP_END + 1, false);
    // The scenario screen displays the turn limit but cannot change it.
    durationSlider->enable(false);
    heroSpecificAbility = ResourceManager::GetSprite("un44.def");
}

CScenarioInfoDlg::~CScenarioInfoDlg()
{
    ResourceManager::Dispose(VictoryIcon);
    ResourceManager::Dispose(LossIcon);
    ResourceManager::Dispose(TownPix);
    ResourceManager::Dispose(bonusSprite);
    ResourceManager::Dispose(heroSpecificAbility);

    for (i32 i = 0; i < kNumPlayers; ++i) {
        ResourceManager::Dispose(Panels[i]);
        ResourceManager::Dispose(Flags[i]);
    }
}

i32 CScenarioInfoDlg::OnWidgetDeselect(i32 id, bool& bExitFlag)
{
    switch (id) {
    case TSingleSelectionWindow::BACK_ID:
        bExitFlag = true;
        break;
    }
    return CHeroWindowEx::OnWidgetDeselect(id, bExitFlag);
}

void CScenarioInfoDlg::UpdateAllyEnemyFlags()
{
    i32 nextEnemy = 0;
    i32 nextAlly = 0;
    i32 localPlayer = gpGame->GetLocalPlayerGamePos();

    for (i32 i = 0; i < kNumPlayers; ++i) {
        GetWidget(i + TSingleSelectionWindow::ENEMY_FLAG1_ID)->hide();
        GetWidget(i + TSingleSelectionWindow::ALLY_FLAG1_ID)->hide();
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (gpGame->OnSameTeam(i, localPlayer)) {
            GetWidget(nextAlly + TSingleSelectionWindow::ALLY_FLAG1_ID)->show();
            GetWidget(nextAlly + TSingleSelectionWindow::ALLY_FLAG1_ID)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++nextAlly;
        } else {
            GetWidget(nextEnemy + TSingleSelectionWindow::ENEMY_FLAG1_ID)->show();
            GetWidget(nextEnemy + TSingleSelectionWindow::ENEMY_FLAG1_ID)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++nextEnemy;
        }
    }
}

// Open the same popups as the selection screen, using the current
// game's settings. The team hotspot covers both groups of flags.
bool CScenarioInfoDlg::ProcessRightSelect(i32 id)
{
    switch (id) {
    case TSingleSelectionWindow::FLAG_RCLICK_ID: {
        CTeamAlignmentDlg dlg(false);
        dlg.CreateWin();
        dlg.DoModal(false);
    }
        return true;

    case TSingleSelectionWindow::TOWN_ID_1:
    case TSingleSelectionWindow::TOWN_ID_2:
    case TSingleSelectionWindow::TOWN_ID_3:
    case TSingleSelectionWindow::TOWN_ID_4:
    case TSingleSelectionWindow::TOWN_ID_5:
    case TSingleSelectionWindow::TOWN_ID_6:
    case TSingleSelectionWindow::TOWN_ID_7:
    case TSingleSelectionWindow::TOWN_ID_8: {
        i32 playerPosition = id - TSingleSelectionWindow::TOWN_ID_1;
        TTownType townType = gpGame->sSetup.alignment[playerPosition];
        if (townType == eTownNeutral) {
            // A random town has no details to display.
        } else {
            CTownDlg dlg(false);
            dlg.CreateWin(TownPix, townType * 2 + 2, townType);
            dlg.DoModal(false);
        }
    }
        return true;

    case TSingleSelectionWindow::FACE_ID_1:
    case TSingleSelectionWindow::FACE_ID_2:
    case TSingleSelectionWindow::FACE_ID_3:
    case TSingleSelectionWindow::FACE_ID_4:
    case TSingleSelectionWindow::FACE_ID_5:
    case TSingleSelectionWindow::FACE_ID_6:
    case TSingleSelectionWindow::FACE_ID_7:
    case TSingleSelectionWindow::FACE_ID_8: {
        i32 playerPosition = id - TSingleSelectionWindow::FACE_ID_1;
        THeroID heroId = gpGame->sSetup.startingHero[playerPosition];
        if (heroId != eHeroNone) {
            CAdvancedOption* row =
                static_cast<CAdvancedOption*>(GetWidget(
                    playerPosition + CAdvancedOption::FIRST_ID));
            hero* startingHero = gpGame->GetHero(heroId);
            CHeroDlg dlg(false);
            dlg.CreateWin(row->m_heroPortrait, startingHero->get_name(),
                          heroSpecificAbility, heroId,
                          startingHero->GetSpecificAbilityTextShort(),
                          startingHero->get_class_name());
            dlg.DoModal(false);
        }
    }
        return true;

    case TSingleSelectionWindow::BONUS_ID_1:
    case TSingleSelectionWindow::BONUS_ID_2:
    case TSingleSelectionWindow::BONUS_ID_3:
    case TSingleSelectionWindow::BONUS_ID_4:
    case TSingleSelectionWindow::BONUS_ID_5:
    case TSingleSelectionWindow::BONUS_ID_6:
    case TSingleSelectionWindow::BONUS_ID_7:
    case TSingleSelectionWindow::BONUS_ID_8: {
        CBonusDlg dlg(false);
        i32 playerPosition = id - TSingleSelectionWindow::BONUS_ID_1;
        i32 frame = BONUS_FRAME_ARTIFACT;
        const char* title =
            "";
        const char* botTitle =
            "";
        const char* description =
            "";

        switch (gpGame->sSetup.startingBonus[playerPosition]) {
        case NEW_MAP_BONUS_ARTIFACT:
            frame = BONUS_FRAME_ARTIFACT;
            title = (*GameText)[GENERAL_TEXT_ARTIFACT_BONUS];
            description = (*GameText)[GENERAL_TEXT_STARTING_ARTIFACT_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_GOLD:
            frame = BONUS_FRAME_GOLD;
            title = (*GameText)[GENERAL_TEXT_GOLD_BONUS];
            botTitle = (*GameText)[GENERAL_TEXT_STARTING_GOLD_RANGE];
            description = (*GameText)[GENERAL_TEXT_STARTING_GOLD_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_RESOURCE:
            // Conflux shares Inferno's resource icon and text.
            if (gpGame->sSetup.alignment[playerPosition] == eTownConflux)
                frame = eTownInferno;
            else
                frame = gpGame->sSetup.alignment[playerPosition];
            title = (*GameText)[GENERAL_TEXT_RESOURCE_BONUS];
            botTitle = GetResourceBonusCaption(
                gpGame->sSetup.alignment[playerPosition]);
            description = GetResourceBonusDescription(
                gpGame->sSetup.alignment[playerPosition]);
            break;
        case NEW_MAP_BONUS_RANDOM:
            frame = BONUS_FRAME_RANDOM;
            title = (*GameText)[GENERAL_TEXT_RANDOM_BONUS];
            description = (*GameText)[GENERAL_TEXT_STARTING_RANDOM_BONUS_DESCRIPTION];
            break;
        }

        dlg.CreateWin(title, bonusSprite, frame, botTitle, description);
        dlg.DoModal(false);
    }
        return true;
    }

    return CHeroWindowEx::ProcessRightSelect(id);
}

// The five buttons show the chosen difficulty but ignore clicks.
void CScenarioInfoDlg::SetDifficultyHiLite()
{
    message msg;

    for (i32 i = TSingleSelectionWindow::EASY_ID;
         i <= TSingleSelectionWindow::IMPOSSIBLE_ID; ++i) {
        GetWidget(i)->enable(false);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.codeY = gpGame->sSetup.difficulty + TSingleSelectionWindow::EASY_ID;
    msg.extra = widget::WIDGET_HIGHLIGHTED;
    BroadcastMessage(msg);
}
