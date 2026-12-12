#ifndef HOMM3_CAMPAIGNBRIEF_H
#define HOMM3_CAMPAIGNBRIEF_H

#include "playercount.h"
#include <bitset>
#include <string>
#include <vector>

#include "window.h"
#include "hero.h"

class game;
class NewSMapHeader;
class TAbstractFile;
struct HeroPlaceholderData;
struct CampaignScenarioPreview;

// Shared saved game snapshot; original Dreamcast name: saveHeader.
// campaignbrief.cpp owns retail 0x69fdc4.
extern game* saveHeader;

class bitmapBorder;
class button;
class coloredBorderFrame;
class iconWidget;
class type_func_button;
class type_text_scroller;

// Retail's vector insert and constructor cleanup both prove this exact
// source-level aggregate: a NewSMapHeader, the trivially copied setup record,
// and one availability byte at +0x4d0.

// The scenario's "starting options" chooser, and it is a HIERARCHY: three
// concrete 13-slot vftables (0x63d98c, 0x63dad8, 0x63db0c) sit under an
// abstract root at 0x63d958 whose six unimplemented slots are __purecall
// and whose slots 5, 7 and 12 carry real shared bodies (0x484f80,
// 0x485090, 0x485000). The SLOT ROLES read straight off 0x63d98c, the
// start-BONUS option, whose every override is a one-line forward to one
// element of a std::vector<t_start_bonus*> at this+8:
//   slot 1 -> the element's building predicate (t_start_bonus+0x04)
//   slot 2 -> the element COUNT, `(_Last - _First) / 4`
//   slot 3 -> the element's icon .def name (t_start_bonus+0x08)
//   slot 4 -> the element's icon frame  (t_start_bonus+0x0c)
//   slot 6 -> the element's description (t_start_bonus+0x10)
//   slot 9 -> the list reader (the type byte 0..7 switch)
//   slot 10 -> Apply on the element campaign.briefingChoice selects
//   slot 11 -> SetTown from the map header's own main-town type
// and the player the whole list belongs to is the dword at +4, byte-proven
// three ways: the reader stores the FIRST byte it reads there, slot 10
// hands it to t_start_bonus::Apply as `whichPlayer`, and slot 11 indexes
// `header->playerSlotAttributes[+4]` with the 0x44 stride.
// The class names are native (the Mac RTTI records them; see
// customcampaign.h); the slot and method names are role inventions, since
// customcampaign.obj has no Dreamcast twin. Slots 5, 7 and 12 keep
// ordinal-derived names because only their bodies, not their callers, are
// decoded; their first parameter is the same opaque per-scenario record in
// all three (it carries a byte vector at +0x18, an int row at +0x4c, a
// vector at +0x70 and a five-dword bit block at +0x90).
class t_scenario_start_options;

// Retail Complete diverges from the Dreamcast class after heroWindow, but
// fixes every field used by the campaign constructor and destructor.
class TCampaignBrief : public heroWindow {
public:
    struct ScenarioStruct;
    struct CampaignHeaderStruct;

    struct MapTextStruct {
        int m_video;
        int m_audio;
        std::string m_subtitles;

        // Retail 0x488fb0, the thiscall SCampaign::PlayScenarioPrologue
        // makes on a scenario's prologue record (name provisional).
        void play();
        void read(TAbstractFile* infile);
    };

    // Dreamcast's LF_FIELDLIST preserves this complete nested enum.  The
    // Complete constructor independently uses the same 100..235 ranges for
    // the background, campaign text, flags and three region-image states.
    // Keeping the names in the class also restores the real C1 declaration
    // environment instead of steering /Ob2 from a stripped-down surrogate.
    //
    // Complete's bonus row diverges from the Dreamcast roster after
    // CHOICE_3_ID. AddBonusIcons still gives 226..228 to the three bitmap
    // pictures, but 229..231 are the sprite form of the same pictures,
    // 232..234 the selection frames, 235..239 the difficulty buttons,
    // 240 and 241 the difficulty arrows and 242 the caption. The Dreamcast
    // names at 229..235 describe the older layout. ECompleteBonusBorderId
    // describes the borders that AddBonusIcons gives to the Windows choices.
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
        BONUS_TEXT_ID,
        ROLLOVER_ID,
        CAMPAIGN_DESCRIPTION_BUTTON_ID,
        SCENARIO_DESCRIPTION_ID
    };
    enum ECompleteBonusBorderId {
        FIRST_BONUS_BORDER_ID = 232,
        SECOND_BONUS_BORDER_ID,
        LAST_BONUS_BORDER_ID
    };
    // The rest of Complete's bonus row (AddBonusIcons). The names are the
    // project's: Dreamcast predates these widgets.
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
    CampaignHeaderStruct* m_campaign;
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
    void updateDifficultyButtons();

private:
    // The Dreamcast procedure is S_LPROC32 (file-static) yet calls this
    // private helper, proving the owning header grants it friendship;
    // campaignbrief.cpp declares the static ahead of this header so the
    // friend binds to it.
    friend int CampaignBriefHandler(message& msg);
    // The DC class type contains this private member in addition to the
    // same-named file-scope helper emitted by campaignbrief.obj.
    void ShowTerritorySmacker(unsigned char evilPost);
    int convertID2HelpID(int id) const;
};
SIZE(TCampaignBrief::MapTextStruct, 0x18);
SIZE(TCampaignBrief, 0xb4);

#endif  /* HOMM3_CAMPAIGNBRIEF_H */
