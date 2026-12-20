#ifndef HOMM3_COMBATCONTROLSUBWINDOW_H
#define HOMM3_COMBATCONTROLSUBWINDOW_H

#include "va.h"

#include "spell_type.h"
#include "subwindow.h"

class bitmapBackedTextWidget;
struct message;
class bitmapBorder;
class hero;
class type_func_button;
class iconWidget;
class textWidget;
class army;

// The combat controls and the placement bar share seven commands. Only
// the combat controls add the message log and its scroll buttons.
//
// The three Windows tables at 0x63d410, 0x63d420 and 0x63d430 each have
// four slots. Dreamcast 0x5708 is a forward declaration.
class type_combat_sub_window : public TSubWindow {
public:
    // The base clears this pointer. The control bar installs cRollovr.pcx.
    bitmapBackedTextWidget* m_rolloverWidget;

    type_combat_sub_window(heroWindow* parent,
                           const char* background_sprite_name);
    virtual ~type_combat_sub_window();
    // Both rollover methods do nothing on the placement bar.
    virtual void set_rollover(const char* newText);
    virtual void set_rollover_buttons(long start, long count);
    virtual void DisableAllButtons();
};
SIZE(type_combat_sub_window, 0x38);

class TCombatControlSubWindow : public type_combat_sub_window {
public:
    type_func_button* m_logScrollUpButton;
    type_func_button* m_logScrollDownButton;

    TCombatControlSubWindow(heroWindow* parent);
    virtual ~TCombatControlSubWindow();
    virtual void set_rollover(const char* new_text);
    virtual void set_rollover_buttons(long start, long count);
    virtual void DisableAllButtons();
};
SIZE(TCombatControlSubWindow, 0x40);

class TCombatPlacementSubWindow : public type_combat_sub_window {
private:
    // Evidence: TCombatWindow allocates 0x3c bytes. No known access identifies
    // this last word. The control bar uses the same offset for its up arrow.
    char m_pad038[4];

public:
    TCombatPlacementSubWindow(heroWindow* parent);
    virtual ~TCombatPlacementSubWindow();
    virtual void DisableAllButtons();
};
SIZE(TCombatPlacementSubWindow, 0x3c);

class TCombatHeroSubWindow : public TSubWindow {
public:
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

    TCombatHeroSubWindow(int x, int y, int w, int h, heroWindow* parent);
    virtual ~TCombatHeroSubWindow();
    void Update(const hero& info, const hero* otherHero,
                bool on_cursed_ground);
    void Show();
    void UnShow();

    DC_ADDRESS(0x087344, 0x8)
    DC_LOC(148, 1)
    bool IsShown() const { return m_shown; }
};
SIZE(TCombatHeroSubWindow, 0x5c);

// The full panel adds a portrait, a troop count and six statistic rows.
// Either panel can show the last three active spells.
class TCombatCreatureSubWindow : public TSubWindow {
public:
    enum { SPELL_ICON_COUNT = ACTIVE_SPELL_ICON_COUNT };

    bitmapBorder* m_backgroundWidget;  // +0x34
    iconWidget* m_creatureIcon;         // +0x38
    textWidget* m_attackText;           // +0x3c
    textWidget* m_defenseText;          // +0x40
    textWidget* m_damageText;           // +0x44
    textWidget* m_healthText;            // +0x48
    iconWidget* m_moraleIcon;            // +0x4c
    iconWidget* m_luckIcon;              // +0x50
    textWidget* m_countText;             // +0x54
    iconWidget* m_spellIcons[SPELL_ICON_COUNT];  // +0x58
    textWidget* m_spellText;             // +0x64

    bool m_shown;
    int m_viewLevel;                     // +0x6c

    TCombatCreatureSubWindow(int x, int y, int w, int h,
                             heroWindow* parent, int view_level);
    virtual ~TCombatCreatureSubWindow();
    void Update(const army& info, const hero* owner);
    void Show();
    void UnShow();
    bool IsShown() const { return m_shown; }
};
SIZE(TCombatCreatureSubWindow, 0x70);

#endif  /* HOMM3_COMBATCONTROLSUBWINDOW_H */
