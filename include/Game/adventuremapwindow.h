#ifndef HOMM3_ADVENTUREMAPWINDOW_H
#define HOMM3_ADVENTUREMAPWINDOW_H

#include "fixed_ints.h"
#include "window.h"

namespace force_feedback { class t_enclosure; }

class CChatEdit;

// DoCombat tests both GoSolo flags before replaying a battle.
extern bool gbGoSoloTest;

// Refresh the visible list without scrolling to a particular hero or town.
#define KEEP_LOCATOR_TOP (-1)

// Refresh the selected hero's portrait if it is in the visible list.
#define CURRENT_HERO_LOCATOR (-1)

// The locator popups and their hero and town backgrounds share this size.
enum EAdventureQuickViewSize {
    QUICK_VIEW_WIDTH = 194,
    QUICK_VIEW_HEIGHT = 186
};

// Windows keeps the adventure map and locator controls in one window.
class TAdventureMapWindow : public heroWindow {
public:
    // Places for the controls of the taller right-hand panel
    // (gScreen.panelExtraHeight), in window pixels before the panel moves
    // with the screen's right edge: eight hero slots and seven town
    // slots 32 pixels apart, and a block of buttons 32 pixels apart under
    // Kingdom Overview, where the panel's button block was before it
    // moved down. The town slots start where the original's do.
    enum ETallPanelLayout {
        TALL_PANEL_HERO_SLOTS = 8,
        TALL_PANEL_HERO_SLOT_Y = 196,
        TALL_PANEL_TOWN_SLOTS = 7,
        TALL_PANEL_BUTTONS_X = 679,
        TALL_PANEL_BUTTONS_Y = 228,
        TALL_PANEL_BUTTON_SIZE = 32,
        TALL_PANEL_STEP = 32,
        // Where the Adventure Options button stands before it moves down.
        OPTIONS_BUTTON_Y = 292,
        // Where the lists and the buttons end and the views below them begin.
        PANEL_LISTS_BOTTOM = 389
    };
    enum EWidgetIDs {
        MAP_ID = 0,
        RADAR_ID = 1,
        SELECTION_WINDOW_ID = 2,
        KINGDOM_OVERVIEW_ID = 3,
        ELEVATION_TOGGLE_ID = 4,
        QUEST_LOG_ID = 5,
        SLEEP_ID = 6,
        MOVE_ID = 7,
        CAST_SPELL_ID = 8,
        ADVENTURE_OPTIONS_ID = 9,
        SYSTEM_OPTIONS_ID = 10,
        NEXT_HERO_ID = 11,
        END_TURN_ID = 12,
        HERO_UP_ID = 13,
        HERO_DOWN_ID = 14,
        HERO_0_ID = 15,
        HERO_1_ID = 16,
        HERO_2_ID = 17,
        HERO_3_ID = 18,
        HERO_4_ID = 19,
        HERO_MOVEMENT_0_ID = 20,
        HERO_MOVEMENT_1_ID = 21,
        HERO_MOVEMENT_2_ID = 22,
        HERO_MOVEMENT_3_ID = 23,
        HERO_MOVEMENT_4_ID = 24,
        HERO_MANA_0_ID = 25,
        HERO_MANA_1_ID = 26,
        HERO_MANA_2_ID = 27,
        HERO_MANA_3_ID = 28,
        HERO_MANA_4_ID = 29,
        TOWN_UP_ID = 30,
        TOWN_DOWN_ID = 31,
        TOWN_0_ID = 32,
        TOWN_1_ID = 33,
        TOWN_2_ID = 34,
        TOWN_3_ID = 35,
        TOWN_4_ID = 36,
        CHAT_TEXT_ID = 37,
        CHAT_EDIT_ID = 38,
        // These highlights overlay the five portraits and respond to
        // clicks and rollover text for the same heroes.
        HERO_LOCATOR_0_ID = 39,
        HERO_LOCATOR_1_ID = 40,
        HERO_LOCATOR_2_ID = 41,
        HERO_LOCATOR_3_ID = 42,
        HERO_LOCATOR_4_ID = 43,
        NUM_HERO_BUTTONS = 5,
        NUM_TOWN_BUTTONS = 5,
        // The taller panel numbers its lists afresh: hero portraits and
        // markers keep their first ids, the towns follow the portraits,
        // and the movement and mana bars come after the markers.
        TALL_TOWN_0_ID = 23,
        TALL_HERO_MOVEMENT_0_ID = 47,
        TALL_HERO_MANA_0_ID = 55,
        // Its buttons under Kingdom Overview and the one that takes the
        // Adventure Options button's place.
        VIEW_WORLD_BUTTON_ID = 63,
        REPLAY_BUTTON_ID = 64,
        PUZZLE_BUTTON_ID = 65,
        DIG_BUTTON_ID = 66,
        SCENARIO_INFO_BUTTON_ID = 67
    };
    enum EOtherWidgetIDs {
        ROLLOVER_ID = 200
    };

