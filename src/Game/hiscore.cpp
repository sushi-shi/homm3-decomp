#include "text.h"
#include "va.h"

#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "platform.h"

#include "hiscore.h"
#include "era_profile.h"

#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "game.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textntry.h"
#include "textresource.h"
#include "textwdgt.h"
#include "winmgr.h"

char* HISCORE_FILENAME =
    "HiScore.dat";
int iLastSpot[SCORE_TABLE_COUNT] = { -1, -1 };

// Each row gives the highest score still shown as that creature.
// Campaign scores are divided by five before this lookup.
//
// Creatures go in order of increasing AI value from CRTRAITS.TXT,
// breaking ties by creature ID. Only the first pair is reversed.
// The Imp (50) comes before the Gremlin (44).
// The cutoff rises by 4 per row up to the Griffin at 184, then by 3
// up to the Black Dragon at 397. Higher scores show the Archangel.
short g_highScoreCreatureTable[kNumRoECreatureTypes][2] = {
    { 4, eCreatureImp },
    { 8, eCreatureApprenticeGremlin },
    { 12, eCreatureGnoll },
    { 16, eCreatureTroglodyte },
    { 20, eCreatureFamiliar },
    { 24, eCreatureSkeleton },
    { 28, eCreatureGoblin },
    { 32, eCreatureMasterGremlin },
    { 36, eCreatureHobgoblin },
    { 40, eCreaturePikeman },
    { 44, eCreatureInfernalTroglodyte },
    { 48, eCreatureSkeletonWarrior },
    { 52, eCreatureGnollMarauder },
    { 56, eCreatureZombie },
    { 60, eCreatureCentaur },
    { 64, eCreatureHalberdier },
    { 68, eCreatureLightCrossbowman },
    { 72, eCreaturePrimitiveLizardman },
    { 76, eCreatureZombieLord },
    { 80, eCreatureGoblinWolfRider },
    { 84, eCreatureEliteCentaur },
    { 88, eCreatureDwarf },
    { 92, eCreatureHarpy },
    { 96, eCreatureAdvancedLizardman },
    { 100, eCreatureGog },
    { 104, eCreatureStoneGargoyle },
    { 108, eCreatureHeavyCrossbowman },
    { 112, eCreatureOrc },
    { 116, eCreatureObsidianGargoyle },
    { 120, eCreatureHobgoblinWolfRider },
    { 124, eCreatureBattleDwarf },
    { 128, eCreatureWoodElf },
    { 132, eCreatureHarpyHag },
    { 136, eCreatureMagog },
    { 140, eCreatureOrcChieftain },
    { 144, eCreatureStoneGolem },
    { 148, eCreatureWight },
    { 152, eCreatureSerpentFly },
    { 156, eCreatureDragonFly },
    { 160, eCreatureWraith },
    { 164, eCreatureWaterElemental },
    { 168, eCreatureEarthElemental },
    { 172, eCreatureGrandElf },
    { 176, eCreatureBeholder },
    { 180, eCreatureFireElemental },
    { 184, eCreatureGriffin },
    { 187, eCreatureAirElemental },
    { 190, eCreatureHellHound },
    { 193, eCreatureEvilEye },
    { 196, eCreatureCerberus },
    { 199, eCreatureIronGolem },
    { 202, eCreatureOgre },
    { 205, eCreatureSwordsman },
    { 208, eCreatureSingleHornedDemon },
    { 211, eCreatureRoyalGriffin },
    { 214, eCreatureDualHornedDemon },
    { 217, eCreatureMonk },
    { 220, eCreatureTreefolk },
    { 223, eCreatureMedusa },
    { 226, eCreaturePegasus },
    { 229, eCreatureSilverPegasus },
    { 232, eCreatureBasilisk },
    { 235, eCreatureVampire },
    { 238, eCreatureMage },
    { 241, eCreatureMedusaQueen },
    { 244, eCreatureCrusader },
    { 247, eCreatureGoldGolem },
    { 250, eCreatureOgreMage },
    { 253, eCreatureArchMage },
    { 256, eCreatureGreaterBasilisk },
    { 259, eCreatureZealot },
    { 262, eCreaturePitFiend },
    { 265, eCreatureDiamondGolem },
    { 268, eCreatureNosferatu },
    { 271, eCreatureBriarTreefolk },
    { 274, eCreatureMinotaur },
    { 277, eCreatureLich },
    { 280, eCreatureGenie },
    { 283, eCreatureCopperGorgon },
    { 286, eCreatureCaliph },
    { 289, eCreatureRoc },
    { 292, eCreatureBronzeGorgon },
    { 295, eCreatureMinotaurKing },
    { 298, eCreaturePowerLich },
    { 301, eCreatureThunderbird },
    { 304, eCreaturePitFoe },
    { 307, eCreatureCyclops },
    { 310, eCreatureWyvern },
    { 313, eCreatureCyclopsLord },
    { 316, eCreatureWyvernMonarch },
    { 319, eCreatureManticore },
    { 322, eCreatureScorpicore },
    { 325, eCreatureEfreet },
    { 328, eCreatureUnicorn },
    { 331, eCreatureEfreetSultan },
    { 334, eCreatureCavalier },
    { 337, eCreatureNagaSentinel },
    { 340, eCreatureWarUnicorn },
    { 343, eCreatureBlackKnight },
    { 346, eCreatureChampion },
    { 349, eCreatureBlackLord },
    { 352, eCreatureNagaGuardian },
    { 355, eCreatureYoungBehemoth },
    { 358, eCreatureBoneDragon },
    { 361, eCreatureLesserTitan },
    { 364, eCreatureHydra },
    { 367, eCreatureGhostDragon },
    { 370, eCreatureRedDragon },
    { 373, eCreatureGreenDragon },
    { 376, eCreatureAngel },
    { 379, eCreatureDevil },
    { 382, eCreatureChaosHydra },
    { 385, eCreatureAncientBehemoth },
    { 388, eCreatureArchDevil },
    { 391, eCreatureGreaterTitan },
    { 394, eCreatureGoldDragon },
    { 397, eCreatureBlackDragon },
    { 32767, eCreatureArchangel }
};

