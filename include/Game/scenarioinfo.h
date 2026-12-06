#ifndef HOMM3_SCENARIOINFO_H
#define HOMM3_SCENARIOINFO_H

#include "playercount.h"
#include "advmgr_popup.h"

class CSprite;
class Bitmap816;

class CScenarioInfoDlg : public CAdvPopup {
public:
    enum EWidgetIDs {
        SCENARIO_INFO_ALLY_FIRST_ID = 112,
        SCENARIO_INFO_ENEMY_FIRST_ID = 120,
        SCENARIO_INFO_ACCEPT_ID = 188,
        SCENARIO_INFO_HERO_FIRST_ID = 362,
        SCENARIO_INFO_TOWN_FIRST_ID = 370,
        SCENARIO_INFO_BONUS_FIRST_ID = 378,
        SCENARIO_INFO_TEAM_ID = 387,
        SCENARIO_INFO_PLAYER_ROW_FIRST_ID = 390
    };

    CSprite* VictoryIcon;
    CSprite* LossIcon;
    CSprite* TownPix;
    CSprite* bonusSprite;
    Bitmap816* Panels[kNumPlayers];
    Bitmap816* Flags[kNumPlayers];
    CSprite* heroSpecificAbility;

    CScenarioInfoDlg();
    virtual ~CScenarioInfoDlg();
    void UpdateAllyEnemyFlags();
    virtual bool ProcessRightSelect(int id);
    virtual int OnWidgetDeselect(int id, bool& bExitFlag);
    void SetDifficultyHiLite();
};

#endif
