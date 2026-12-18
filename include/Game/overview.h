#ifndef HOMM3_OVERVIEW_H
#define HOMM3_OVERVIEW_H

#include <vector>

#include "advmgr_popup.h"

class textWidget;

// Per-hero artifact subpage selected in the kingdom overview. Retail's
// SetupDynamicStuff and click handler prove that the first two pages show
// nine equipped slots each and the third page is the backpack. The tabs
// that select them are labelled GENERAL_TEXT_EQUIPPED,
// GENERAL_TEXT_MISCELLANEOUS and GENERAL_TEXT_BACKPACK.
enum EOverviewHeroArtifactPage {
    OVERVIEW_HERO_EQUIPPED_PAGE = 0,
    OVERVIEW_HERO_MISCELLANEOUS_PAGE = 1,
    OVERVIEW_HERO_BACKPACK_PAGE = 2
};

// Actions consumed by TOverviewWindow::DoFlaggableButtons. The values are
// fixed by its four-entry retail jump table; names describe the proven
// effects because neither debug stream preserves the original enum.
enum EOverviewFlaggableAction {
    OVERVIEW_FLAGGABLE_HOME = 0,
    OVERVIEW_FLAGGABLE_PREVIOUS = 1,
    OVERVIEW_FLAGGABLE_NEXT = 2,
    OVERVIEW_FLAGGABLE_END = 3
};

// Widget/message ids consumed by game::ProcessIconSelect. Dreamcast proves
// the source-domain groupings and Complete extends the roster with the level,
// mana, specialty, summoning-portal, and second help bands. The band bases
// and unique controls below are byte-proven by the retail switch tables;
// individual consecutive slots are written as base-plus-offset at use sites.
// Each *_COUNT_FIRST_ID band holds the quantity labels SetupDynamicStuff
// puts under the icons of the band named before it.
enum EOverviewIconId {
    // The four fixed strip-navigation buttons and the unlabelled control
    // dispatched between them. Their actions are fixed by the retail
    // WindowHandler switch; the original names do not survive.
    OVERVIEW_FLAGGABLE_HOME_ID = 12,
    OVERVIEW_FLAGGABLE_END_ID = 13,
    OVERVIEW_CONTROL_14_ID = 14,
    OVERVIEW_FLAGGABLE_PREVIOUS_ID = 15,
    OVERVIEW_FLAGGABLE_NEXT_ID = 16,
    OVERVIEW_TOWN_PORTRAIT_ID = 4,
    OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID = 5,
    OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID = 12,
    OVERVIEW_TOWN_RECRUIT_FIRST_ID = 19,
    // The border over the daily-income text (id 27); its rollover is
    // GENERAL_TEXT_DAILY_INCOME.
    OVERVIEW_DAILY_INCOME_ID = 28,
    OVERVIEW_MINE_FIRST_ID = 29,
    OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID = 33,
    OVERVIEW_FLAGGABLE_FIRST_ID = 40,
    // The visiting hero's portrait (x 497). 50 is never created in
    // Complete; it survives only in the click and rollover case lists.
    OVERVIEW_TOWN_VISITING_HERO_ID = 48,
    OVERVIEW_TOWN_VISITING_HERO_UNUSED_ID = 50,
    OVERVIEW_TOWN_GARRISON_HERO_ID = 53,
    OVERVIEW_TOWN_VISITING_ARMY_FIRST_ID = 54,
    OVERVIEW_TOWN_VISITING_ARMY_COUNT_FIRST_ID = 61,
    OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID = 69,
    OVERVIEW_TOWN_GROWTH_TEXT_FIRST_ID = 83,
    OVERVIEW_TOWN_SUMMONING_GROWTH_ICON_ID = 99,
    OVERVIEW_TOWN_SUMMONING_GROWTH_TEXT_ID = 100,
    OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID = 101,
    OVERVIEW_TOWN_SUMMONING_PORTAL_TEXT_ID = 102,
    OVERVIEW_HERO_VIEW_ICON_ID = 103,
    OVERVIEW_HERO_VIEW_NAME_ID = 104,
    OVERVIEW_HERO_ARMY_FIRST_ID = 105,
    OVERVIEW_HERO_ARMY_COUNT_FIRST_ID = 112,
    OVERVIEW_HERO_ARTIFACT_FIRST_ID = 119,
    OVERVIEW_HERO_EQUIPPED_PAGE_ID = 128,
    OVERVIEW_HERO_MISCELLANEOUS_PAGE_ID = 129,
    OVERVIEW_HERO_BACKPACK_FIRST_ID = 130,
    OVERVIEW_HERO_BACKPACK_PAGE_ID = 138,
    OVERVIEW_HERO_SECONDARY_SKILL_FIRST_ID = 158,
    OVERVIEW_HERO_PRIMARY_STAT_FIRST_ID = 182,
    OVERVIEW_HERO_LUCK_ID = 187,
    OVERVIEW_HERO_MORALE_ID = 188,
    // pskil32.def frame 4, the experience icon (the number is +190).
    OVERVIEW_HERO_EXPERIENCE_ID = 189,
    OVERVIEW_HERO_MANA_ID = 191,
    OVERVIEW_HERO_SPECIALTY_ID = 193,
    OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID = 194,
    OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID = 195,
    OVERVIEW_SELECT_HEROES_ID = 195,
    OVERVIEW_SELECT_TOWNS_ID = 196,
    OVERVIEW_ROW_FIRST_ID = 200,
    OVERVIEW_ROW_STRIDE = 200,
    OVERVIEW_HELP_FIRST_ID = 1001,
    OVERVIEW_HELP_SECOND_BAND_FIRST_ID = 1009
};

