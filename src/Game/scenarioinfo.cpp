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

// The scenario dialog owns one row per player. Each row owns its portrait.
//
// Mac RTTI (vtable data+0x4d698) names CAdvancedOption. The SoD 3.1
// constructor and setter at 0x658230 and 0x658310 precede Draw, Main,
// zBufferDraw and the destructor pair in this order. The class is local
// to this dialog. Its layout follows 0x5680fd..0x56822c and 0x5693a0.
class CAdvancedOption : public widget {
public:
    Bitmap816* m_panel;                 // +0x30
    Bitmap816* m_flag;                  // +0x34
    CSprite* m_townSprite;              // +0x38
    int m_townType;                     // +0x3c
    const char* m_playerName;           // +0x40
    const char* m_handicapText;         // +0x44
    const char* m_playerTypeText;       // +0x48
    int m_rowIndex;                     // +0x4c display row (Draw: y = row * 50)
    int m_startingBonus;                // +0x50
    CSprite* m_bonusSprite;             // +0x54
    Bitmap816* m_heroPortrait;          // +0x58, owned
    hero* m_startingHero;               // +0x5c

    // Retail's inlined constructor ends with `mov word ptr [edi+0x10], dx`
    // (0x568160) - the widget id, `390 + i` (the player index), which is exactly
    // the row ProcessRightSelect fetches back with GetWidget to reach
    // heroPortrait.  The store sits INSIDE the new-expression's
    // allocation-succeeded arm, so it is the constructor's, not the caller's.
    // Retail stores the vtable before town (+0x38), so town is a body
    // assignment; a mem-initializer stores it ahead of the vptr.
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
        m_startingBonus = 4;
        m_startingHero = NULL;
        id = widgetId;
    }

    // Windows 0x568168..0x568221 and Mac 0x15fa04..0x15fa84 capture all
    // arguments before storing position/name/handicap/type/panel/flag/town/
    // bonus/sprite/hero. The following portrait branch reads the stored hero.
    // This inferred setter restores the Windows 0xa78 frame and argument
    // homes; direct caller assignments miss that capture boundary. Original
    // method name and parameter spellings are unknown; Complete inlines it,
    // SoD 3.1 keeps it (0x658310), taking the hero before the bonus.
    void setPlayerInfo(int rowIndex, const char* playerName,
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
        // Retail +0xf72..+0xf91 selects the name into one GetBitmap816 call.
        // The SoD 3.1 /Od body (0x658310) calls GetBitmap816 in each arm of
        // an if/else; that form costs the inlined copy in Complete's
        // constructor (99.56%), so the conditional stays.
        m_heroPortrait = ResourceManager::GetBitmap816(m_startingHero
            ? akHeroTraits[m_startingHero->portrait].m_small_portrait_name
            : "hpsrand6.pcx");
    }

    // The player name uses smallFont and every later label tinyFont.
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
                bonusFrame = 3;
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

// Slot 0 of the Complete-only vtable.
VA_COMPGEN(0x00569740, 0x21, SCALAR_DELETING_DTOR,
           CAdvancedOption)

