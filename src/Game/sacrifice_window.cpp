#include "sacrifice_window.h"

#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "game.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "sample.h"
#include "slider.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "terrain.h"
#include "textresource.h"
#include "viewarmywindow.h"
#include "winmgr.h"

static void update_offering(iconWidget* artifact_widget,
                           textWidget* value_widget,
                           const type_artifact_offering& offering);

void type_artifact_offering::set(const type_artifact& arg, TArtifactSlot slot,
                                 const hero* this_hero)
{
    long artifactClass =
        akArtifactTraits[arg.type].m_class;
    type = arg.type;
    spell = arg.spell;
    source = slot;
    value = 0;

    // These are the shared ARTRAITS.TXT masks, read directly from m_class.
    switch (artifactClass) {
    case ArtifactClassTreasure:
        value = 1000;
        break;
    case ArtifactClassMinor:
        value = 1500;
        break;
    case ArtifactClassMajor:
        value = 3000;
        break;
    case ArtifactClassRelic:
        value = 6000;
        break;
    }
    value *= this_hero->GetExperienceBonusFactor();
}

inline type_doll_slot_widget::type_doll_slot_widget(
    const type_doll_slot_definition& def, long _id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = def.slot;
}

inline type_backpack_slot_widget::type_backpack_slot_widget(
    const type_icon_definition& def, long _slot, long _id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = _slot;
}

inline type_artifact_offering_widget::type_artifact_offering_widget(
    long new_x, long new_y, long new_width, long new_height, long new_item_number,
    long new_id, const char* image)
    : iconWidget(new_x, new_y, new_width, new_height, new_id, image, 0, 0, false, 0,
                 iconWidget::ICON_STYLE_PLAIN)
{
    m_itemNumber = new_item_number;
}

// The doll-slot twin of the two below - the equipped-slot handler. The
// public UAA_N_N0 signature preserves native Boolean click values.
bool type_doll_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        static_cast<type_sacrifice_window*>(parentWindow)->artifact_click(
            m_slot, right_click);
        return true;
    }
    return false;
}

// The public UAA_N_N0 signature preserves native Boolean click values.
bool type_backpack_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        static_cast<type_sacrifice_window*>(parentWindow)->backpack_click(
            m_slot, right_click);
        return true;
    }
    return false;
}

// The public UAA_N_N0 signature preserves native Boolean click values.
bool type_artifact_offering_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        static_cast<type_sacrifice_window*>(parentWindow)->offering_click(
            m_itemNumber, right_click);
        return true;
    }
    return false;
}

// The slot-widget handler several slot classes share; it forwards to
// type_transformer_slot::handle_click.

// The army-slot member of the same family. The public UAA_N_N0 signature
// preserves native Boolean click values.
bool type_army_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        static_cast<type_sacrifice_window*>(parentWindow)->creature_click(
            m_slot, right_click, m_leftPane);
        return true;
    }
    return false;
}

type_army_slot_widget::type_army_slot_widget(
    long new_x, long new_y, long new_w, long new_h, long new_slot,
    long new_id, const char* image, unsigned char _left_pane)
    : iconWidget(new_x, new_y, new_w, new_h, new_id, image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = new_slot;
    m_leftPane = _left_pane;
}

