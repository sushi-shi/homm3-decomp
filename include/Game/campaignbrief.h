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

// Shared saved game snapshot.
extern game* saveHeader;

class bitmapBorder;
class button;
class coloredBorderFrame;
class iconWidget;
class type_func_button;
class type_text_scroller;

// The scenario's "starting options" chooser, and it is a HIERARCHY: three
// concrete 13-slot vftables sit under an abstract root whose six
// unimplemented slots are __purecall and whose slots 5, 7 and 12 carry
// real shared bodies.
//   slot 1 -> the element's building predicate (t_start_bonus+0x04)
//   slot 2 -> the element COUNT, `(_Last - _First) / 4`
//   slot 3 -> the element's icon .def name (t_start_bonus+0x08)
//   slot 4 -> the element's icon frame  (t_start_bonus+0x0c)
//   slot 6 -> the element's description (t_start_bonus+0x10)
//   slot 9 -> the list reader (the type byte 0..7 switch)
//   slot 10 -> Apply on the element campaign.briefingChoice selects
//   slot 11 -> SetTown from the map header's own main-town type
// Slots 5, 7 and 12 keep ordinal-derived names because only their bodies,
// not their callers, are decoded; their first parameter is the same opaque
// per-scenario record in all three.
class t_scenario_start_options;

class TCampaignBrief : public heroWindow {
public:
    struct ScenarioStruct;
    struct CampaignHeaderStruct;

    struct MapTextStruct {
        int m_video;
        int m_audio;
        std::string m_subtitles;

        void play();
        void read(TAbstractFile* infile);
    };

    // StartScenario passes this exact nested record to game::NewMap.
    struct ScenarioStruct {
        std::string m_name;
        int m_offset;

    private:
        // Stored map-data span, not inflated output size.
        // ScenarioStruct::read owns its only write; callers query the span
        // or hasMap.
        int m_mapDataSize;

    public:
        std::vector<bool> m_prerequisites;

        std::string m_regionDesc;

    public:
        signed char m_regionColor;
        signed char m_difficulty;
        MapTextStruct* m_prologue;
        MapTextStruct* m_epilogue;
        bool m_retainXp;
        bool m_retainPskills;
        bool m_retainSskills;
        bool m_retainSpellbook;
        bool m_retainArtifacts;

    private:
        // Per-player crossover hero counts: applyCampaignMapHeader copies
        // each player slot's m_defaultPlaceholders here. External
        // initialization uses the setter; scenario queries own the reads.
        int m_crossoverHeroCounts[kNumPlayers];

    public:
        // The installed MSL THeroID clear matches all 56 native bytes.
        std::vector<THeroID> m_heroPlaceholders;
        std::bitset<kNumCreatureTypes> m_crossoverCreatures;
        std::bitset<kNumArtifacts> m_crossoverArtifacts;

    private:
        // Owned by this scenario: read constructs it and the destructor
        // deletes it. External setup mutates the option through its API;
        // callers never replace the owned pointer.
        t_scenario_start_options* m_options;
        void readStartOption(TAbstractFile* infile);

    public:
        // Header placement serves both TUs.
        t_scenario_start_options* getStartOptions() { return m_options; }
        const t_scenario_start_options* getStartOptions() const { return m_options; }
        int getStartOptionCount() const;
        // Forwards to the owned option record like getStartOptionCount and
        // getBonusText. UpdateAllyEnemyFlags' evaluation order needs the
        // choice as this query's argument.
        int getStartOptionPlayer(int choice) const;