// 2026-10-07 trace: retail expands one nested size() in each of the last two
// button push_backs; ours sees depth-4 budgets 10/15 against cost 42, the
// same late-budget class as TAdventureMapWindow's constructor.
VA(0x00567290, 0x2109)
DC_ADDRESS(0x129db4, 0xcbc)
MAC_ADDRESS(0x15ddc0, 0x2640)  // anchor CAdvPopup ctor + GSelPop1.pcx + DC source shape
DC_LOC(258, 216)
CScenarioInfoDlg::CScenarioInfoDlg()
    // DC 258 centers against SCREEN_WIDTH/HEIGHT; retail +0x2f/+0x31
    // pushes y=7 then x=18 for the fixed 800x600 screen.
    : CAdvPopup((WINDOW_SCREEN_WIDTH - 763) / 2,
                (WINDOW_SCREEN_HEIGHT - 585) / 2, 763, 585,
                SAVEBACK)
{
    // Exact. The last two button appends' nested vector::size expansions
    // are late-budget decisions (trace: caller cb 4346, retail window
    // 4364..4405). Three source facts close them together: the row
    // constructor assigns town in its body (vptr-first store order, 99.56%),
    // the setter selects the portrait name into one call, and the player
    // slot attributes are read through gpGame rather than a slot-pointer
    // alias (cb 4359 alone). Each alone is short of 100%. Rejected: staging
    // the difficulty buttons through one reused pointer (DC lines 432..436
    // record one new/construct/push_back statement per button), inlining
    // the hotspot y (flat), and respelling the starting-hero id (98.55%).
    char sTemp[256];
    char LossText[1024];
    char tempName[256];
    char VictoryText[1024];

    Widgets.reserve(100);

    Widgets.push_back(new bitmapBorder(
        393, 0, 370, 585, 100, "GSelPop1.pcx", 0x800));
    Widgets.push_back(new bitmapBorder(
        0, 0, 557, 585, 102, "AdvOptBk.pcx", 0x800));

    // Dreamcast scenarioinfo.cpp:275 calls TTextResource::operator[].
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY]);
    Widgets.push_back(new textWidget(
        411, 429, 334, 19, gText, "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 132,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_RATING]);
    Widgets.push_back(new textWidget(
        662, 429, 84, 19, gText, "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 133,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        411, 429, 90, 19, (*GameText)[GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 134,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 21, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_NAME_LABEL], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 131, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 105, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 282, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        419, 338, 278, 18, (*GameText)[GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));

    iconWidget* mapSizeIcon = new iconWidget(
        711, 22, 29, 23, 189, "scnrmpsz.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(mapSizeIcon);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(
        411, 397, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8));
    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(
        576, 397, 58, 23, gText, "smalfont.fnt", font::WHITE, 386,
        font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8));

    NewSMapHeader& mapHeader = gpGame->sMapHeader;
    // DC locals and lines 299..300 prove pointers, with initialization
    // before the map-name widget. Retail keeps both addresses until icons.
    // Initialize from the game fields independently of the map-header alias:
    // retail +0x5b8..+0x5c9 materializes both addresses here. Deriving them
    // from mapHeader postpones that work and drops 98.2671% to 98.0916%.
    VictoryConditionStruct* vc = &gpGame->sMapHeader.m_victoryCondition;
    LossConditionStruct* lc = &gpGame->sMapHeader.m_lossCondition;

    Widgets.push_back(new textWidget(
        419, 39, 324, 30, mapHeader.Name.c_str(),
        "bigfont.fnt", font::HEADING_HIGHLIGHT, 100,
        font::LEFT_JUSTIFIED, 0, 8));
    Widgets.push_back(new CScrollTextWidget(
        mapHeader.Description.c_str(), 419, 149, 319, 115,
        "smalfont.fnt", font::WHITE, slider::BLUE));

    // Retail +0x6c0/+0x743 passes justify=5 for the difficulty labels;
    // +0x7c3/+0x822 passes justify=4 for the victory/loss descriptions.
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
        55, 84, 104, 36, (*GameText)[GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 339,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    int gameTypeId = 341;
    if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        gameTypeId = 342;
    Widgets.push_back(new textWidget(
        160, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_TOWN_HEADER], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, gameTypeId,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        236, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_HERO_HEADER], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 343,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        312, 84, 75, 36, (*GameText)[GENERAL_TEXT_STARTING_BONUS_HEADER], "smalfont.fnt",
        font::PRIMARY_HIGHLIGHT, 344,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        55, 528, 334, 20, (*GameText)[GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER], "smalfont.fnt",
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
        55, 18, 334, 59, (*GameText)[GENERAL_TEXT_SCENARIO_INFORMATION], "bigfont.fnt",
        font::HEADING_HIGHLIGHT, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        253, 550, 134, 18, TurnDurations[gpGame->sSetup.turnDuration],
        "smalfont.fnt", font::WHITE, -1,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    // Complete-only rows are absent from DC's body in the 366..412 gap;
    // that gap does not recover their source or explain their omission.
    // Retail +0x1436..+0x1457 increments the display index and y only after
    // adding an active row; +0x1457 advances the player index even on skip.
    // Widget IDs retain i so ProcessRightSelect can find the owning player.
    // Retail +0xf86 reads hero traits +0x30 (small portrait), not +0x34.
    int rowPosition = 0;
    for (i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        int playerType;
        // Retail +0xe19..+0xe37 addresses each attribute from gpGame.
        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman)
            playerType =
                gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer
                    ? 0 : 1;
        else if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
            playerType = 2;
        else
            continue;

        // Mac 0x15f96c initializes null before the outer -1 guard; 0x15f980
        // still contains getHero's inner check. CodeWarrior -O3 reproduces
        // that pair for this guarded call, unlike a plain call or ternary.
        hero* startingHero = NULL;
        int startingHeroId = gpGame->sSetup.startingHero[i];
        if (startingHeroId != -1)
            startingHero = gpGame->GetHero(startingHeroId);
        CAdvancedOption* row = new CAdvancedOption(
            TownPix, i + SCENARIO_INFO_PLAYER_ROW_FIRST_ID);
        row->setPlayerInfo(rowPosition, gpGame->player[i].cName,
            HandiText[gpGame->sSetup.handicap[i]], HumanCPU[playerType],
            Panels[i], Flags[i], gpGame->sSetup.alignment[i],
            bonusSprite, startingHero, gpGame->sSetup.startingBonus[i]);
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

    // SOURCE-SHAPE RATCHET: Dreamcast scenarioinfo.cpp:661 retains this
    // ordinary member boundary; retail expands its five-widget/message body
    // here. Keep the declaration non-inline and let VC6 choose this caller.
    SetDifficultyHiLite();
    SetHelpText(gSingleSelectionHelp + 4, 104, 345, false);
    // Retail +0xccd saves the duration slider in [ebp-0x10]; +0x205c
    // reloads that same object for Enable(false), after SetHelpText.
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
    case SCENARIO_INFO_ACCEPT_ID:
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
        GetWidget(i + SCENARIO_INFO_ENEMY_FIRST_ID)->hide();
        GetWidget(i + SCENARIO_INFO_ALLY_FIRST_ID)->hide();
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (gpGame->OnSameTeam(i, localPlayer)) {
            GetWidget(nextAlly + SCENARIO_INFO_ALLY_FIRST_ID)->show();
            GetWidget(nextAlly + SCENARIO_INFO_ALLY_FIRST_ID)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++nextAlly;
        } else {
            GetWidget(nextEnemy + SCENARIO_INFO_ENEMY_FIRST_ID)->show();
            GetWidget(nextEnemy + SCENARIO_INFO_ENEMY_FIRST_ID)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++nextEnemy;
        }
    }
}

// SoD 3.1 /Od 0x658e20 form: each dialog closes its block before the case's
// return, the town case names its player position, Conflux's frame is an
// if/else and the gold texts are set title first.
VA(0x005699C0, 0x320)
DC_ADDRESS(0x12ac28, 0x368)
MAC_ADDRESS(0x1606a0, 0x390)
DC_LOC(538, 120)
bool CScenarioInfoDlg::ProcessRightSelect(int id)
{
    switch (id) {
    case SCENARIO_INFO_TEAM_ID: {
        CTeamAlignmentDlg dlg(false);
        dlg.CreateWin();
        dlg.DoModal(false);
    }
        return true;

    case SCENARIO_INFO_TOWN_FIRST_ID:
    case SCENARIO_INFO_TOWN_FIRST_ID + 1:
    case SCENARIO_INFO_TOWN_FIRST_ID + 2:
    case SCENARIO_INFO_TOWN_FIRST_ID + 3:
    case SCENARIO_INFO_TOWN_FIRST_ID + 4:
    case SCENARIO_INFO_TOWN_FIRST_ID + 5:
    case SCENARIO_INFO_TOWN_FIRST_ID + 6:
    case SCENARIO_INFO_TOWN_FIRST_ID + 7: {
        int playerPosition = id - SCENARIO_INFO_TOWN_FIRST_ID;
        int townType = gpGame->sSetup.alignment[playerPosition];
        if (townType == -1) {
            // A random town has nothing to show.
        } else {
            CTownDlg dlg(false);
            dlg.CreateWin(
                TownPix, townType * 2 + 2,
                static_cast<TTownType>(townType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            dlg.DoModal(false);
        }
    }
        return true;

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
    }
        return true;

    case SCENARIO_INFO_BONUS_FIRST_ID:
    case SCENARIO_INFO_BONUS_FIRST_ID + 1:
    case SCENARIO_INFO_BONUS_FIRST_ID + 2:
    case SCENARIO_INFO_BONUS_FIRST_ID + 3:
    case SCENARIO_INFO_BONUS_FIRST_ID + 4:
    case SCENARIO_INFO_BONUS_FIRST_ID + 5:
    case SCENARIO_INFO_BONUS_FIRST_ID + 6:
    case SCENARIO_INFO_BONUS_FIRST_ID + 7: {
        CBonusDlg dlg(false);
        int playerPosition = id - SCENARIO_INFO_BONUS_FIRST_ID;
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
            // Conflux shares Inferno's icon frame exactly as it shares
            // Inferno's text row in GetResourceBonusCaption.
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

// E:\\gamedcs\\scenarioinfo.cpp:661
// Dreamcast keeps this as an ordinary out-of-line member; inlined in
// Complete's constructor (the five-widget/message sequence).
DC_ADDRESS(0x12af90, 0x74)
MAC_ADDRESS(0x160be0, 0xc4)
DC_LOC(661, 16)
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
