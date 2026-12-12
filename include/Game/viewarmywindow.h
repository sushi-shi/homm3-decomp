#ifndef HOMM3_VIEWARMYWINDOW_H
#define HOMM3_VIEWARMYWINDOW_H

#include <string>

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

// DC's named tail begins at +0x58 after its 0x58-byte CAdvPopup. Retail's
// proven CAdvPopup is 0x60, and each of the two STLport 12-byte strings
// expands to a 16-byte VC6 string. Retail's destructor independently
// confirms their data pointers at +0x70/+0x84 and the total allocation
// sites bound the resulting 0xb8-byte object.
// The DC class records agree on method order and private helper/member
// ownership. Retail allocation and member accesses independently fix layout.
class TViewArmyWindow : public CAdvPopup {
public:
    // Complete retains public action IDs; the older DC enum records UPGRADE_ID.
    enum EWidgetIDs {
        UPGRADE_ID = 300,
        // The battle view's Faerie Dragon cast button (icm005.def);
        // combatManager casts getFaerieDragonSpell when the dialog returns it.
        CAST_SPELL_ID = 301,
        ACCEPT_ID = 0x7802,
        DISMISS_ID = 0x7803
    };

    TViewArmyWindow(int army_type, int x0, int y0, bool show_ok);
    TViewArmyWindow(const army* this_army, int x0, int y0,
                    bool show_ok);
    // Complete adds the tenth hasAngelicAlliance argument (ret 0x28) and
    // uses the mutable group pointer required by GetArmyMorale/GetArmyLuck.
    TViewArmyWindow(armyGroup* group, int iarmy, const hero* thisHero,
                    const town* thisTown, int x0, int y0, int upgrade,
                    bool showDismiss, bool showOk,
                    unsigned char hasAngelicAlliance);
    virtual ~TViewArmyWindow();
    void DoModal();
    void QuickView();
    virtual int WindowHandler(message& msg);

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
        // The bitmapBackedTextWidget the one-army constructor parks in
        // RolloverWidget: id 0xe0 pushed at 0x5f3940, one past the
        // spell row and the only widget id in the popup that is not
        // already named.
        ROLLOVER_ID = 224,
        OK_BORDER_ID = 225
    };
    enum { NWIDGETS = 28, VIEW_ARMY_DELAY = 100, NSPELLS = 3 };

    // Original declaration order from both complete DC class records,
    // 0x1a93/0x4aff. Bodies and named source-call boundaries remain in the TU.
    void create_background_widget(const hero* this_hero);
    void create_name_widget(const char* name);
    void create_portrait_widget(const char* sprite_name, TTownType town_type, int count);
    void create_attack_widget(int normal_attack_skill, int current_attack_skill);
    void create_defense_widget(int normal_defense_skill, int current_defense_skill);
    void create_damage_widget(const TCreatureTypeTraits& traits, const hero* our_hero);
    void create_shots_widget(const TCreatureTypeTraits& traits,
                           int normal_shots, int current_shots);
    void create_hitpoints_widget(int normal_hitpoints, int current_hitpoints);
    void create_hitpoints_left_widget(int hitpoints_left);
    void create_speed_widget(int normal_speed, int current_speed);
    void create_morale_widget(int new_morale);
    void create_luck_widget(int new_luck);
    void create_spell_influence_widgets(const army* this_army);
    void create_ok_widget();
    void create_upgrade_widget();
    void create_dismiss_widget();
    void create_rollover_widget();
    int convertID2HelpID(int id) const;

    // Dreamcast ArmyType; DC CodeView proves TCreatureType and retail
    // keeps this four-byte field at +0x60. Upgrade below is int.
    TCreatureType ArmyType;
    int ArmySize;
    // Inferred helpers; no native record. The combat constructor passes the
    // morale to its description through getMorale() and reads the luck into
    // a local through getLuck() before its description: retail holds both
    // values the way an inlined getter's result is held (TViewArmyWindow
    // constructor 97.80 -> 100).
    int getMorale() const { return morale; }
    int getLuck() const { return luck; }
    int morale;
    std::string morale_help;
    int luck;
    std::string luck_help;
    int Upgrade;
    bool ShowingUpgradeButton;
    bool ShowingDismissButton;
    bool ShowingOkButton;
    // The three flag bytes leave one byte of natural four-byte alignment
    // before Influence. DC records 14 real members and no padding field.
    SpellID Influence[3];
    int Duration[3];
    bitmapBackedTextWidget* RolloverWidget;
    iconWidget* SpriteWidget;

};
SIZE(TViewArmyWindow, 0xb8);

#endif  /* HOMM3_VIEWARMYWINDOW_H */