type_sacrifice_window::type_sacrifice_window(hero* new_hero, int cur_player)
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    current_hero = new_hero;
    x = 100;
    y = 2;
    width = 600;
    height = 593;
    type = SAVEBACK | DROP_SHADOW;

    long widget_id = 100;
    widget* new_widget;
    Widgets.reserve(150);
    create_artifact_widgets(widget_id, cur_player);
    create_creature_widgets(widget_id, cur_player);

    Widgets.push_back(new textWidget(
        24, 414, 104, 50,
        (*GameText)[GENERAL_TEXT_SACRIFICE_NEXT_LEVEL],
        "smalfont.fnt", font::HEADING, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8));

    experience_widget = new textWidget(
        44, 468, 66, 16, "0", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(experience_widget);

    Widgets.push_back(new textWidget(
        24, 492, 104, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TOTAL_EXPERIENCE],
        "smalfont.fnt", font::HEADING, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8));

    experience_total_widget = new textWidget(
        41, 536, 66, 16, "0", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(experience_total_widget);

    sacrifice_button = new type_func_button(
        269, 520, 64, 32, widget_id++, "AltSacr.def",
        sacrifice, 0, 1);
    Widgets.push_back(sacrifice_button);

    new_widget = new type_func_button(
        515, 520, 64, 30, widget_id++, "iOkay.def",
        exit_click, 0, 1);
    static_cast<type_func_button*>(new_widget)->set_hotkey(KEYCODE_ENTER);
    new_widget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_EXIT_BUTTON].Rollover, NULL, true);
    Widgets.push_back(new_widget);

    rollover_widget = new textWidget(
        8, 567, 584, 18, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(rollover_widget);

    int townType = akHeroClassTraits[current_hero->hero_class].m_townType;
    can_sacrifice_artifacts =
        !(townType > TOWN_TOWER && townType < TOWN_STRONGHOLD);
    can_sacrifice_creatures = townType > TOWN_TOWER;
    total_experience = 0;

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

// These labels use the public text subscript.
void type_sacrifice_window::create_artifact_widgets(
    long& widget_id, int cur_player)
{
    static const long slot_definitions[kNumArtifactSlots + 1][2] = {
        {143, 18}, {202, 230}, {143, 68}, {17, 57}, {196, 172},
        {143, 119}, {65, 57}, {244, 172}, {149, 283}, {17, 131},
        {33, 181}, {49, 232}, {65, 283}, {198, 18}, {244, 18},
        {244, 64}, {244, 110}, {244, 299}, {15, 283}
    };
    static const long row_start[5][2] = {
        {314, 50}, {314, 120}, {314, 190}, {314, 260}, {395, 330}
    };
    static const long row_size[5] = {5, 5, 5, 5, 2};
    artifact_widgets.reserve(80);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 593, widget_id++,
        gpGame->m_gameVersion >= GAME_VERSION_SOD ? "AltrArt2.pcx" : "AltarArt.pcx",
        0x800);
    backgroundBorder->SetPlayerPaletteColors(cur_player);
    Widgets.push_back(backgroundBorder);
    artifact_widgets.push_back(backgroundBorder);

    type_doll_slot_definition def;
    iconWidget* icon_widget;
    def.m_width = 44;
    def.m_height = 44;
    def.m_image = "artifact.def";
    long count = gpGame->m_gameVersion >= GAME_VERSION_SOD
        ? kNumArtifactSlots + 1 : kNumArtifactSlots;
    long i;
    for (i = 0; i < count; ++i) {
        def.m_x = slot_definitions[i][0];
        def.m_y = slot_definitions[i][1];
        def.slot = i;

        icon_widget = new iconWidget(
            def.m_x, def.m_y, def.m_width, def.m_height, widget_id++, def.m_image,
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(icon_widget);
        slot_back_widgets.push_back(icon_widget);

        icon_widget = new type_doll_slot_widget(def, widget_id++);
        Widgets.push_back(icon_widget);
        slot_widgets.push_back(icon_widget);
        artifact_widgets.push_back(icon_widget);
    }

    def.m_x = 43;
    def.m_y = 352;
    for (i = 0; i < 5; ++i) {
        icon_widget = new type_backpack_slot_widget(def, i, widget_id++);
        def.m_x += 44;
        Widgets.push_back(icon_widget);
        backpack_widgets.push_back(icon_widget);
        artifact_widgets.push_back(icon_widget);
    }

    left_backpack_button = new type_func_button(
        20, 352, 22, 46, widget_id++, "hsbtns3.def",
        scroll_backpack_left, 0, 1);
    Widgets.push_back(left_backpack_button);
    artifact_widgets.push_back(left_backpack_button);

    right_backpack_button = new type_func_button(
        264, 352, 22, 46, widget_id++, "hsbtns5.def",
        scroll_backpack_right, 0, 1);
    Widgets.push_back(right_backpack_button);
    artifact_widgets.push_back(right_backpack_button);

    long item_count = 0;
    // Line 444 initializes item_count before that constructor.
    type_artifact_offering artifact_offering;
    artifact_offering.type = eArtifactNone;
    textWidget* text_widget;
    long j;
    for (j = 0; j < 5; ++j) {
        long itemX = row_start[j][0];
        int item_y = row_start[j][1];
        long text_x = itemX - 2;
        long text_y = item_y + 47;
        for (count = row_size[j]; count > 0; --count) {
            text_widget = new textWidget(
                text_x, text_y, 48, 16, "",
                "smalfont.fnt", font::PRIMARY, widget_id++,
                font::CENTER_JUSTIFIED, 0, 8);
            Widgets.push_back(text_widget);
            artifact_widgets.push_back(text_widget);
            artifact_value_widgets.push_back(text_widget);

            icon_widget = new type_artifact_offering_widget(
                itemX, item_y, 44, 44, item_count++,
                widget_id++, "artifact.def");
            Widgets.push_back(icon_widget);
            artifact_widgets.push_back(icon_widget);
            artifact_offering_widgets.push_back(icon_widget);
            artifact_offerings.push_back(artifact_offering);

            text_x += 54;
            itemX += 54;
        }
    }

    current_artifact_value = new textWidget(
        269, 492, 66, 16,
        "0",
        "smalfont.fnt", font::PRIMARY, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(current_artifact_value);
    artifact_widgets.push_back(current_artifact_value);

    current_artifact_widget = new iconWidget(
        279, 440, 44, 44, widget_id++, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    current_artifact_widget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_ARTIFACT].Rollover, NULL, true);
    Widgets.push_back(current_artifact_widget);
    artifact_widgets.push_back(current_artifact_widget);

    type_func_button::handler_type emptyBackpackHandler = empty_backpack;
    empty_backpack_button = new type_func_button(
        146, 520, 64, 32, widget_id++, "AltEmBk.def",
        emptyBackpackHandler, 0, 1);
    empty_backpack_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_EMPTY_BACKPACK].Rollover, NULL, true);
    Widgets.push_back(empty_backpack_button);
    artifact_widgets.push_back(empty_backpack_button);

    all_artifacts_button = new type_func_button(
        392, 520, 64, 32, widget_id++, "AltFill.def",
        all_artifacts, 0, 1);
    all_artifacts_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_ALL_ARTIFACTS].Rollover, NULL, true);
    Widgets.push_back(all_artifacts_button);
    artifact_widgets.push_back(all_artifacts_button);

    creatures_button = new type_func_button(
        515, 421, 64, 32, widget_id++, "AltSacC.def",
        sacrifice_creatures, 0, 1);
    creatures_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON].Rollover,
        NULL, true);
    Widgets.push_back(creatures_button);
    artifact_widgets.push_back(creatures_button);

    text_widget = new textWidget(
        317, 23, 256, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_ARTIFACTS_TITLE],
        "smalfont.fnt", font::HEADING, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(text_widget);
    artifact_widgets.push_back(text_widget);

    text_widget = new textWidget(
        159, 415, 283, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_ARTIFACTS_INSTRUCTIONS],
        "smalfont.fnt", font::HEADING, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(text_widget);
    artifact_widgets.push_back(text_widget);
}

