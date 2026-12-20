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

DATA(0x0067f1f0)
char* HISCORE_FILENAME =
    DATA_COMPGEN(0x0067f4d0, highScoreFileName, "HiScore.dat");
DATA(0x0067f1f4) int iLastSpot[SCORE_TABLE_COUNT] = { -1, -1 };

// Each row gives the highest score still shown as that creature.
// Campaign scores are divided by five before this lookup.
//
// Creatures go in order of increasing AI value from CRTRAITS.TXT,
// breaking ties by creature ID. Only the first pair is reversed.
// The Imp (50) comes before the Gremlin (44).
// The cutoff rises by 4 per row up to the Griffin at 184, then by 3
// up to the Black Dragon at 397. Higher scores show the Archangel.
//
// Evidence: The order was checked against Complete's CRTRAITS.TXT and
// SoD 3.0's, which also gives the Gremlin 44. Every readable Windows
// build from Restoration of Erathia 1.0 to the 2015 HD edition, and
// Dreamcast, has the same rows; no Restoration of Erathia data file was
// available to show whether the Gremlin's value was once higher.
DATA(0x0067f1fc) short g_highScoreCreatureTable[kNumRoECreatureTypes][2] = {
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

// Dead in retail (never read; confirmed in Complete): The second
// table runs in descending score order. No caller identifies its mode.
//
// After 9999 the scores fall by 200 to 2000, by 100 to 1000 and by 20
// to 400, then end at 0. The creatures are the upgraded ones of the
// eight Restoration of Erathia towns, the seven levels in turn, each in
// town order, then the four elementals and the Gold and Diamond Golems
// (ids 112 to 117).
//
// Evidence: Its 62 rows end immediately before lastIMHoverID in
// Dreamcast hiscore.obj. The entire region matches Windows.
DATA(0x0067f3d4) short g_highScoreCreatureTableDescending[62][2] = {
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

// Evidence: The active window pointer has a layout-constrained, inferred name.
DATA(0x006991c0) static THighScoreWindow* g_highScoreDialog;

// The name-entry dialog uses a single edit field.
class CHighScoreEdit : public textEntryWidget {
public:
    CHighScoreEdit* m_nextEdit;
    CHighScoreEdit* m_prevEdit;

    VA(0x004e96a0, 0x62)
    DC_ADDRESS(0x0d8d2c, 0xa0)
    DC_LOC(179, 4)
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

    VA(0x004e9710, 0x2C)
    DC_ADDRESS(0x0d8dcc, 0x3c)
    MAC_ADDRESS(0x10c0dc, 0x34)
    OD_ADDRESS(0x584cc0, 0x62)
    DC_LOC(195, 27)
    virtual int OnKeyPress(message& msg)
    {
        if (!focus)
            return 0;

        short shiftState = GetKeyState(VK_SHIFT);
        // Dead in retail (never read; SoD 3.1 /Od 0x584cc0, unconfirmed in Complete):
        // This edit checks Shift like CMPEdit but does not handle Tab.
        bool shift = false;
        if (HIWORD(shiftState))
            shift = true;

        int result = textEntryWidget::OnKeyPress(msg);
        return result;
    }

    DC_ADDRESS(0x0d8e08, 0x28)
    MAC_ADDRESS(0x10c110, 0x40)
    DC_LOC(225, 12)
    virtual void OnNextEdit()
    {
        if (!m_nextEdit)
            return;
        if (m_nextEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_nextEdit->id);
    }

    DC_ADDRESS(0x0d8e30, 0x28)
    MAC_ADDRESS(0x10c150, 0x40)
    DC_LOC(239, 11)
    virtual void OnPrevEdit()
    {
        if (!m_prevEdit)
            return;
        if (m_prevEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_prevEdit->id);
    }

    DC_ADDRESS(0x0d8e58, 0x18)
    MAC_ADDRESS(0x10afb0, 0x20)
    DC_LOC(252, 5)
    virtual void SetFocus(bool state)
    {
        textEntryWidget::SetFocus(state);
    }
};
SIZE(CHighScoreEdit, 0x78);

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
    //
    // Evidence: The Dreamcast dialog handles a virtual keyboard
    // through a separate WindowHandler.
    DC_ADDRESS(0x0d8ebc, 0x290)
    DC_LOC(293, 34)
    CHSInputDlg(int maxChars1)
        : CHeroWindowEx((SCREEN_WIDTH - 232) / 2,
                        (SCREEN_HEIGHT - 212) / 2, 232, 212,
                        SAVEBACK | DROP_SHADOW)
    {
        // Dead in retail (never read; SoD 3.1 /Od 0x584871, unconfirmed in Complete):
        // A zero-initialized local precedes the widget list.
        int unused = 0;
        Widgets.reserve(3);
        Widgets.push_back(new bitmapBorder(
            0, 0, width, height, BACKGROUND_ID,
            DATA_COMPGEN(0x0067f4e8, highScoreNameBackground, "HighName.pcx"),
            widget::BITMAP_BORDER));

        field1 = new CHighScoreEdit(
            18, 105, 199, 23, maxChars1,
            DATA_COMPGEN(0x00691210, highScoreInputEmptyText, ""),
            DATA_COMPGEN(0x0065f2f8, highScoreSmallFont, "smalfont.fnt"),
            font::WHITE, font::VERT_CENTER_JUSTIFIED, NULL, 0, FIELD1_ID,
            widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        header1 = new textWidget(
            13, 13, 205, 100, (*GameText)[GENERAL_TEXT_HIGH_SCORE_NAME_PROMPT],
            DATA_COMPGEN(0x0065f2f8, highScoreSmallFont, "smalfont.fnt"),
            font::WHITE, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
        Widgets.push_back(field1);
        Widgets.push_back(header1);
        Widgets.push_back(new button(
            84, 143, 64, 32, OKAY_ID,
            DATA_COMPGEN(0x0067f4dc, highScoreOkayButton, "mubchck.def"),
            0, 1, false, KEYCODE_ENTER, widget::BUTTON));

        rollover = new textWidget(
            8, 186, 216, 18, NULL,
            DATA_COMPGEN(0x0065f2f8, highScoreSmallFont, "smalfont.fnt"),
            font::PRIMARY, ROLLOVER_ID, font::CENTER_JUSTIFIED, 32, widget::TEXT_WIDGET);
        Widgets.push_back(rollover);

        AddWidgetsToMessageStream();
        SetFocus(field1->id);
        field1->SetFocus(true);
        field1->SetAutoDraw(true);
    }

    VA(0x004e9740, 0x4E)
    DC_ADDRESS(0x0d914c, 0x44)
    MAC_ADDRESS(0x10af38, 0x78)
    OD_ADDRESS(0x584eb0, 0x59)
    DC_LOC(329, 3)
    virtual ~CHSInputDlg()
    {
        delete_widgets();
    }

    VA(0x004e9790, 0x53)
    DC_ADDRESS(0x0d9190, 0x3c)
    MAC_ADDRESS(0x10c190, 0x90)
    DC_LOC(334, 20)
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
    DC_ADDRESS(0x0d91cc, 0x38)
    DC_LOC(357, 10)
    bool OnOK()
    {
        if (field1->status & widget::WIDGET_ACTIVE) {
            if (!strlen(field1->GetText()))
                return false;
        }
        return true;
    }

    VA(0x004e97f0, 0x04)
    DC_ADDRESS(0x0d9204, 0x6)
    MAC_ADDRESS(0x10c228, 0x8)
    OD_ADDRESS(0x584ff0, 0x19)
    DC_LOC(369, 1)
    virtual textWidget* GetRolloverWidget()
    {
        return rollover;
    }
};
SIZE(CHSInputDlg, 0x5c);

VA(0x004e8fb0, 0xBD)
DC_ADDRESS(0x0d7a08, 0xc4)
MAC_ADDRESS(0x10a668, 0xe4)
OD_ADDRESS(0x584040, 0x178)
DC_LOC(615, 14)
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

VA(0x004e9070, 0x1C)
DC_ADDRESS(0x0d7acc, 0x3a)
MAC_ADDRESS(0x10a74c, 0x40)
OD_ADDRESS(0x584220, 0x34)
DC_LOC(637, 3)
highScoreManager::highScoreManager()
{
    m_highScoreType = SCORE_STANDARD;
}

VA(0x004e9090, 0x07)
DC_ADDRESS(0x0d7b08, 0x20)
MAC_ADDRESS(0x10a78c, 0x48)
OD_ADDRESS(0x584270, 0x1c)
DC_LOC(648, 2)
highScoreManager::~highScoreManager()
{
}

// CampHigh.txt supplies the defaults before this read. A short
// HiScore.dat overwrites only the bytes the read returns.
VA(0x004e90a0, 0x66)
DC_ADDRESS(0x0d7b28, 0x5e)
MAC_ADDRESS(0x10a7d4, 0xa4)
OD_ADDRESS(0x5842a0, 0x86)
DC_LOC(658, 44)
int highScoreManager::Open(int newPriority)
{
    char path[351];
    sprintf(path,
            DATA_COMPGEN(0x00660358, highScorePathFormat, "%s%s"),
            DATA_COMPGEN(0x00677d88, highScoreDataDirectory, ".\\DATA\\"),
            HISCORE_FILENAME);
    int file = ::open(path, _O_BINARY);
    if (file != -1) {
        ::read(file, m_highScores, sizeof(m_highScores));
        ::close(file);
    }
    return 0;
}

DC_ADDRESS(0x0d7b88, 0x44)
MAC_ADDRESS(0x10a878, 0x4)
DC_LOC(711, 2)
void highScoreManager::Close()
{
}

DC_ADDRESS(0x0d7bcc, 0x4)
MAC_ADDRESS(0x10a87c, 0x8)
DC_LOC(721, 2)  // DC stub
int highScoreManager::Main(message& msg)
{
    return 0;
}

VA(0x004e9110, 0xC0)
DC_ADDRESS(0x0d7bd0, 0x22)
MAC_ADDRESS(0x10a884, 0x38)
OD_ADDRESS(0x584390, 0x64)
DC_LOC(732, 4)
void highScoreManager::ViewHiScore()
{
    THighScoreWindow high_score_window;
    high_score_window.DoModal();
}

// Save both lists after adding a result or restoring the defaults.
DC_ADDRESS(0x0d7bf4, 0x46)
MAC_ADDRESS(0x10a8bc, 0xc4)
DC_LOC(738, 28)
void WriteHighScores()
{
    char cBuf[351];
    sprintf(cBuf,
        DATA_COMPGEN(0x00660358, highScorePathFormat, "%s%s"),
        DATA_COMPGEN(0x00677d88, highScoreDataDirectory, ".\\DATA\\"),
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

// Higher scores move ahead of lower scores. Ties stay behind the
// existing entries. Cheating puts a result straight into row 11.
//
//     insert at rank 3 (example)
//     rank      1   2   3   4    ...   10   11
//     before    A   B   C   D    ...    J    K
//     after     A   B  new  C    ...    I    J
VA(0x004e91d0, 0x4CC)
DC_ADDRESS(0x0d7c3c, 0x1d0)
MAC_ADDRESS(0x10a980, 0x5b8)
DC_LOC(772, 54)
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

VA_COMPGEN(0x004e9800, 0x21, SCALAR_DELETING_DTOR, CHSInputDlg)

// Evidence: Chinese SoD's jump table fits the TCreatureType return.
// Dreamcast's earlier declaration returns int.
VA(0x004e9830, 0x48)
DC_ADDRESS(0x0d7e0c, 0x2e)
MAC_ADDRESS(0x10afd0, 0x54)
OD_ADDRESS(0x585060, 0x57)
DC_LOC(837, 12)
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
//
// Evidence: Mac 0x10b024 and Chinese SoD 0x585710 retain this helper.
MAC_ADDRESS(0x10b024, 0x60)
static const char* highScoreCreatureImageName(int index, int scoreType)
{
    int score = gpHighScoreManager->m_highScores[scoreType][index].m_score;
    TCreatureType monsterType = highScoreManager::GetMonType(score, scoreType);
    CObjectType* type = gpGame->worldMap.get_type(MONSTER, monsterType);
    return type->ImageName.c_str();
}

// Build both lists up front. Only the selected list starts visible.
VA(0x004e9880, 0x506)
DC_ADDRESS(0x0d7e3c, 0x5c4)
MAC_ADDRESS(0x10b084, 0x684)  // vtable/global/widget/resource xrefs
DC_LOC(858, 72)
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
        DATA_COMPGEN(0x0067f538, highScoreExitButton, "HiScExt.def"),
        0, 1, false, KEYCODE_ENTER, widget::BUTTON);
    okay->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(okay);
    Widgets.push_back(new button(
        726, 114, 41, 199, RESET_ID,
        DATA_COMPGEN(0x0067f52c, highScoreResetButton, "HiScRes.def"),
        0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        31, 114, 41, 199, CAMPAIGN_ID,
        DATA_COMPGEN(0x0067f520, highScoreCampaignButton, "HiScCam.def"),
        0, 1, false, KEYCODE_C, widget::BUTTON));
    Widgets.push_back(new button(
        31, 346, 41, 199, STANDARD_ID,
        DATA_COMPGEN(0x0067f514, highScoreStandardButton, "HiScSta.def"),
        0, 1, false, KEYCODE_S, widget::BUTTON));

    memset(CreatureFrames, 0, sizeof(CreatureFrames));
    for (i = 0; i < SCORE_ROWS; ++i) {
        // Dead in retail (never read; SoD 3.1 /Od 0x58535b, unconfirmed in
        // Complete): highScoreCreatureImageName looks up the row again.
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
        // Dead in retail (never read; SoD 3.1 /Od 0x58543e, unconfirmed in Complete):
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
        DATA_COMPGEN(0x0067f504, highScoreBackground0, "hiscore2.pcx"));
    hiScoreBack[SCORE_STANDARD] = ResourceManager::GetBitmap816(
        DATA_COMPGEN(0x0067f4f8, highScoreBackground1, "hiscore.pcx"));

    for (int row = 0; row < SCORE_ROWS; ++row) {
        g_highScoreDialog->Creatures[g_highScoreDialog->bIsStandard][row]
            ->show();
    }
}

DC_ADDRESS(0x0d8400, 0x22)
MAC_ADDRESS(0x10b708, 0x44)
DC_LOC(940, 5)
void THighScoreWindow::DoModal()
{
    Update();
    gpWindowManager->DoDialog(this, HighScoreWindowHandler, 0);
}

VA_COMPGEN(0x004e9d90, 0x21, SCALAR_DELETING_DTOR, THighScoreWindow)

VA(0x004e9dc0, 0x81)
DC_ADDRESS(0x0d8424, 0x76)
MAC_ADDRESS(0x10b74c, 0xd4)
DC_LOC(953, 7)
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
VA(0x004e9e50, 0x372)
DC_ADDRESS(0x0d849c, 0x3ac)
MAC_ADDRESS(0x10b820, 0x474)
DC_LOC(969, 42)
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

        sprintf(gText, DATA_COMPGEN(0x00660a1c, highScoreDecimalFormat, "%d"),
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

        sprintf(gText, DATA_COMPGEN(0x00660a1c, highScoreDecimalFormat, "%d"),
                bIsStandard ? currentRec.m_days : currentRec.m_score);
        medFont->DrawBoundedString(
            gText, gpWindowManager->screenBitmap,
            0x213, 0x35 + i * 0x32, bIsStandard ? 0x34 : 0x7a, 0x1a, color,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);

        if (bIsStandard) {
            sprintf(gText,
                    DATA_COMPGEN(0x00660a1c, highScoreDecimalFormat, "%d"),
                    currentRec.m_score);
            medFont->DrawBoundedString(
                gText, gpWindowManager->screenBitmap,
                0x259, 0x35 + i * 0x32, 0x34, 0x1a, color,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }
    }
}

// Switch all eleven rows before redrawing the selected list.
//
// Evidence: Dreamcast shows five rows at a time. Windows hides both
// icons in each row, then shows the one for the selected list.
DC_ADDRESS(0x0d8848, 0x126)
MAC_ADDRESS(0x10bc94, 0xe8)
DC_LOC(1014, 18)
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

VA(0x004ea1d0, 0x458)
DC_ADDRESS(0x0d8970, 0x3a4)
MAC_ADDRESS(0x10bd7c, 0x300)
DC_LOC(1034, 151)
static int HighScoreWindowHandler(message& msg)
{
    // Dead in retail (never read; confirmed in Complete): The hover
    // ID starts at -1 and is never updated.
    DATA(0x0067f4cc) static int lastIMHoverID = -1;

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

VA_COMPGEN(0x004ea630, 0x9F, VECTOR_RESERVE, widget)