// Never read. The second
// table runs in descending score order. No caller identifies its mode.
//
// The creatures are the upgraded ones of the eight Restoration of
// Erathia towns, the seven levels in turn, each in town order, then the
// four elementals and the Gold and Diamond Golems (ids 112 to 117).
short g_highScoreCreatureTableDescending[62][2] = {
    { 9999, eCreatureHalberdier },
    { 5800, eCreatureEliteCentaur },
    { 5600, eCreatureMasterGremlin },
    { 5400, eCreatureFamiliar },
    { 5200, eCreatureSkeletonWarrior },
    { 5000, eCreatureInfernalTroglodyte },
    { 4800, eCreatureHobgoblin },
    { 4600, eCreatureGnollMarauder },
    { 4400, eCreatureHeavyCrossbowman },
    { 4200, eCreatureBattleDwarf },
    { 4000, eCreatureObsidianGargoyle },
    { 3800, eCreatureMagog },
    { 3600, eCreatureZombieLord },
    { 3400, eCreatureHarpyHag },
    { 3200, eCreatureHobgoblinWolfRider },
    { 3000, eCreatureAdvancedLizardman },
    { 2800, eCreatureRoyalGriffin },
    { 2600, eCreatureGrandElf },
    { 2400, eCreatureIronGolem },
    { 2200, eCreatureCerberus },
    { 2000, eCreatureWraith },
    { 1900, eCreatureEvilEye },
    { 1800, eCreatureOrcChieftain },
    { 1700, eCreatureBronzeGorgon },
    { 1600, eCreatureCrusader },
    { 1500, eCreatureSilverPegasus },
    { 1400, eCreatureArchMage },
    { 1300, eCreatureDualHornedDemon },
    { 1200, eCreatureNosferatu },
    { 1100, eCreatureMedusaQueen },
    { 1000, eCreatureOgreMage },
    { 980, eCreatureDragonFly },
    { 960, eCreatureZealot },
    { 940, eCreatureBriarTreefolk },
    { 920, eCreatureCaliph },
    { 900, eCreaturePitFoe },
    { 880, eCreaturePowerLich },
    { 860, eCreatureMinotaurKing },
    { 840, eCreatureThunderbird },
    { 820, eCreatureGreaterBasilisk },
    { 800, eCreatureChampion },
    { 780, eCreatureWarUnicorn },
    { 760, eCreatureNagaGuardian },
    { 740, eCreatureEfreetSultan },
    { 720, eCreatureBlackLord },
    { 700, eCreatureScorpicore },
    { 680, eCreatureCyclopsLord },
    { 660, eCreatureWyvernMonarch },
    { 640, eCreatureArchangel },
    { 620, eCreatureGoldDragon },
    { 600, eCreatureGreaterTitan },
    { 580, eCreatureArchDevil },
    { 560, eCreatureGhostDragon },
    { 540, eCreatureBlackDragon },
    { 520, eCreatureAncientBehemoth },
    { 500, eCreatureChaosHydra },
    { 480, eCreatureAirElemental },
    { 460, eCreatureEarthElemental },
    { 440, eCreatureFireElemental },
    { 420, eCreatureWaterElemental },
    { 400, eCreatureGoldGolem },
    { 0, eCreatureDiamondGolem }
};