    // Rows in gAdventureWindowHelp. All five hero portraits, highlights
    // and movement and mana bars share the same help entry.
    enum ESharedHelpIDs {
        HELP_RADAR = 0,
        HELP_SELECTION_WINDOW,
        HELP_KINGDOM_OVERVIEW,
        HELP_ELEVATION_TOGGLE,
        HELP_QUEST_LOG,
        HELP_SLEEP,
        HELP_MOVE,
        HELP_CAST_SPELL,
        HELP_ADVENTURE_OPTIONS,
        HELP_SYSTEM_OPTIONS,
        HELP_NEXT_HERO,
        HELP_END_TURN,
        HELP_HERO_UP,
        HELP_HERO_DOWN,
        HELP_HERO,
        HELP_TOWN_UP,
        HELP_TOWN_DOWN,
        HELP_TOWN,
        // TResourceDisplay supplies the resource and date rows, 18..25.
        HELP_ROLLOVER = 26
    };

    enum { NWIDGETS = 39 };

    const widget* RadarWidget;
    const widget* MapWidget;
    textWidget* ChatTextWidget;  // CompleteDraw's chat update target
    CChatEdit* chatEdit;
    class TResourceDisplay* ResourceDisplay;

    class bitmapBackedTextWidget* RolloverWidget;
    i32 topHero;
    i32 topTown;

private:
    bool animate_in_background;

public:
    class bitmapBorder* m_heroPortraits[TALL_PANEL_HERO_SLOTS];
    class bitmapBorder* m_heroLocators[TALL_PANEL_HERO_SLOTS];

    // A row of a list as it stands on the panel, counted from the top.
    enum EListSlot {
        NO_LIST_SLOT = -1,
        FIRST_LIST_SLOT = 0
    };
    // Rows in the hero and town lists: five each, or eight heroes and seven
    // towns on the taller panel, which has no hero arrows.
    i32 HeroSlots() const { return m_heroSlots; }
    i32 TownSlots() const { return m_townSlots; }
    bool TallPanel() const { return m_heroSlots == TALL_PANEL_HERO_SLOTS; }
    i32 HeroPortraitId(i32 slot) const { return HERO_0_ID + slot; }
    i32 HeroLocatorId(i32 slot) const { return HERO_LOCATOR_0_ID + slot; }
    i32 HeroMovementId(i32 slot) const
    {
        return (TallPanel() ? TALL_HERO_MOVEMENT_0_ID : HERO_MOVEMENT_0_ID) + slot;
    }
    i32 HeroManaId(i32 slot) const
    {
        return (TallPanel() ? TALL_HERO_MANA_0_ID : HERO_MANA_0_ID) + slot;
    }
    i32 TownIconId(i32 slot) const
    {
        return (TallPanel() ? TALL_TOWN_0_ID : TOWN_0_ID) + slot;
    }
    // The list row a widget belongs to, or NO_LIST_SLOT: a portrait or its
    // marker; with bars, also the movement and mana bars; a town.
    i32 HeroSlotOf(i32 id, bool withBars = false) const;
    i32 TownSlotOf(i32 id) const;

private:
    i32 m_heroSlots;
    i32 m_townSlots;
    void AddTallPanelButtons();

public:

private:
    class type_bottom_view_window* bottom_view;

public:
    // OnSleep suspends and resumes the force feedback enclosure.
    force_feedback::t_enclosure* m_immersion;
    TAdventureMapWindow();
    // Move the 800 x 600 layout onto the real screen.
    void FitToScreen();
    ~TAdventureMapWindow();
    virtual i32 Open(i32 zOrder, bool update);
    virtual void Close(bool update);

protected:
    virtual void OnSleep(bool goToSleep);

public:
    void SleepAllWidgets(bool put_to_sleep);
    bool ProcessRightSelect(const message& msg);
    bool ProcessHover(i32 hx, i32 hy);
    // The next hover describes its widget even if it is the last one.
    void ForgetHover();
    void DoHeroKnob(bool up);
    void DoTownKnob(bool up);
    void UpdateHeroLocators(i32 top = KEEP_LOCATOR_TOP, bool drawWin = true,
                             bool update = true);
    void UpdateTownLocators(i32 top = KEEP_LOCATOR_TOP, bool drawWin = true,
                             bool update = true);
    void UpdateHeroLocator(i32 which, bool drawWinSect = true, bool update = true);
    void UpdateTownLocator(i32 which, bool drawWinSect, bool update);
    void HighlightLocators(bool update);
    void UpdateSpellButton(const class hero* this_hero);
    void UpdateSleepButton(const class hero* thisHero);
    void UpdateQuestLogButton(bool update);
    bool SetElevationToggleImage(i32 level);
    // The same picture without drawing it, also while the screen sleeps
    // under another window: its next draw shows the button for the level.
    void PresetElevationToggleImage(i32 level);
    void SetSleepImage(i32 image);
    void animate_bottom_view(bool in_background);
    void ClearBottomView();
    void draw_bottom_view(bool update);
    inline void set_background_animation(bool enable);
    void set_bottom_view(class type_bottom_view_window* new_view);
    void UpdateResourceDisplay(bool draw, bool update);
    void DrawChatText(bool update);
    void UpdateButtons(bool draw, bool update);

private:
    i32 convertID2HelpID(i32 id) const;
};

inline void TAdventureMapWindow::set_background_animation(bool enable)
{
    animate_in_background = enable;
}

#endif
