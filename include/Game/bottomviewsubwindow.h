#ifndef HOMM3_BOTTOMVIEWSUBWINDOW_H
#define HOMM3_BOTTOMVIEWSUBWINDOW_H

#include "fixed_ints.h"
#include "subwindow.h"
#include "playercount.h"

class iconWidget;
class textWidget;

// The adventure screen switches the contents of its lower panel when
// the selection, turn or message changes.
class type_bottom_view_window : public TSubWindow {
public:
    // The panel on the 800 x 600 screen. It keeps to the right edge of a
    // larger one, and a taller right-hand panel moves it down.
    enum EPlace {
        BOTTOM_VIEW_X = 614,
        BOTTOM_VIEW_Y = 400,
        BOTTOM_VIEW_WIDTH = 176,
        BOTTOM_VIEW_HEIGHT = 166
    };
    // Where a hero panel shows army slot 0..6, from the panel's corner;
    // the HD edition's town panel uses the same places.
    static void ArmySlotPosition(i32 slot, i32& x, i32& y);
    // The HD edition marks the slot chosen for a swap there.
    void AddArmySelection(i32 slot, i32 id);
    // The hero and town banners number widgets like their quick views.
    enum EWidgetIDs {
        BOTTOM_VIEW_BACKGROUND_ID = 0x7d0,
        BOTTOM_VIEW_TEXT_ID = 0x834,
        // The resource message's amount and icon under the text.
        BOTTOM_VIEW_RESOURCE_QUANTITY_ID = 0x836,
        BOTTOM_VIEW_RESOURCE_ICON_ID = 0x837,
        // An object message's second icon and its caption.
        BOTTOM_VIEW_SECOND_CAPTION_ID = 0x838,
        BOTTOM_VIEW_SECOND_ICON_ID = 0x839,
        // The HD edition's mark on the army slot chosen for a swap.
        BOTTOM_VIEW_ARMY_SELECTION_ID = 0x897,
        // The enemy-turn icons start a separate run of IDs.
        BOTTOM_VIEW_ENEMY_TURN_ID = 0x88e
    };

    type_bottom_view_window(heroWindow* parent_window);
    virtual ~type_bottom_view_window();
    virtual void animate();
};

class TBottomViewHero : public type_bottom_view_window {
public:
    TBottomViewHero(heroWindow* parent);
};

class TBottomViewTown : public type_bottom_view_window {
public:
    TBottomViewTown(heroWindow* parent);
};

class TBottomViewKingdom : public type_bottom_view_window {
public:
    TBottomViewKingdom(heroWindow* parent);
};

// For a computer player the hourglass tracks the share of the heroes'
// movement points already spent.
class TBottomViewEnemyTurn : public type_bottom_view_window {
public:
    // The crest frame identifies the player taking the turn.
    iconWidget* m_crest;
    // Both sprites occupy the same rectangle. The glass shows the
    // level and the falling sand loops underneath.
    iconWidget* m_hourGlass;
    iconWidget* m_sand;
    u32 m_lastStepTime;            // GameTime::Get at the last step
    // Initial movement budget for each computer player, including the extra 1000.
    i32 m_mobility[kNumPlayers];
    i32 m_lastPlayerPos;
    i32 m_frame;
    i32 m_frameDelay;              // 50 ticks
    i32 m_step;

    TBottomViewEnemyTurn(heroWindow* parent);
    virtual void animate();

private:
    i32 sum_mobility(i32 player_id);
};

// Redraw the week or day caption over the animated icon.
class TBottomViewNewTurn : public type_bottom_view_window {
public:
    textWidget* m_caption;
    iconWidget* m_icon;
    i32 m_frame;                   // the current sequence-0 frame
    i32 m_frameDelay;              // ticks between steps
    u32 m_lastStepTime;            // GameTime::Get at the last step

#if HOMM3_FIX_BUGS
    TBottomViewNewTurn(heroWindow* parent, bool playSound);
#else
    TBottomViewNewTurn(heroWindow* parent);
#endif
    virtual void animate();
};

// The adventure manager supplies the message and the resource amount.
class TBottomViewResourceMessage : public type_bottom_view_window {
public:
    TBottomViewResourceMessage(heroWindow* parent, i32 res,
                               i32 quantity, const std::string& message);
};

class TBottomViewMessage : public type_bottom_view_window {
public:
    TBottomViewMessage(heroWindow* parent, const std::string& message);
};

// A visited object's message in place of its dialog.
class TBottomViewObjectMessage : public type_bottom_view_window {
public:
    TBottomViewObjectMessage(heroWindow* parent,
                             const struct TObjectPanelMessage& message);
};

#endif
