#ifndef HOMM3_HISCORE_H
#define HOMM3_HISCORE_H

#include "basemgr.h"
#include "bitmap16.h"
#include "textntry.h"
#include "window.h"

class message;
class textWidget;
class iconWidget;
class Bitmap816;
class highScoreManager : public baseManager {
public:
struct HighScoreRec {
    char m_playerName[41];
    char m_land[41];
    int m_score;
    int m_days;
    int m_difficulty;
    bool m_cheated;
};

    HighScoreRec m_highScores[2][11];
    int m_highScoreType;

    highScoreManager();
    ~highScoreManager();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);

    void ResetHighScores();
    void ViewHiScore();
    int AddScoreToHighScore(int iScore, int iDays, int iDiffRating,
                            int iHighScoreType, const char* cLand);
    static int GetMonType(int iScore, int iScoreType);
};

extern highScoreManager* gpHighScoreManager;
extern int gbShowHighScore;

static void UpdateCreatures();
static int HighScoreWindowHandler(message& msg);
class THighScoreWindow : public heroWindow {
    friend void UpdateCreatures();
    friend int HighScoreWindowHandler(message& msg);

public:
    // The two family selectors and the reset control the constructor gives
    // ids 1001/1002/1003, and the three cases HighScoreWindowHandler's
    // deselect switch dispatches on (0x3e9/0x3ea/0x3eb). The creature
    // icons take eleven consecutive ids per family from the two bases.
    enum EWidgetIDs {
        CAMPAIGN_ID = 1001,
        STANDARD_ID = 1002,
        RESET_ID = 1003,
        STANDARD_CREATURE_1_ID = 1004,
        CAMPAIGN_CREATURE_1_ID = 1015
    };

    THighScoreWindow();
    virtual ~THighScoreWindow();
    void DoModal();

    iconWidget* Creatures[2][11];
    int CreatureFrames[2][11];
    void Update();

private:
    unsigned char bIsStandard;

    int iCreatureFrame;
    unsigned long lLastServe;
    Bitmap816* hiScoreBack[2];
};

#endif