void type_sacrifice_window::create_creature_widgets(
    long& widget_id, int cur_player)
{
    static long const_creature_sources[2][2] = {
        {45, 109}, {128, 305}
    };
    static long const_source_sizes[2][2] = {
        {3, 2}, {1, 1}
    };
    static long const_creature_offerings[2][2] = {
        {334, 109}, {417, 305}
    };
    std::string buffer;
    long count;
    creature_widgets.reserve(60);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 593, widget_id++, "AltarMon.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(cur_player);
    Widgets.push_back(backgroundBorder);
    creature_widgets.push_back(backgroundBorder);

    buffer = format_string(
        (*GameText)[GENERAL_TEXT_HERO_CREATURES_FORMAT],
        current_hero->name);

    textWidget* currentTextWidget = new textWidget(
        28, 21, 256, 18, buffer.c_str(), "smalfont.fnt",
        font::HEADING, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(currentTextWidget);
    creature_widgets.push_back(currentTextWidget);

    creature_name_widget = new textWidget(
        29, 56, 256, 42, "", "medfont.fnt",
        font::HEADING, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(creature_name_widget);
    creature_widgets.push_back(creature_name_widget);

    currentTextWidget = new textWidget(
        317, 21, 256, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_ALTAR_TITLE],
        "smalfont.fnt", font::HEADING, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(currentTextWidget);
    creature_widgets.push_back(currentTextWidget);

    currentTextWidget = new textWidget(
        318, 56, 256, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURES_INSTRUCTIONS],
        "smalfont.fnt", font::HEADING, widget_id++,
        font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(currentTextWidget);
    creature_widgets.push_back(currentTextWidget);

    iconWidget* new_icon_widgets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    iconWidget* selection_frames[armyGroup::ARMY_GROUP_SLOT_COUNT];
    textWidget* new_text_widgets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    long itemNumber = 0;

    long defIndex;
    for (defIndex = 0; defIndex < 2; ++defIndex) {
        count = create_creature_icons(
            const_creature_sources[defIndex][0],
            const_creature_sources[defIndex][1],
            const_source_sizes[defIndex][0],
            const_source_sizes[defIndex][1], itemNumber, widget_id,
            new_icon_widgets, selection_frames, new_text_widgets, 1);
        for (long i = 0; i < count; ++i) {
            creature_offerings[itemNumber + i].m_iconWidget =
                new_icon_widgets[i];
            creature_offerings[itemNumber + i].m_creatureCountText =
                new_text_widgets[i];
            creature_offerings[itemNumber + i].m_sourceSelectionFrame =
                selection_frames[i];
        }
        itemNumber += count;
    }

    itemNumber = 0;
    for (defIndex = 0; defIndex < 2; ++defIndex) {
        count = create_creature_icons(
            const_creature_offerings[defIndex][0],
            const_creature_offerings[defIndex][1],
            const_source_sizes[defIndex][0],
            const_source_sizes[defIndex][1], itemNumber, widget_id,
            new_icon_widgets, selection_frames, new_text_widgets, 0);
        for (long i = 0; i < count; ++i) {
            type_creature_offering& offering =
                creature_offerings[itemNumber + i];
            offering.m_selectionWidget = new_icon_widgets[i];
            offering.m_experienceText = new_text_widgets[i];
            offering.m_offeringSelectionFrame = selection_frames[i];
        }
        itemNumber += count;
    }

    current_creature.m_creatureCountText = new textWidget(
        145, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    current_creature.m_creatureCountText->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_CREATURE_AMOUNT].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_creatureCountText);
    creature_widgets.push_back(current_creature.m_creatureCountText);

    current_creature.m_iconWidget = new type_army_slot_widget(
        149, 421, 58, 64, -1, widget_id++, "Twcrport.def", 1);
    current_creature.m_iconWidget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_SOURCE_CREATURE].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_iconWidget);
    creature_widgets.push_back(current_creature.m_iconWidget);
    current_creature.m_sourceSelectionFrame = NULL;

    current_creature.m_experienceText = new textWidget(
        391, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    current_creature.m_experienceText->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_AMOUNT].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_experienceText);
    creature_widgets.push_back(current_creature.m_experienceText);

    current_creature.m_selectionWidget = new type_army_slot_widget(
        395, 421, 58, 64, -2, widget_id++, "TwCrPort.def", 0);
    current_creature.m_selectionWidget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_CREATURE].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_selectionWidget);
    creature_widgets.push_back(current_creature.m_selectionWidget);
    current_creature.m_offeringSelectionFrame = NULL;

    creature_slider = new slider(
        230, 479, 138, 16, widget_id++, 1, creature_slider_change,
        slider::BROWN, 0, false);
    creature_slider->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CREATURE_SLIDER].Rollover, NULL, true);
    Widgets.push_back(creature_slider);
    creature_widgets.push_back(creature_slider);

    max_creatures_button = new type_func_button(
        146, 520, 64, 32, widget_id++, "IrcBtns.def",
        max_creatures, 0, 1);
    max_creatures_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_MAX_CREATURES].Rollover, NULL, true);
    Widgets.push_back(max_creatures_button);
    creature_widgets.push_back(max_creatures_button);

    all_creatures_button = new type_func_button(
        392, 520, 64, 32, widget_id++, "AltArmy.def",
        all_creatures, 0, 1);
    all_creatures_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].Rollover, NULL, true);
    Widgets.push_back(all_creatures_button);
    creature_widgets.push_back(all_creatures_button);

    artifacts_button = new type_func_button(
        515, 421, 54, 32, widget_id++, "AltArt.def",
        sacrifice_artifacts, 0, 1);
    artifacts_button->set_help_text(
        gSacrificeWindowHelp[
            SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON].Rollover,
        NULL, true);
    Widgets.push_back(artifacts_button);
    creature_widgets.push_back(artifacts_button);
}

long type_sacrifice_window::create_creature_icons(
    long icon_x, long icon_y, long columns, long rows, long item_number,
    long& widget_id, iconWidget** icon_widgets,
    iconWidget** selection_widgets, textWidget** text_widgets,
    unsigned char left_pane)
{
    long count = 0;
    long textX = icon_x - 4;
    long text_y = icon_y + 68;

    for (long row = 0; row < rows; ++row) {
        for (long column = 0; column < columns; ++column) {
            text_widgets[count] = new textWidget(
                textX, text_y, 66, 16, "",
                "smalfont.fnt", font::PRIMARY, widget_id++,
                font::CENTER_JUSTIFIED, 0, 8);
            text_widgets[count]->set_help_text(
                gSacrificeWindowHelp[SACRIFICE_HELP_CREATURE_SLOT].Rollover,
                NULL, true);
            Widgets.push_back(text_widgets[count]);
            creature_widgets.push_back(text_widgets[count]);

            icon_widgets[count] = new type_army_slot_widget(
                icon_x, icon_y, 58, 64, item_number + count, widget_id++,
                "twcrport.def", left_pane);
            Widgets.push_back(icon_widgets[count]);
            creature_widgets.push_back(icon_widgets[count]);

            selection_widgets[count] = new type_army_slot_widget(
                icon_x, icon_y, 58, 64, item_number + count, widget_id++,
                "TwCrPort.def", left_pane);
            Widgets.push_back(selection_widgets[count]);
            creature_widgets.push_back(selection_widgets[count]);
            selection_widgets[count]->SetIconFrame(1);

            ++count;
            textX += 83;
            icon_x += 83;
        }
        textX -= columns * 83;
        icon_x -= columns * 83;
        text_y += 98;
        icon_y += 98;
    }
    return count;
}

type_sacrifice_window::~type_sacrifice_window()
{
    delete_widgets();
}

static std::string convert_with_commas(long value)
{
    long digits = 0;
    std::string result;
    result = format_string(
        "%d", value);

    long position = result.length();
    while (position--) {
        if (++digits == COMMA_DIGIT_THRESHOLD) {
            result.insert(result.begin() + position + 1, ',');
            digits = 1;
        }
    }
    return result;
}

void type_sacrifice_window::update_experience()
{
    std::string result;
    result = convert_with_commas(
        hero::GetExperience(current_hero->Level + 1)
        - current_hero->experience);
    experience_widget->SetText(result.c_str());

    result = convert_with_commas(total_experience);
    experience_total_widget->SetText(result.c_str());
    sacrifice_button->enable(total_experience > 0);
}

static std::string convert_with_commas(long value);

