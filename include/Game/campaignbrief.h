#ifndef HOMM3_CAMPAIGNBRIEF_H
#define HOMM3_CAMPAIGNBRIEF_H

#include "playercount.h"
#include <string>
#include <vector>

#include "window.h"

class TAbstractFile;
struct CampaignScenarioPreview;

class bitmapBorder;
class button;
class coloredBorderFrame;
class iconWidget;
class type_func_button;
class type_text_scroller;

class t_scenario;
class t_campaign_header;

// A scenario's prologue or epilogue: the video, its sound and the subtitle
// text.
//
// Evidence: the SoD 3.1 jumps to its constructor, destructor, read and
// play (0x4f28f0, 0x4efb20, 0x4ef5e0, 0x4f3d50) fit t_campaign_movie as a
// global class; it was not nested in TCampaignBrief.
struct t_campaign_movie {
    int m_video;
    int m_audio;
    std::string m_subtitles;

    // Retail 0x488fb0, the thiscall t_campaign_state::playScenarioPrologue
    // makes on a scenario's prologue record.
    void play();
    void read(TAbstractFile* infile);
};

// Retail Complete diverges from the Dreamcast class after heroWindow, but
// fixes every field used by the campaign constructor and destructor.
class TCampaignBrief : public heroWindow {
public:
    // Dreamcast's EOtherWidgetIDs still identifies the widgets through
    // CHOICE_3_HIGHLIGHT_ID (231). Complete uses 229..231 for the sprite
    // versions of the three bonus pictures. AddBonusIcons assigns 232..234
    // to their selection frames and 235 to the first difficulty button.
    // These replace BONUS_TEXT_ID, ROLLOVER_ID, CAMPAIGN_DESCRIPTION_BUTTON_ID
    // and SCENARIO_DESCRIPTION_ID from the older layout.
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 100,
        CAMPAIGN_NAME_ID,
        CAMPAIGN_DESCRIPTION_ID,
        MAP_NAME_ID,
        MAP_DESCRIPTION_ID,
        HERO_FACE_ID,
        HERO_LEFT_ID,
        HERO_RITE_ID,
        ARTIFACT_ID,
        GOLD_ID,
        RESOURCE_ID,
        RESTART_ID,
        VIDEO_ID,
        ALLY_FLAG1_ID,
        ALLY_FLAG2_ID,
        ALLY_FLAG3_ID,
        ALLY_FLAG4_ID,
        ALLY_FLAG5_ID,
        ALLY_FLAG6_ID,
        ALLY_FLAG7_ID,
        ALLY_FLAG8_ID,
        ENEMY_FLAG1_ID,
        ENEMY_FLAG2_ID,
        ENEMY_FLAG3_ID,
        ENEMY_FLAG4_ID,
        ENEMY_FLAG5_ID,
        ENEMY_FLAG6_ID,
        ENEMY_FLAG7_ID,
        ENEMY_FLAG8_ID,
        WHICHMAP_ID,
        MAP_CONQUERED_1_ID,
        MAP_CONQUERED_2_ID,
        MAP_CONQUERED_3_ID,
        MAP_CONQUERED_4_ID,
        MAP_CONQUERED_5_ID,
        MAP_CONQUERED_6_ID,
        MAP_CONQUERED_7_ID,
        MAP_CONQUERED_8_ID,
        MAP_CONQUERED_9_ID,
        MAP_CONQUERED_10_ID,
        MAP_CONQUERED_11_ID,
        MAP_CONQUERED_12_ID,
        MAP_CONQUERED_13_ID,
        MAP_CONQUERED_14_ID,
        MAP_CONQUERED_15_ID,
        MAP_CONQUERED_16_ID,
        MAP_CONQUERED_17_ID,
        MAP_CONQUERED_18_ID,
        MAP_CONQUERED_19_ID,
        MAP_CONQUERED_20_ID,
        MAP_CONQUERED_21_ID,
        MAP_CONQUERED_22_ID,
        MAP_CONQUERED_23_ID,
        MAP_CONQUERED_24_ID,
        MAP_CONQUERED_25_ID,
        MAP_CONQUERED_26_ID,
        MAP_CONQUERED_27_ID,
        MAP_CONQUERED_28_ID,
        MAP_CONQUERED_29_ID,
        MAP_CONQUERED_30_ID,
        MAP_CONQUERED_31_ID,
        MAP_CONQUERED_32_ID,
        MAP_ENABLED_1_ID,
        MAP_ENABLED_2_ID,
        MAP_ENABLED_3_ID,
        MAP_ENABLED_4_ID,
        MAP_ENABLED_5_ID,
        MAP_ENABLED_6_ID,
        MAP_ENABLED_7_ID,
        MAP_ENABLED_8_ID,
        MAP_ENABLED_9_ID,
        MAP_ENABLED_10_ID,
        MAP_ENABLED_11_ID,
        MAP_ENABLED_12_ID,
        MAP_ENABLED_13_ID,
        MAP_ENABLED_14_ID,
        MAP_ENABLED_15_ID,
        MAP_ENABLED_16_ID,
        MAP_ENABLED_17_ID,
        MAP_ENABLED_18_ID,
        MAP_ENABLED_19_ID,
        MAP_ENABLED_20_ID,
        MAP_ENABLED_21_ID,
        MAP_ENABLED_22_ID,
        MAP_ENABLED_23_ID,
        MAP_ENABLED_24_ID,
        MAP_ENABLED_25_ID,
        MAP_ENABLED_26_ID,
        MAP_ENABLED_27_ID,
        MAP_ENABLED_28_ID,
        MAP_ENABLED_29_ID,
        MAP_ENABLED_30_ID,
        MAP_ENABLED_31_ID,
        MAP_ENABLED_32_ID,
        MAP_SELECTED_1_ID,
        MAP_SELECTED_2_ID,
        MAP_SELECTED_3_ID,
        MAP_SELECTED_4_ID,
        MAP_SELECTED_5_ID,
        MAP_SELECTED_6_ID,
        MAP_SELECTED_7_ID,
        MAP_SELECTED_8_ID,
        MAP_SELECTED_9_ID,
        MAP_SELECTED_10_ID,
        MAP_SELECTED_11_ID,
        MAP_SELECTED_12_ID,
        MAP_SELECTED_13_ID,
        MAP_SELECTED_14_ID,
        MAP_SELECTED_15_ID,
        MAP_SELECTED_16_ID,
        MAP_SELECTED_17_ID,
        MAP_SELECTED_18_ID,
        MAP_SELECTED_19_ID,
        MAP_SELECTED_20_ID,
        MAP_SELECTED_21_ID,
        MAP_SELECTED_22_ID,
        MAP_SELECTED_23_ID,
        MAP_SELECTED_24_ID,
        MAP_SELECTED_25_ID,
        MAP_SELECTED_26_ID,
        MAP_SELECTED_27_ID,
        MAP_SELECTED_28_ID,
        MAP_SELECTED_29_ID,
        MAP_SELECTED_30_ID,
        MAP_SELECTED_31_ID,
        MAP_SELECTED_32_ID,
        CHOICE_1_ID,
        CHOICE_2_ID,
        CHOICE_3_ID,
        CHOICE_1_HIGHLIGHT_ID,
        CHOICE_2_HIGHLIGHT_ID,
        CHOICE_3_HIGHLIGHT_ID,
        // Each choice has a bitmap, a sprite and a selection frame.
        FIRST_BONUS_BORDER_ID = 232,
        SECOND_BONUS_BORDER_ID,
        LAST_BONUS_BORDER_ID
    };
    // SoD and Complete have a separate difficulty control after the three choices.
    // These names and the grouping are inferred from AddBonusIcons.
    enum ECompleteDifficultyId {
        DIFFICULTY_EASY_ID = 235,
        DIFFICULTY_NORMAL_ID,
        DIFFICULTY_HARD_ID,
        DIFFICULTY_EXPERT_ID,
        DIFFICULTY_IMPOSSIBLE_ID,
        DIFFICULTY_DECREASE_ID,
        DIFFICULTY_INCREASE_ID,
        CHOOSE_BONUS_TEXT_ID,
        WIDGET_ID_END                   // one past the last widget id
    };
    enum { NWIDGETS = 80 };

    unsigned short* zBuffer;
    int oldVolume;
    std::vector<CampaignScenarioPreview> m_scenarios;
    t_campaign_header* m_campaign;
    int m_field68;
    int m_selectedScenario;
    coloredBorderFrame* m_startBonusBorders[CHOICE_3_ID - CHOICE_1_ID + 1];
    bitmapBorder* m_bitmapBonusImages[CHOICE_3_ID - CHOICE_1_ID + 1];
    iconWidget* m_spriteBonusImages[CHOICE_3_ID - CHOICE_1_ID + 1];
    button* m_difficultyButtons[5];
    type_func_button* m_difficultyDecrButton;
    type_func_button* m_difficultyIncrButton;
    type_text_scroller* m_scroller;

    TCampaignBrief(bool newCampaign, bool bViewFromGame);
    virtual ~TCampaignBrief();
    void AddBonusIcons();
    void UpdateBonusIcons();
    void DoModal();
    void Select(int which);
    void ClearSelected();
    void ResetMapAndDescription(int which);
    void SetHumanSlot();
    void SetupCurrentTerritory();
    void UpdateAllyEnemyFlags();

private:
    static int message_handler(message& msg);
    static int decrease_difficulty(message& msg);
    static int increase_difficulty(message& msg);
    void update_difficulty();

    // Dreamcast also declared ShowTerritorySmacker here. Windows uses
    // t_campaign_state::playScenarioPrologue and playScenarioEpilogue instead.
    int convertID2HelpID(int id) const;
};
SIZE(t_campaign_movie, 0x18);
SIZE(TCampaignBrief, 0xb4);

#endif  /* HOMM3_CAMPAIGNBRIEF_H */
