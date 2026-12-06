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
#include "widget.h"
#include "window.h"
#include "winmgr.h"

class CAdvancedOption : public widget {
public:
    Bitmap816* m_panel;
    Bitmap816* m_flag;
    CSprite* m_townSprite;
    int m_townType;
    const char* m_playerName;
    const char* m_handicapText;
    const char* m_playerTypeText;
    int m_playerPosition;
    int m_startingBonus;
    CSprite* m_bonusSprite;
    Bitmap816* m_heroPortrait;          // owned
    hero* m_startingHero;

    CAdvancedOption(CSprite* town, int widgetId)
    {
        m_townSprite = town;
        m_townType = 0;
        m_panel = NULL;
        m_flag = NULL;
        m_playerName = NULL;
        m_handicapText = NULL;
        m_playerTypeText = NULL;
        m_playerPosition = 0;
        m_bonusSprite = NULL;
        m_heroPortrait = NULL;
        m_startingBonus = 4;
        m_startingHero = NULL;
        id = widgetId;
    }

    // The following portrait branch reads the stored hero.
    void setPlayerInfo(int playerPosition, const char* playerName,
                       const char* handicapText, const char* playerTypeText,
                       Bitmap816* panel, Bitmap816* flag, int townType,
                       CSprite* bonusSprite, int startingBonus, hero* startingHero)
    {
        m_playerPosition = playerPosition;
        m_playerName = playerName;
        m_handicapText = handicapText;
        m_playerTypeText = playerTypeText;
        m_panel = panel;
        m_flag = flag;
        m_townType = townType;
        m_startingBonus = startingBonus;
        m_bonusSprite = bonusSprite;
        m_startingHero = startingHero;
        m_heroPortrait = ResourceManager::GetBitmap816(m_startingHero
            ? akHeroTraits[m_startingHero->portrait].m_small_portrait_name
            : "hpsrand6.pcx");
    }

    virtual ~CAdvancedOption();
    virtual int Main(message& msg) { return widget::Main(msg); }
    virtual void zBufferDraw(unsigned short*, int) const {}
    virtual void Draw() const;
};

