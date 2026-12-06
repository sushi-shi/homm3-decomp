#ifndef HOMM3_COMBATCONTROLSUBWINDOW_H
#define HOMM3_COMBATCONTROLSUBWINDOW_H

#include "subwindow.h"

class bitmapBackedTextWidget;
class message;
class bitmapBorder;
class hero;
class type_func_button;
class iconWidget;
class textWidget;
class army;

// The family base.

// The base's extent is NOT settled and no derived field is named here.
// The three destructors below need none of it: every one is the base
// body, and the base body touches only the inherited TSubWindow
// subobject.
class type_combat_sub_window : public TSubWindow {
public:
    bitmapBackedTextWidget* m_rolloverWidget;

public:
    type_combat_sub_window(heroWindow* parent,
                           const char* background_sprite_name);
    virtual ~type_combat_sub_window();
    virtual void set_rollover(const char* newText);
    virtual void set_rollover_buttons(long first, long second);
    virtual void DisableAllButtons();
};

// The destructor body is empty in.
class TCombatControlSubWindow : public type_combat_sub_window {
public:
    type_func_button* m_logScrollUpButton;
    type_func_button* m_logScrollDownButton;

public:
    TCombatControlSubWindow(heroWindow* parent);
    virtual ~TCombatControlSubWindow();
    virtual void set_rollover(const char* new_text);
    virtual void set_rollover_buttons(long first, long second);
    virtual void DisableAllButtons();
};

// The same shape one class over.
class TCombatPlacementSubWindow : public type_combat_sub_window {
private:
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

public:
    TCombatHeroSubWindow(int x, int y, int w, int h, heroWindow* parent);
    virtual ~TCombatHeroSubWindow();
    void Update(const hero& info, const hero* otherHero,
                bool on_cursed_ground);
    void Show();
    void UnShow();

    bool IsShown() const { return m_shown; }
};

class TCombatCreatureSubWindow : public TSubWindow {
public:
    bitmapBorder* m_backgroundWidget;
    iconWidget* m_creatureIcon;         // full-stat arm only
    textWidget* m_attackText;           // full-stat arm only
    textWidget* m_defenseText;          // full-stat arm only
    textWidget* m_damageText;           // full-stat arm only
    textWidget* m_speedText;            // full-stat arm only
    iconWidget* m_moraleIcon;            // full-stat arm only
    iconWidget* m_luckIcon;              // full-stat arm only
    textWidget* m_countText;             // full-stat arm only
    iconWidget* m_spellIcons[3];
    textWidget* m_spellText;

    bool m_shown;

    int m_viewLevel;

public:
    TCombatCreatureSubWindow(int x, int y, int w, int h,
                             heroWindow* parent, int view_level);

    virtual ~TCombatCreatureSubWindow();

    void Update(const army& info, const hero* owner);
    void Show();

    void UnShow();
    bool isShown() const { return m_shown; }
};

#endif
