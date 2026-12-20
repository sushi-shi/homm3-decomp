#include "va.h"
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
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "resourcemanager.h"
#include "singleselectionpopups.h"
#include "singleselectionwindow.h"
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
//
// Evidence: Mac RTTI names CAdvancedOption. Chinese SoD 0x658230
// through 0x658a60 preserves its methods. The member names are
// inferred from the constructor and Draw.
class CAdvancedOption : public widget {
public:
    enum { FIRST_ID = 390 };

    Bitmap816* m_panel;
    Bitmap816* m_flag;
    CSprite* m_townSprite;
    int m_townType;
    const char* m_playerName;
    const char* m_handicapText;
    const char* m_playerTypeText;
    int m_rowIndex;
    int m_startingBonus;
    CSprite* m_bonusSprite;
    Bitmap816* m_heroPortrait;
    hero* m_startingHero;

    // Evidence: 0x568160 writes the ID inside the allocation success
    // path. The town sprite follows the vtable store, which excludes
    // a member initializer for this pointer.
    CAdvancedOption(CSprite* town, int widgetId)
    {
        m_townSprite = town;
        m_townType = 0;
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

    // Evidence: Chinese SoD keeps this setter at 0x658310. Setup
    // with an int town and a hero pointer before the bonus fits its
    // jump. Windows 0x568168 and Mac 0x15fa04 capture all arguments
    // before copying them into the row.
    void Setup(int rowIndex, const char* playerName,
               const char* handicapText, const char* playerTypeText,
               Bitmap816* panel, Bitmap816* flag, int townType,
               CSprite* bonusSprite, hero* startingHero, int startingBonus)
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

    VA(0x005693a0, 0x394)
    MAC_ADDRESS(0x160de8, 0x4cc)
    OD_ADDRESS(0x6583f0, 0x49d)
    virtual void Draw() const
    {
        int windowX = parentWindow->x;
        int windowY = parentWindow->y;

        m_panel->Draw(0, 0, m_panel->GetWidth(), m_panel->GetHeight(),
                    gpWindowManager->screenBitmap,
                    windowX + 54, windowY + m_rowIndex * 50 + 122, true);
        m_flag->Draw(0, 0, m_flag->GetWidth(), m_flag->GetHeight(),
                   gpWindowManager->screenBitmap,
                   windowX + 11, windowY + m_rowIndex * 50 + 124, true);

        smallFont->DrawBoundedString(
            m_playerName, gpWindowManager->screenBitmap,
            windowX + 59, windowY + m_rowIndex * 50 + 124,
            97, 17, font::PRIMARY, font::CENTER_JUSTIFIED, -1);
        tinyFont->DrawBoundedString(
            m_playerTypeText, gpWindowManager->screenBitmap,
            windowX + 59, windowY + m_rowIndex * 50 + 145,
            46, 24, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        if (gpGame->IsMultiplayer()) {
            tinyFont->DrawBoundedString(
                m_handicapText, gpWindowManager->screenBitmap,
                windowX + 107, windowY + m_rowIndex * 50 + 145,
                50, 24, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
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
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

        if (m_heroPortrait) {
            m_heroPortrait->Draw(0, 0, m_heroPortrait->GetWidth(), m_heroPortrait->GetHeight(),
                               gpWindowManager->screenBitmap,
                               windowX + 249,
                               windowY + m_rowIndex * 50 + 124, false);
        }
        if (m_startingHero) {
            tinyFont->DrawBoundedString(
                m_startingHero->name, gpWindowManager->screenBitmap,
                windowX + 237, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        } else {
            tinyFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_SETUP_NONE], gpWindowManager->screenBitmap,
                windowX + 237, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }

        int bonusFrame = 10;
        switch (m_startingBonus) {
        case NEW_MAP_BONUS_ARTIFACT:
            bonusFrame = 9;
            break;
        case NEW_MAP_BONUS_GOLD:
            bonusFrame = 8;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (m_townType == eTownConflux)
                bonusFrame = eTownInferno;
            else
                bonusFrame = m_townType;
            break;
        case NEW_MAP_BONUS_RANDOM:
            bonusFrame = 10;
            break;
        case NEW_MAP_BONUS_NONE:
            bonusFrame = 10;
            break;
        }
        m_bonusSprite->Draw(0, bonusFrame, 0, 0,
                          m_bonusSprite->GetWidth(), m_bonusSprite->GetHeight(),
                          gpWindowManager->screenBitmap,
                          windowX + 325, windowY + m_rowIndex * 50 + 124,
                          false, true);

        // Retail bug: if a row reaches Draw with NEW_MAP_BONUS_NONE,
        // it reads AGRText[4] from a table with only three entries.
        // Setup normally replaces this constructor default.
        //
        // Evidence: 0x56969a handles only the random bonus separately.
        // The lookup at 0x5696e7 uses the original index. Android gives
        // AGRText a size of 12 bytes.
        if (m_startingBonus == NEW_MAP_BONUS_RANDOM) {
            tinyFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_SETUP_RANDOM], gpWindowManager->screenBitmap,
                windowX + 313, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        } else {
            tinyFont->DrawBoundedString(
                AGRText[m_startingBonus], gpWindowManager->screenBitmap,
                windowX + 313, windowY + m_rowIndex * 50 + 156,
                71, 16, font::WHITE,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }
    }

    virtual int Main(message& msg) { return widget::Main(msg); }
    virtual void zBufferDraw(unsigned short*, int) const {}

    VA(0x00569770, 0x55)
    MAC_ADDRESS(0x160d6c, 0x7c)
    OD_ADDRESS(0x658a60, 0x69)
    virtual ~CAdvancedOption()
    {
        if (m_heroPortrait)
            ResourceManager::Dispose(m_heroPortrait);
    }
};
SIZE(CAdvancedOption, 0x60);

VA_COMPGEN(0x00569740, 0x21, SCALAR_DELETING_DTOR,
           CAdvancedOption)

// Reuse the scenario selection artwork, widget IDs and help. The
// backdrop shifts three pixels left and six up within this window.
//
// Evidence: Mac 0x15f4f8 binds Escape to Back. Chinese SoD 0x655d40
// keeps the color letters with tempName, creates the condition text
// buffers at first use and reuses a single pointer for the icons.
VA(0x00567290, 0x2109)
DC_ADDRESS(0x129db4, 0xcbc)
MAC_ADDRESS(0x15ddc0, 0x2640)
DC_LOC(258, 216)
CScenarioInfoDlg::CScenarioInfoDlg()
    : CAdvPopup((SCREEN_WIDTH - 763) / 2,
                (SCREEN_HEIGHT - 585) / 2, 763, 585,
                SAVEBACK)
{
    int i;
    char tempName[256];
    const char* colorChars = "rbygopts";
    font::TColor headerColor = font::PRIMARY_HIGHLIGHT;

    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        393, 0, 370, 585, TSingleSelectionWindow::BACKGROUND_ID,
        "GSelPop1.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        0, 0, 557, 585, TSingleSelectionWindow::ADVANCED_BACKGROUND_ID,
        "AdvOptBk.pcx", widget::BITMAP_BORDER));

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY]);
    Widgets.push_back(new textWidget(
        411, 429, 334, 19, gText, "smalfont.fnt",
        headerColor, TSingleSelectionWindow::MAP_DIFFICULTY_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_RATING]);
    Widgets.push_back(new textWidget(
        662, 429, 84, 19, gText, "smalfont.fnt",
        headerColor, TSingleSelectionWindow::RATING_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        411, 429, 90, 19, (*GameText)[GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::MAP_SIZE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        419, 21, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_NAME_LABEL], "smalfont.fnt",
        headerColor, 100, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        419, 131, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::SCENARIO_DESC_ID,
        font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        419, 282, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL], "smalfont.fnt",
        headerColor, 100, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        419, 338, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL], "smalfont.fnt",
        headerColor, 100, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    iconWidget* mapSizeIcon = new iconWidget(
        711, 22, 29, 23, TSingleSelectionWindow::WHICHMAP_ID,
        "scnrmpsz.def", 0, 0, false, 0,
        widget::ICON_WIDGET);
    Widgets.push_back(mapSizeIcon);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(
        411, 397, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(
        576, 397, 58, 23, gText, "smalfont.fnt", font::WHITE,
        TSingleSelectionWindow::ENEMY_TEXT_ID,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    NewSMapHeader& mapHeader = gpGame->sMapHeader;
    // Evidence: Dreamcast records vc and lc as pointers before the
    // map name. Complete 0x56785c computes both addresses from gpGame.
    // Using mapHeader instead delays those calculations.
    VictoryConditionStruct* vc = &gpGame->sMapHeader.m_victoryCondition;
    LossConditionStruct* lc = &gpGame->sMapHeader.m_lossCondition;

    Widgets.push_back(new textWidget(
        419, 39, 324, 30, mapHeader.Name.c_str(),
        "bigfont.fnt", font::HEADING_HIGHLIGHT, 100,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new type_text_scroller(
        mapHeader.Description.c_str(), 419, 149, 319, 115,
        "smalfont.fnt", font::WHITE, slider::BLUE));

    Widgets.push_back(new textWidget(
        411, 448, 89, 48,
        cDifficulty[mapHeader.iDifficulty], "smalfont.fnt",
        font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    char sTemp[256];
    sprintf(sTemp, "%d%%",
            difficultyRating[gpGame->sSetup.difficulty]);
    Widgets.push_back(new textWidget(
        663, 448, 83, 48, sTemp, "smalfont.fnt", font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    char VictoryText[1024];
    char LossText[1024];
    gpGame->GetVictoryConditionText(VictoryText);
    gpGame->GetLossConditionText(LossText);
    Widgets.push_back(new textWidget(
        453, 299, 288, 32, VictoryText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        453, 358, 288, 32, LossText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    for (i = 0; i < kNumPlayers; ++i) {
        Widgets.push_back(new iconWidget(
            457 + i * 15, 399, 15, 20,
            TSingleSelectionWindow::ALLY_FLAG1_ID + i, "itgflags.def",
            0, 0, false, 0, widget::ICON_WIDGET));
        Widgets.push_back(new iconWidget(
            637 + i * 15, 399, 15, 20,
            TSingleSelectionWindow::ENEMY_FLAG1_ID + i, "itgflags.def",
            0, 0, false, 0, widget::ICON_WIDGET));
    }

    Widgets.push_back(new CHotspotWidget(
        453, 396, 310, 25, TSingleSelectionWindow::FLAG_RCLICK_ID));
    Widgets.push_back(new textWidget(
        55, 84, 104, 36, (*GameText)[GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::PLAYER_HANDICAP_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    int townHeadingId = TSingleSelectionWindow::STARTING_TOWN_HEADER_ID;
    if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        townHeadingId = TSingleSelectionWindow::STARTING_TOWN_HEADER_W_CONFLUX_ID;
    Widgets.push_back(new textWidget(
        160, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_TOWN_HEADER], "smalfont.fnt",
        headerColor, townHeadingId,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        236, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_HERO_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::STARTING_HERO_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        312, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_BONUS_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::STARTING_BONUS_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        55, 528, 334, 20, (*GameText)[GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER], "smalfont.fnt",
        headerColor, TSingleSelectionWindow::TURN_DURATION_HEADER_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new button(
        581, 529, 166, 40, TSingleSelectionWindow::BACK_ID, "scnrback.def",
        0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));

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
        55, 551, 194, 16, TSingleSelectionWindow::SLIDER_DURATION_ID,
        11, NULL, slider::BLUE, 0, false);
    durationSlider->SetState(gpGame->sSetup.turnDuration);
    Widgets.push_back(durationSlider);

    Widgets.push_back(new textWidget(
        55, 18, 334, 59, (*GameText)[GENERAL_TEXT_SCENARIO_INFORMATION], "bigfont.fnt",
        font::HEADING_HIGHLIGHT, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        253, 550, 134, 18, TurnDurations[gpGame->sSetup.turnDuration],
        "smalfont.fnt", font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    // Skip inactive slots without leaving gaps. The display row sets
    // the vertical position. The ID keeps the player index so that
    // right-clicking a hero can find the matching portrait.
    int rowPosition = 0;
    for (i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        int playerType;
        // Evidence: Chinese SoD 0x6571ee sets the computer label or
        // skips the slot. Extra braces on these two arms change
        // inlining in the third difficulty button.
        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman) {
            if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
                playerType = 0;
            else
                playerType = 1;
        } else if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
            playerType = 2;
        else
            continue;

        // Evidence: Mac 0x15f96c initializes the pointer before the
        // outer check and retains GetHero's own test at 0x15f980.
        CAdvancedOption* row;
        THeroID startingHeroId = gpGame->sSetup.startingHero[i];
        hero* startingHero = NULL;
        // Dead in retail (never read; SoD 3.1 /Od 0x657222, unconfirmed in Complete):
        // The player row keeps a second copy of the selected hero id.
        THeroID selectedHeroId = startingHeroId;
        if (startingHeroId != eHeroNone)
            startingHero = gpGame->GetHero(startingHeroId);
        row = new CAdvancedOption(
            TownPix, i + CAdvancedOption::FIRST_ID);
        row->Setup(rowPosition, gpGame->player[i].cName,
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
        417, 302, 32, 24, -1, "scnrvict.def", 0, 0, false, 0,
        widget::ICON_WIDGET);
    if (vc->Type >= 0)
        conditionIcon->SetIconFrame(vc->Type);
    else
        conditionIcon->SetIconFrame(kNumVictoryConditionTypes);
    Widgets.push_back(conditionIcon);

    conditionIcon = new iconWidget(
        417, 359, 32, 24, -1, "scnrloss.def", 0, 0, false, 0,
        widget::ICON_WIDGET);
    if (lc->Type >= 0)
        conditionIcon->SetIconFrame(lc->Type);
    else
        conditionIcon->SetIconFrame(kNumLossConditionTypes);
    Widgets.push_back(conditionIcon);

    Widgets.push_back(new button(
        503, 450, 30, 46, TSingleSelectionWindow::EASY_ID,
        "gspbut3.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        535, 450, 30, 46, TSingleSelectionWindow::NORMAL_ID,
        "gspbut4.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        567, 450, 30, 46, TSingleSelectionWindow::HARD_ID,
        "gspbut5.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        599, 450, 30, 46, TSingleSelectionWindow::EXPERT_ID,
        "gspbut6.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        631, 450, 30, 46, TSingleSelectionWindow::IMPOSSIBLE_ID,
        "gspbut7.def", 0, 1, false, 0, widget::BUTTON));

    AddWidgetsToMessageStream();
    UpdateAllyEnemyFlags();

    int mapSizeFrame = 0;
    switch (gpGame->sMapHeader.Size) {
    case MAP_DIMENSION_SMALL:       mapSizeFrame = 0; break;
    case MAP_DIMENSION_MEDIUM:      mapSizeFrame = 1; break;
    case MAP_DIMENSION_LARGE:       mapSizeFrame = 2; break;
    case MAP_DIMENSION_EXTRA_LARGE: mapSizeFrame = 3; break;
    default:  mapSizeFrame = 4; break;
    }
    mapSizeIcon->SetIconFrame(mapSizeFrame);

    SetDifficultyHiLite();
    SetHelpText(gSingleSelectionHelp + 4,
                TSingleSelectionWindow::HELP_START + 4,
                TSingleSelectionWindow::HELP_END + 1, false);
    // The scenario screen displays the turn limit but cannot change it.
    durationSlider->enable(false);
    heroSpecificAbility = ResourceManager::GetSprite("un44.def");
}

VA_COMPGEN(0x005697d0, 0x21, SCALAR_DELETING_DTOR, CScenarioInfoDlg)

VA(0x00569800, 0x98)
DC_ADDRESS(0x12aa70, 0x8e)
MAC_ADDRESS(0x160400, 0x114)
OD_ADDRESS(0x658b40, 0xe2)
DC_LOC(477, 12)
CScenarioInfoDlg::~CScenarioInfoDlg()
{
    ResourceManager::Dispose(VictoryIcon);
    ResourceManager::Dispose(LossIcon);
    ResourceManager::Dispose(TownPix);
    ResourceManager::Dispose(bonusSprite);
    ResourceManager::Dispose(heroSpecificAbility);

    for (int i = 0; i < kNumPlayers; ++i) {
        ResourceManager::Dispose(Panels[i]);
        ResourceManager::Dispose(Flags[i]);
    }
}

VA(0x005698a0, 0x1E)
DC_ADDRESS(0x12ab00, 0x20)
MAC_ADDRESS(0x160514, 0x34)
OD_ADDRESS(0x658c60, 0x3c)
DC_LOC(493, 11)
int CScenarioInfoDlg::OnWidgetDeselect(int id, bool& bExitFlag)
{
    switch (id) {
    case TSingleSelectionWindow::BACK_ID:
        bExitFlag = true;
        break;
    }
    return CHeroWindowEx::OnWidgetDeselect(id, bExitFlag);
}

VA(0x005698c0, 0xF2)
DC_ADDRESS(0x12ab20, 0x108)
MAC_ADDRESS(0x160548, 0x158)
OD_ADDRESS(0x658cb0, 0x125)
DC_LOC(508, 27)
void CScenarioInfoDlg::UpdateAllyEnemyFlags()
{
    int nextEnemy = 0;
    int nextAlly = 0;
    int localPlayer = gpGame->GetLocalPlayerGamePos();

    for (int i = 0; i < kNumPlayers; ++i) {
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
//
// Evidence: SoD 0x658e20 destroys each dialog before the case
// returns. The test at 0x658eed branches to the town dialog for
// a known alignment and otherwise jumps over the entire block.
VA(0x005699C0, 0x320)
DC_ADDRESS(0x12ac28, 0x368)
MAC_ADDRESS(0x1606a0, 0x390)
DC_LOC(538, 120)
bool CScenarioInfoDlg::ProcessRightSelect(int id)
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
        int playerPosition = id - TSingleSelectionWindow::TOWN_ID_1;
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
        int playerPosition = id - TSingleSelectionWindow::FACE_ID_1;
        THeroID heroId = gpGame->sSetup.startingHero[playerPosition];
        if (heroId != eHeroNone) {
            CAdvancedOption* row =
                static_cast<CAdvancedOption*>(GetWidget(
                    playerPosition + CAdvancedOption::FIRST_ID));
            hero* startingHero = gpGame->GetHero(heroId);
            CHeroDlg dlg(false);
            dlg.CreateWin(row->m_heroPortrait, startingHero->name,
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
        int playerPosition = id - TSingleSelectionWindow::BONUS_ID_1;
        int frame = 9;
        const char* title =
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");
        const char* botTitle =
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");
        const char* description =
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");

        switch (gpGame->sSetup.startingBonus[playerPosition]) {
        case NEW_MAP_BONUS_ARTIFACT:
            frame = 9;
            title = (*GameText)[GENERAL_TEXT_ARTIFACT_BONUS];
            description = (*GameText)[GENERAL_TEXT_STARTING_ARTIFACT_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_GOLD:
            frame = 8;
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
            frame = 10;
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
DC_ADDRESS(0x12af90, 0x74)
MAC_ADDRESS(0x160be0, 0xc4)
DC_LOC(661, 16)
void CScenarioInfoDlg::SetDifficultyHiLite()
{
    message msg;

    for (int i = TSingleSelectionWindow::EASY_ID;
         i <= TSingleSelectionWindow::IMPOSSIBLE_ID; ++i) {
        GetWidget(i)->enable(false);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.codeY = gpGame->sSetup.difficulty + TSingleSelectionWindow::EASY_ID;
    msg.extra = widget::WIDGET_HIGHLIGHTED;
    BroadcastMessage(msg);
}
