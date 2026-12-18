#ifndef HOMM3_ADVENTUREMAPWINDOW_H
#define HOMM3_ADVENTUREMAPWINDOW_H

#include "va.h"

#include "window.h"

namespace force_feedback { class t_enclosure; }

class CChatEdit;

// Retail .data 0x691208.
// DoCombat uses both GoSolo flags to select the replay path.
extern bool gbGoSoloTest;

// The adventure screen's own window. town::Deallocate (0x5be2d0) ends with
// `mov ecx,[gpAdvManager+0x44]` / push 1 / push 1 / push 0 /
// `call 0x403420`, so +0x44 holds a pointer to the class that owns
// 0x403420 and that entry takes THREE stack arguments.

// Arity note: the adventuremapwindow.cpp claim file pairs 0x403420
// with the DC's `TAdventureMapWindow::UpdateTownLocators()`, which the
// DC build carries as a FOUR-byte stub taking no arguments. The three
// pushed arguments refute that spelling; the signature that fits is the
// DC's `TAdvMenu::UpdateTownLocators(int, unsigned char, unsigned
// char)` (dc 0x2668, 374 B vs retail's 305 - ratio 0.82, and its four
// band neighbours ratio 0.81-0.92 against the same TAdvMenu roster).
// On the DC the menu bar was split out of the adventure window; on this
// image the bodies still sit in adventuremapwindow.obj's own band, so
// the CLASS stays TAdventureMapWindow and only the parameter list comes
// from the DC's TAdvMenu twin.
// hero::UseSpell independently reaches 0x403560 with the same three-argument
// shape; that neighbouring row is the hero-locator counterpart.

// executive::CallManager calls heroWindow::Sleep at 0x5ff5b0 on the
// adventure window pointer at +0x44. SleepAllWidgets is the older loop.
class TAdventureMapWindow : public heroWindow {
public:
    // Dreamcast TAdventureMapWindow::EWidgetIDs, complete. Retail uses the
    // same ids in the window's broadcast-message helpers.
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
        // The second hero row, a Complete-era addition the Dreamcast enum
        // (which stops at CHAT_EDIT_ID) never saw, so the spelling is
        // PROVISIONAL and the role is what the bytes prove. Three retail
        // dispatchers agree on the block: advManager::ProcessSelect's
        // byte-index table sends 15..19 AND 39..43 to one arm that
        // normalises the id with `id - 15` below 39 and `id - 39` at or
        // above it and then indexes topHero + slot, and
        // TAdventureMapWindow::ProcessRightSelect (0x402e70) does exactly
        // the same - so 39..43 answer for the same five hero slots as the
        // portrait buttons, and ProcessHover (0x403010) gives them the same
        // hero rollover. They are the selected-hero highlight frames laid
        // over the portraits (hpsyyy.pcx, shown only for the current hero).
        HERO_LOCATOR_0_ID = 39,
        HERO_LOCATOR_1_ID = 40,
        HERO_LOCATOR_2_ID = 41,
        HERO_LOCATOR_3_ID = 42,
        HERO_LOCATOR_4_ID = 43,
        NUM_HERO_BUTTONS = 5,
        NUM_TOWN_BUTTONS = 5
    };
    // Dreamcast CodeView's TAdventureMapWindow::EOtherWidgetIDs.
    enum EOtherWidgetIDs {
        ROLLOVER_ID = 200
    };

    enum { NWIDGETS = 39 };

    // The DC roster puts RadarWidget/MapWidget at +0x44/+0x48. Retail's
    // heroWindow is eight bytes wider, placing them at +0x4c/+0x50;
    // InMapArea independently proves MapWidget's retail offset and reads
    // its widget x/y/width/height fields. Dreamcast declares both
    // `const widget*`; every reader only takes the widget's bounds.
    const widget* RadarWidget;
    const widget* MapWidget;
    textWidget* ChatTextWidget;  // +0x54, CompleteDraw's chat update target
    // Retail heroWindow is 8 bytes wider than the Dreamcast base (0x4c
    // versus 0x44). Applying that independently proven shift to the DC
    // TAdventureMapWindow member roster puts chatEdit@0x50 at retail
    // +0x58. KeyboardMessageHandler confirms the result directly with
    // `mov ecx,[advWindow+0x58] / mov al,[ecx+0x6d]`; +0x6d is the
    // byte-proven textEntryWidget::bHasFocus field. Dreamcast's member roster
    // supplies the stronger source type CChatEdit*; Complete retains the same
    // inherited field offset.
    CChatEdit* chatEdit;
    // UpdateResourceDisplay (0x403f00) calls through this +0x5c field.
    class TResourceDisplay* ResourceDisplay;

    // Dreamcast makes this private; advManager::DrawRolloverText reads it
    // for the screen update and the natives show no accessor.
    class bitmapBackedTextWidget* RolloverWidget;  // +0x60
    int topHero;
    int topTown;

