#ifndef HOMM3_COMBATCONTROLSUBWINDOW_H
#define HOMM3_COMBATCONTROLSUBWINDOW_H

#include <vector>

#include "fixed_ints.h"
#include "border.h"
#include "spell_type.h"
#include "subwindow.h"

class bitmapBackedTextWidget;
struct message;
class bitmapBorder;
class Bitmap16Bit;
class Bitmap816;
class CSprite;
class hero;
class type_func_button;
class iconWidget;
class textWidget;
class army;
namespace Era { struct PanelParts; }

// The panel under the battlefield comes in four layouts. The original
// one is 44 pixels high; on a screen less than 664 pixels high the HD
// edition keeps its size, with tidier bars of its own and the controls a
// pixel further right and up. On a higher screen it draws a 66-pixel
// panel with a status line across its foot, or, with the battle queue
// shown, an 83-pixel one:
//
//   y 556 +--------+--------------------------------+--------+
//         | 2001   |  queue: 15 cells of 38 x 54    | 2008   |
//         | 2002   |  at x 101 + 40 i, y 557        | 11000  |
//         | 2003   |                                | 2009   |
//         | 2004   |                                | 2010   |
//   y 616 |        |  status line 594 x 19 at x 103 |        |
//   y 639 +--------+--------------------------------+--------+
//
// The seven commands sit in two columns of narrower buttons at each end
// (11000 opens the combat log).
enum ECombatPanelLayout {
    COMBAT_PANEL_ORIGINAL,
    COMBAT_PANEL_STATUS_LINE,
    COMBAT_PANEL_QUEUE,
    COMBAT_PANEL_TIDY,
    COMBAT_PANEL_LAYOUT_COUNT
};

// Where the battle's messages stand, panel relative: the status line of
// the queue layout, and the two-line area of the original panel, which
// the other HD layouts have a pixel further right and up.
enum ECombatMessagePlace {
    QUEUE_STATUS_X = 103,
    QUEUE_STATUS_Y = 60,
    QUEUE_STATUS_WIDTH = 594,
    QUEUE_STATUS_HEIGHT = 19,
    MESSAGE_AREA_X = 214,
    MESSAGE_AREA_Y = 7,
    MESSAGE_AREA_WIDTH = 400,
    // Between GEM's buttons.
    CLOSE_CHAT_X = 195,
    CLOSE_MESSAGE_AREA_WIDTH = 390,
    MESSAGE_AREA_HEIGHT = 32
};

// The panel's height in the two taller layouts.
enum ECombatPanelHeight {
    STATUS_LINE_PANEL_HEIGHT = 66,
    QUEUE_PANEL_HEIGHT = 83
};

// The panel's height in each layout.
i32 CombatPanelHeight(ECombatPanelLayout layout);

// The battle queue's portraits: the town screen's 58 x 64 pictures of the
// creatures, reduced to 37 x 39. Each is made when it is first shown and
// kept as long as the panel.
class TQueuePortraits {
public:
    enum {
        WIDTH = 37,
        HEIGHT = 39
    };

    TQueuePortraits();
    ~TQueuePortraits();

    // The creature's portrait; for an arrow tower the picture of the
    // besieged town. NULL when there is none.
    const Bitmap16Bit* Get(i32 creature);

private:
    TQueuePortraits(const TQueuePortraits&);
    TQueuePortraits& operator=(const TQueuePortraits&);

    std::vector<Bitmap16Bit*> m_creatures;
    Bitmap16Bit* m_town;
};

// One place of the battle queue: a stack, with its portrait, its count on
// its owner's colour (grey for neutral stacks) and a frame, or the start
// of the next round with its number.
class TBattleQueueCell : public border {
public:
    enum {
        WIDTH = 38,
        HEIGHT = 54,
        // The round of a cell that shows a stack or nothing.
        NO_ROUND = 0
    };
    // The frame shows the stack the pointer is on: in gold for the stack
    // whose turn it is, in a second colour for the others.
    enum EFrame {
        FRAME_PLAIN,
        FRAME_CURRENT,
        FRAME_OTHER,
        FRAME_COUNT
    };

    // The cells of a panel share its portraits.
    TBattleQueueCell(i32 x, i32 y, i32 id, TQueuePortraits* portraits);
    virtual ~TBattleQueueCell();
    virtual void Draw() const;

    // player is the owner's colour, NO_PLAYER for none.
    void ShowStack(army* stack, i32 player);
    void ShowRound(i32 round);
    void ShowNothing();
    army* GetStack() const { return m_stack; }
    EFrame GetFrame() const { return m_frame; }
    void SetFrame(EFrame frame) { m_frame = frame; }

private:
    army* m_stack;
    i32 m_type;
    i32 m_count;
    i32 m_player;
    i32 m_round;
    EFrame m_frame;

    Bitmap816* m_background;
    Bitmap816* m_ownerStrip;
    Bitmap816* m_neutralStrip;
    Bitmap816* m_frames[FRAME_COUNT];
    TQueuePortraits* m_portraits;
};

