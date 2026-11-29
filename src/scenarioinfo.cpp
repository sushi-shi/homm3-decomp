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
#include "widget.h"
#include "window.h"
#include "winmgr.h"

// Complete adds this compact row renderer to the scenario-info dialog. It
// has no Dreamcast counterpart, so the class name is role-derived; its base,
// complete 0x60-byte layout, vtable shape, and owned portrait are retail
// facts from 0x5680fd..0x56822c and 0x5693a0..0x5697c4. The class is
// private to this dialog module; no original header location is established.
class CScenarioPlayerInfoWidget : public widget {
public:
    Bitmap816* m_panel;                 // +0x30
    Bitmap816* m_flag;                  // +0x34
    CSprite* m_townSprite;              // +0x38
    int m_townType;                     // +0x3c
    const char* m_playerName;           // +0x40
    const char* m_handicapText;         // +0x44
    const char* m_playerTypeText;       // +0x48
    int m_playerPosition;               // +0x4c
    int m_startingBonus;                // +0x50
    CSprite* m_bonusSprite;             // +0x54
    Bitmap816* m_heroPortrait;          // +0x58, owned
    hero* m_startingHero;               // +0x5c

    // Retail's inlined constructor ends with `mov word ptr [edi+0x10], dx`
    // (0x568160) - the widget id, `390 + playerPosition`, which is exactly
    // the row ProcessRightSelect fetches back with GetWidget to reach
    // heroPortrait.  The store sits INSIDE the new-expression's
    // allocation-succeeded arm, so it is the constructor's, not the caller's.
    // Retail stores the vtable before town (+0x38), so town is a body
    // assignment; a mem-initializer stores it ahead of the vptr.
    CScenarioPlayerInfoWidget(CSprite* town, int widgetId)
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
        m_id = widgetId;
    }

    // Windows 0x568168..0x568221 and Mac 0x15fa04..0x15fa84 capture all
    // arguments before storing position/name/handicap/type/panel/flag/town/
    // bonus/sprite/hero. The following portrait branch reads the stored hero.
    // This inferred setter restores the Windows 0xa78 frame and argument
    // homes; direct caller assignments miss that capture boundary. Original
    // method name and parameter spellings are unknown; both builds inline it.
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
        // Retail +0xf72..+0xf91 selects the name into one GetBitmap816 call.
        m_heroPortrait = ResourceManager::GetBitmap816(m_startingHero
            ? akHeroTraits[m_startingHero->m_portrait].m_small_portrait_name
            : "hpsrand6.pcx");
    }

    virtual ~CScenarioPlayerInfoWidget();
    virtual int main(message& msg) { return widget::main(msg); }
    virtual void zBufferDraw(unsigned short*, int) const {}
    virtual void draw() const;
};
SIZE(CScenarioPlayerInfoWidget, 0x60);