private:
    // DC member name at +0x64; retail's independently proven 8-byte base
    // shift places it at +0x6c, exactly where animate_bottom_view reads it.
    bool animate_in_background;

public:
    // Complete keeps the byte at +0x6c before the pointer array at +0x70.
    // +0x70 and +0x84, proven by UpdateHeroLocator (0x403560) and
    // HighlightLocators (0x4038c0): the first row takes
    // bitmapBorder::SetImage with the portrait name out of akHeroTraits
    // and is indexed `[this + i*4 + 0x70]`, the second takes SetImage
    // with hpsyyy.pcx plus a send_message/Draw pair and is indexed
    // `[this + i*4 + 0x84]`. Five entries each is fixed at both ends -
    // the loops bound on 5 and 0x70 + 2*5*4 lands exactly on bottomView.
    class bitmapBorder* m_heroPortraits[5];
    class bitmapBorder* m_heroLocators[5];

private:
    // ClearBottomView (0x403ee0) owns and clears the pointer at +0x98.
    class type_bottom_view_window* bottom_view;

public:
    // Open creates the enclosure, OnSleep suspends or resumes it and
    // Close deletes it. The field name is provisional.
    force_feedback::t_enclosure* m_immersion;
    TAdventureMapWindow();
    ~TAdventureMapWindow();
    virtual int Open(int zOrder, bool update);
    virtual void Close(bool update);

protected:
    virtual void OnSleep(bool goToSleep);

public:
    void SleepAllWidgets(bool put_to_sleep);
    bool ProcessRightSelect(const message& msg);
    bool ProcessHover(int hx, int hy);
    void DoHeroKnob(bool up);
    void DoTownKnob(bool up);
    void UpdateHeroLocators(int top, bool drawWin, bool update);
    void UpdateTownLocators(int top, bool drawWin, bool update);
    void UpdateHeroLocator(int which, bool drawWinSect, bool update);
    void UpdateTownLocator(int which, bool drawWinSect, bool update);
    void HighlightLocators(bool update);
    void UpdateSpellButton(const class hero* this_hero);
    void UpdateSleepButton(const class hero* thisHero);
    void UpdateQuestLogButton(bool update);
    bool SetElevationToggleImage(int level);
    // Retail 0x403cc0 is `ret 4` over one stack argument, so the
    // Dreamcast roster's zero-parameter TAdventureMapWindow spelling does
    // not transfer - the same divergence UpdateSleepButton records just
    // above. DC's TAdvMenu sibling (adventuremapwindow.cpp:2056, dc
    // 0x2a74) carries the parameter and names it `image`, and
    // DoAdvCommand's one call site passes the literal 0.
    void SetSleepImage(int image);
    void animate_bottom_view(bool in_background);
    void ClearBottomView();
    void draw_bottom_view(bool update);
    inline void set_background_animation(bool enable);
    void set_bottom_view(class type_bottom_view_window* new_view);
    void UpdateResourceDisplay(bool draw, bool update);
    void DrawChatText(bool update);
    void UpdateButtons(bool draw, bool update);

private:
    int convertID2HelpID(int id) const;
};
SIZE(TAdventureMapWindow, 0xa0);

DC_ADDRESS(0x0bd0a0, 0x14)
DC_LOC(238, 3)
inline void TAdventureMapWindow::set_background_animation(bool enable)
{
    animate_in_background = enable;
}

#endif  /* HOMM3_ADVENTUREMAPWINDOW_H */