CScenarioInfoDlg::CScenarioInfoDlg()
    : CAdvPopup((WINDOW_SCREEN_WIDTH - 763) / 2,
                (WINDOW_SCREEN_HEIGHT - 585) / 2, 763, 585,
                SAVEBACK)
{
    // Exact.
    char sTemp[256];
    char LossText[1024];
    char tempName[256];
    char VictoryText[1024];

    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        393, 0, 370, 585, 100, "GSelPop1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        0, 0, 557, 585, 102, "AdvOptBk.pcx", 0x800));

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY]);
    Widgets.push_back(new textWidget(
        411, 429, 334, 19, gText, "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 132,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_RATING));
    Widgets.push_back(new textWidget(
        662, 429, 84, 19, gText, "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 133,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        411, 429, 90, 19, GameText->GetText(GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 134,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 21, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_NAME_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 131, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 105, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 282, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 338, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));

    iconWidget* mapSizeIcon = new iconWidget(
        711, 22, 29, 23, 189, "scnrmpsz.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(mapSizeIcon);

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ALLIES));
    Widgets.push_back(new textWidget(
        411, 397, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8));
    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ENEMIES));
    Widgets.push_back(new textWidget(
        576, 397, 58, 23, gText, "smalfont.fnt", font::WHITE, 386,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8));

    NewSMapHeader& mapHeader = gpGame->sMapHeader;
    VictoryConditionStruct* vc = &gpGame->sMapHeader.m_victoryCondition;
    LossConditionStruct* lc = &gpGame->sMapHeader.m_lossCondition;

    Widgets.push_back(new textWidget(
        419, 39, 324, 30, mapHeader.Name.c_str(),
        "bigfont.fnt", font::HEADING_HIGHLIGHT, 100,
        font::LEFT_JUSTIFIED, 0, 8));
    Widgets.push_back(new CScrollTextWidget(
        mapHeader.Description.c_str(), 419, 149, 319, 115,
        "smalfont.fnt", font::WHITE, slider::BLUE));

    Widgets.push_back(new textWidget(
        411, 448, 89, 48,
        cDifficulty[mapHeader.iDifficulty], "smalfont.fnt",
        font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(sTemp, "%d%%",
            difficultyRating[gpGame->sSetup.difficulty]);
    Widgets.push_back(new textWidget(
        663, 448, 83, 48, sTemp, "smalfont.fnt", font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    gpGame->GetVictoryConditionText(VictoryText);
    gpGame->GetLossConditionText(LossText);
    Widgets.push_back(new textWidget(
        453, 299, 288, 32, VictoryText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        453, 358, 288, 32, LossText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    int i;
    for (i = 0; i < kNumPlayers; ++i) {
        Widgets.push_back(new iconWidget(
            457 + i * 15, 399, 15, 20, 112 + i, "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        Widgets.push_back(new iconWidget(
            637 + i * 15, 399, 15, 20, 120 + i, "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    Widgets.push_back(new CHotspotWidget(453, 396, 310, 25, 387));
    Widgets.push_back(new textWidget(
        55, 84, 104, 36, GameText->GetText(GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 339,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    int gameTypeId = 341;
    if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        gameTypeId = 342;
    Widgets.push_back(new textWidget(
        160, 84, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_TOWN_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, gameTypeId,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        236, 84, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_HERO_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 343,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        312, 84, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_BONUS_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 344,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        55, 528, 334, 20, GameText->GetText(GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 340,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new button(
        581, 529, 166, 40, SCENARIO_INFO_ACCEPT_ID, "scnrback.def",
        0, 1, false, 1, 2));

    VictoryIcon = ResourceManager::GetSprite("scnrvict.def");
    LossIcon = ResourceManager::GetSprite("scnrloss.def");
    TownPix = ResourceManager::GetSprite("itpa.def");
    bonusSprite = ResourceManager::GetSprite("ScnrStar.def");

    const char* colorChars = "rbygopts";
    for (i = 0; i < kNumPlayers; ++i) {
        sprintf(tempName, "adop%cpnl.pcx", colorChars[i]);
        Panels[i] = ResourceManager::GetBitmap816(tempName);
        sprintf(tempName, "adopflg%c.pcx", colorChars[i]);
        Flags[i] = ResourceManager::GetBitmap816(tempName);
    }

    slider* durationSlider = new slider(
        55, 551, 194, 16, 338, 11, NULL, slider::BLUE, 0, false);
    durationSlider->SetState(gpGame->sSetup.turnDuration);
    Widgets.push_back(durationSlider);

    Widgets.push_back(new textWidget(
        55, 18, 334, 59, GameText->GetText(GENERAL_TEXT_SCENARIO_INFORMATION), "bigfont.fnt",
        font::HEADING_HIGHLIGHT, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        253, 550, 134, 18, TurnDurations[gpGame->sSetup.turnDuration],
        "smalfont.fnt", font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    int rowPosition = 0;
    for (i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        int playerType;
        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman)
            playerType =
                gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer
                    ? 0 : 1;
        else if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
            playerType = 2;
        else
            continue;

        hero* startingHero = NULL;
        int startingHeroId = gpGame->sSetup.startingHero[i];
        if (startingHeroId != -1)
            startingHero = gpGame->GetHero(startingHeroId);
        CAdvancedOption* row = new CAdvancedOption(
            TownPix, i + SCENARIO_INFO_PLAYER_ROW_FIRST_ID);
        row->setPlayerInfo(rowPosition, gpGame->player[i].cName,
            HandiText[gpGame->sSetup.handicap[i]], HumanCPU[playerType],
            Panels[i], Flags[i], gpGame->sSetup.alignment[i],
            bonusSprite, gpGame->sSetup.startingBonus[i], startingHero);
        Widgets.push_back(row);

        int rowY = 124 + rowPosition * 50;
        Widgets.push_back(new CHotspotWidget(173, rowY, 48, 32, 370 + i));
        Widgets.push_back(new CHotspotWidget(249, rowY, 48, 32, 362 + i));
        Widgets.push_back(new CHotspotWidget(325, rowY, 48, 32, 378 + i));
        ++rowPosition;
    }

    iconWidget* victory = new iconWidget(
        417, 302, 32, 24, -1, "scnrvict.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    if (vc->Type >= 0)
        victory->SetIconFrame(vc->Type);
    else
        victory->SetIconFrame(11);
    Widgets.push_back(victory);

    iconWidget* loss = new iconWidget(
        417, 359, 32, 24, -1, "scnrloss.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    if (lc->Type >= 0)
        loss->SetIconFrame(lc->Type);
    else
        loss->SetIconFrame(3);
    Widgets.push_back(loss);

    Widgets.push_back(new button(
        503, 450, 30, 46, 107, "gspbut3.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        535, 450, 30, 46, 108, "gspbut4.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        567, 450, 30, 46, 109, "gspbut5.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        599, 450, 30, 46, 110, "gspbut6.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        631, 450, 30, 46, 111, "gspbut7.def", 0, 1, false, 0, 2));

    AddWidgetsToMessageStream();
    UpdateAllyEnemyFlags();

    int mapSizeFrame;
    switch (gpGame->sMapHeader.Size) {
    case MAP_DIMENSION_SMALL:       mapSizeFrame = 0; break;
    case MAP_DIMENSION_MEDIUM:      mapSizeFrame = 1; break;
    case MAP_DIMENSION_LARGE:       mapSizeFrame = 2; break;
    case MAP_DIMENSION_EXTRA_LARGE: mapSizeFrame = 3; break;
    default:  mapSizeFrame = 4; break;
    }
    mapSizeIcon->SetIconFrame(mapSizeFrame);

    SetDifficultyHiLite();
    SetHelpText(gSingleSelectionHelp + 4, 104, 345, false);
    durationSlider->enable(false);
    heroSpecificAbility = ResourceManager::GetSprite("un44.def");
}

// The player name uses smallFont and every later label tinyFont.
void CAdvancedOption::Draw() const
{
    int windowX = parentWindow->x;
    int windowY = parentWindow->y;

    m_panel->Draw(0, 0, m_panel->GetWidth(), m_panel->GetHeight(),
                gpWindowManager->screenBitmap,
                windowX + 54, windowY + m_playerPosition * 50 + 122, true);
    m_flag->Draw(0, 0, m_flag->GetWidth(), m_flag->GetHeight(),
               gpWindowManager->screenBitmap,
               windowX + 11, windowY + m_playerPosition * 50 + 124, true);

    smallFont->DrawBoundedString(
        m_playerName, gpWindowManager->screenBitmap,
        windowX + 59, windowY + m_playerPosition * 50 + 124,
        97, 17, font::PRIMARY, font::CENTER_JUSTIFIED, -1);
    tinyFont->DrawBoundedString(
        m_playerTypeText, gpWindowManager->screenBitmap,
        windowX + 59, windowY + m_playerPosition * 50 + 145,
        46, 24, font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    if (gpGame->IsMultiplayer()) {
        tinyFont->DrawBoundedString(
            m_handicapText, gpWindowManager->screenBitmap,
            windowX + 107, windowY + m_playerPosition * 50 + 145,
            50, 24, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }

    m_townSprite->Draw(0, m_townType * 2 + 2, 0, 0,
                     m_townSprite->GetWidth(), m_townSprite->GetHeight(),
                     gpWindowManager->screenBitmap,
                     windowX + 173, windowY + m_playerPosition * 50 + 124,
                     false, true);
    tinyFont->DrawBoundedString(
        gTownTypeNames[m_townType + 1], gpWindowManager->screenBitmap,
        windowX + 161, windowY + m_playerPosition * 50 + 156,
        71, 16, font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

    if (m_heroPortrait) {
        m_heroPortrait->Draw(0, 0, m_heroPortrait->GetWidth(), m_heroPortrait->GetHeight(),
                           gpWindowManager->screenBitmap,
                           windowX + 249,
                           windowY + m_playerPosition * 50 + 124, false);
    }
    if (m_startingHero) {
        tinyFont->DrawBoundedString(
            m_startingHero->name, gpWindowManager->screenBitmap,
            windowX + 237, windowY + m_playerPosition * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    } else {
        tinyFont->DrawBoundedString(
            GameText->GetText(GENERAL_TEXT_NO_HERO), gpWindowManager->screenBitmap,
            windowX + 237, windowY + m_playerPosition * 50 + 156,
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
        bonusFrame = m_townType == TOWN_CONFLUX ? 3 : m_townType;
        break;
    case NEW_MAP_BONUS_RANDOM:
    case NEW_MAP_BONUS_NONE:
        bonusFrame = 10;
        break;
    }
    m_bonusSprite->Draw(0, bonusFrame, 0, 0,
                      m_bonusSprite->GetWidth(), m_bonusSprite->GetHeight(),
                      gpWindowManager->screenBitmap,
                      windowX + 325, windowY + m_playerPosition * 50 + 124,
                      false, true);

    if (m_startingBonus == NEW_MAP_BONUS_RANDOM) {
        tinyFont->DrawBoundedString(
            GameText->GetText(GENERAL_TEXT_RANDOM_HERO), gpWindowManager->screenBitmap,
            windowX + 313, windowY + m_playerPosition * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    } else {
        tinyFont->DrawBoundedString(
            AGRText[m_startingBonus], gpWindowManager->screenBitmap,
            windowX + 313, windowY + m_playerPosition * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }
}

CAdvancedOption::~CAdvancedOption()
{
    if (m_heroPortrait)
        m_heroPortrait->dispose();
}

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

int CScenarioInfoDlg::OnWidgetDeselect(int id, bool& bExitFlag)
{
    if (id == SCENARIO_INFO_ACCEPT_ID)
        bExitFlag = true;
    return CHeroWindowEx::OnWidgetDeselect(id, bExitFlag);
}

void CScenarioInfoDlg::UpdateAllyEnemyFlags()
{
    int localPlayer = gpGame->GetLocalPlayerGamePos();
    widget* flag;
    int i = 0;
    int nextEnemy = SCENARIO_INFO_ENEMY_FIRST_ID;
    int nextAlly = SCENARIO_INFO_ALLY_FIRST_ID;

    for (; i < kNumPlayers; ++i) {
        flag = GetWidget(i + SCENARIO_INFO_ENEMY_FIRST_ID);
        flag->hide();
        flag = GetWidget(i + SCENARIO_INFO_ALLY_FIRST_ID);
        flag->hide();

        if (gpGame->sSetup.playerPos[i] >= 0) {
            if (gpGame->OnSameTeam(i, localPlayer)) {
                flag = GetWidget(nextAlly);
                flag->show();
                GetWidget(nextAlly)->send_message(
                    widget::WIDGET_SET_ICON_FRAME, i);
                ++nextAlly;
            } else {
                flag = GetWidget(nextEnemy);
                flag->show();
                GetWidget(nextEnemy)->send_message(
                    widget::WIDGET_SET_ICON_FRAME, i);
                ++nextEnemy;
            }
        }
    }
}

void CScenarioInfoDlg::SetDifficultyHiLite()
{
    message msg;

    for (int i = 107; i <= 111; ++i)
        GetWidget(i)->enable(false);

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.codeY = gpGame->sSetup.difficulty + 107;
    msg.extra = widget::WIDGET_HIGHLIGHTED;
    BroadcastMessage(msg);
}

bool CScenarioInfoDlg::ProcessRightSelect(int id)
{
    switch (id) {
    case SCENARIO_INFO_TEAM_ID: {
        CTeamAlignmentDlg dlg(false);
        dlg.CreateWin();
        dlg.DoModal(false);
        return true;
    }

    case SCENARIO_INFO_TOWN_FIRST_ID:
    case SCENARIO_INFO_TOWN_FIRST_ID + 1:
    case SCENARIO_INFO_TOWN_FIRST_ID + 2:
    case SCENARIO_INFO_TOWN_FIRST_ID + 3:
    case SCENARIO_INFO_TOWN_FIRST_ID + 4:
    case SCENARIO_INFO_TOWN_FIRST_ID + 5:
    case SCENARIO_INFO_TOWN_FIRST_ID + 6:
    case SCENARIO_INFO_TOWN_FIRST_ID + 7: {
        int townType =
            gpGame->sSetup.alignment[id - SCENARIO_INFO_TOWN_FIRST_ID];
        if (townType != -1) {
            CTownDlg dlg(false);
            dlg.CreateWin(
                TownPix, townType * 2 + 2,
                static_cast<TTownType>(townType));
            dlg.DoModal(false);
        }
        return true;
    }

    case SCENARIO_INFO_HERO_FIRST_ID:
    case SCENARIO_INFO_HERO_FIRST_ID + 1:
    case SCENARIO_INFO_HERO_FIRST_ID + 2:
    case SCENARIO_INFO_HERO_FIRST_ID + 3:
    case SCENARIO_INFO_HERO_FIRST_ID + 4:
    case SCENARIO_INFO_HERO_FIRST_ID + 5:
    case SCENARIO_INFO_HERO_FIRST_ID + 6:
    case SCENARIO_INFO_HERO_FIRST_ID + 7: {
        int playerPosition = id - SCENARIO_INFO_HERO_FIRST_ID;
        int heroId = gpGame->sSetup.startingHero[playerPosition];
        if (heroId != -1) {
            CAdvancedOption* row =
                static_cast<CAdvancedOption*>(GetWidget(
                    playerPosition + SCENARIO_INFO_PLAYER_ROW_FIRST_ID));
            hero* startingHero = gpGame->GetHero(heroId);
            CHeroDlg dlg(false);
            dlg.CreateWin(row->m_heroPortrait, startingHero->name,
                          heroSpecificAbility, heroId,
                          startingHero->GetSpecificAbilityTextShort(),
                          startingHero->getClassName());
            dlg.DoModal(false);
        }
        return true;
    }

    case SCENARIO_INFO_BONUS_FIRST_ID:
    case SCENARIO_INFO_BONUS_FIRST_ID + 1:
    case SCENARIO_INFO_BONUS_FIRST_ID + 2:
    case SCENARIO_INFO_BONUS_FIRST_ID + 3:
    case SCENARIO_INFO_BONUS_FIRST_ID + 4:
    case SCENARIO_INFO_BONUS_FIRST_ID + 5:
    case SCENARIO_INFO_BONUS_FIRST_ID + 6:
    case SCENARIO_INFO_BONUS_FIRST_ID + 7: {
        int playerPosition = id - SCENARIO_INFO_BONUS_FIRST_ID;
        CBonusDlg dlg(false);
        int frame = 9;
        const char* title =
            "";
        const char* botTitle =
            "";
        const char* description =
            "";

        switch (gpGame->sSetup.startingBonus[playerPosition]) {
        case NEW_MAP_BONUS_ARTIFACT:
            frame = 9;
            title = GameText->GetText(GENERAL_TEXT_ARTIFACT_BONUS);
            description = GameText->GetText(GENERAL_TEXT_STARTING_ARTIFACT_DESCRIPTION);
            break;
        case NEW_MAP_BONUS_GOLD:
            frame = 8;
            botTitle = GameText->GetText(GENERAL_TEXT_STARTING_GOLD_RANGE);
            title = GameText->GetText(GENERAL_TEXT_GOLD_BONUS);
            description = GameText->GetText(GENERAL_TEXT_STARTING_GOLD_DESCRIPTION);
            break;
        case NEW_MAP_BONUS_RESOURCE:
            // Conflux shares Inferno's icon frame exactly as it shares
            // Inferno's text row in GetResourceBonusCaption.
            frame = TOWN_INFERNO;
            if (gpGame->sSetup.alignment[playerPosition] != TOWN_CONFLUX)
                frame = gpGame->sSetup.alignment[playerPosition];
            title = GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS);
            botTitle = GetResourceBonusCaption(
                gpGame->sSetup.alignment[playerPosition]);
            description = GetResourceBonusDescription(
                gpGame->sSetup.alignment[playerPosition]);
            break;
        case NEW_MAP_BONUS_RANDOM:
            frame = 10;
            title = GameText->GetText(GENERAL_TEXT_RANDOM_BONUS);
            description = GameText->GetText(GENERAL_TEXT_STARTING_RANDOM_BONUS_DESCRIPTION);
            break;
        }

        dlg.CreateWin(title, bonusSprite, frame, botTitle, description);
        dlg.DoModal(false);
        return true;
    }
    }

    return CHeroWindowEx::ProcessRightSelect(id);
}
