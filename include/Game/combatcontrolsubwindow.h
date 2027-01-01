#ifndef HOMM3_COMBATCONTROLSUBWINDOW_H
#define HOMM3_COMBATCONTROLSUBWINDOW_H

#include "fixed_ints.h"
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
namespace Era { struct PanelParts; }

// The combat controls and the placement bar share seven commands. Only
// the combat controls add the message log and its scroll buttons.
class type_combat_sub_window : public TSubWindow {
public:
    // The base clears this pointer. The control bar installs cRollovr.pcx.
    bitmapBackedTextWidget* m_rolloverWidget;

    type_combat_sub_window(heroWindow* parent,
                           const char* background_sprite_name);
    virtual ~type_combat_sub_window();
    // Both rollover methods do nothing on the placement bar.
    virtual void set_rollover(const char* newText);
    virtual void set_rollover_buttons(i32 start, i32 count);
    virtual void DisableAllButtons();
};

class TCombatControlSubWindow : public type_combat_sub_window {
public:
    type_func_button* m_logScrollUpButton;
    type_func_button* m_logScrollDownButton;

    TCombatControlSubWindow(heroWindow* parent);
    virtual ~TCombatControlSubWindow();
    virtual void set_rollover(const char* new_text);
    virtual void set_rollover_buttons(i32 start, i32 count);
    virtual void DisableAllButtons();
};

class TCombatPlacementSubWindow : public type_combat_sub_window {
private:
    // The placement bar reserves four bytes after the common controls.
#if __cplusplus >= 201703L
    [[maybe_unused]]
#endif
    char m_pad038[4];

public:
    TCombatPlacementSubWindow(heroWindow* parent);
    virtual ~TCombatPlacementSubWindow();
    virtual void DisableAllButtons();
};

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

    TCombatHeroSubWindow(i32 x, i32 y, i32 w, i32 h, heroWindow* parent);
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
