#ifndef HOMM3_SACRIFICE_WINDOW_H
#define HOMM3_SACRIFICE_WINDOW_H

#include <vector>

#include "advmgr_popup.h"
#include "hero.h"
#include "iconwdgt.h"
#include "textwdgt.h"

class armyGroup;
class sample;
class slider;
class type_func_button;

// A 16-byte type_artifact-derived record, with the wearable source slot at
// +8 and the displayed sacrifice value at +12.
struct type_artifact_offering : public type_artifact {
    long source;
    long value;

    // Its base call passes -1 to type_artifact(TArtifact), so the inherited
    // default-argument path supplies construction without written wrappers.

    void set(const type_artifact& arg, TArtifactSlot slot, const hero* this_hero);
};

enum ECommaFormatting {
    COMMA_DIGIT_THRESHOLD = 4
};

enum ESacrificeWindowHelp {
    SACRIFICE_HELP_EXIT_BUTTON = 0,
    SACRIFICE_HELP_CURRENT_ARTIFACT = 1,
    SACRIFICE_HELP_EMPTY_BACKPACK = 2,
    SACRIFICE_HELP_ALL_ARTIFACTS = 3,
    SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON = 4,
    SACRIFICE_HELP_CURRENT_CREATURE_AMOUNT = 5,
    SACRIFICE_HELP_CURRENT_SOURCE_CREATURE = 6,
    SACRIFICE_HELP_CURRENT_OFFERING_AMOUNT = 7,
    SACRIFICE_HELP_CURRENT_OFFERING_CREATURE = 8,
    SACRIFICE_HELP_CREATURE_SLIDER = 9,
    SACRIFICE_HELP_MAX_CREATURES = 10,
    SACRIFICE_HELP_ALL_CREATURES = 11,
    SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON = 12,
    SACRIFICE_HELP_CREATURE_SLOT = 13,
    SACRIFICE_HELP_EMPTY_ARTIFACT_OFFERING = 14,
    SACRIFICE_HELP_ARTIFACT_OFFERING_VALUE = 15,
    SACRIFICE_HELP_SACRIFICE_ARTIFACTS = 16,
    SACRIFICE_HELP_SACRIFICE_CREATURES = 17,
    SACRIFICE_HELP_SCROLL_BACKPACK_LEFT = 18,
    SACRIFICE_HELP_SCROLL_BACKPACK_RIGHT = 19,
    SACRIFICE_HELP_COUNT = 20
};

enum ESacrificeArtifactSlotFrame {
    SACRIFICE_ARTIFACT_SLOT_DROP_FRAME = 0x90,
    SACRIFICE_EQUIPPED_SLOT_COUNT = 16,
    SACRIFICE_BACKPACK_SOURCE_SLOT = kNumArtifactSlots + 1,
    SACRIFICE_BACKPACK_ARTIFACT_COUNT = HERO_BACKPACK_CAPACITY
};

extern THelpText gSacrificeWindowHelp[SACRIFICE_HELP_COUNT];

enum ETransformerWindowHelp {
    TRANSFORMER_HELP_ALL_CREATURES = 0,
    TRANSFORMER_HELP_SACRIFICE = 1,
    TRANSFORMER_HELP_EXIT = 2,
    TRANSFORMER_HELP_COUNT = 3
};
extern THelpText
    gTransformerWindowHelp[TRANSFORMER_HELP_COUNT];

struct type_icon_definition {
    long m_x;
    long m_y;
    long m_width;
    long m_height;
    const char* m_image;
};

struct type_doll_slot_definition : public type_icon_definition {
    long slot;
};

struct type_creature_offering {
    iconWidget* m_iconWidget;
    iconWidget* m_sourceSelectionFrame;
    textWidget* m_creatureCountText;
    iconWidget* m_selectionWidget;
    // The same builder supplies the offered-creature grid's selection frame.
    iconWidget* m_offeringSelectionFrame;
    // update_creature_offering formats sacrifice_value * amount * the hero's
    // experience bonus here, using the experience label text.
    textWidget* m_experienceText;
    long m_group;
    long m_amount;
};

class type_sacrifice_window : public CAdvPopup {
public:
    type_sacrifice_window(hero* new_hero, int cur_player);

    // The two mode switches DoModal picks between. Bodies still deferred.
    virtual ~type_sacrifice_window();

    void artifact_click(long slot, bool right_click);
    void backpack_click(long slot, bool right_click);
    void creature_click(long slot, bool right_click,
                        unsigned char left_pane);
    void offering_click(long slot, bool right_click);