static void update_artifact_widget(iconWidget* slot_widget, type_artifact artifact)
{
    if (artifact.type == eArtifactNone) {
        slot_widget->set_visible(false);
        slot_widget->set_help_text(NULL, NULL, true);
    } else {
        slot_widget->SetIconFrame(artifact.type);
        slot_widget->set_visible(true);
        slot_widget->set_help_text(
            akArtifactTraits[artifact.type].m_name, NULL, true);
    }
}

void type_sacrifice_window::update_slot(long slot)
{
    type_artifact artifact =
        current_hero->get_artifact(static_cast<TArtifactSlot>(slot));

    if (holding_artifact.type != eArtifactNone
        && current_hero->canReplaceArtifactInSlot(
               holding_artifact.type, slot)) {
        update_artifact_widget(slot_back_widgets[slot], artifact);

        slot_widgets[slot]->set_visible(true);
        slot_widgets[slot]->SetIconFrame(SACRIFICE_ARTIFACT_SLOT_DROP_FRAME);
        slot_widgets[slot]->set_help_text(
            slot_back_widgets[slot]->get_help_text(), NULL, true);
    } else {
        slot_back_widgets[slot]->set_visible(false);
        update_artifact_widget(slot_widgets[slot], artifact);
    }

    if (artifact.type == eArtifactNone) {
        slot_widgets[slot]->set_help_text(
            akArtifactSlotTraits[slot].m_name, NULL, true);
    }
}

void type_sacrifice_window::update_all_slots()
{
    long slotCount = gpGame->getGameVersion() >= 2 ? 19 : 18;
    for (long slot = 0; slot < slotCount; ++slot)
        update_slot(slot);
}

void type_sacrifice_window::set_artifact_mode()
{
    unsigned long i;
    for (i = 0; i < creature_widgets.size(); ++i)
        creature_widgets[i]->hide();
    for (i = 0; i < artifact_widgets.size(); ++i)
        artifact_widgets[i]->show();

    holding_artifact.type = eArtifactNone;
    update_all_slots();

    for (i = 0; i < artifact_offering_widgets.size(); ++i)
        update_artifact_offering(i);

    update_backpack();

    update_offering(current_artifact_widget, current_artifact_value,
                    holding_artifact);
    sacrificing_artifacts = true;
    empty_backpack_button->enable(
        current_hero->get_number_in_backpack(true) > 0);
    sacrifice_button->enable(false);
    sacrifice_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_ARTIFACTS].Rollover,
        NULL, true);
    all_artifacts_button->enable(
        current_hero->get_number_in_backpack(true) > 0
        || current_hero->get_equipped_artifacts(true) > 0);
    creatures_button->enable(can_sacrifice_creatures);
    update_experience();
}

static void update_offering(iconWidget* artifact_widget,
                           textWidget* value_widget,
                           const type_artifact_offering& offering)
{
    update_artifact_widget(artifact_widget, offering);

    if (offering.type == eArtifactNone) {
        artifact_widget->set_help_text(
            gSacrificeWindowHelp[SACRIFICE_HELP_EMPTY_ARTIFACT_OFFERING].Rollover,
            NULL, true);
        value_widget->set_visible(false);
        value_widget->set_help_text(NULL, NULL, true);
    } else {
        value_widget->SetText(convert_with_commas(offering.value).c_str());
        value_widget->set_visible(true);
        value_widget->set_help_text(
            gSacrificeWindowHelp[SACRIFICE_HELP_ARTIFACT_OFFERING_VALUE].Rollover,
            NULL, true);
    }
}

static long sacrifice_value(TCreatureType creature)
{
    return akCreatureTypeTraits[creature].AI_value / 40 * 5;
}

// The two general-text indices are rows 0x7b and 0x1e2 of gpGeneralText's
// pointer table. Complete's three return paths are source returns, and
// the rollover-help arm is a straight-line tail.
void type_sacrifice_window::update_creature_offering(
    type_creature_offering& creature)
{
    TCreatureType creatureType;
    long available;
    if (creature.m_group < 0) {
        creatureType = eCreatureNone;
        creature.m_amount = 0;
    } else {
        creatureType = current_hero->heroArmy.armies[creature.m_group];
        available = current_hero->heroArmy.numTroops[creature.m_group];
    }

    if (creatureType == eCreatureNone) {
        creature.m_iconWidget->set_visible(false);
        creature.m_creatureCountText->set_visible(false);
        creature.m_selectionWidget->set_visible(false);
        creature.m_experienceText->set_visible(false);
    } else {
        long total_hits = static_cast<long>(
            (sacrifice_value(creatureType) * creature.m_amount)
            * current_hero->GetExperienceBonusFactor());
        std::string result;

        creature.m_iconWidget->SetIconFrame(creatureType + 2);
        creature.m_iconWidget->set_visible(true);
        if (!creature.m_sourceSelectionFrame) {
            result = convert_with_commas(creature.m_amount);
        } else {
            result = convert_with_commas(available);
        }
        creature.m_creatureCountText->SetText(result.c_str());
        creature.m_creatureCountText->set_visible(true);

        creature.m_selectionWidget->SetIconFrame(creatureType + 2);
        creature.m_selectionWidget->set_visible(creature.m_amount > 0);
        result = convert_with_commas(total_hits);
        result = format_string(
            (*GameText)[GENERAL_TEXT_SACRIFICE_EXPERIENCE],
            result.c_str());
        creature.m_experienceText->SetText(result.c_str());
        creature.m_experienceText->set_visible(creature.m_amount > 0);
    }

    if (!creature.m_sourceSelectionFrame)
        return;

    if (creatureType == eCreatureNone) {
        creature.m_sourceSelectionFrame->set_help_text(NULL, NULL, true);
        creature.m_offeringSelectionFrame->set_help_text(NULL, NULL, true);
        return;
    }

    std::string help_text;
    help_text = format_string(
        (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURE],
        GetArmyName(creatureType, 0));
    creature.m_sourceSelectionFrame->set_help_text(help_text.c_str(), NULL, true);
    creature.m_offeringSelectionFrame->set_help_text(help_text.c_str(), NULL, true);
}

void type_sacrifice_window::set_creature_mode()
{
    unsigned long i;
    for (i = 0; i < artifact_widgets.size(); ++i)
        artifact_widgets[i]->hide();
    for (i = 0; i < creature_widgets.size(); ++i)
        creature_widgets[i]->show();

    for (long group = 0; group < armyGroup::ARMY_GROUP_SLOT_COUNT; ++group) {
        creature_offerings[group].m_amount = 0;
        creature_offerings[group].m_group = group;
        update_creature_offering(creature_offerings[group]);
        creature_offerings[group].m_sourceSelectionFrame->set_visible(false);
        creature_offerings[group].m_offeringSelectionFrame->set_visible(false);
    }

    current_creature.m_group = -1;
    update_creature_offering(current_creature);
    sacrificing_artifacts = false;
    max_creatures_button->enable(false);
    creature_slider->enable(false);
    sacrifice_button->enable(false);
    sacrifice_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_CREATURES].Rollover,
        NULL, true);
    creature_name_widget->set_visible(false);
    all_creatures_button->enable(
        current_hero->heroArmy.get_creature_total() > 1);
    artifacts_button->enable(can_sacrifice_artifacts);
    update_experience();
}