// The combat controls and the placement bar share seven commands. Only
// the combat controls add the message log and its scroll buttons.
class type_combat_sub_window : public TSubWindow {
public:
    // The base clears this pointer. The control bar installs cRollovr.pcx.
    bitmapBackedTextWidget* m_rolloverWidget;
    ECombatPanelLayout m_layout;

    type_combat_sub_window(heroWindow* parent,
                           const char* background_sprite_name,
                           ECombatPanelLayout layout = COMBAT_PANEL_ORIGINAL);
    virtual ~type_combat_sub_window();
    // Both rollover methods do nothing on the placement bar.
    virtual void set_rollover(const char* newText);
    virtual void set_rollover_buttons(i32 start, i32 count);
    virtual void DisableAllButtons();
};

class TCombatControlSubWindow : public type_combat_sub_window {
public:
    enum {
        QUEUE_CELL_COUNT = 15,
        NO_QUEUE_CELL = -1,
        FIRST_QUEUE_CELL_ID = 11100,
        COMBAT_LOG_ID = 11000,
        // The message area as a button that opens the combat log.
        COMBAT_LOG_AREA_ID = 11001
    };

    type_func_button* m_logScrollUpButton;
    type_func_button* m_logScrollDownButton;
    // The battle queue, empty in the other layouts.
    std::vector<TBattleQueueCell*> m_queueCells;
    TQueuePortraits m_queuePortraits;

    TCombatControlSubWindow(heroWindow* parent,
                            ECombatPanelLayout layout = COMBAT_PANEL_ORIGINAL);
    virtual ~TCombatControlSubWindow();
    virtual void set_rollover(const char* new_text);
    virtual void set_rollover_buttons(i32 start, i32 count);
    virtual void DisableAllButtons();

    // Fill the queue with the turns to come and draw it: a round marker,
    // with the round's number, before the first turn of each later round.
    void ShowTurnOrder(i32 currentRound);
    // The cell under a point of the window, or NO_QUEUE_CELL.
    i32 QueueCellAt(i32 x, i32 y) const;
    // Frame the given cell, or the first cell of the given stack, and
    // redraw the cells whose frame changed.
    void FrameQueueCell(i32 cell);
    void FrameQueueStack(const army* stack);
};

class TCombatPlacementSubWindow : public type_combat_sub_window {
private:
    // The placement bar reserves four bytes after the common controls.
    [[maybe_unused]] char m_pad038[4];

public:
    TCombatPlacementSubWindow(heroWindow* parent,
                              ECombatPanelLayout layout = COMBAT_PANEL_ORIGINAL);
    virtual ~TCombatPlacementSubWindow();
    virtual void DisableAllButtons();
};

class TCombatHeroSubWindow : public TSubWindow {
public:
    enum {
        PANEL_WIDTH = 78,
        PANEL_HEIGHT = 202,
        BACKGROUND_ID = 0x834
    };

    bitmapBorder* m_backgroundWidget;
    bitmapBorder* m_portrait;
    textWidget* m_attackText;
    textWidget* m_defenseText;
    textWidget* m_powerText;
    textWidget* m_knowledgeText;
    iconWidget* m_moraleIcon;
    iconWidget* m_luckIcon;
    textWidget* m_manaText;

    bool m_shown;

    TCombatHeroSubWindow(i32 x, i32 y, i32 w, i32 h, heroWindow* parent,
                         const char* background = "CHrPop.pcx");
    virtual ~TCombatHeroSubWindow();
    void Update(const hero& info, const hero* otherHero,
                bool on_cursed_ground);
    void Show();
    void UnShow();

    bool IsShown() const { return m_shown; }
};

// The full panel adds a portrait, a troop count and six statistic rows.
// Either panel can show the last three active spells.
class TCombatCreatureSubWindow : public TSubWindow {
public:
    enum { SPELL_ICON_COUNT = ACTIVE_SPELL_ICON_COUNT };
    // The heights of the full and the compact panel. Both are as wide as
    // the hero panel.
    enum {
        VERBOSE_PANEL_HEIGHT = 288,
        COMPACT_PANEL_HEIGHT = 126
    };

    bitmapBorder* m_backgroundWidget;
    iconWidget* m_creatureIcon;
    textWidget* m_attackText;
    textWidget* m_defenseText;
    textWidget* m_damageText;
    textWidget* m_healthText;
    iconWidget* m_moraleIcon;
    iconWidget* m_luckIcon;
    textWidget* m_countText;
    iconWidget* m_spellIcons[SPELL_ICON_COUNT];
    textWidget* m_spellText;

    bool m_shown;
    i32 m_viewLevel;
    Era::PanelParts* m_parts;       // what a mod adds, or NULL

    TCombatCreatureSubWindow(i32 x, i32 y, i32 w, i32 h,
                             heroWindow* parent, i32 view_level);
    virtual ~TCombatCreatureSubWindow();
    void detach();
    void Update(const army& info, const hero* owner);
    void Show();
    void UnShow();
    bool IsShown() const { return m_shown; }
};

#endif