// E:\gamedcs\scenarioinfo.cpp:258
// 2026-10-07 trace: retail expands one nested size() in each of the last two
// button push_backs; ours sees depth-4 budgets 10/15 against cost 42, the
// same late-budget class as TAdventureMapWindow's constructor.
VA(0x00567290, 0x2109)
DC_ADDRESS(0x129db4, 0xcbc)
MAC_ADDRESS(0x15ddc0, 0x2640)  // anchor CAdvPopup ctor + GSelPop1.pcx + DC source shape
CScenarioInfoDlg::CScenarioInfoDlg()
    // DC 258 centers against SCREEN_WIDTH/HEIGHT; retail +0x2f/+0x31
    // pushes y=7 then x=18 for the fixed 800x600 screen.
    : CAdvPopup((WINDOW_SCREEN_WIDTH - 763) / 2,
                (WINDOW_SCREEN_HEIGHT - 585) / 2, 763, 585,
                WINDOW_FLAG_SAVE_BACKGROUND)
{
    // Exact. The last two button appends' nested vector::size expansions
    // are late-budget decisions (trace: caller cb 4346, retail window
    // 4364..4405). Three source facts close them together: the row
    // constructor assigns town in its body (vptr-first store order, 99.56%),
    // the setter selects the portrait name into one call, and the player
    // slot attributes are read through g_game rather than a slot-pointer
    // alias (cb 4359 alone). Each alone is short of 100%. Rejected: staging
    // the difficulty buttons through one reused pointer (DC lines 432..436
    // record one new/construct/push_back statement per button), inlining
    // the hotspot y (flat), and respelling the starting-hero id (98.55%).
    char tempText[256];
    char lossText[1024];
    char tempName[256];
    char victoryText[1024];

    m_widgets.reserve(100);

    m_widgets.push_back(new bitmapBorder(
        393, 0, 370, 585, 100, "GSelPop1.pcx", 0x800));
    m_widgets.push_back(new bitmapBorder(
        0, 0, 557, 585, 102, "AdvOptBk.pcx", 0x800));

    // Dreamcast scenarioinfo.cpp:275 calls TTextResource::operator[].
    sprintf(g_text, "%s:", (*g_generalText)[GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY]);
    m_widgets.push_back(new textWidget(
        411, 429, 334, 19, g_text, "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 132,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(g_text, "%s:", g_generalText->GetText(GENERAL_TEXT_RATING));
    m_widgets.push_back(new textWidget(
        662, 429, 84, 19, g_text, "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 133,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        411, 429, 90, 19, g_generalText->GetText(GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 134,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        419, 21, 278, 18, g_generalText->GetText(GENERAL_TEXT_SCENARIO_NAME_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        419, 131, 278, 18, g_generalText->GetText(GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 105, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        419, 282, 278, 18, g_generalText->GetText(GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        419, 338, 278, 18, g_generalText->GetText(GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));

    iconWidget* mapSizeIcon = new iconWidget(
        711, 22, 29, 23, 189, "scnrmpsz.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    m_widgets.push_back(mapSizeIcon);

    sprintf(g_text, "%s:", g_generalText->GetText(GENERAL_TEXT_ALLIES));
    m_widgets.push_back(new textWidget(
        411, 397, 44, 23, g_text, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8));
    sprintf(g_text, "%s:", g_generalText->GetText(GENERAL_TEXT_ENEMIES));
    m_widgets.push_back(new textWidget(
        576, 397, 58, 23, g_text, "smalfont.fnt", font::WHITE, 386,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8));

    NewSMapHeader& mapHeader = g_game->m_mapHeader;
    // DC locals and lines 299..300 prove pointers, with initialization
    // before the map-name widget. Retail keeps both addresses until icons.
    // Initialize from the game fields independently of the map-header alias:
    // retail +0x5b8..+0x5c9 materializes both addresses here. Deriving them
    // from mapHeader postpones that work and drops 98.2671% to 98.0916%.
    VictoryConditionStruct* vc = &g_game->m_mapHeader.m_victoryCondition;
    LossConditionStruct* lc = &g_game->m_mapHeader.m_lossCondition;

    m_widgets.push_back(new textWidget(
        419, 39, 324, 30, mapHeader.m_mapName.c_str(),
        "bigfont.fnt", font::HEADING_HIGHLIGHT, 100,
        font::LEFT_JUSTIFIED, 0, 8));
    m_widgets.push_back(new CScrollTextWidget(
        mapHeader.m_mapDescription.c_str(), 419, 149, 319, 115,
        "smalfont.fnt", font::WHITE, slider::BLUE));

    // Retail +0x6c0/+0x743 passes justify=5 for the difficulty labels;
    // +0x7c3/+0x822 passes justify=4 for the victory/loss descriptions.
    m_widgets.push_back(new textWidget(
        411, 448, 89, 48,
        g_difficulty[mapHeader.m_difficulty], "smalfont.fnt",
        font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(tempText, "%d%%",
            g_difficultyRatingPercent[g_game->m_setup.m_difficulty]);
    m_widgets.push_back(new textWidget(
        663, 448, 83, 48, tempText, "smalfont.fnt", font::WHITE, 100,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    g_game->getVictoryConditionText(victoryText);
    g_game->getLossConditionText(lossText);
    m_widgets.push_back(new textWidget(
        453, 299, 288, 32, victoryText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        453, 358, 288, 32, lossText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED, 0, 8));

    int i;
    for (i = 0; i < 8; ++i) {
        m_widgets.push_back(new iconWidget(
            457 + i * 15, 399, 15, 20, 112 + i, "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        m_widgets.push_back(new iconWidget(
            637 + i * 15, 399, 15, 20, 120 + i, "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    m_widgets.push_back(new CHotspotWidget(453, 396, 310, 25, 387));
    m_widgets.push_back(new textWidget(
        55, 84, 104, 36, g_generalText->GetText(GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 339,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    int gameTypeId = 341;
    if (g_videoGameState == SINGLE_SELECTION_CONTEXT_1
            || g_videoGameState == SINGLE_SELECTION_CONTEXT_3)
        gameTypeId = 342;
    m_widgets.push_back(new textWidget(
        160, 84, 75, 36, g_generalText->GetText(GENERAL_TEXT_STARTING_TOWN_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, gameTypeId,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        236, 84, 75, 36, g_generalText->GetText(GENERAL_TEXT_STARTING_HERO_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 343,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        312, 84, 75, 36, g_generalText->GetText(GENERAL_TEXT_STARTING_BONUS_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 344,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        55, 528, 334, 20, g_generalText->GetText(GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER), "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 340,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new button(
        581, 529, 166, 40, SCENARIO_INFO_ACCEPT_ID, "scnrback.def",
        0, 1, false, 1, 2));

    m_victoryIcon = ResourceManager::GetSprite("scnrvict.def");
    m_lossIcon = ResourceManager::GetSprite("scnrloss.def");
    m_townPix = ResourceManager::GetSprite("itpa.def");
    m_bonusSprite = ResourceManager::GetSprite("ScnrStar.def");

    const char* colorChars = "rbygopts";
    for (i = 0; i < NUM_PLAYERS; ++i) {
        sprintf(tempName, "adop%cpnl.pcx", colorChars[i]);
        m_panels[i] = ResourceManager::GetBitmap816(tempName);
        sprintf(tempName, "adopflg%c.pcx", colorChars[i]);
        m_flags[i] = ResourceManager::GetBitmap816(tempName);
    }

    slider* durationSlider = new slider(
        55, 551, 194, 16, 338, 11, NULL, slider::BLUE, 0, false);
    durationSlider->setState(g_game->m_setup.m_turnDuration);
    m_widgets.push_back(durationSlider);

    m_widgets.push_back(new textWidget(
        55, 18, 334, 59, g_generalText->GetText(GENERAL_TEXT_SCENARIO_INFORMATION), "bigfont.fnt",
        font::HEADING_HIGHLIGHT, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        253, 550, 134, 18, g_turnDurationText[g_game->m_setup.m_turnDuration],
        "smalfont.fnt", font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    // Complete-only rows are absent from DC's body in the 366..412 gap;
    // that gap does not recover their source or explain their omission.
    // Retail +0x1436..+0x1457 increments the display index and y only after
    // adding an active row; +0x1457 advances the player index even on skip.
    // Widget IDs retain i so ProcessRightSelect can find the owning player.
    // Retail +0xf86 reads hero traits +0x30 (small portrait), not +0x34.
    int rowPosition = 0;
    for (i = 0; i < NUM_PLAYERS; ++i) {
        if (g_game->m_setup.m_playerPos[i] < 0)
            continue;

        int playerType;
        // Retail +0xe19..+0xe37 addresses each attribute from g_game.
        if (g_game->m_mapHeader.m_playerSlotAttributes[i].m_canBeHuman)
            playerType =
                g_game->m_mapHeader.m_playerSlotAttributes[i].m_canBeComputer
                    ? 0 : 1;
        else if (g_game->m_mapHeader.m_playerSlotAttributes[i].m_canBeComputer)
            playerType = 2;
        else
            continue;

        // Mac 0x15f96c initializes null before the outer -1 guard; 0x15f980
        // still contains getHero's inner check. CodeWarrior -O3 reproduces
        // that pair for this guarded call, unlike a plain call or ternary.
        hero* startingHero = NULL;
        int startingHeroId = g_game->m_setup.m_startingHero[i];
        if (startingHeroId != -1)
            startingHero = g_game->getHero(startingHeroId);
        CScenarioPlayerInfoWidget* row = new CScenarioPlayerInfoWidget(
            m_townPix, i + SCENARIO_INFO_PLAYER_ROW_FIRST_ID);
        row->setPlayerInfo(rowPosition, g_game->m_players[i].m_name,
            g_handiText[g_game->m_setup.m_handicap[i]], g_humanCpu[playerType],
            m_panels[i], m_flags[i], g_game->m_setup.m_alignment[i],
            m_bonusSprite, g_game->m_setup.m_startingBonus[i], startingHero);
        m_widgets.push_back(row);

        int y = 124 + rowPosition * 50;
        m_widgets.push_back(new CHotspotWidget(173, y, 48, 32, 370 + i));
        m_widgets.push_back(new CHotspotWidget(249, y, 48, 32, 362 + i));
        m_widgets.push_back(new CHotspotWidget(325, y, 48, 32, 378 + i));
        ++rowPosition;
    }

    iconWidget* victory = new iconWidget(
        417, 302, 32, 24, -1, "scnrvict.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    if (vc->m_type >= 0)
        victory->setIconFrame(vc->m_type);
    else
        victory->setIconFrame(11);
    m_widgets.push_back(victory);

    iconWidget* loss = new iconWidget(
        417, 359, 32, 24, -1, "scnrloss.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    if (lc->m_type >= 0)
        loss->setIconFrame(lc->m_type);
    else
        loss->setIconFrame(3);
    m_widgets.push_back(loss);

    m_widgets.push_back(new button(
        503, 450, 30, 46, 107, "gspbut3.def", 0, 1, false, 0, 2));
    m_widgets.push_back(new button(
        535, 450, 30, 46, 108, "gspbut4.def", 0, 1, false, 0, 2));
    m_widgets.push_back(new button(
        567, 450, 30, 46, 109, "gspbut5.def", 0, 1, false, 0, 2));
    m_widgets.push_back(new button(
        599, 450, 30, 46, 110, "gspbut6.def", 0, 1, false, 0, 2));
    m_widgets.push_back(new button(
        631, 450, 30, 46, 111, "gspbut7.def", 0, 1, false, 0, 2));

    addWidgetsToMessageStream();
    updateAllyEnemyFlags();

    int mapSizeFrame;
    switch (g_game->m_mapHeader.m_size) {
    case MAP_DIMENSION_SMALL:       mapSizeFrame = 0; break;
    case MAP_DIMENSION_MEDIUM:      mapSizeFrame = 1; break;
    case MAP_DIMENSION_LARGE:       mapSizeFrame = 2; break;
    case MAP_DIMENSION_EXTRA_LARGE: mapSizeFrame = 3; break;
    default:  mapSizeFrame = 4; break;
    }
    mapSizeIcon->setIconFrame(mapSizeFrame);

    // SOURCE-SHAPE RATCHET: Dreamcast scenarioinfo.cpp:661 retains this
    // ordinary member boundary; retail expands its five-widget/message body
    // here. Keep the declaration non-inline and let VC6 choose this caller.
    setDifficultyHiLite();
    setHelpText(g_singleSelectionHelp + 4, 104, 345, false);
    // Retail +0xccd saves the duration slider in [ebp-0x10]; +0x205c
    // reloads that same object for Enable(false), after SetHelpText.
    durationSlider->enable(0);
    m_heroSpecificAbility = ResourceManager::GetSprite("un44.def");
}

// The player name uses g_smallFont and every later label g_tinyFont.
VA(0x005693a0, 0x394)
MAC_ADDRESS(0x160de8, 0x4cc)
void CScenarioPlayerInfoWidget::draw() const
{
    int windowX = m_parentWindow->m_x;
    int windowY = m_parentWindow->m_y;

    m_panel->Draw(0, 0, m_panel->GetWidth(), m_panel->GetHeight(),
                g_windowManager->m_screenBitmap,
                windowX + 54, windowY + m_playerPosition * 50 + 122, true);
    m_flag->Draw(0, 0, m_flag->GetWidth(), m_flag->GetHeight(),
               g_windowManager->m_screenBitmap,
               windowX + 11, windowY + m_playerPosition * 50 + 124, true);

    g_smallFont->DrawBoundedString(
        m_playerName, g_windowManager->m_screenBitmap,
        windowX + 59, windowY + m_playerPosition * 50 + 124,
        97, 17, font::PRIMARY, font::CENTER_JUSTIFIED, -1);
    g_tinyFont->DrawBoundedString(
        m_playerTypeText, g_windowManager->m_screenBitmap,
        windowX + 59, windowY + m_playerPosition * 50 + 145,
        46, 24, font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    if (g_game->isMultiplayer()) {
        g_tinyFont->DrawBoundedString(
            m_handicapText, g_windowManager->m_screenBitmap,
            windowX + 107, windowY + m_playerPosition * 50 + 145,
            50, 24, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }

    m_townSprite->Draw(0, m_townType * 2 + 2, 0, 0,
                     m_townSprite->GetWidth(), m_townSprite->GetHeight(),
                     g_windowManager->m_screenBitmap,
                     windowX + 173, windowY + m_playerPosition * 50 + 124,
                     false, true);
    g_tinyFont->DrawBoundedString(
        g_townTypeNames[m_townType + 1], g_windowManager->m_screenBitmap,
        windowX + 161, windowY + m_playerPosition * 50 + 156,
        71, 16, font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

    if (m_heroPortrait) {
        m_heroPortrait->Draw(0, 0, m_heroPortrait->GetWidth(), m_heroPortrait->GetHeight(),
                           g_windowManager->m_screenBitmap,
                           windowX + 249,
                           windowY + m_playerPosition * 50 + 124, false);
    }
    if (m_startingHero) {
        g_tinyFont->DrawBoundedString(
            m_startingHero->m_name, g_windowManager->m_screenBitmap,
            windowX + 237, windowY + m_playerPosition * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    } else {
        g_tinyFont->DrawBoundedString(
            g_generalText->GetText(GENERAL_TEXT_NO_HERO), g_windowManager->m_screenBitmap,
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
                      g_windowManager->m_screenBitmap,
                      windowX + 325, windowY + m_playerPosition * 50 + 124,
                      false, true);

    if (m_startingBonus == NEW_MAP_BONUS_RANDOM) {
        g_tinyFont->DrawBoundedString(
            g_generalText->GetText(GENERAL_TEXT_RANDOM_HERO), g_windowManager->m_screenBitmap,
            windowX + 313, windowY + m_playerPosition * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    } else {
        g_tinyFont->DrawBoundedString(
            g_agrText[m_startingBonus], g_windowManager->m_screenBitmap,
            windowX + 313, windowY + m_playerPosition * 50 + 156,
            71, 16, font::WHITE,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }
}

// Slot 0 of the Complete-only vtable.
VA_COMPGEN(0x00569740, 0x21, SCALAR_DELETING_DTOR,
           CScenarioPlayerInfoWidget)

VA(0x00569770, 0x55)
MAC_ADDRESS(0x160d6c, 0x7c)
CScenarioPlayerInfoWidget::~CScenarioPlayerInfoWidget()
{
    if (m_heroPortrait)
        m_heroPortrait->dispose();
}

VA_COMPGEN(0x005697d0, 0x21, SCALAR_DELETING_DTOR, CScenarioInfoDlg)

VA(0x00569800, 0x98)
DC_ADDRESS(0x12aa70, 0x8e)
MAC_ADDRESS(0x160400, 0x114)
CScenarioInfoDlg::~CScenarioInfoDlg()
{
    ResourceManager::Dispose(m_victoryIcon);
    ResourceManager::Dispose(m_lossIcon);
    ResourceManager::Dispose(m_townPix);
    ResourceManager::Dispose(m_bonusSprite);
    ResourceManager::Dispose(m_heroSpecificAbility);

    for (int i = 0; i < NUM_PLAYERS; ++i) {
        ResourceManager::Dispose(m_panels[i]);
        ResourceManager::Dispose(m_flags[i]);
    }
}

VA(0x005698a0, 0x1E)
DC_ADDRESS(0x12ab00, 0x20)
MAC_ADDRESS(0x160514, 0x34)
int CScenarioInfoDlg::onWidgetDeselect(int id, bool& exitFlag)
{
    if (id == SCENARIO_INFO_ACCEPT_ID)
        exitFlag = true;
    return CHeroWindowEx::onWidgetDeselect(id, exitFlag);
}

VA(0x005698c0, 0xF2)
DC_ADDRESS(0x12ab20, 0x108)
MAC_ADDRESS(0x160548, 0x158)
void CScenarioInfoDlg::updateAllyEnemyFlags()
{
    int localPlayer = g_game->getLocalPlayerGamePos();
    widget* flag;
    int i = 0;
    int nextEnemy = SCENARIO_INFO_ENEMY_FIRST_ID;
    int nextAlly = SCENARIO_INFO_ALLY_FIRST_ID;

    for (; i < NUM_PLAYERS; ++i) {
        flag = getWidget(i + SCENARIO_INFO_ENEMY_FIRST_ID);
        flag->hide();
        flag = getWidget(i + SCENARIO_INFO_ALLY_FIRST_ID);
        flag->hide();

        if (g_game->m_setup.m_playerPos[i] >= 0) {
            if (g_game->onSameTeam(i, localPlayer)) {
                flag = getWidget(nextAlly);
                flag->show();
                getWidget(nextAlly)->sendMessage(
                    widget::WIDGET_SET_ICON_FRAME, i);
                ++nextAlly;
            } else {
                flag = getWidget(nextEnemy);
                flag->show();
                getWidget(nextEnemy)->sendMessage(
                    widget::WIDGET_SET_ICON_FRAME, i);
                ++nextEnemy;
            }
        }
    }
}

// E:\\gamedcs\\scenarioinfo.cpp:661
// Dreamcast keeps this as an ordinary out-of-line member; inlined in
// Complete's constructor (the five-widget/message sequence).
DC_ADDRESS(0x12af90, 0x74)
MAC_ADDRESS(0x160be0, 0xc4)
void CScenarioInfoDlg::setDifficultyHiLite()
{
    message msg;

    for (int i = 107; i <= 111; ++i)
        getWidget(i)->enable(0);

    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_STATUS;
    msg.m_codeY = g_game->m_setup.m_difficulty + 107;
    msg.m_extra = widget::WIDGET_HIGHLIGHTED;
    broadcastMessage(msg);
}

VA(0x005699C0, 0x320)
DC_ADDRESS(0x12ac28, 0x368)
MAC_ADDRESS(0x1606a0, 0x390)
unsigned char CScenarioInfoDlg::processRightSelect(int id)
{
    switch (id) {
    case SCENARIO_INFO_TEAM_ID: {
        CTeamAlignmentDlg dlg(false);
        dlg.createWin();
        dlg.doModal(false);
        return 1;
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
            g_game->m_setup.m_alignment[id - SCENARIO_INFO_TOWN_FIRST_ID];
        if (townType != -1) {
            CTownDlg dlg(false);
            dlg.createWin(
                m_townPix, townType * 2 + 2,
                static_cast<TTownType>(townType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            dlg.doModal(false);
        }
        return 1;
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
        int heroId = g_game->m_setup.m_startingHero[playerPosition];
        if (heroId != -1) {
            CScenarioPlayerInfoWidget* row =
                static_cast<CScenarioPlayerInfoWidget*>(getWidget(
                    playerPosition + SCENARIO_INFO_PLAYER_ROW_FIRST_ID));
            hero* startingHero = g_game->getHero(heroId);
            CHeroDlg dlg(false);
            dlg.createWin(row->m_heroPortrait, startingHero->m_name,
                          m_heroSpecificAbility, heroId,
                          startingHero->getSpecificAbilityTextShort(),
                          startingHero->getClassName());
            dlg.doModal(false);
        }
        return 1;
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
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");
        const char* botTitle =
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");
        const char* description =
            DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");

        switch (g_game->m_setup.m_startingBonus[playerPosition]) {
        case NEW_MAP_BONUS_ARTIFACT:
            frame = 9;
            title = g_generalText->GetText(GENERAL_TEXT_ARTIFACT_BONUS);
            description = g_generalText->GetText(GENERAL_TEXT_STARTING_ARTIFACT_DESCRIPTION);
            break;
        case NEW_MAP_BONUS_GOLD:
            frame = 8;
            botTitle = g_generalText->GetText(GENERAL_TEXT_STARTING_GOLD_RANGE);
            title = g_generalText->GetText(GENERAL_TEXT_GOLD_BONUS);
            description = g_generalText->GetText(GENERAL_TEXT_STARTING_GOLD_DESCRIPTION);
            break;
        case NEW_MAP_BONUS_RESOURCE:
            // Conflux shares Inferno's icon frame exactly as it shares
            // Inferno's text row in GetResourceBonusCaption.
            frame = TOWN_INFERNO;
            if (g_game->m_setup.m_alignment[playerPosition] != TOWN_CONFLUX)
                frame = g_game->m_setup.m_alignment[playerPosition];
            title = g_generalText->GetText(GENERAL_TEXT_RESOURCE_BONUS);
            botTitle = getResourceBonusCaption(
                g_game->m_setup.m_alignment[playerPosition]);
            description = getResourceBonusDescription(
                g_game->m_setup.m_alignment[playerPosition]);
            break;
        case NEW_MAP_BONUS_RANDOM:
            frame = 10;
            title = g_generalText->GetText(GENERAL_TEXT_RANDOM_BONUS);
            description = g_generalText->GetText(GENERAL_TEXT_STARTING_RANDOM_BONUS_DESCRIPTION);
            break;
        }

        dlg.createWin(title, m_bonusSprite, frame, botTitle, description);
        dlg.doModal(false);
        return 1;
    }
    }

    return CHeroWindowEx::processRightSelect(id);
}