        ScenarioStruct();
        // Reads one scenario record out of the campaign stream. The
        // second argument is the region's own scenario count (the
        // prerequisite bitmap's width) and the third the campaign file
        // version.
        void read(TAbstractFile* infile, int numScenarios,
                  int campaignVersion);
        // Complete's campaign-map loader calls this on the selected
        // scenario record for each matching map hero placeholder.
        void initializeCrossoverHero(HeroPlaceholderData* placeholder,
                                     hero* sourceHero);
        void placeStartingHero(HeroPlaceholderData* placeholder);
        void placeCrossoverHeroes();
        void giveCrossoverArtifacts();
        // The campaign-header wrapper below is its sole direct caller.
        void startScenario(std::streambuf* stream, int option);
        void playText(bool epilogue);
        bool prerequisitesMet() const;
        std::string getRegionDescription() const;
        std::string getBonusText(CampaignHeaderStruct* campaign, int option);
        ~ScenarioStruct();
        void loadMapHeader(std::streambuf* stream, NewSMapHeader* mapHeader,
                           int which);
        // This output plane is only cleared, set and tested for membership.
        void markCrossoverHeroes(bool* wanted);
        int getCrossoverHeroCount(int player) const
        {
            return m_crossoverHeroCounts[player];
        }
        void setCrossoverHeroCount(int player, int count)
        {
            m_crossoverHeroCounts[player] = count;
        }
        // The loader needs the scalar span to advance its stream offset.
        int getMapDataSize() const { return m_mapDataSize; }
        signed char getDifficulty() const { return m_difficulty; }
        // The briefing constructor's region loop reads the colour
        // through it.
        signed char getRegionColor() const { return m_regionColor; }
        void setOffset(int offset) { m_offset = offset; }
        bool hasMap() const { return getMapDataSize() > 0; }
        int getMaxCrossoverHeroes() const;
        bool usesCrossoverPool(int pool) const;
    };

    struct CampaignHeaderStruct {
        // Complete's Load body sets OPEN_FAILED when its reader factory
        // returns null and VERSION_UNSUPPORTED when campaign_version < 4.
        enum EFileError {
            CAMPAIGN_FILE_OK = 0,
            CAMPAIGN_FILE_OPEN_FAILED = 1,
            CAMPAIGN_FILE_VERSION_UNSUPPORTED = 2
        };

        EFileError m_fileError;

        std::string m_fileName;

    public:
        int m_campaignVersion;
        int m_regionMap;

        std::string m_campaignName;
        std::string m_campaignDesc;
        std::vector<ScenarioStruct*> m_scenarios;

    public:
        unsigned char* m_data;
        std::streambuf* m_stream;
        bool m_variableDifficulty;
        int m_campaignMusic;

        CampaignHeaderStruct(const char* filename);
        ~CampaignHeaderStruct();
        bool load();
        bool loadScenario(int which, NewSMapHeader* mapHeader);
        std::string getCampaignName() const;
        std::string getCampaignDescription() const;
        std::string getFileName() const;
        void startMusic();
        void getAvailableScenarios(unsigned char* available) const;
        void startScenario(int which, int option);
        void playScenarioText(int which, bool epilogue);
        void freeData();
        int getNumMaps() const;
        void markRequiredCampaignHeroes(bool* wanted) const;
        // Signed count boundary shared by briefing selection and pool pruning.
        int getScenarioCount() const { return m_scenarios.size(); }
        int getRegionMap() const { return m_regionMap; }
        ScenarioStruct* getScenario(int which) { return m_scenarios[which]; }
        // The player slot a scenario's start option hands the briefing choice
        // to. CampaignBriefHandler's OK arm asks the header in one call.
        int getStartOptionPlayer(int which, int choice)
        {
            return getScenario(which)->getStartOptionPlayer(choice);
        }

        void clearScenarios();

    private:
        void readScenario(TAbstractFile* file, int numScenarios, ScenarioStruct*& scenario);
    };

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
    // The rest of Complete's bonus row (AddBonusIcons).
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
    // The handler reaches the three start-bonus frames through this accessor
    // when it moves the selection.
    coloredBorderFrame* getStartBonusBorder(int which) { return m_startBonusBorders[which]; }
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
    friend int CampaignBriefHandler(message& msg);
    void ShowTerritorySmacker(unsigned char evilPost);
    int convertID2HelpID(int id) const;
};

#endif
