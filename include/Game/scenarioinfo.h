#ifndef HOMM3_SCENARIOINFO_H
#define HOMM3_SCENARIOINFO_H

#include "fixed_ints.h"
#include "playercount.h"
#include "advmgr_popup.h"

class CSprite;
class Bitmap816;

// The dialog shares the condition and player artwork across all rows.
// Each row holds its own hero portrait.
class CScenarioInfoDlg : public CAdvPopup {
public:
    CSprite* VictoryIcon;
    CSprite* LossIcon;
    CSprite* TownPix;
    CSprite* bonusSprite;
    Bitmap816* Panels[kNumPlayers];
    Bitmap816* Flags[kNumPlayers];
    CSprite* heroSpecificAbility;

    CScenarioInfoDlg();
    virtual ~CScenarioInfoDlg();
    virtual i32 OnWidgetDeselect(i32 id, bool& bExitFlag);
    void UpdateAllyEnemyFlags();
    virtual bool ProcessRightSelect(i32 id);
    void SetDifficultyHiLite();
};

#endif
