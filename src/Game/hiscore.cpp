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
int iLastSpot[2] = { -1, -1 };

// Each row gives the highest score still shown as that creature.
// Campaign scores are divided by five before this lookup.
//
// The creatures are the 118 of ids 0 to 117 in rising AI value from
// CRTRAITS.TXT, ties in id order, except that the first two rows have
// the Imp (50) before the Gremlin (44).
short g_highScoreCreatureTable[118][2] = {
    { 4, 42 },
    { 8, 28 },
    { 12, 98 },
    { 16, 70 },
    { 20, 43 },
    { 24, 56 },
    { 28, 84 },
    { 32, 29 },
    { 36, 85 },
    { 40, 0 },
    { 44, 71 },
    { 48, 57 },
    { 52, 99 },
    { 56, 58 },
    { 60, 14 },
    { 64, 1 },
    { 68, 2 },
    { 72, 100 },
    { 76, 59 },
    { 80, 86 },
    { 84, 15 },
    { 88, 16 },
    { 92, 72 },
    { 96, 101 },
    { 100, 44 },
    { 104, 30 },
    { 108, 3 },
    { 112, 88 },
    { 116, 31 },
    { 120, 87 },
    { 124, 17 },
    { 128, 18 },
    { 132, 73 },
    { 136, 45 },
    { 140, 89 },
    { 144, 32 },
    { 148, 60 },
    { 152, 104 },
    { 156, 105 },
    { 160, 61 },
    { 164, 115 },
    { 168, 113 },
    { 172, 19 },
    { 176, 74 },
    { 180, 114 },
    { 184, 4 },
    { 187, 112 },
    { 190, 46 },
    { 193, 75 },
    { 196, 47 },
    { 199, 33 },
    { 202, 90 },
    { 205, 6 },
    { 208, 48 },
    { 211, 5 },
    { 214, 49 },
    { 217, 8 },
    { 220, 22 },
    { 223, 76 },
    { 226, 20 },
    { 229, 21 },
    { 232, 106 },
    { 235, 62 },
    { 238, 34 },
    { 241, 77 },
    { 244, 7 },
    { 247, 116 },
    { 250, 91 },
    { 253, 35 },
    { 256, 107 },
    { 259, 9 },
    { 262, 50 },
    { 265, 117 },
    { 268, 63 },
    { 271, 23 },
    { 274, 78 },
    { 277, 64 },
    { 280, 36 },
    { 283, 102 },
    { 286, 37 },
    { 289, 92 },
    { 292, 103 },
    { 295, 79 },
    { 298, 65 },
    { 301, 93 },
    { 304, 51 },
    { 307, 94 },
    { 310, 108 },
    { 313, 95 },
    { 316, 109 },
    { 319, 80 },
    { 322, 81 },
    { 325, 52 },
    { 328, 24 },
    { 331, 53 },
    { 334, 10 },
    { 337, 38 },
    { 340, 25 },
    { 343, 66 },
    { 346, 11 },
    { 349, 67 },
    { 352, 39 },
    { 355, 96 },
    { 358, 68 },
    { 361, 40 },
    { 364, 110 },
    { 367, 69 },
    { 370, 82 },
    { 373, 26 },
    { 376, 12 },
    { 379, 54 },
    { 382, 111 },
    { 385, 97 },
    { 388, 55 },
    { 391, 41 },
    { 394, 27 },
    { 397, 83 },
    { 32767, 13 }
};

// Never read. The second
// table runs in descending score order. No caller identifies its mode.
//
// The creatures are the upgraded ones of the eight Restoration of
// Erathia towns, the seven levels in turn, each in town order, then the
// four elementals and the Gold and Diamond Golems (ids 112 to 117).
short g_highScoreCreatureTableDescending[62][2] = {
    { 9999, 1 },
    { 5800, 15 },
    { 5600, 29 },
    { 5400, 43 },
    { 5200, 57 },
    { 5000, 71 },
    { 4800, 85 },
    { 4600, 99 },
    { 4400, 3 },
    { 4200, 17 },
    { 4000, 31 },
    { 3800, 45 },
    { 3600, 59 },
    { 3400, 73 },
    { 3200, 87 },
    { 3000, 101 },
    { 2800, 5 },
    { 2600, 19 },
    { 2400, 33 },
    { 2200, 47 },
    { 2000, 61 },
    { 1900, 75 },
    { 1800, 89 },
    { 1700, 103 },
    { 1600, 7 },
    { 1500, 21 },
    { 1400, 35 },
    { 1300, 49 },
    { 1200, 63 },
    { 1100, 77 },
    { 1000, 91 },
    { 980, 105 },
    { 960, 9 },
    { 940, 23 },
    { 920, 37 },
    { 900, 51 },
    { 880, 65 },
    { 860, 79 },
    { 840, 93 },
    { 820, 107 },
    { 800, 11 },
    { 780, 25 },
    { 760, 39 },
    { 740, 53 },
    { 720, 67 },
    { 700, 81 },
    { 680, 95 },
    { 660, 109 },
    { 640, 13 },
    { 620, 27 },
    { 600, 41 },
    { 580, 55 },
    { 560, 69 },
    { 540, 83 },
    { 520, 97 },
    { 500, 111 },
    { 480, 112 },
    { 460, 113 },
    { 440, 114 },
    { 420, 115 },
    { 400, 116 },
    { 0, 117 }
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
    for (int i = 0; i < 11; ++i) {
        strncpy(m_highScores[1][i].m_playerName, gHighScoreStandardDefault[i][0],
                sizeof(m_highScores[1][i].m_playerName));
        strncpy(m_highScores[1][i].m_land, gHighScoreStandardDefault[i][1],
                sizeof(m_highScores[1][i].m_land));
        m_highScores[1][i].m_days = atoi(gHighScoreStandardDefault[i][2]);
        m_highScores[1][i].m_score = atoi(gHighScoreStandardDefault[i][3]);

        strncpy(m_highScores[0][i].m_playerName, gHighScoreCampaignDefault[i][0],
                sizeof(m_highScores[0][i].m_playerName));
        strncpy(m_highScores[0][i].m_land, gHighScoreCampaignDefault[i][1],
                sizeof(m_highScores[0][i].m_land));
        m_highScores[0][i].m_days = atoi(gHighScoreCampaignDefault[i][2]);
        m_highScores[0][i].m_score = atoi(gHighScoreCampaignDefault[i][3]);
    }
}