static THighScoreWindow* g_highScoreDialog;

// The name-entry dialog uses a single edit field.
class CHighScoreEdit : public textEntryWidget {
public:
    CHighScoreEdit* m_nextEdit;
    CHighScoreEdit* m_prevEdit;

    CHighScoreEdit(int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight, int textStringSize,
        char* textString, char* textFontName, int colorIndex,
        font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle,
        int iReadType, int textInsetX, int textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
        m_nextEdit = NULL;
        m_prevEdit = NULL;
    }

    virtual int OnKeyPress(message& msg)
    {
        if (!focus)
            return 0;

        short shiftState = GetKeyState(VK_SHIFT);
        // Never read.
        // This edit checks Shift like CMPEdit but does not handle Tab.
        bool shift = false;
        if (HIWORD(shiftState))
            shift = true;

        int result = textEntryWidget::OnKeyPress(msg);
        return result;
    }

    virtual void OnNextEdit()
    {
        if (!m_nextEdit)
            return;
        if (m_nextEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_nextEdit->id);
    }

    virtual void OnPrevEdit()
    {
        if (!m_prevEdit)
            return;
        if (m_prevEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_prevEdit->id);
    }

    virtual void SetFocus(bool state)
    {
        textEntryWidget::SetFocus(state);
    }
};

class CHSInputDlg : public CHeroWindowEx {
public:
    enum {
        FIRST_WIDGET = 500,
        BACKGROUND_ID = 500,
        FIELD1_ID = 501,
        HEADER1_ID = 502,
        OKAY_ID = 503,
        ROLLOVER_ID = 504,
        LAST_WIDGET = 503
    };

    CHighScoreEdit* field1;
    textWidget* header1;
    textWidget* rollover;