void type_sacrifice_window::pick_up_artifact(
    type_artifact artifact, long slot, bool new_artifact)
{
    holding_artifact.set(artifact, TArtifactSlot(slot), current_hero);
    if (new_artifact) {
        total_experience += holding_artifact.value;
        update_experience();
    }
    update_offering(current_artifact_widget, current_artifact_value,
                    holding_artifact);
    gpMouseManager->SetPointer(holding_artifact.type,
                               mouseManager::ARTIFACT_SET);
    update_all_slots();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void type_sacrifice_window::put_down_artifact(
    bool change_experience)
{
    if (change_experience) {
        total_experience -= holding_artifact.value;
        update_experience();
    }
    holding_artifact.type = eArtifactNone;
    update_offering(current_artifact_widget, current_artifact_value,
                    holding_artifact);
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    update_all_slots();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void type_sacrifice_window::artifact_click(
    long slot, bool right_click)
{
    type_artifact old_artifact = current_hero->get_artifact(TArtifactSlot(slot));

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;

        if (right_click) {
            current_hero->ViewArtifact(old_artifact, right_click);
            return;
        }

        if (old_artifact.type == eArtifactSpellbook) {
            TSpellbookWindow spell_book_window(
                *current_hero, NULL, TSpellbookWindow::eContextNeither,
                current_hero->get_special_terrain());
            spell_book_window.DoModal(false);
            return;
        }

        if (old_artifact.type == eArtifactCatapult) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SACRIFICE_CANNOT_SACRIFICE_ARTIFACT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }

        current_hero->remove_artifact(slot);
        update_slot(slot);
        pick_up_artifact(old_artifact, slot, true);
        return;
    }

    if (right_click)
        return;
    if (!current_hero->canReplaceArtifactInSlot(
            holding_artifact.type, slot))
        return;

    if (old_artifact.type != eArtifactNone)
        current_hero->remove_artifact(slot);
    current_hero->equip_artifact(holding_artifact, slot);
    update_slot(slot);
    put_down_artifact(true);
    if (old_artifact.type != eArtifactNone)
        pick_up_artifact(old_artifact, slot, true);
}

void type_sacrifice_window::update_backpack()
{
    for (unsigned long i = 0; i < backpack_widgets.size(); ++i)
        update_artifact_widget(backpack_widgets[i],
                               current_hero->get_backpack(i));

    bool scrollBackpack =
        current_hero->get_last_backpack_index() + 1
        > backpack_widgets.size();
    left_backpack_button->enable(scrollBackpack);
    right_backpack_button->enable(scrollBackpack);
}

// Picking up an artifact removes its backpack record. Putting one down inserts
// it or displays the backpack error.
void type_sacrifice_window::backpack_click(
    long slot, bool right_click)
{
    type_artifact old_artifact = current_hero->get_backpack(slot);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_click) {
                current_hero->ViewArtifact(
                    old_artifact, right_click);
            } else {
                current_hero->remove_backpack_artifact(slot);
                update_backpack();
                pick_up_artifact(old_artifact, SACRIFICE_BACKPACK_SOURCE_SLOT, true);
            }
        }
    } else if (!right_click) {
        if (!current_hero->add_to_backpack(holding_artifact, slot)) {
            NormalDialog(
                current_hero
                    ->get_backpack_error(
                        holding_artifact.type)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            update_backpack();
            put_down_artifact(true);
        }
    }
}

static void update_artifact_widget(iconWidget* slot_widget, type_artifact artifact);

void type_sacrifice_window::update_artifact_offering(long slot)
{
    update_offering(artifact_offering_widgets[slot],
                    artifact_value_widgets[slot],
                    artifact_offerings[slot]);
}

void type_sacrifice_window::offering_click(
    long slot, bool right_click)
{
    type_artifact_offering old_artifact = artifact_offerings[slot];

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type != eArtifactNone) {
            if (right_click) {
                current_hero->ViewArtifact(
                    old_artifact, right_click);
            } else {
                artifact_offerings[slot].type = eArtifactNone;
                update_artifact_offering(slot);
                pick_up_artifact(
                    old_artifact, old_artifact.source, false);
            }
        }
    } else if (!right_click) {
        artifact_offerings[slot] = holding_artifact;
        update_artifact_offering(slot);
        put_down_artifact(false);
        if (old_artifact.type != eArtifactNone)
            pick_up_artifact(old_artifact, old_artifact.source, false);
    }
}

int type_sacrifice_window::scroll_backpack_left(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SCROLL_BACKPACK_LEFT].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->current_hero->rotate_backpack_left();
        window->update_backpack();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_sacrifice_window::scroll_backpack_right(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SCROLL_BACKPACK_RIGHT].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->current_hero->rotate_backpack_right();
        window->update_backpack();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// It fills the first empty offering, adds that record's scaled value, and
// refreshes the corresponding pair of offering widgets.
bool type_sacrifice_window::add_artifact(
    type_artifact artifact, TArtifactSlot source)
{
    long i;
    for (i = 0; i < artifact_offerings.size(); ++i)
        if (artifact_offerings[i].type == eArtifactNone)
            break;
    if (i == artifact_offerings.size())
        return false;

    artifact_offerings[i].set(artifact, source, current_hero);
    total_experience += artifact_offerings[i].value;
    update_artifact_offering(i);
    return true;
}

// Scan the fixed 64-record backpack for its next occupied slot and stop if
// the offering pane fills.
void type_sacrifice_window::empty_backpack()
{
    type_artifact artifact;
    while (current_hero->get_number_in_backpack(true) > 0) {
        long i;
        for (i = 0; i < SACRIFICE_BACKPACK_ARTIFACT_COUNT; ++i) {
            artifact = current_hero->get_backpack(i);
            if (artifact.type != eArtifactNone)
                break;
        }
        if (!add_artifact(artifact,
                TArtifactSlot(SACRIFICE_BACKPACK_SOURCE_SLOT)))
            break;
        current_hero->remove_backpack_artifact(i);
    }
    update_backpack();
}

