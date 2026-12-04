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

// ResetHighScores 0x4e8fb0 zeroes exactly 22 0x64-byte records, then copies
// two 41-byte strings and parses the dwords at +0x54/+0x58. AddScoreToHighScore
// 0x4e91d0 stores difficulty at +0x5c and its one-byte cheat latch at +0x60;
// the three trailing bytes remain padding.
// Semantic names below are retail-derived: AddScoreToHighScore 0x4e91d0
// copies the local player's edited name at +0, land at +0x29, and its
// score/days/difficulty arguments at +0x54/+0x58/+0x5c. No original record
// field spellings were recovered in the current DC/NH3API corpora.
struct HighScoreRec {
    char m_playerName[41];
    char m_land[41];
    int m_score;
    int m_days;
    int m_difficulty;
    unsigned char m_cheated;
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
SIZE(highScoreManager::HighScoreRec, 0x64);
SIZE(highScoreManager, 0x8d4);

// Retail oldmain opens this manager and invokes ViewHiScore through the
// pointer at 0x6993cc; kb.cpp owns the DATA definition.
extern highScoreManager* gpHighScoreManager;
DATA(0x0069955c) extern int gbShowHighScore;

// DC names the two eleven-entry icon arrays Creatures and their matching
// frame slots CreatureFrames.  Retail retains both arrays at +0x4c/+0xa4,
// but drops DC's intervening m_h_index dword: bIsStandard consequently lands
// at +0xfc, followed by iCreatureFrame/lLastServe at +0x100/+0x104.
// Its GetBitmap816 calls store the two captured backgrounds at +0x108/+0x10c;
// the destructor independently reads those same final two slots.
// DC retains UpdateCreatures as a free TU helper, preceding the handler.
static void UpdateCreatures();
// DC HighScoreWindowHandler is the (static) dialog callback the class
// befriends.
static int HighScoreWindowHandler(message& msg);
class THighScoreWindow : public heroWindow {
    // DC hiscore.cpp:1014-1031/1034-1184 directly reads/writes private
    // bIsStandard and lLastServe in these free functions; the class method
    // record contains no category/clock accessors. Retail 0x4ea1d0 agrees.
    friend void UpdateCreatures();
    friend int HighScoreWindowHandler(message& msg);

public:
    // The two family selectors and the reset control the constructor gives
    // ids 1001/1002/1003, and the three cases HighScoreWindowHandler's
    // deselect switch dispatches on (0x3e9/0x3ea/0x3eb at 0x4ea241).
    // The creature icons take eleven consecutive ids per family from the
    // two bases (Dreamcast STANDARD_CREATURE_1_ID..11_ID and
    // CAMPAIGN_CREATURE_1_ID..11_ID).
    enum EWidgetIDs {
        CAMPAIGN_ID = 1001,
        STANDARD_ID = 1002,
        RESET_ID = 1003,
        STANDARD_CREATURE_1_ID = 1004,
        CAMPAIGN_CREATURE_1_ID = 1015
    };

    iconWidget* Creatures[2][11];
    int CreatureFrames[2][11];

private:
    unsigned char bIsStandard;

public:

    THighScoreWindow();
    virtual ~THighScoreWindow();
    void DoModal();
    void Update();

private:
    int iCreatureFrame;
    unsigned long lLastServe;
    Bitmap816* hiScoreBack[2];
};
SIZE(THighScoreWindow, 0x110);

#endif  /* HOMM3_HISCORE_H */
