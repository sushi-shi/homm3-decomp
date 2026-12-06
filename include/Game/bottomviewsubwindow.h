#ifndef HOMM3_BOTTOMVIEWSUBWINDOW_H
#define HOMM3_BOTTOMVIEWSUBWINDOW_H

#include "subwindow.h"

class iconWidget;
class textWidget;

// The constructor reached by advManager::UpdBottomViewEnemyTurn
// allocates 0x74 bytes and uses the TSubWindow subobject at offset zero.
// No unobserved derived fields are named here.
class type_bottom_view_window : public TSubWindow {
public:
    // Widget ids of the family, read off the constructors. The hero banner
    // numbers its widgets as TQuickHeroWindow does; the town banner
    // follows TQuickTownWindow from the same base.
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
        // The enemy-turn window numbers its own widgets from a separate
        // base; its constructor seeds one incrementing local with 0x88e.
        BOTTOM_VIEW_ENEMY_TURN_ID = 0x88e,
        // The town banner's silo row has exactly two shapes, selected by
        // how many of get_silo_income's seven entries are non-zero:
        // TWO stacks a pair of icons at y=75 and y=87, ONE centres a
        // single icon at y=81, and anything else draws nothing. The
        // count IS the domain the constructor switches on, so it is
        // named here rather than compared against a bare literal.
        BOTTOM_VIEW_SILO_ONE_RESOURCE = 1,
        BOTTOM_VIEW_SILO_TWO_RESOURCES = 2
    };

    type_bottom_view_window(heroWindow* parent_window);
    virtual ~type_bottom_view_window();
    virtual void animate();
};

class TBottomViewHero : public type_bottom_view_window {
public:
    TBottomViewHero(heroWindow* parent);
    virtual ~TBottomViewHero();
};

class TBottomViewTown : public type_bottom_view_window {
public:
    TBottomViewTown(heroWindow* parent);
    virtual ~TBottomViewTown();
};

class TBottomViewKingdom : public type_bottom_view_window {
public:
    TBottomViewKingdom(heroWindow* parent);
    virtual ~TBottomViewKingdom();
};

// Every derived destructor here is virtual and empty in.
class TBottomViewEnemyTurn : public type_bottom_view_window {
public:
    // Its FRAME is the acting player's game position, and animate
    // re-frames it whenever that position changes - which is what pairs
    // it with lastPlayerPos below.
    iconWidget* m_crest;
    iconWidget* m_hourGlass;
    iconWidget* m_sand;
    unsigned long m_lastStepTime;  // GameTime::Get at the last step
    // One entry per player, filled here and refreshed by animate
    // through the SAME sum_mobility below.
    long m_mobility[8];
    int m_lastPlayerPos;
    int m_frame;
    int m_frameDelay;              // 50 ticks
    int m_step;

    TBottomViewEnemyTurn(heroWindow* parent);
    virtual ~TBottomViewEnemyTurn();
    virtual void animate();

    long sum_mobility(long player_id);
};

class TBottomViewNewTurn : public type_bottom_view_window {
public:
    // A textWidget, redrawn through slot 4 immediately after the icon
    // on every frame step.
    textWidget* m_backdrop;
    // An iconWidget: animate calls SetIconFrame and send_message on it
    // and reads Sprite->GetNumFrames(0) through it.
    iconWidget* m_icon;
    int m_frame;                   // the current sequence-0 frame
    int m_frameDelay;              // ticks between steps
    unsigned long m_lastStepTime;  // GameTime::Get at the last step

    TBottomViewNewTurn(heroWindow* parent);
    virtual ~TBottomViewNewTurn();
    virtual void animate();
};

// Resource-message state is supplied by advManager.
class TBottomViewResourceMessage : public type_bottom_view_window {
public:
    TBottomViewResourceMessage(heroWindow* parent, int res,
                               int quantity, const std::string* message);
    virtual ~TBottomViewResourceMessage();
};

class TBottomViewMessage : public type_bottom_view_window {
public:
    TBottomViewMessage(heroWindow* parent, const std::string* message);
    virtual ~TBottomViewMessage();
};

#endif
