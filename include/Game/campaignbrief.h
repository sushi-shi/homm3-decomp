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
// NAMES ARE ROLE INVENTIONS: customcampaign.obj has no Dreamcast twin and
// no RTTI descriptor names any of these classes. Slots 5, 7 and 12 keep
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

    // StartScenario passes this exact nested record to game::NewMap.
    struct ScenarioStruct {
        std::string m_name;
        int m_offset;

    private:
        // Stored map-data span, not inflated output size: Mac 0x97310 adds
        // this field to the underlying stream offset before loadMapHeader
        // opens the next inflater. Retail tests it with signed jle.
        // ScenarioStruct::read owns its only write; callers query the span
        // or hasMap. The original name is unknown.
        int m_mapDataSize;

    public:
        // Mac reads this plane through MSL's packed vector<bool> (0x9d354
        // insert, 0x99fb8 test). VC6's std::vector<bool> is the primary
        // template over one-byte bools (only vector<bool,
        // allocator<unsigned int>> is the packed _Bvector), which is what
        // GetAvailableScenarios (0x488f00) walks: byte elements at +0x1c
        // and the prologue pointer at +0x3c.
        std::vector<bool> m_prerequisites;

        std::string m_regionDesc;

    public:
        signed char m_regionColor;
        signed char m_difficulty;
        // The loader reads regionColor/difficulty as bytes at +0x38/39;
        // prologue starts at +0x3c.
        MapTextStruct* m_prologue;
        MapTextStruct* m_epilogue;
        bool m_retainXp;
        bool m_retainPskills;
        bool m_retainSskills;
        bool m_retainSpellbook;
        bool m_retainArtifacts;
        // The loader expands five retention bits into booleans at +0x44..48;
        // m_crossoverHeroCounts starts at +0x4c.

    private:
        // Per-player crossover hero counts: applyMapHeader copies
        // each player slot's m_defaultPlaceholders here. External
        // initialization uses the setter; scenario queries own the reads.
        int m_crossoverHeroCounts[kNumPlayers];

    public:
        // Copied from CMapHeaderData; native 0x941e4 uses the same enum-vector
        // cleanup. The installed MSL THeroID clear matches all 56 native bytes.
        std::vector<THeroID> m_heroPlaceholders;
        std::bitset<kNumCreatureTypes> m_crossoverCreatures;
        std::bitset<kNumArtifacts> m_crossoverArtifacts;

    private:
        // Owned by this scenario: read constructs it and the destructor
        // deletes it. External setup mutates the option through its API;
        // callers never replace the owned pointer. Name/visibility inferred.
        t_scenario_start_options* m_options;

    public:
        // Native callers repeatedly expand this pointer lookup before the
        // option's virtual operation. Header placement serves both TUs;
        // the accessor name and const overload boundary remain inferred.
        t_scenario_start_options* getStartOptions() { return m_options; }
        const t_scenario_start_options* getStartOptions() const { return m_options; }
        int getStartOptionCount() const;
        // Forwards to the owned option record like getStartOptionCount and
        // getBonusText. UpdateAllyEnemyFlags' evaluation order needs the
        // choice as this query's argument; the name is inferred.
        int getStartOptionPlayer(int choice) const;

        ScenarioStruct();
        // Retail 0x487e40 (`ret 0xc`): reads one scenario record out of
        // the campaign stream. The second argument is the region's own
        // scenario count (the prerequisite bitmap's width) and the third
        // the campaign file version. Name provisional - no Dreamcast row
        // covers this Complete-only type.
        void read(TAbstractFile* infile, int numScenarios,
                  int campaignVersion);
        // Complete's campaign-map loader calls this on the selected
        // scenario record for each matching map hero placeholder.  The
        // receiver offsets prove this is ScenarioStruct itself; both
        // arguments are fixed by the 0x10-byte placeholder stride and the
        // 0x492-byte carry-over hero vector stride.
        void initializeCrossoverHero(HeroPlaceholderData* placeholder,
                                     hero* sourceHero);
        // Retail 0x487020, the placeholder half of the same pass: a map
        // hero placeholder with no carried hero behind it becomes a live
        // hero of the player's own alignment (or the carried record is
        // re-homed first), is dropped on the object's trigger cell and
        // registered with its player, the availability table and the
        // fog. `this` is dead in the body - the receiver is fixed by the
        // call site, not by the code. Name provisional.
        void placeStartingHero(HeroPlaceholderData* placeholder);
        // Retail 0x487290, game::NewMap's second campaign callee: the map's
        // hero placeholders are sorted by power rating and handed the
        // scenario's carried heroes, strongest first. Name provisional.
        void placeCrossoverHeroes();
        // Retail 0x487900, game::NewMap's third campaign callee: every
        // artifact the scenario's carry-over pool still holds is offered to
        // the option's player, and the option's own Apply runs last. Name
        // provisional.
        void giveCrossoverArtifacts();
        // Complete-only retained wrapper at 0x4884c0.  The campaign-header
        // wrapper below is its sole direct caller.
        void startScenario(std::streambuf* stream, int option);
        void playText(bool epilogue);
        bool prerequisitesMet() const;
        std::string getRegionDescription() const;
        std::string getBonusText(CampaignHeaderStruct* campaign, int option);
        ~ScenarioStruct();
        void loadMapHeader(std::streambuf* stream, NewSMapHeader* mapHeader,
                           int which);
        // This output plane is only cleared, set and tested for membership.
        // Bool is inferred from those uses; native bytes prove width only.
        void markCrossoverHeroes(bool* wanted);
        // Expanded scenario query at Mac 0x95f10/0x95f54 and 0x931d0.
        // The original accessor name is unknown; its result is the signed
        // count copied from the player's default placeholder quota.
        int getCrossoverHeroCount(int player) const
        {
            return m_crossoverHeroCounts[player];
        }
        // Mac applyMapHeader (0x95fb0) copies the eight default
        // placeholder counts into this plane. Setter name/boundary inferred.
        void setCrossoverHeroCount(int player, int count)
        {
            m_crossoverHeroCounts[player] = count;
        }
        // The loader needs the scalar span to advance its stream offset.
        int getMapDataSize() const { return m_mapDataSize; }
        signed char getDifficulty() const { return m_difficulty; }
        // Inferred helper; no native record. The briefing constructor's
        // region loop reads the colour through it (retail's call set).
        signed char getRegionColor() const { return m_regionColor; }
        void setOffset(int offset) { m_offset = offset; }
        // Mac repeats this positive-size scenario predicate in the map
        // count, pool query and pruning path. Name/boundary are inferred.
        // SoD 3.1 /Od 0x4a5ee0 reads the field, not getMapDataSize().
        bool hasMap() const { return m_mapDataSize > 0; }
        int getMaxCrossoverHeroes() const;
        void applyMapHeader(NewSMapHeader* mapHeader);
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
        // The /Od SoD 3.1 TCampaignBrief constructor reads the load error
        // through this (0x4a5f10); name inferred.
        EFileError getFileError() const { return m_fileError; }

        std::string m_fileName;

    public:
        int m_campaignVersion;
        int m_regionMap;

        std::string m_campaignName;
        std::string m_campaignDesc;
        std::vector<ScenarioStruct*> m_scenarios;

    public:
        unsigned char* m_data;
        // FreeData (0x4887e0) destroys it through vtable slot 0 with the
        // deleting flag, and the two loaders hand it to ScenarioStruct.
        // A std::streambuf (a filebuf or a strstreambuf by Load's vftable
        // stores): the loaders seek it through slot 8 with seekoff's
        // hidden-return-plus-three ABI and wrap it in a TGzInflateBuf.
        std::streambuf* m_stream;
        bool m_variableDifficulty;
        // The loader stores variableDifficulty as a bool at +0x54 and
        // campaignMusic as an int at +0x58.
        int m_campaignMusic;

        CampaignHeaderStruct(const char* filename);
        ~CampaignHeaderStruct();
        // SoD 3.1 /Od 0x4a3fb0: the briefing's difficulty arrows read the
        // flag through this getter; name ours.
        bool hasVariableDifficulty() const { return m_variableDifficulty; }
        bool load();
        bool loadScenario(int which, NewSMapHeader* mapHeader);
        // Header inlines: the /Od SoD 3.1 build emits both as COMDATs in the
        // getter run after TCampaignBrief's constructor (0x4a5f50, 0x4a5fa0).
        VA(0x0045a520, 0x134)
        MAC_ADDRESS(0x067098, 0x24)
        std::string getCampaignName() const { return m_campaignName; }
        VA(0x0045a660, 0x134)
        MAC_ADDRESS(0x067074, 0x24)
        std::string getCampaignDescription() const { return m_campaignDesc; }
        std::string getFileName() const;
        void startMusic();
        void getAvailableScenarios(unsigned char* available) const;
        void startScenario(int which, int option);
        void playScenarioText(int which, bool epilogue);
        void freeData();
        int getNumMaps() const;
        void markRequiredCampaignHeroes(bool* wanted) const;
        // Signed count boundary shared by briefing selection and pool pruning.
        // Windows retains the nested vector query in both expansions; the
        // original helper name and class ownership remain inferred.
        int getScenarioCount() const { return m_scenarios.size(); }
        int getRegionMap() const { return m_regionMap; }
        // Mac 0x645b8 (UpdateAllyEnemyFlags) retains the vector storage call
        // one accessor level around operator[] leaves. Name inferred.
        ScenarioStruct* getScenario(int which) { return m_scenarios[which]; }
        // The player slot a scenario's start option hands the briefing choice
        // to. CampaignBriefHandler's OK arm asks the header in one call:
        // retail keeps the campaign, storage and scenario pointers in EAX
        // (0x45b9d4..) and prices the lookup as one top-level inline site
        // between the map header's constructor and destructor. The /Od
        // SoD 3.1 body (0x4a2b90) indexes the vector itself, not through
        // getScenario.
        int getStartOptionPlayer(int which, int choice)
        {
            return m_scenarios[which]->getStartOptionPlayer(choice);
        }

        void clearScenarios();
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
    // The handler reaches the three start-bonus frames through this accessor
    // when it moves the selection: one free inline site behind the OK arm's
    // map header, which leaves its destructor retail's nested budget (the
    // hero-info map's destructor and vector::_Destroy stay calls). Name
    // inferred; no native build keeps the body.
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
SIZE(TCampaignBrief::ScenarioStruct, 0xa8);
SIZE(TCampaignBrief::CampaignHeaderStruct, 0x5c);
SIZE(TCampaignBrief, 0xb4);

#endif  /* HOMM3_CAMPAIGNBRIEF_H */