// Complete allocates TOverviewWindow as exactly 0x80 bytes. Its destructor
// proves that the CAdvPopup base is followed by two VC6 vectors: it tears down
// their allocation pointers at +0x74 and +0x64, in reverse construction
// order. The earlier vector's element stride is independently eight bytes in
// the retail helper at 0x51e670. Dreamcast only exposes a forward reference
// for this class; the member names below describe retail-proven roles.
//
// The inferred type name fits all 21 SoD incremental jumps for the
// vector and its allocator, including the element construction helpers.
struct t_generator_info {
    // The category code: a creature-generator subtype (below 80) or an
    // ASCII letter ('R' lighthouse, 'P' elemental and 'Q' golem
    // conflux dwellings, 'S'/'T' garrisons, 'U' abandoned mine, 'W'
    // shipyard). UpdateFlaggableIcon (0x51e670) uses it as the FlagPort.def
    // frame and DoRollover branches on it; it is not an object type.
    int m_itemType;
    // How many of the player's flagged objects fall in this category,
    // incremented during construction and formatted as "%i".
    int m_count;
};
SIZE(t_generator_info, 8);

class TOverviewWindow : public CAdvPopup {
public:
    TOverviewWindow();
    virtual ~TOverviewWindow();
    virtual int WindowHandler(message& msg);

    void UpdateFlaggableIcons();

private:
    void add_generator(int itemType);
    void UpdateFlaggableIcon(int i);
    void DoFlaggableButtons(int which);
    void artifact_mode_click(int row, int rowWidgetId, int pageId);
    void ClearButtons(int slot);
    void UpdateRollover(char* cText);
    void DoRollover(int codeY);

    // The flaggable-object category records, consumed by
    // UpdateFlaggableIcon and the scrolling controls.
    std::vector<t_generator_info> m_flaggableItems;
    // UpdateFlaggableIcon invokes textWidget's SetText virtual on every
    // element; retail therefore proves the derived pointer type, not the
    // earlier widget* placeholder.
    // The window keeps one count label per category record here;
    // UpdateFlaggableIcon updates/hides each label.
    std::vector<textWidget*> m_flaggableCountWidgets;
};
SIZE(TOverviewWindow, 0x80);

#endif  /* HOMM3_OVERVIEW_H */
