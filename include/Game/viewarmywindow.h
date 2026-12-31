#ifndef HOMM3_VIEWARMYWINDOW_H
#define HOMM3_VIEWARMYWINDOW_H

#include <string>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "town_type.h"

class army;
class armyGroup;
class hero;
class town;
class bitmapBackedTextWidget;
class iconWidget;
struct TCreatureTypeTraits;
namespace Era {
class CreatureView;
}

class TViewArmyWindow : public CAdvPopup {
public:
    enum EWidgetIDs {
        UPGRADE_ID = 300,
        // Faerie Dragon spell button in combat.
        CAST_SPELL_ID = 301,
        CAST_BORDER_ID = 302,
        DISMISS_ID = 0x7803
    };

    TViewArmyWindow(TCreatureType army_type, i32 x0, i32 y0, bool show_ok);
    TViewArmyWindow(const army* this_army, i32 x0, i32 y0,
                    bool show_ok);
    TViewArmyWindow(const armyGroup& group, i32 iarmy, const hero* this_hero,
                    const town* this_town, i32 x0, i32 y0, TCreatureType upgrade,
                    bool show_dismiss, bool show_ok, bool hasAngelicAlliance);
    virtual ~TViewArmyWindow();
    using CAdvPopup::DoModal;
    void DoModal();
    void QuickView();
    virtual i32 WindowHandler(message& msg);
    virtual bool ProcessRightSelect(i32 id);

private:
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 200,
        SPRITE_ID = 201,
        SPRITE_BACKGROUND_ID = 202,
        NAME_ID = 203,
        NUMBER_ID = 204,
        ATTACK_LABEL_ID = 205,
        ATTACK_ID = 206,
        DEFENSE_LABEL_ID = 207,
        DEFENSE_ID = 208,
        SHOTS_LABEL_ID = 209,
        SHOTS_ID = 210,
        DAMAGE_LABEL_ID = 211,
        DAMAGE_ID = 212,
        HEALTH_LABEL_ID = 213,
        HEALTH_ID = 214,
        HEALTH_REMAINING_LABEL_ID = 215,
        HEALTH_REMAINING_ID = 216,
        SPEED_LABEL_ID = 217,
        SPEED_ID = 218,
        MORALE_ID = 219,
        LUCK_ID = 220,
        AFFECTING_SPELLS_0_ID = 221,
        AFFECTING_SPELLS_1_ID = 222,
        AFFECTING_SPELLS_2_ID = 223,
        ROLLOVER_ID = 224,
        OK_BORDER_ID = 225
    };
    enum {
        WINDOW_WIDTH = 298,
        WINDOW_HEIGHT = 311,
        NWIDGETS = 28,
        VIEW_ARMY_DELAY = 100,
        NSPELLS = ACTIVE_SPELL_ICON_COUNT
    };

    void create_background_widget(const hero* this_hero);
    void create_name_widget(const char* name);
    void create_portrait_widget(const char* sprite_name, TTownType town_type, i32 count);
    void create_attack_widget(i32 normal_attack_skill, i32 current_attack_skill);
    void create_defense_widget(i32 normal_defense_skill, i32 current_defense_skill);
    void create_damage_widget(const TCreatureTypeTraits& traits, const hero* our_hero);
    void create_shots_widget(const TCreatureTypeTraits& traits,
                           i32 normal_shots, i32 current_shots);
    void create_hitpoints_widget(i32 normal_hitpoints, i32 current_hitpoints);
    void create_hitpoints_left_widget(i32 hitpoints_left);
    void create_speed_widget(i32 normal_speed, i32 current_speed);
    void create_morale_widget(i32 new_morale);
    void create_luck_widget(i32 new_luck);
    void create_spell_influence_widgets(const army* this_army);
    void create_ok_widget();
    void create_upgrade_widget();
    void create_dismiss_widget();
    void create_rollover_widget();
    i32 convertID2HelpID(i32 id) const;
    std::string helpText(i32 row, bool rightClick) const;
    static i32 cast_spell(message& msg);

    TCreatureType ArmyType;
    i32 ArmySize;
    i32 morale;
    std::string morale_help;
    i32 luck;
    std::string luck_help;
    TCreatureType Upgrade;
    bool ShowingUpgradeButton;
    bool ShowingDismissButton;
    bool ShowingOkButton;
    SpellID Influence[NSPELLS];
    i32 Duration[NSPELLS];
    bitmapBackedTextWidget* RolloverWidget;
    iconWidget* SpriteWidget;
    // The larger window of a plugin, NULL without it.
    Era::CreatureView* m_view;
};

#endif