highScoreManager::highScoreManager()
{
    m_highScoreType = 1;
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

    if (!iHighScoreType && gpGame->sCampaign.is_cheater())
        cheater = true;

    if (cheater) {
        rank = 10;
    } else {
        for (rank = 0; rank < 10; ++rank) {
            if (iScore > scores[rank].m_score
                    || scores[rank].m_score == -1)
                break;
        }
    }

    int spot = rank;
    if (rank < 10) {
        for (int source = 9; source >= rank; --source)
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
    iLastSpot[iHighScoreType == 1] = spot;

    WriteHighScores();

    gbShowHighScore = 1;
    return 0;
}

TCreatureType highScoreManager::GetMonType(int iScore, int iScoreType)
{
    if (!iScoreType)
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

    bIsStandard = gpHighScoreManager->m_highScoreType == 1;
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
    for (i = 0; i < 11; ++i) {
        // Never read. highScoreCreatureImageName looks up the row again.
        highScoreManager::HighScoreRec& rec =
            gpHighScoreManager->m_highScores[1][i];
        Creatures[1][i] = new iconWidget(
            649, 26 + 50 * i, 64, 64, STANDARD_CREATURE_1_ID + i,
            highScoreCreatureImageName(i, 1),
            0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Creatures[1][i]->hide();
        Widgets.push_back(Creatures[1][i]);
    }
    for (i = 0; i < 11; ++i) {
        // Never read.
        // The helper looks up each campaign row again too.
        highScoreManager::HighScoreRec& rec =
            gpHighScoreManager->m_highScores[0][i];
        Creatures[0][i] = new iconWidget(
            649, 26 + 50 * i, 64, 64, CAMPAIGN_CREATURE_1_ID + i,
            highScoreCreatureImageName(i, 0),
            0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Creatures[0][i]->hide();
        Widgets.push_back(Creatures[0][i]);
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    hiScoreBack[0] = ResourceManager::GetBitmap816(
        "hiscore2.pcx");
    hiScoreBack[1] = ResourceManager::GetBitmap816(
        "hiscore.pcx");

    for (int row = 0; row < 11; ++row) {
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
    ResourceManager::Dispose(hiScoreBack[1]);
    ResourceManager::Dispose(hiScoreBack[0]);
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

    for (int i = 0; i < 11; ++i) {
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
    for (int row = 0; row < 11; ++row) {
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
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_RESET_HIGH_SCORES_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                    gpHighScoreManager->ResetHighScores();

                    WriteHighScores();

                    // Reset replaces the images but keeps the last highlighted
                    // row and the per-row animation counters.
                    for (int row = 0; row < 11; ++row) {
                        g_highScoreDialog->Creatures[1][row]->SetSprite(
                            highScoreCreatureImageName(row, 1));
                        g_highScoreDialog->Creatures[1][row]->SetIconFrame(0);
                        g_highScoreDialog->Creatures[0][row]->SetSprite(
                            highScoreCreatureImageName(row, 0));
                        g_highScoreDialog->Creatures[0][row]->SetIconFrame(0);
                    }
                }
                break;

            case DIALOG_RETURN_OK:
                endDialog = true;
                break;

            case THighScoreWindow::CAMPAIGN_ID:
                g_highScoreDialog->bIsStandard = 0;
                UpdateCreatures();
                break;

            case THighScoreWindow::STANDARD_ID:
                g_highScoreDialog->bIsStandard = 1;
                UpdateCreatures();
            }
        }
    } else {
        unsigned long now = GameTime::Get();
        if (GameTime::Elapsed(now, g_highScoreDialog->lLastServe) > 200) {
            g_highScoreDialog->lLastServe = now;
            for (int row = 0; row < 11; ++row) {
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