int type_sacrifice_window::empty_backpack(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[SACRIFICE_HELP_EMPTY_BACKPACK].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->empty_backpack();
        window->update_experience();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_sacrifice_window::all_artifacts(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[SACRIFICE_HELP_ALL_ARTIFACTS].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        type_artifact artifact;
        for (long slot = 0; slot < SACRIFICE_EQUIPPED_SLOT_COUNT; ++slot) {
            artifact = window->current_hero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone) {
                if (!window->add_artifact(artifact, TArtifactSlot(slot)))
                    break;
                window->current_hero->remove_artifact(slot);
                window->update_slot(slot);
            }
        }
        window->empty_backpack();
        window->update_experience();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_sacrifice_window::sacrifice(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_ARTIFACTS].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        if (window->sacrificing_artifacts) {
            for (unsigned long i = 0;
                 i < window->artifact_offerings.size(); ++i) {
                window->artifact_offerings[i].type = eArtifactNone;
                window->update_artifact_offering(i);
            }
            if (window->holding_artifact.type != eArtifactNone)
                window->put_down_artifact(false);
        } else {
            armyGroup* army = &window->current_hero->heroArmy;
            long group;
            for (group = 0;
                 group < armyGroup::ARMY_GROUP_SLOT_COUNT; ++group) {
                army->numTroops[group] -=
                    window->creature_offerings[group].m_amount;
                if (army->numTroops[group] <= 0)
                    army->Dismiss(group);
                window->creature_offerings[group].m_amount = 0;
                window->update_creature_offering(
                    window->creature_offerings[group]);
                window->creature_offerings[group].m_sourceSelectionFrame->set_visible(false);
                window->creature_offerings[group].m_offeringSelectionFrame->set_visible(false);
            }
            window->current_creature.m_group = -1;
            window->update_creature_offering(window->current_creature);
            window->creature_name_widget->set_visible(false);
            window->all_creatures_button->enable(
                army->get_creature_total() > 1);
            window->creature_slider->SetResolution(1);
            window->creature_slider->SetState(0);
            window->creature_slider->enable(false);
            window->max_creatures_button->enable(false);
        }

        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        window->current_hero->GiveExperience(
            window->total_experience, 1, true);
        window->total_experience = 0;
        window->update_experience();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_sacrifice_window::sacrifice_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->clear();
        window->set_creature_mode();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

void type_sacrifice_window::return_artifact(
    const type_artifact_offering& artifact)
{
    if (artifact.source < kNumArtifactSlots + 1) {
        if (current_hero->equip_artifact(artifact, artifact.source))
            return;
        if (current_hero->equip_artifact(artifact, -1))
            return;
    }
    if (current_hero->add_to_backpack(artifact, -1))
        return;
    current_hero->equip_artifact(artifact, -1);
}

void type_sacrifice_window::clear()
{
    for (unsigned long i = 0; i < artifact_offerings.size(); ++i) {
        if (artifact_offerings[i].type != eArtifactNone) {
            return_artifact(artifact_offerings[i]);
            artifact_offerings[i].type = eArtifactNone;
        }
    }

    if (holding_artifact.type != eArtifactNone) {
        return_artifact(holding_artifact);
        holding_artifact.type = eArtifactNone;
    }
    total_experience = 0;
}

int type_sacrifice_window::exit_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[SACRIFICE_HELP_EXIT_BUTTON].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->clear();
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = 0;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

void type_sacrifice_window::set_creature_sacrifice(long slot, long new_amount)
{
    if (creature_offerings[slot].m_amount == new_amount)
        return;

    TCreatureType type = current_hero->heroArmy.armies[slot];
    long old_value = sacrifice_value(type);
    long oldExperience = static_cast<long>(
        (old_value * creature_offerings[slot].m_amount)
        * current_hero->GetExperienceBonusFactor());
    total_experience += static_cast<long>(
        (old_value * new_amount) * current_hero->GetExperienceBonusFactor())
        - oldExperience;

    creature_offerings[slot].m_amount = new_amount;
    update_creature_offering(creature_offerings[slot]);
    if (current_creature.m_group == slot) {
        current_creature.m_amount = new_amount;
        update_creature_offering(current_creature);
    }
}

// The scan preserves one troop only when every other army slot has
// already been offered to its limit.
long type_sacrifice_window::get_max_amount(long slot) const
{
    long amount = current_hero->heroArmy.numTroops[slot];
    if (amount <= 0)
        return 0;

    long other;
    for (other = 0; other < armyGroup::ARMY_GROUP_SLOT_COUNT; ++other) {
        if (other != slot
            && creature_offerings[other].m_amount
                < current_hero->heroArmy.numTroops[other])
            break;
    }
    if (other == armyGroup::ARMY_GROUP_SLOT_COUNT)
        --amount;
    return amount;
}

int type_sacrifice_window::all_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        long slot = armyGroup::ARMY_GROUP_SLOT_COUNT;
        while (slot--)
            window->set_creature_sacrifice(slot, window->get_max_amount(slot));
        window->creature_slider->SetState(
            window->creature_slider->get_maximum() - 1);
        window->update_experience();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_sacrifice_window::max_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[SACRIFICE_HELP_MAX_CREATURES].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        int maximum = window->creature_slider->get_maximum() - 1;
        window->creature_slider->SetState(maximum);
        creature_slider_change(maximum, window);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_sacrifice_window::sacrifice_artifacts(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->clear();
        window->set_artifact_mode();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

void type_sacrifice_window::creature_click(
    long slot, bool right_click, unsigned char left_pane)
{
    if (right_click || slot == current_creature.m_group || slot < 0) {
        if (slot < 0)
            slot = current_creature.m_group;
        if (slot < 0) {
            if (right_click) {
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_SACRIFICE_EMPTY_CREATURE],
                    NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
            return;
        }

        TCreatureType creatureType = current_hero->heroArmy.armies[slot];
        long amount = creature_offerings[slot].m_amount;
        if (left_pane)
            amount = current_hero->heroArmy.numTroops[slot] - amount;
        if (creatureType != eCreatureNone && amount > 0) {
            TViewArmyWindow view_army_window(
                creatureType, 119, 32,
                static_cast<unsigned char>(!right_click));
            view_army_window.CenterWindow(-1, -1);
            if (right_click)
                view_army_window.QuickView();
            else
                view_army_window.DoModal();
        }
    } else {
        if (current_creature.m_group >= 0) {
            creature_offerings[current_creature.m_group].m_offeringSelectionFrame->set_visible(false);
            creature_offerings[current_creature.m_group].m_sourceSelectionFrame->set_visible(false);
        }

        current_creature.m_group = slot;
        current_creature.m_amount = creature_offerings[slot].m_amount;
        update_creature_offering(current_creature);
        update_creature_offering(creature_offerings[slot]);

        if (current_hero->heroArmy.armies[slot] == eCreatureNone) {
            creature_name_widget->set_visible(false);
        } else {
            std::string buffer;
            buffer = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURE_NAME],
                GetArmyName(current_hero->heroArmy.armies[slot], 0));
            creature_name_widget->SetText(buffer.c_str());
            creature_name_widget->set_visible(true);
            creature_offerings[slot].m_offeringSelectionFrame->set_visible(true);
            creature_offerings[slot].m_sourceSelectionFrame->set_visible(true);
        }

        long maximum = get_max_amount(slot);
        creature_slider->SetResolution(maximum + 1);
        creature_slider->SetState(current_creature.m_amount);
        creature_slider->enable(maximum > 0);
        max_creatures_button->enable(maximum > 0);
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
}

void type_sacrifice_window::creature_slider_change(
    int state, heroWindow* parent_window)
{
    type_sacrifice_window* window =
        static_cast<type_sacrifice_window*>(parent_window);
    window->set_creature_sacrifice(window->current_creature.m_group, state);
    window->update_experience();
    window->DrawWindow(
        true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void type_sacrifice_window::DoModal(bool fadeIn)
{
    if (can_sacrifice_artifacts)
        set_artifact_mode();
    else
        set_creature_mode();
    heroWindow::DoModal(fadeIn);
}

void type_sacrifice_window::handle_widget_hover(widget* current_widget)
{
    if (!current_widget->get_help_text())
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(current_widget->get_help_text());
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// The slot is the skeleton window's identical override; both source
// methods stay.
int type_sacrifice_window::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

// Complete returns any held artifact to its original equipped slot where
// possible, then tries an arbitrary equipped slot, the backpack, and finally
// the arbitrary equipped path once more before closing the modal dialog.
int type_sacrifice_window::ExitDialog(message& msg)
{
    type_artifact_offering* artifact = &holding_artifact;
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;

    if (artifact->type != eArtifactNone) {
        return_artifact(*artifact);
        artifact->type = eArtifactNone;
    }
    return MESSAGE_DISPATCH_FORWARD;
}

// The public UAA_N_N0 signature preserves native Boolean click values.
bool type_transformer_slot::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        static_cast<type_skeleton_window*>(parentWindow)->creature_click(
            m_group, m_slot, right_click);
        return true;
    }
    return false;
}

// Skeleton transformer targets, indexed by creature type. Defined with
// the transformer code.
static const TCreatureType g_deathCreature[kNumCreatureTypes] = {
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureBoneDragon, eCreatureBoneDragon, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureBoneDragon, eCreatureBoneDragon, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureBoneDragon, eCreatureBoneDragon, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureBoneDragon, eCreatureBoneDragon, eCreatureBoneDragon,
    eCreatureBoneDragon, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton
};

type_transformer_slot::type_transformer_slot(
    long new_x, long new_y, long new_w, long new_h, long new_group,
    long new_slot, long new_id, const char* image)
    : iconWidget(new_x, new_y, new_w, new_h, new_id, image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = new_slot;
    m_group = new_group;
}

// The transformer dialog's own deleting-destructor/destructor pair.

type_skeleton_window::type_skeleton_window(armyGroup* new_army)
    : CAdvPopup(100, 67, 600, 485,
                SAVEBACK | DROP_SHADOW)
{
    long widget_id = 100;
    selected_creatures.Initialize();
    armies[0] = new_army;
    armies[1] = &selected_creatures;
    selected_group = -1;
    selected_index = -1;

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 485, widget_id++, "SkTrnBk.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    std::vector<widget*>& widgets = Widgets;
    widgets.insert(widgets.end(), new textWidget(
        25, 21, 257, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_SOURCE_TITLE],
        "smalfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        320, 21, 257, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_DESTINATION_TITLE],
        "smalfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        25, 55, 257, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_SOURCE_DESCRIPTION],
        "medfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        320, 55, 257, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_DESTINATION_DESCRIPTION],
        "medfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));

    create_creature_icons(
        45, 109, 3, 2, 0, 0, widget_id,
        &army_widget[0][0], &select_border[0][0], &army_label[0][0]);
    create_creature_icons(
        128, 305, 1, 1, 0, 6, widget_id,
        &army_widget[0][6], &select_border[0][6], &army_label[0][6]);
    create_creature_icons(
        334, 109, 3, 2, 1, 0, widget_id,
        &army_widget[1][0], &select_border[1][0], &army_label[1][0]);
    create_creature_icons(
        417, 305, 1, 1, 1, 6, widget_id,
        &army_widget[1][6], &select_border[1][6], &army_label[1][6]);

    all_creatures_button = new type_func_button(
        146, 416, 64, 32, widget_id++, "AltArmy.def",
        all_creatures, 0, 1);
    all_creatures_button->set_help_text(
        gTransformerWindowHelp[TRANSFORMER_HELP_ALL_CREATURES].Rollover,
        NULL, true);
    Widgets.push_back(all_creatures_button);

    sacrifice_button = new type_func_button(
        269, 416, 64, 32, widget_id++, "AltSacr.def",
        sacrifice, 0, 1);
    sacrifice_button->set_help_text(
        gTransformerWindowHelp[TRANSFORMER_HELP_SACRIFICE].Rollover,
        NULL, true);
    sacrifice_button->enable(false);
    Widgets.push_back(sacrifice_button);

    type_func_button* exitButton = new type_func_button(
        392, 416, 64, 32, widget_id++, "iCancel.def",
        exit_click, 0, 1);
    exitButton->set_help_text(
        gTransformerWindowHelp[TRANSFORMER_HELP_EXIT].Rollover, NULL, true);
    Widgets.push_back(exitButton);

    rollover_widget = new textWidget(
        8, 459, 585, 19, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(rollover_widget);

    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        update(0, i);
    AddWidgetsToMessageStream();
}

type_skeleton_window::~type_skeleton_window()
{
    for (unsigned int i = 0; i < death_samples.size(); i++) {
        gpSoundManager->StopSample(death_samples[i]->memSample.memHSample);
        // The preceding dereference and Complete release are unguarded.
        ResourceManager::Dispose(static_cast<resource*>(death_samples[i]));
    }
    delete_widgets();
}

void type_skeleton_window::unselect()
{
    if (selected_group < 0)
        return;
    select_border[selected_group][selected_index]->set_visible(false);
    selected_group = -1;
    selected_index = -1;
}

void type_skeleton_window::update_buttons()
{
    long i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        long creatureType = armies[1]->armies[i];
        if (creatureType == eCreatureNone)
            continue;
        if (creatureType != g_deathCreature[creatureType])
            break;
    }
    sacrifice_button->enable(i < armyGroup::ARMY_GROUP_SLOT_COUNT);
    all_creatures_button->enable(armies[0]->HasCreatures());
}

void type_skeleton_window::update(long group, long index)
{
    TCreatureType type = armies[group]->armies[index];
    if (type == eCreatureNone) {
        army_widget[group][index]->set_visible(false);
        army_label[group][index]->set_visible(false);
        select_border[group][index]->set_help_text(NULL, NULL, true);
        army_widget[group][index]->set_help_text(NULL, NULL, true);
        army_label[group][index]->set_help_text(NULL, NULL, true);
        return;
    }

    std::string result;
    const char* name = GetArmyName(
        type, armies[group]->numTroops[index]);

    army_widget[group][index]->SetIconFrame(type + 2);
    result = format_string(
        "%d",
        armies[group]->numTroops[index]);
    army_label[group][index]->SetText(result.c_str());
    army_widget[group][index]->set_visible(true);
    army_label[group][index]->set_visible(true);

    if (group == 0) {
        result = format_string(
            (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURE], name);
    } else {
        int transformed = g_deathCreature[type];
        if (transformed != type) {
            result = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORM_CREATURE],
                name, GetArmyName(
                    transformed, armies[group]->numTroops[index]));
        } else if (armies[group]->numTroops[index] == 1) {
            result = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_ALREADY_TRANSFORMED_ONE],
                name);
        } else {
            result = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_ALREADY_TRANSFORMED_MANY],
                name);
        }
    }

    army_widget[group][index]->set_help_text(result.c_str(), NULL, true);
    select_border[group][index]->set_help_text(result.c_str(), NULL, true);
    result = format_string(
        "%d %s",
        armies[group]->numTroops[index], name);
    army_label[group][index]->set_help_text(result.c_str(), NULL, true);
}