    virtual void handle_widget_hover(widget* current_widget);
    virtual void DoModal(bool fadeIn);
    virtual int WindowHandler(message& msg);
    virtual int ExitDialog(message& msg);

private:
    bool add_artifact(type_artifact artifact, TArtifactSlot source);
    void clear();
    void create_artifact_widgets(long& widget_id, int cur_player);
    long create_creature_icons(
        long icon_x, long icon_y, long columns, long rows,
        long item_number, long& widget_id, iconWidget** icon_widgets,
        iconWidget** selection_widgets, textWidget** text_widgets,
        unsigned char left_pane);
    void create_creature_widgets(long& widget_id, int cur_player);
    void empty_backpack();
    static int empty_backpack(message& msg);
    long get_max_amount(long slot) const;
    void pick_up_artifact(type_artifact artifact, long slot,
                          bool new_artifact);
    void put_down_artifact(bool change_experience);
    void return_artifact(const type_artifact_offering& artifact);
    void set_artifact_mode();
    void set_creature_mode();
    void set_creature_sacrifice(long slot, long new_amount);
    void update_backpack();
    void update_experience();
    void update_all_slots();
    void update_artifact_offering(long slot);
    void update_creature_offering(type_creature_offering& creature);
    void update_slot(long slot);
    static int all_artifacts(message& msg);
    static int all_creatures(message& msg);
    static void creature_slider_change(int state, heroWindow* parent_window);
    static int exit_click(message& msg);
    static int max_creatures(message& msg);
    static int sacrifice(message& msg);
    static int sacrifice_artifacts(message& msg);
    static int sacrifice_creatures(message& msg);
    static int scroll_backpack_left(message& msg);
    static int scroll_backpack_right(message& msg);

    hero* current_hero;
    type_artifact_offering holding_artifact;
    bool sacrificing_artifacts;
    bool can_sacrifice_artifacts;
    bool can_sacrifice_creatures;

    long total_experience;
    textWidget* experience_widget;
    textWidget* experience_total_widget;
    textWidget* current_artifact_value;
    textWidget* creature_name_widget;
    // Offsets either side of it are unchanged.
    textWidget* rollover_widget;
    iconWidget* current_artifact_widget;
    slider* creature_slider;
    type_func_button* left_backpack_button;
    type_func_button* right_backpack_button;
    type_func_button* empty_backpack_button;
    type_func_button* sacrifice_button;
    type_func_button* all_artifacts_button;
    type_func_button* creatures_button;
    type_func_button* max_creatures_button;
    type_func_button* all_creatures_button;
    type_func_button* artifacts_button;
    std::vector<type_artifact_offering> artifact_offerings;
    std::vector<textWidget*> artifact_value_widgets;
    std::vector<iconWidget*> artifact_offering_widgets;
    std::vector<iconWidget*> slot_back_widgets;
    std::vector<iconWidget*> slot_widgets;
    std::vector<iconWidget*> backpack_widgets;
    type_creature_offering creature_offerings[armyGroup::ARMY_GROUP_SLOT_COUNT];
    type_creature_offering current_creature;
    std::vector<widget*> artifact_widgets;
    std::vector<widget*> creature_widgets;
};

// The equipped-artifact doll slots.
class type_doll_slot_widget : public iconWidget {
public:
    long m_slot;

    type_doll_slot_widget(const type_doll_slot_definition& def, long _id);

    virtual bool handle_click(bool down_click,
                                       bool right_click);
};

class type_backpack_slot_widget : public iconWidget {
public:
    long m_slot;

    type_backpack_slot_widget(const type_icon_definition& def,
                              long _slot, long _id);

    virtual bool handle_click(bool down_click,
                                       bool right_click);
};

class type_artifact_offering_widget : public iconWidget {
public:
    long m_itemNumber;

    type_artifact_offering_widget(long new_x, long new_y, long new_width, long new_height,
                                  long new_item_number, long new_id,
                                  const char* image);

    virtual bool handle_click(bool down_click,
                                       bool right_click);
};

// The army slots on both panes.
class type_army_slot_widget : public iconWidget {
public:
    long m_slot;
    unsigned char m_leftPane;

    type_army_slot_widget(long new_x, long new_y, long new_w, long new_h,
                          long new_slot, long new_id, const char* image,
                          unsigned char _left_pane);

    virtual bool handle_click(bool down_click,
                                       bool right_click);
};

class type_skeleton_window : public CAdvPopup {
public:
    type_skeleton_window(armyGroup* new_army);

    virtual ~type_skeleton_window();
    void creature_click(long side, long slot, bool right_click);
    virtual void handle_widget_hover(widget* current_widget);
    virtual int WindowHandler(message& msg);
    virtual int ExitDialog(message& msg);

private:
    void create_creature_icons(
        long icon_x, long icon_y, long columns, long rows,
        long group_number, long item_number, long& widget_id,
        iconWidget** icon_widgets, iconWidget** selection_widgets,
        textWidget** text_widgets);
    void unselect();
    void update(long group, long index);
    void update_buttons();
    static int all_creatures(message& msg);
    static int exit_click(message& msg);
    static int sacrifice(message& msg);
    textWidget* rollover_widget;
    type_func_button* sacrifice_button;
    type_func_button* all_creatures_button;
    long selected_group;
    long selected_index;
    armyGroup selected_creatures;
    armyGroup* armies[2];
    iconWidget* army_widget[2][armyGroup::ARMY_GROUP_SLOT_COUNT];
    iconWidget* select_border[2][armyGroup::ARMY_GROUP_SLOT_COUNT];
    textWidget* army_label[2][armyGroup::ARMY_GROUP_SLOT_COUNT];
    std::vector<sample*> death_samples;
};

// The transformer dialog's creature slots.
class type_transformer_slot : public iconWidget {
public:
    long m_group;
    long m_slot;

    type_transformer_slot(long new_x, long new_y, long new_w, long new_h,
                          long new_group, long new_slot, long new_id,
                          const char* image);

    virtual bool handle_click(bool down_click,
                                       bool right_click);
};

#endif
