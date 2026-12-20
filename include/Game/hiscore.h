#ifndef HOMM3_HISCORE_H
#define HOMM3_HISCORE_H

#include "armygrp.h"
#include "basemgr.h"
#include "window.h"

enum EHighScoreTable {
    SCORE_CAMPAIGN = 0,
    SCORE_STANDARD = 1,
    SCORE_TABLE_COUNT
};

// A score outside the top ten can still appear in the final row.
enum EHighScoreRows {
    SCORE_RANKS = 10,
    SCORE_ROWS = SCORE_RANKS + 1
};

struct message;
class iconWidget;
class Bitmap816;
class highScoreManager : public baseManager {
public:
    // HiScore.dat contains two lists of eleven 100-byte records.
    // The eleventh row holds the most recent result outside the top ten
    // or the last entry displaced by a higher score.
    //
    //     offset in bytes    contents
    //        0..40           player name
    //       41..81           land or campaign name
    //       82..83           padding
    //       84, 88, 92       score, days, difficulty rating (4 bytes each)
    //       96               cheated
    //       97..99           padding
    //
    // Evidence: ResetHighScores and AddScoreToHighScore establish the
    // layout. The field names are inferred.
    struct HighScoreRec {
        char m_playerName[41];
        char m_land[41];
        int m_score;
        int m_days;
        int m_difficultyRating;
        bool m_cheated;
    };

    HighScoreRec m_highScores[SCORE_TABLE_COUNT][SCORE_ROWS];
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
    static TCreatureType GetMonType(int iScore, int iScoreType);
};
SIZE(highScoreManager::HighScoreRec, 0x64);
SIZE(highScoreManager, 0x8d4);

extern highScoreManager* gpHighScoreManager;
DATA(0x0069955c) extern int gbShowHighScore;

static void UpdateCreatures();
static int HighScoreWindowHandler(message& msg);
class THighScoreWindow : public heroWindow {
    // Both callbacks access this window's private state directly.
    friend void UpdateCreatures();
    friend int HighScoreWindowHandler(message& msg);

public:
    enum EWidgetIDs {
        TEXT_ID = 1000,
        CAMPAIGN_ID = 1001,
        STANDARD_ID = 1002,
        RESET_ID = 1003,
        STANDARD_CREATURE_1_ID = 1004,
        STANDARD_CREATURE_2_ID = 1005,
        STANDARD_CREATURE_3_ID = 1006,
        STANDARD_CREATURE_4_ID = 1007,
        STANDARD_CREATURE_5_ID = 1008,
        STANDARD_CREATURE_6_ID = 1009,
        STANDARD_CREATURE_7_ID = 1010,
        STANDARD_CREATURE_8_ID = 1011,
        STANDARD_CREATURE_9_ID = 1012,
        STANDARD_CREATURE_10_ID = 1013,
        STANDARD_CREATURE_11_ID = 1014,
        CAMPAIGN_CREATURE_1_ID = 1015,
        CAMPAIGN_CREATURE_2_ID = 1016,
        CAMPAIGN_CREATURE_3_ID = 1017,
        CAMPAIGN_CREATURE_4_ID = 1018,
        CAMPAIGN_CREATURE_5_ID = 1019,
        CAMPAIGN_CREATURE_6_ID = 1020,
        CAMPAIGN_CREATURE_7_ID = 1021,
        CAMPAIGN_CREATURE_8_ID = 1022,
        CAMPAIGN_CREATURE_9_ID = 1023,
        CAMPAIGN_CREATURE_10_ID = 1024,
        CAMPAIGN_CREATURE_11_ID = 1025,
        DOWN_ID = 1026,
        UP_ID = 1027
    };

    enum { NWIDGETS = 18 };

    THighScoreWindow();
    virtual ~THighScoreWindow();
    void DoModal();

    // Each list has a separate icon and animation frame per score.
    //
    // Evidence: Windows omits Dreamcast's m_h_index after these arrays.
    // The category flag is at +0xfc and the backgrounds at +0x108.
    iconWidget* Creatures[SCORE_TABLE_COUNT][SCORE_ROWS];
    int CreatureFrames[SCORE_TABLE_COUNT][SCORE_ROWS];
    void Update();

private:
    unsigned char bIsStandard;

    int iCreatureFrame;
    unsigned long lLastServe;
    Bitmap816* hiScoreBack[SCORE_TABLE_COUNT];
};
SIZE(THighScoreWindow, 0x110);

#endif  /* HOMM3_HISCORE_H */