    // Type the player's name directly into the score dialog.
    CHSInputDlg(int maxChars1)
        : CHeroWindowEx((SCREEN_WIDTH - 232) / 2,
                        (SCREEN_HEIGHT - 212) / 2, 232, 212,
                        SAVEBACK | DROP_SHADOW)
    {
        // Never read.
        // A zero-initialized local precedes the widget list.
        int unused = 0;
        Widgets.reserve(3);
        Widgets.push_back(new bitmapBorder(
            0, 0, width, height, BACKGROUND_ID,
            "HighName.pcx",
            widget::BITMAP_BORDER));

        field1 = new CHighScoreEdit(
            18, 105, 199, 23, maxChars1,
            "",
            "smalfont.fnt",
            font::WHITE, font::VERT_CENTER_JUSTIFIED, NULL, 0, FIELD1_ID,
            widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        header1 = new textWidget(
            13, 13, 205, 100, (*GameText)[GENERAL_TEXT_HIGH_SCORE_NAME_PROMPT],
            "smalfont.fnt",
            font::WHITE, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
        Widgets.push_back(field1);
        Widgets.push_back(header1);
        Widgets.push_back(new button(
            84, 143, 64, 32, OKAY_ID,
            "mubchck.def",
            0, 1, false, KEYCODE_ENTER, widget::BUTTON));

        rollover = new textWidget(
            8, 186, 216, 18, NULL,
            "smalfont.fnt",
            font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 32, widget::TEXT_WIDGET);
        Widgets.push_back(rollover);

        AddWidgetsToMessageStream();
        SetFocus(field1->id);
        field1->SetFocus(true);
        field1->SetAutoDraw(true);
    }

    virtual ~CHSInputDlg()
    {
        delete_widgets();
    }

    virtual int OnWidgetDeselect(int id, bool& bExitFlag)
    {
        switch (id) {
        case OKAY_ID:
            if (OnOK()) {
                bExitFlag = true;
                gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
                return 1;
            }
            break;
        }
        return 0;
    }

    // An active name field must contain at least one character.
    bool OnOK()
    {
        if (field1->status & widget::WIDGET_ACTIVE) {
            if (!strlen(field1->GetText()))
                return false;
        }
        return true;
    }

    virtual textWidget* GetRolloverWidget()
    {
        return rollover;
    }
};

void highScoreManager::ResetHighScores()
{
    memset(m_highScores, 0, sizeof(m_highScores));
    for (int i = 0; i < SCORE_ROWS; ++i) {
        strncpy(m_highScores[SCORE_STANDARD][i].m_playerName, gHighScoreStandardDefault[i][0],
                sizeof(m_highScores[SCORE_STANDARD][i].m_playerName));
        strncpy(m_highScores[SCORE_STANDARD][i].m_land, gHighScoreStandardDefault[i][1],
                sizeof(m_highScores[SCORE_STANDARD][i].m_land));
        m_highScores[SCORE_STANDARD][i].m_days = atoi(gHighScoreStandardDefault[i][2]);
        m_highScores[SCORE_STANDARD][i].m_score = atoi(gHighScoreStandardDefault[i][3]);

        strncpy(m_highScores[SCORE_CAMPAIGN][i].m_playerName, gHighScoreCampaignDefault[i][0],
                sizeof(m_highScores[SCORE_CAMPAIGN][i].m_playerName));
        strncpy(m_highScores[SCORE_CAMPAIGN][i].m_land, gHighScoreCampaignDefault[i][1],
                sizeof(m_highScores[SCORE_CAMPAIGN][i].m_land));
        m_highScores[SCORE_CAMPAIGN][i].m_days = atoi(gHighScoreCampaignDefault[i][2]);
        m_highScores[SCORE_CAMPAIGN][i].m_score = atoi(gHighScoreCampaignDefault[i][3]);
    }
}

highScoreManager::highScoreManager()
{
    m_highScoreType = SCORE_STANDARD;
}

highScoreManager::~highScoreManager()
{
}

// CampHigh.txt supplies the defaults before this read. A short
// HiScore.dat overwrites only the bytes the read returns.
int highScoreManager::Open(int newPriority)
{
    char path[351];
    sprintf(path,
            "%s\\%s",
            Era::profileDirectory() ? Era::profileDirectory() : ".\\DATA",
            HISCORE_FILENAME);
    int file = ::open(path, _O_BINARY);
    if (file != -1) {
        ::read(file, m_highScores, sizeof(m_highScores));
        ::close(file);
    }
    return 0;
}

void highScoreManager::Close()
{
}

int highScoreManager::Main(message& msg)
{
    return 0;
}

void highScoreManager::ViewHiScore()
{
    THighScoreWindow high_score_window;
    high_score_window.DoModal();
}

// Save both lists after adding a result or restoring the defaults.
void WriteHighScores()
{
    char cBuf[351];
    sprintf(cBuf,
        "%s\\%s",
        Era::profileDirectory() ? Era::profileDirectory() : ".\\DATA",
        HISCORE_FILENAME);
    int file = ::open(cBuf, _O_BINARY | _O_CREAT | _O_TRUNC | _O_WRONLY,
                     _S_IWRITE);
    if (file == -1) {
        FileError(HISCORE_FILENAME);
    } else {
        ::write(file, gpHighScoreManager->m_highScores,
               sizeof(gpHighScoreManager->m_highScores));
        ::close(file);
    }
}

// Ties stay behind the existing entries. Cheating puts a result
// straight into row 11.
//
//     insert at rank 3 (example)
//     rank      1   2   3   4    ...   10   11
//     before    A   B   C   D    ...    J    K
//     after     A   B  new  C    ...    I    J
int highScoreManager::AddScoreToHighScore(int iScore, int iDays,
    int iDiffRating, int iHighScoreType, const char* cLand)
{
    int rank;
    bool cheater = gpGame->bIsCheater == 1;
    HighScoreRec* scores = m_highScores[iHighScoreType];
    m_highScoreType = iHighScoreType;

    if (iHighScoreType == SCORE_CAMPAIGN && gpGame->sCampaign.is_cheater())
        cheater = true;

    if (cheater) {
        rank = SCORE_RANKS;
    } else {
        for (rank = 0; rank < SCORE_RANKS; ++rank) {
            if (iScore > scores[rank].m_score
                    || scores[rank].m_score == -1)
                break;
        }
    }

    int spot = rank;
    if (rank < SCORE_RANKS) {
        for (int source = SCORE_RANKS - 1; source >= rank; --source)
            scores[source + 1] = scores[source];
    }

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(false);

    {
        CHSInputDlg hsDlg(40);
        hsDlg.field1->SetText(gpGame->GetLocalPlayer()->GetName());
        hsDlg.DoModal(false);

        memset(&scores[spot], 0, sizeof(scores[spot]));
        strcpy(scores[spot].m_playerName, hsDlg.field1->GetText());
    }

    strcpy(scores[spot].m_land,
        cheater ? (*GameText)[GENERAL_TEXT_CHEATER] : cLand);
    scores[spot].m_score = iScore;
    scores[spot].m_days = iDays;
    scores[spot].m_difficultyRating = iDiffRating;
    scores[spot].m_cheated = cheater;
    iLastSpot[iHighScoreType == SCORE_STANDARD] = spot;

    WriteHighScores();

    gbShowHighScore = 1;
    return 0;
}

TCreatureType highScoreManager::GetMonType(int iScore, int iScoreType)
{
    if (iScoreType == SCORE_CAMPAIGN)
        iScore /= 5;

    TCreatureType monsterType;
    int i = 0;
    while (iScore > g_highScoreCreatureTable[i][0])
        ++i;
    monsterType = TCreatureType(g_highScoreCreatureTable[i][1]);
    return monsterType;
}

// Both the initial display and the reset action obtain each creature
// image through the map's object types.
static const char* highScoreCreatureImageName(int index, int scoreType)
{
    int score = gpHighScoreManager->m_highScores[scoreType][index].m_score;
    TCreatureType monsterType = highScoreManager::GetMonType(score, scoreType);
    CObjectType* type = gpGame->worldMap.get_type(MONSTER, monsterType);
    return type->ImageName.c_str();
}

// Build both lists up front. Only the selected list starts visible.
THighScoreWindow::THighScoreWindow()
    : heroWindow(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    button* okay;
    int i;

    bIsStandard = gpHighScoreManager->m_highScoreType == SCORE_STANDARD;
    iCreatureFrame = 0;
    lLastServe = GameTime::Get();
    g_highScoreDialog = this;

    Widgets.reserve(NWIDGETS);

    okay = new button(
        726, 346, 41, 199, DIALOG_RETURN_OK,
        "HiScExt.def",
        0, 1, false, KEYCODE_ENTER, widget::BUTTON);
    okay->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okay);
    Widgets.push_back(new button(
        726, 114, 41, 199, RESET_ID,
        "HiScRes.def",
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        31, 114, 41, 199, CAMPAIGN_ID,
        "HiScCam.def",
        0, 1, false, KEYCODE_C, widget::BUTTON));
    Widgets.push_back(new button(
        31, 346, 41, 199, STANDARD_ID,
        "HiScSta.def",
        0, 1, false, KEYCODE_S, widget::BUTTON));

    memset(CreatureFrames, 0, sizeof(CreatureFrames));
    for (i = 0; i < SCORE_ROWS; ++i) {
        // Never read. highScoreCreatureImageName looks up the row again.
        highScoreManager::HighScoreRec& rec =
            gpHighScoreManager->m_highScores[SCORE_STANDARD][i];
        Creatures[SCORE_STANDARD][i] = new iconWidget(
            649, 26 + 50 * i, 64, 64, STANDARD_CREATURE_1_ID + i,
            highScoreCreatureImageName(i, SCORE_STANDARD),
            0, 0, false, 0,
            widget::ICON_WIDGET);
        Creatures[SCORE_STANDARD][i]->hide();
        Widgets.push_back(Creatures[SCORE_STANDARD][i]);
    }
    for (i = 0; i < SCORE_ROWS; ++i) {
        // Never read.
        // The helper looks up each campaign row again too.
        highScoreManager::HighScoreRec& rec =
            gpHighScoreManager->m_highScores[SCORE_CAMPAIGN][i];
        Creatures[SCORE_CAMPAIGN][i] = new iconWidget(
            649, 26 + 50 * i, 64, 64, CAMPAIGN_CREATURE_1_ID + i,
            highScoreCreatureImageName(i, SCORE_CAMPAIGN),
            0, 0, false, 0,
            widget::ICON_WIDGET);
        Creatures[SCORE_CAMPAIGN][i]->hide();
        Widgets.push_back(Creatures[SCORE_CAMPAIGN][i]);
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    hiScoreBack[SCORE_CAMPAIGN] = ResourceManager::GetBitmap816(
        "hiscore2.pcx");
    hiScoreBack[SCORE_STANDARD] = ResourceManager::GetBitmap816(
        "hiscore.pcx");

    for (int row = 0; row < SCORE_ROWS; ++row) {
        g_highScoreDialog->Creatures[g_highScoreDialog->bIsStandard][row]
            ->show();
    }
}

void THighScoreWindow::DoModal()
{
    Update();
    gpWindowManager->DoDialog(this, HighScoreWindowHandler, 0);
}

THighScoreWindow::~THighScoreWindow()
{
    ResourceManager::Dispose(hiScoreBack[SCORE_STANDARD]);
    ResourceManager::Dispose(hiScoreBack[SCORE_CAMPAIGN]);
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// The two lists share a header row and a 50-pixel row spacing.
// Campaign scores fill the space used for two numbers on a single map.
//
//      x (pixels)   88    163       303         531       601
//      standard    Rank   Player    Land        Days      Score
//      campaign    Rank   Player    Campaign    [    Score    ]
void THighScoreWindow::Update()
{
    GetWidget(STANDARD_ID)->send_message(widget::WIDGET_CLEAR_STATUS,
                                  widget::WIDGET_HIGHLIGHTED);
    GetWidget(CAMPAIGN_ID)->send_message(widget::WIDGET_CLEAR_STATUS,
                                  widget::WIDGET_HIGHLIGHTED);

    if (bIsStandard)
        GetWidget(STANDARD_ID)->send_message(widget::WIDGET_SET_STATUS,
                                             widget::WIDGET_HIGHLIGHTED);
    else
        GetWidget(CAMPAIGN_ID)->send_message(widget::WIDGET_SET_STATUS,
                                             widget::WIDGET_HIGHLIGHTED);

    hiScoreBack[bIsStandard]->Draw(x, y, width, height,
                                   gpWindowManager->screenBitmap, 0, 0,
                                   false);

    medFont->DrawBoundedString(
        (*GameText)[GENERAL_TEXT_HIGH_SCORE_RANK], gpWindowManager->screenBitmap,
        0x58, 0xb, 0x3a, 0x1a, font::PRIMARY,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    medFont->DrawBoundedString(
        (*GameText)[GENERAL_TEXT_PLAYER], gpWindowManager->screenBitmap,
        0xa3, 0xb, 0x7a, 0x1a, font::PRIMARY,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    medFont->DrawBoundedString(
        bIsStandard ? (*GameText)[GENERAL_TEXT_LAND]
                    : (*GameText)[GENERAL_TEXT_CAMPAIGN],
        gpWindowManager->screenBitmap,
        0x12f, 0xb, 0xd2, 0x1a, font::PRIMARY,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

    medFont->DrawBoundedString(
        bIsStandard ? (*GameText)[GENERAL_TEXT_DAYS]
                    : (*GameText)[GENERAL_TEXT_SCORE_COLUMN_HEADER],
        gpWindowManager->screenBitmap,
        0x213, 0xb, bIsStandard ? 0x34 : 0x7a, 0x1a, font::PRIMARY,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    if (bIsStandard) {
        medFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_SCORE_COLUMN_HEADER], gpWindowManager->screenBitmap,
            0x259, 0xb, 0x34, 0x1a, font::PRIMARY,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }

    for (int i = 0; i < SCORE_ROWS; ++i) {
        font::TColor color = iLastSpot[bIsStandard] == i
                        ? font::HEADING_HIGHLIGHT
                        : font::PRIMARY;
        highScoreManager::HighScoreRec& currentRec =
            gpHighScoreManager->m_highScores[bIsStandard][i];

        sprintf(gText, "%d",
                i + 1);
        medFont->DrawBoundedString(
            gText, gpWindowManager->screenBitmap,
            0x58, 0x35 + i * 0x32, 0x3a, 0x1a, color,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        medFont->DrawBoundedString(
            currentRec.m_playerName, gpWindowManager->screenBitmap,
            0xa3, 0x35 + i * 0x32, 0x7a, 0x1a, color,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        medFont->DrawBoundedString(
            currentRec.m_land, gpWindowManager->screenBitmap,
            0x12f, 0x35 + i * 0x32, 0xd2, 0x1a, color,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

        sprintf(gText, "%d",
                bIsStandard ? currentRec.m_days : currentRec.m_score);
        medFont->DrawBoundedString(
            gText, gpWindowManager->screenBitmap,
            0x213, 0x35 + i * 0x32, bIsStandard ? 0x34 : 0x7a, 0x1a, color,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

        if (bIsStandard) {
            sprintf(gText,
                    "%d",
                    currentRec.m_score);
            medFont->DrawBoundedString(
                gText, gpWindowManager->screenBitmap,
                0x259, 0x35 + i * 0x32, 0x34, 0x1a, color,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }
    }
}

// Switch all eleven rows before redrawing the selected list.
static void UpdateCreatures()
{
    for (int row = 0; row < SCORE_ROWS; ++row) {
        g_highScoreDialog->Creatures[g_highScoreDialog->bIsStandard][row]
            ->hide();
        g_highScoreDialog->Creatures[!g_highScoreDialog->bIsStandard][row]
            ->hide();
        g_highScoreDialog->Creatures[g_highScoreDialog->bIsStandard][row]
            ->show();
    }
    g_highScoreDialog->Update();
    g_highScoreDialog->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                 heroWindow::MAX_WIDGET_ID);
}

static int HighScoreWindowHandler(message& msg)
{
    // Never read. The hover
    // ID starts at -1 and is never updated.
    static int lastIMHoverID = -1;

    bool endDialog = false;
    PollSound();

    if (msg.id == MESSAGE_KEY_DOWN) {
        switch (msg.codeX) {
        case KEYCODE_ESCAPE:
        case KEYCODE_ENTER:
            endDialog = true;
            msg.codeY = DIALOG_RETURN_OK;
            break;
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case THighScoreWindow::RESET_ID:
                NormalDialog((*GameText)[GENERAL_TEXT_RESET_HIGH_SCORES_PROMPT],
                             NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                    gpHighScoreManager->ResetHighScores();

                    WriteHighScores();

                    // Reset replaces the images but keeps the last highlighted
                    // row and the per-row animation counters.
                    for (int row = 0; row < SCORE_ROWS; ++row) {
                        g_highScoreDialog->Creatures[SCORE_STANDARD][row]->SetSprite(
                            highScoreCreatureImageName(row, SCORE_STANDARD));
                        g_highScoreDialog->Creatures[SCORE_STANDARD][row]->SetIconFrame(0);
                        g_highScoreDialog->Creatures[SCORE_CAMPAIGN][row]->SetSprite(
                            highScoreCreatureImageName(row, SCORE_CAMPAIGN));
                        g_highScoreDialog->Creatures[SCORE_CAMPAIGN][row]->SetIconFrame(0);
                    }
                }
                break;

            case DIALOG_RETURN_OK:
                endDialog = true;
                break;

            case THighScoreWindow::CAMPAIGN_ID:
                g_highScoreDialog->bIsStandard = SCORE_CAMPAIGN;
                UpdateCreatures();
                break;

            case THighScoreWindow::STANDARD_ID:
                g_highScoreDialog->bIsStandard = SCORE_STANDARD;
                UpdateCreatures();
            }
        }
    } else {
        unsigned long now = GameTime::Get();
        if (GameTime::Elapsed(now, g_highScoreDialog->lLastServe) > 200) {
            g_highScoreDialog->lLastServe = now;
            for (int row = 0; row < SCORE_ROWS; ++row) {
                int& frameNumber = g_highScoreDialog
                    ->CreatureFrames[g_highScoreDialog->bIsStandard][row];
                iconWidget*& creature = g_highScoreDialog
                    ->Creatures[g_highScoreDialog->bIsStandard][row];
                ++frameNumber;
                if (frameNumber >= creature->Sprite->GetNumFrames(0))
                    frameNumber = 0;
                creature->send_message(widget::WIDGET_SET_ICON_FRAME,
                                       frameNumber);
            }
            g_highScoreDialog->Update();
            g_highScoreDialog->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                                          heroWindow::MAX_WIDGET_ID);
        }
    }

    if (endDialog) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
