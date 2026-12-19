#ifndef HOMM3_BOTTOMVIEWSUBWINDOW_H
#define HOMM3_BOTTOMVIEWSUBWINDOW_H

#include "subwindow.h"
#include "playercount.h"

class iconWidget;
class textWidget;

// The adventure screen switches the contents of its lower panel when
// the selection, turn or message changes.
class type_bottom_view_window : public TSubWindow {
public:
    // The hero and town banners number widgets like their quick views.
    enum EWidgetIDs {
        BOTTOM_VIEW_BACKGROUND_ID = 0x7d0,
        BOTTOM_VIEW_HERO_PORTRAIT_ID = 0x7d1,
        BOTTOM_VIEW_HERO_NAME_ID = 0x7d2,
        BOTTOM_VIEW_HERO_ATTACK_ID = 0x7d3,
        BOTTOM_VIEW_HERO_MORALE_ID = 0x7d8,
        BOTTOM_VIEW_HERO_LUCK_ID = 0x7d9,
        BOTTOM_VIEW_HERO_SPELL_POINTS_ID = 0x7da,
        BOTTOM_VIEW_HERO_ARMY_1_SPRITE_ID = 0x7db,
        BOTTOM_VIEW_TEXT_ID = 0x834,
        // The resource message's amount and icon under the text.
        BOTTOM_VIEW_RESOURCE_QUANTITY_ID = 0x836,
        BOTTOM_VIEW_RESOURCE_ICON_ID = 0x837,
        // The enemy-turn icons start a separate run of IDs.
        BOTTOM_VIEW_ENEMY_TURN_ID = 0x88e
    };

    // The town banner centres one silo icon at y=81 or stacks two at
    // y=75 and y=87, according to the number of nonzero income entries.
    enum ESiloResourceCount {
        BOTTOM_VIEW_SILO_ONE_RESOURCE = 1,
        BOTTOM_VIEW_SILO_TWO_RESOURCES = 2
    };

    type_bottom_view_window(heroWindow* parent_window);
    virtual ~type_bottom_view_window();
    virtual void animate();
};
SIZE(type_bottom_view_window, 0x34);

class TBottomViewHero : public type_bottom_view_window {
public:
    TBottomViewHero(heroWindow* parent);
};
SIZE(TBottomViewHero, 0x34);

class TBottomViewTown : public type_bottom_view_window {
public:
    TBottomViewTown(heroWindow* parent);
};
SIZE(TBottomViewTown, 0x34);

class TBottomViewKingdom : public type_bottom_view_window {
public:
    TBottomViewKingdom(heroWindow* parent);
};
SIZE(TBottomViewKingdom, 0x34);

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
    unsigned long m_lastStepTime;  // +0x40, GameTime::Get at the last step
    // Initial movement budget for each computer player, including the extra 1000.
    long m_mobility[kNumPlayers];
    int m_lastPlayerPos;           // +0x64
    int m_frame;                   // +0x68
    int m_frameDelay;              // +0x6c, 50 ticks
    int m_step;                    // +0x70

    TBottomViewEnemyTurn(heroWindow* parent);
    virtual void animate();

private:
    // Evidence: Chinese SoD's jump table supports private access.
    long sum_mobility(long player_id);
};
SIZE(TBottomViewEnemyTurn, 0x74);

// Redraw the week or day caption over the animated icon.
class TBottomViewNewTurn : public type_bottom_view_window {
public:
    // Evidence: The temporary passed to Widgets.push_back comes from
    // converting a textWidget pointer to a widget pointer.
    textWidget* m_caption;
    iconWidget* m_icon;
    int m_frame;                   // +0x3c, the current sequence-0 frame
    int m_frameDelay;              // +0x40, ticks between steps
    unsigned long m_lastStepTime;  // +0x44, GameTime::Get at the last step

    TBottomViewNewTurn(heroWindow* parent);
    virtual void animate();
};
SIZE(TBottomViewNewTurn, 0x48);

// The adventure manager supplies the message and the resource amount.
class TBottomViewResourceMessage : public type_bottom_view_window {
public:
    TBottomViewResourceMessage(heroWindow* parent, int res,
                               int quantity, const std::string& message);
};
SIZE(TBottomViewResourceMessage, 0x34);

class TBottomViewMessage : public type_bottom_view_window {
public:
    TBottomViewMessage(heroWindow* parent, const std::string& message);
};
SIZE(TBottomViewMessage, 0x34);

#endif  /* HOMM3_BOTTOMVIEWSUBWINDOW_H */
