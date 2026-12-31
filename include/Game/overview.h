#ifndef HOMM3_OVERVIEW_H
#define HOMM3_OVERVIEW_H

#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "era_hero_view.h"
#include "secondaryskill.h"

class textWidget;

// Each hero remembers a tab, even when scrolled off screen.
//
//   Equipped        slots 0..8    head through feet
//   Miscellaneous   slots 9..17   first four misc items through spellbook
//   Backpack        eight items from the current scroll position
//
// The fifth miscellaneous slot added in Shadow of Death has no cell here.
enum EOverviewHeroArtifactPage {
    OVERVIEW_HERO_EQUIPPED_PAGE = 0,
    OVERVIEW_HERO_MISCELLANEOUS_PAGE = 1,
    OVERVIEW_HERO_BACKPACK_PAGE = 2
};

// Scroll the column of owned adventure map objects on the right.
enum EOverviewFlaggableAction {
    OVERVIEW_FLAGGABLE_HOME = 0,
    OVERVIEW_FLAGGABLE_PREVIOUS = 1,
    OVERVIEW_FLAGGABLE_NEXT = 2,
    OVERVIEW_FLAGGABLE_END = 3
};

// Hero and town rows reuse these offsets. A quantity has the same
// position within its *_COUNT_FIRST_ID group as its icon has in the
// preceding group.
enum EOverviewIconId {
    OVERVIEW_BACKGROUND_ID = 0,
    // Four strip controls and a command that closes the dialog.
    // No known button sets the close command.
    OVERVIEW_FLAGGABLE_HOME_ID = 12,
    OVERVIEW_FLAGGABLE_END_ID = 13,
    OVERVIEW_END_DIALOG_ID = 14,
    OVERVIEW_FLAGGABLE_PREVIOUS_ID = 15,
    OVERVIEW_FLAGGABLE_NEXT_ID = 16,
    OVERVIEW_TOWN_PORTRAIT_ID = 4,
    OVERVIEW_TOWN_GARRISON_ARMY_FIRST_ID = 5,
    OVERVIEW_TOWN_GARRISON_ARMY_COUNT_FIRST_ID = 12,
    OVERVIEW_TOWN_RECRUIT_FIRST_ID = 19,
    OVERVIEW_MINE_COUNT_FIRST_ID = 20,
    // The border around the income text handles rollover.
    OVERVIEW_DAILY_INCOME_TEXT_ID = 27,
    OVERVIEW_DAILY_INCOME_ID = 28,
    OVERVIEW_MINE_FIRST_ID = 29,
    OVERVIEW_TOWN_RECRUIT_COUNT_FIRST_ID = 33,
    OVERVIEW_ROLLOVER_BACK_ID = 36,
    OVERVIEW_ROLLOVER_TEXT_ID = 37,
    OVERVIEW_FLAGGABLE_FIRST_ID = 40,
    // The visiting portrait uses 48. Click and hover also accept 50.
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
    // The icon uses frame 4 of pskil32.def. Its value has row offset 190.
    OVERVIEW_HERO_EXPERIENCE_ID = 189,
    OVERVIEW_HERO_MANA_ID = 191,
    OVERVIEW_HERO_SPECIALTY_ID = 193,
    OVERVIEW_HERO_BACKPACK_SCROLL_LEFT_ID = 194,
    OVERVIEW_HERO_BACKPACK_SCROLL_RIGHT_ID = 195,
    OVERVIEW_SELECT_HEROES_ID = 195,
    OVERVIEW_SELECT_TOWNS_ID = 196,
    OVERVIEW_TITLE_BACK_ID = 197,
    OVERVIEW_ROW_FIRST_ID = 200,
    OVERVIEW_ROW_STRIDE = 200
};

// In FlagPort.def, frames 0 through 79 are single-creature dwelling
// subtypes. The overview skips frame 86 (FlagFlux.pcx).
enum EOverviewFlaggableFrame {
    OVERVIEW_ELEMENTAL_CONFLUX_FRAME = 80,
    OVERVIEW_GOLEM_FACTORY_FRAME = 81,
    OVERVIEW_LIGHTHOUSE_FRAME = 82,
    OVERVIEW_GARRISON_FRAME = 83,
    OVERVIEW_ANTI_MAGIC_GARRISON_FRAME = 84,
    OVERVIEW_ABANDONED_MINE_FRAME = 85,
    OVERVIEW_SHIPYARD_FRAME = 87
};

// One record per kind of object the local player owns.
struct t_generator_info {
    // A dwelling subtype or one of the special frames above.
    i32 m_itemType;
    i32 m_count;
    // Some dwellings share a source frame but have their own names.
    i32 m_dwellingClass;
    i32 m_subtype;
};

class TOverviewWindow : public CAdvPopup {
public:
    TOverviewWindow();
    virtual ~TOverviewWindow();
    virtual i32 WindowHandler(message& msg);

    void UpdateFlaggableIcons();
    enum { VisibleRows = 4 };
    Era::SkillCard m_skills[VisibleRows][kNumSecSkillsPerHero];

    // The background is the high-resolution interface's
    // (HasFramedScreenArt in canvas.h).
    bool m_framedArt;

private:
    void add_generator(i32 itemType, i32 dwellingClass = 0, i32 subtype = -1);
    void UpdateFlaggableIcon(i32 i);
    void DoFlaggableButtons(i32 which);
    void artifact_mode_click(i32 row, i32 rowWidgetId, i32 pageId);
    void ClearButtons(i32 slot);
    void UpdateRollover(char* cText);
    void DoRollover(i32 codeY);

    // Categories appear in the order the window first encounters them.
    std::vector<t_generator_info> m_flaggableItems;
    // Seven labels, one per visible slot. Scrolling reuses these
    // widgets and hides any whose slot has no category.
    std::vector<textWidget*> m_flaggableCountWidgets;
};

// Close Kingdom Overview at its next message when it is open.
void RequestOverviewClose();

#endif