void type_skeleton_window::creature_click(
    long side, long slot, bool right_click)
{
    TCreatureType type = armies[side]->armies[slot];

    if (right_click
        || (slot == selected_index && side == selected_group)) {
        if (type != eCreatureNone) {
            TViewArmyWindow view_army_window(
                type, 119, 32,
                static_cast<unsigned char>(!right_click));
            view_army_window.CenterWindow(-1, -1);
            if (right_click)
                view_army_window.QuickView();
            else
                view_army_window.DoModal();
        }
    } else if (selected_group < 0) {
        selected_index = slot;
        selected_group = side;
        select_border[side][slot]->set_visible(true);
        select_border[side][slot]->Draw();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    } else {
        if (type
            == armies[selected_group]->armies[selected_index]) {
            armies[side]->Add(
                type,
                armies[selected_group]->numTroops[selected_index], slot);
            armies[selected_group]->Dismiss(selected_index);
        } else {
            long troops = armies[side]->numTroops[slot];
            armies[side]->armies[slot] =
                armies[selected_group]->armies[selected_index];
            armies[side]->numTroops[slot] =
                armies[selected_group]->numTroops[selected_index];
            armies[selected_group]->armies[selected_index] = type;
            armies[selected_group]->numTroops[selected_index] = troops;
        }
        select_border[selected_group][selected_index]->set_visible(false);
        update(side, slot);
        update(selected_group, selected_index);

        widget::clear_hover_widget();
        selected_group = -1;
        selected_index = -1;

        update_buttons();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
}

int type_skeleton_window::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

int type_skeleton_window::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

void type_skeleton_window::handle_widget_hover(widget* current_widget)
{
    if (!current_widget->get_help_text())
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(current_widget->get_help_text());
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void type_skeleton_window::create_creature_icons(
    long icon_x, long icon_y, long columns, long rows,
    long group_number, long item_number, long& widget_id,
    iconWidget** icon_widgets, iconWidget** selection_widgets,
    textWidget** text_widgets)
{
    long row;
    long count = 0;
    long column;
    long textX = icon_x - 5;
    long text_y = icon_y + 68;

    for (row = 0; row < rows; ++row) {
        for (column = 0; column < columns; ++column) {
            text_widgets[count] = new textWidget(
                textX, text_y, 66, 16, "",
                "smalfont.fnt", font::PRIMARY, widget_id++,
                font::CENTER_JUSTIFIED, 0, 8);
            Widgets.push_back(text_widgets[count]);

            icon_widgets[count] = new type_transformer_slot(
                icon_x, icon_y, 58, 64, group_number, item_number + count,
                widget_id++, "twcrport.def");
            Widgets.push_back(icon_widgets[count]);

            selection_widgets[count] = new type_transformer_slot(
                icon_x, icon_y, 58, 64, group_number, item_number + count,
                widget_id++, "TwCrPort.def");
            Widgets.push_back(selection_widgets[count]);
            selection_widgets[count]->SetIconFrame(1);
            selection_widgets[count]->set_visible(false);

            ++count;
            textX += 83;
            icon_x += 83;
        }
        textX -= columns * 83;
        icon_x -= columns * 83;
        text_y += 98;
        icon_y += 98;
    }
}

// Occupied source slots move into the same destination slot when free,
// otherwise armyGroup::Add chooses a slot.
static void move_all_armies(armyGroup* source, armyGroup* dest)
{
    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->armies[i] == eCreatureNone)
            continue;
        long destIndex = i;
        if (dest->armies[i] != eCreatureNone)
            destIndex = -1;
        dest->Add(source->armies[i], source->numTroops[i], destIndex);
        source->Dismiss(i);
    }
}

int type_skeleton_window::all_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        NormalDialog(
            gTransformerWindowHelp[TRANSFORMER_HELP_ALL_CREATURES].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        move_all_armies(window->armies[0], window->armies[1]);
        for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            window->update(0, i);
            window->update(1, i);
        }
        window->update_buttons();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

int type_skeleton_window::exit_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        NormalDialog(
            gTransformerWindowHelp[TRANSFORMER_HELP_EXIT].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        move_all_armies(window->armies[1], window->armies[0]);
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = 0;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

int type_skeleton_window::sacrifice(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        NormalDialog(
            gTransformerWindowHelp[TRANSFORMER_HELP_SACRIFICE].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType creatureType = window->armies[1]->armies[i];
            if (creatureType == eCreatureNone)
                continue;
            if (creatureType == g_deathCreature[creatureType])
                continue;

            sprintf(gText,
                    "%skill.82M",
                    akCreatureTypeTraits[creatureType].cSamplePrefix);
            sample* new_sample = ResourceManager::GetSample(gText);
            window->death_samples.push_back(new_sample);
            gpSoundManager->MemorySample(new_sample);
            window->armies[1]->armies[i] = g_deathCreature[creatureType];
            window->update(1, i);
        }
        window->update_buttons();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}
