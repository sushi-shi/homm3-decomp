#ifndef HOMM3_SACRIFICE_WINDOW_H
#define HOMM3_SACRIFICE_WINDOW_H

#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "hero.h"

class iconWidget;
class sample;
class slider;
class type_func_button;

// Store the original equipment slot in source. Backpack items use
// kNumArtifactSlots, one past the last equipment slot.
struct type_artifact_offering : public type_artifact {
    TArtifactSlot source;
    i32 value;

    void set(const type_artifact& arg, TArtifactSlot slot, const hero* this_hero);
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
    i32 m_x;
    i32 m_y;
    i32 m_width;
    i32 m_height;
    const char* m_image;
};

// One record drives both halves of a stack's row. The slider also
// uses a record, with no selection frames and m_group = -1 while idle.
//
//   hero's army         altar
//   portrait            portrait if m_amount > 0
//   stack size          experience for m_amount
//
// The slider's left label shows m_amount instead of the stack size.
struct type_creature_offering {
    iconWidget* m_sourceIconWidget;
    iconWidget* m_sourceSelectionFrame;
    textWidget* m_creatureCountText;
    iconWidget* m_offeringIconWidget;
    iconWidget* m_offeringSelectionFrame;
    textWidget* m_experienceText;
    i32 m_group;
    i32 m_amount;
};

// The altar keeps both sets of controls alive and shows one at a time.
class type_sacrifice_window : public CAdvPopup {
public:
    type_sacrifice_window(hero* new_hero, i32 cur_player);
    virtual ~type_sacrifice_window();

    void artifact_click(TArtifactSlot slot, bool right_click);
    void backpack_click(i32 slot, bool right_click);
    void creature_click(i32 slot, bool right_click,
                        bool left_pane);
    void offering_click(i32 slot, bool right_click);

    // Ctrl and a left click with nothing on the cursor (HD edition): an
    // artifact of the hero goes straight to the first free place on the
    // altar, an offering to the front of the backpack. War machines and
    // the spell book on the doll stay. Each returns whether it took the
    // click.
    bool offer_from_doll(TArtifactSlot slot);
    bool offer_from_backpack(i32 slot);
    bool take_offering_back(i32 slot);
    // All Artifacts of the HD edition: the artifact in the fifth
    // miscellaneous slot goes to the first free place, before the others.
    void offer_fifth_misc();

    virtual void DoModal(bool fadeIn);
    virtual i32 WindowHandler(message& msg);
    virtual i32 ExitDialog(message& msg);
    virtual void handle_widget_hover(widget* current_widget);

private:
    bool add_artifact(type_artifact artifact, TArtifactSlot source);
    enum { NO_FREE_OFFERING = -1 };
    // The first free place on the altar, or NO_FREE_OFFERING.
    i32 find_free_offering() const;
    bool takes_quick_move(const type_artifact& artifact) const;
    void clear();
    void create_artifact_widgets(i32& widget_id, i32 cur_player);
    i32 create_creature_icons(
        i32 icon_x, i32 icon_y, i32 columns, i32 rows,
        i32 item_number, i32& widget_id, iconWidget** icon_widgets,
        iconWidget** selection_widgets, textWidget** text_widgets,
        bool left_pane);
    void create_creature_widgets(i32& widget_id, i32 cur_player);
    static i32 empty_backpack(message& msg);
    void empty_backpack();
    i32 get_max_amount(i32 slot) const;
    void pick_up_artifact(type_artifact artifact, TArtifactSlot slot,
                          bool new_artifact);
    void put_down_artifact(bool change_experience);
    void return_artifact(const type_artifact_offering& artifact);
    void set_artifact_mode();
    void set_creature_mode();
    void set_creature_sacrifice(i32 slot, i32 new_amount);
    // Redraw what the hero carries and leads.
    void show_hero_again();
    void update_backpack();
    void update_experience();
    void update_all_slots();
    void update_artifact_offering(i32 slot);
    void update_creature_offering(type_creature_offering& creature);
    void update_slot(TArtifactSlot slot);
    static i32 all_artifacts(message& msg);
    static i32 all_creatures(message& msg);
    static void creature_slider_change(i32 state, heroWindow* parent_window);
    static i32 exit_click(message& msg);
    static i32 max_creatures(message& msg);
    static i32 sacrifice(message& msg);
    static i32 sacrifice_artifacts(message& msg);
    static i32 sacrifice_creatures(message& msg);
    static i32 scroll_backpack_left(message& msg);
    static i32 scroll_backpack_right(message& msg);

    enum { const_base_widget_id = 100 };

    hero* current_hero;
    type_artifact_offering holding_artifact;
    bool sacrificing_artifacts;
    bool can_sacrifice_artifacts;
    bool can_sacrifice_creatures;

    i32 total_experience;
    textWidget* experience_widget;
    textWidget* experience_total_widget;
    textWidget* current_artifact_value;
    textWidget* creature_name_widget;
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

// The left army belongs to the caller. The right army holds the
// stacks the player has moved into the transformer.
class type_skeleton_window : public CAdvPopup {
public:
    type_skeleton_window(armyGroup* new_army);
    virtual ~type_skeleton_window();
    void creature_click(i32 side, i32 slot, bool right_click);
    virtual i32 WindowHandler(message& msg);
    virtual i32 ExitDialog(message& msg);
    virtual void handle_widget_hover(widget* current_widget);

private:
    // Which of the two armies, armies[] and the widgets' first index.
    enum EGroup {
        NO_GROUP = -1,
        LEFT_GROUP = 0,
        RIGHT_GROUP = 1
    };
    void create_creature_icons(
        i32 icon_x, i32 icon_y, i32 columns, i32 rows,
        i32 group_number, i32 item_number, i32& widget_id,
        iconWidget** icon_widgets, iconWidget** selection_widgets,
        textWidget** text_widgets);
    void unselect();
    // Ctrl and a click move a stack to the other side, Alt and a click
    // join the stacks of its creature on this side (HD edition). Returns
    // whether it took the click.
    bool quick_creature_click(i32 side, i32 slot);
    void update(i32 group, i32 index);
    void update_buttons();
    static i32 handler(message& msg);
    static i32 all_creatures(message& msg);
    static i32 exit_click(message& msg);
    static i32 sacrifice(message& msg);
    textWidget* rollover_widget;
    type_func_button* sacrifice_button;
    type_func_button* all_creatures_button;
    i32 selected_group;
    i32 selected_index;
    armyGroup selected_creatures;
    armyGroup* armies[2];
    iconWidget* army_widget[2][armyGroup::ARMY_GROUP_SLOT_COUNT];
    iconWidget* select_border[2][armyGroup::ARMY_GROUP_SLOT_COUNT];
    textWidget* army_label[2][armyGroup::ARMY_GROUP_SLOT_COUNT];
    // Keep each sound alive until the dialog closes.
    std::vector<sample*> death_samples;
};

#endif
