#include "va.h"

#include "terrain.h"
#include "game.h"
#include "sacrifice_window.h"

#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "sample.h"
#include "slider.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "textresource.h"
#include "viewarmywindow.h"
#include "winmgr.h"

// DC update_offering is a (static) procedure of this file; the window's
// mode switches call it before its body.
static void update_offering(iconWidget* artifact_widget,
                           textWidget* value_widget,
                           const type_artifact_offering& offering);

// DC records const type_artifact& and TArtifactSlot.
VA(0x0055fc30, 0xab)
DC_ADDRESS(0x123e8c, 0x7c)
MAC_ADDRESS(0x1552ec, 0xe0)
OD_ADDRESS(0x64b240, 0xea)
DC_LOC(125, 28)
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
    // DC 151 reloads m_value after the factor call and multiplies in single
    // precision, as the compound form does.
    value *= this_hero->GetExperienceBonusFactor();
}

// DC field list 0x2712: a type_icon_definition base and slot at +0x14.
struct type_doll_slot_definition : public type_icon_definition {
    TArtifactSlot slot;
};
SIZE(type_doll_slot_definition, 0x18);

// Dreamcast places the five implicit widget destructors in this file
// at lines 172, 206, 237, 266 and 1894, each between the constructor
// and handle_click. Only these two dialogs construct the widgets.
//
// iconWidget ends at +0x48 in retail. Each vtable's added slot 13 reads the
// derived state there before forwarding to its parent sacrifice window.

// The equipped-artifact doll slots. Retail 0x55fce0 reads the single dword at
// +0x48 and forwards it with right_click, so the class adds exactly that.
class type_doll_slot_widget : public iconWidget {
public:
    long m_slot;

    type_doll_slot_widget(const type_doll_slot_definition& def, long _id);

    virtual bool handle_click(bool down_click, bool right_click);
};
SIZE(type_doll_slot_widget, 0x4c);

// Inlined in the artifact widget builder. Each slot widget's constructor
// is an ordinary definition ahead of its handle_click, at its Dreamcast line
// (doll 170/178, backpack 204/213, offering 235/243, army 263/272): VC6
// emits each class's vtable with the constructor's own body (which /OPT:REF
// drops), which gives retail's .rdata order doll, backpack, offering, army,
// sacrifice window (0x641540..0x641620). As inline bodies grouped ahead of
// the clicks the three artifact vtables came behind the window's.
DC_ADDRESS(0x123f08, 0x80)
MAC_ADDRESS(0x1553cc, 0x80)
DC_LOC(170, 3)
type_doll_slot_widget::type_doll_slot_widget(
    const type_doll_slot_definition& def, long _id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = def.slot;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x15d604, 0x60, IMPLICIT_DTOR, type_doll_slot_widget)

// The doll-slot twin of the two below, in the Dreamcast roster's own order
// (doll, backpack, offering, army), forwarding to artifact_click - the
// equipped-slot handler.
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fce0, 0x26)
DC_ADDRESS(0x123f88, 0x28)
MAC_ADDRESS(0x15544c, 0x40)  // linkorder + iconWidget parent/+0x48 read
DC_LOC(178, 7)
bool type_doll_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        window->artifact_click(TArtifactSlot(m_slot), right_click);
        return true;
    }
    return false;
}

class type_backpack_slot_widget : public iconWidget {
public:
    long m_slot;

    type_backpack_slot_widget(const type_icon_definition& def,
                              long _slot, long _id);

    virtual bool handle_click(bool down_click, bool right_click);
};
SIZE(type_backpack_slot_widget, 0x4c);

// Inlined in the artifact widget builder.
DC_ADDRESS(0x123fb0, 0x78)
MAC_ADDRESS(0x15548c, 0x80)
DC_LOC(204, 3)
type_backpack_slot_widget::type_backpack_slot_widget(
    const type_icon_definition& def, long _slot, long _id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = _slot;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x15d5a4, 0x60, IMPLICIT_DTOR, type_backpack_slot_widget)

// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fd10, 0x26)
DC_ADDRESS(0x124028, 0x28)
MAC_ADDRESS(0x15550c, 0x40)
DC_LOC(213, 7)
bool type_backpack_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        window->backpack_click(m_slot, right_click);
        return true;
    }
    return false;
}

class type_artifact_offering_widget : public iconWidget {
public:
    long m_itemNumber;

    type_artifact_offering_widget(long new_x, long new_y, long new_width, long new_height,
                                  long new_item_number, long new_id,
                                  const char* image);

    virtual bool handle_click(bool down_click, bool right_click);
};
SIZE(type_artifact_offering_widget, 0x4c);

// Inlined in the artifact widget builder.
DC_ADDRESS(0x124050, 0x74)
MAC_ADDRESS(0x15554c, 0x6c)
DC_LOC(235, 3)
type_artifact_offering_widget::type_artifact_offering_widget(
    long new_x, long new_y, long new_width, long new_height, long new_item_number,
    long new_id, const char* image)
    : iconWidget(new_x, new_y, new_width, new_height, new_id, image, 0, 0, false, 0,
                 iconWidget::ICON_STYLE_PLAIN)
{
    m_itemNumber = new_item_number;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x15d544, 0x60, IMPLICIT_DTOR, type_artifact_offering_widget)

// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fd40, 0x26)
DC_ADDRESS(0x1240c4, 0x28)
MAC_ADDRESS(0x1555b8, 0x40)
DC_LOC(243, 7)
bool type_artifact_offering_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        window->offering_click(m_itemNumber, right_click);
        return true;
    }
    return false;
}

// The army slots on both panes. Retail 0x55fda0 reads a dword at +0x48 AND a
// byte at +0x4c and forwards both around right_click, which is exactly
// creature_click's (slot, right_click, left_pane) argument list and exactly
// the pair the Dreamcast constructor takes (new_slot, _left_pane).
class type_army_slot_widget : public iconWidget {
public:
    long m_slot;
    unsigned char m_leftPane;

    type_army_slot_widget(long new_x, long new_y, long new_w, long new_h,
                          long new_slot, long new_id, const char* image,
                          unsigned char _left_pane);

    virtual bool handle_click(bool down_click, bool right_click);
};
SIZE(type_army_slot_widget, 0x50);

// Inlined at both calls in create_creature_icons.
// Dreamcast types _left_pane bool (..._N), as it does create_creature_icons'
// and creature_click's left_pane; the chain stays unsigned char here because
// bool lets VC6 inline vector::push_back in create_creature_icons (97.15%)
// where retail calls it (config/reviews/bool-literals.tsv).
DC_ADDRESS(0x1240ec, 0x80)
MAC_ADDRESS(0x1555f8, 0x7c)
DC_LOC(263, 4)
type_army_slot_widget::type_army_slot_widget(
    long new_x, long new_y, long new_w, long new_h, long new_slot,
    long new_id, const char* image, unsigned char _left_pane)
    : iconWidget(new_x, new_y, new_w, new_h, new_id, image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = new_slot;
    m_leftPane = _left_pane;
}

// The army-slot member of the same family; it forwards a THIRD value, the
// byte at +0x4c alongside the dword at +0x48: creature_click's (slot,
// right_click, left_pane), matching the Dreamcast constructor's (new_slot,
// _left_pane).
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fda0, 0x2a)
DC_ADDRESS(0x12416c, 0x30)
MAC_ADDRESS(0x155674, 0x44)  // linkorder + the +0x48/+0x4c pair
OD_ADDRESS(0x64b880, 0x4a)
DC_LOC(272, 7)
bool type_army_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        window->creature_click(m_slot, right_click, m_leftPane);
        return true;
    }
    return false;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x15d4e4, 0x60, IMPLICIT_DTOR, type_army_slot_widget)

VA(0x0055fdd0, 0x574)
DC_ADDRESS(0x12419c, 0x51c)
MAC_ADDRESS(0x1556b8, 0x820)
DC_LOC(287, 66)
type_sacrifice_window::type_sacrifice_window(hero* new_hero, int cur_player)
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    current_hero = new_hero;
    x = 100;
    y = 2;
    width = 600;
    height = 593;
    type = SAVEBACK | DROP_SHADOW;

    long widget_id = const_base_widget_id;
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
        !(townType > eTownTower && townType < eTownStronghold);
    can_sacrifice_creatures = townType > eTownTower;
    total_experience = 0;

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

// These labels use the public text subscript (DC names operator[] in both
// widget builders).
// SoD 3.1 /Od 0x64c1b0 differs where the game does not follow: the slot
// icons take a literal 44x44 "artifact.def", and each offering row counts
// up from 0 to row_size[j] in two locals of its own.
//
// Measured 2026-12-11, not adopted, not yet tested against the inline
// oracle: 99.59% and 96.80% against the game.
VA(0x00560380, 0xD67)
DC_ADDRESS(0x1246b8, 0x7a8)
MAC_ADDRESS(0x155fc0, 0x1468)  // ctor caller + dc name/order/locals
DC_LOC(360, 170)
void type_sacrifice_window::create_artifact_widgets(
    long& widget_id, int cur_player)
{
    // Dreamcast's local statics slot_definitions, row_start and row_size.
    // Complete adds the nineteenth SoD equipment slot to DC's 18-pair table.
    DATA(0x00641228) static const POINT slot_definitions[kNumArtifactSlots + 1] = {
        {143, 18}, {202, 230}, {143, 68}, {17, 57}, {196, 172},
        {143, 119}, {65, 57}, {244, 172}, {149, 283}, {17, 131},
        {33, 181}, {49, 232}, {65, 283}, {198, 18}, {244, 18},
        {244, 64}, {244, 110}, {244, 299}, {15, 283}
    };
    DATA(0x006412c0) static const POINT row_start[5] = {
        {314, 50}, {314, 120}, {314, 190}, {314, 260}, {395, 330}
    };
    DATA(0x006412e8) static const long row_size[5] = {5, 5, 5, 5, 2};
    artifact_widgets.reserve(80);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 593, widget_id++,
        gpGame->iGameType >= GAME_VERSION_SOD ? "AltrArt2.pcx" : "AltarArt.pcx",
        0x800);
    backgroundBorder->SetPlayerPaletteColors(cur_player);
    Widgets.push_back(backgroundBorder);
    artifact_widgets.push_back(backgroundBorder);

    type_doll_slot_definition def;
    iconWidget* icon_widget;
    def.m_width = 44;
    def.m_height = 44;
    def.m_image = "artifact.def";
    long count = gpGame->iGameType >= GAME_VERSION_SOD
        ? kNumArtifactSlots + 1 : kNumArtifactSlots;
    long i;
    for (i = 0; i < count; ++i) {
        def.m_x = slot_definitions[i].x;
        def.m_y = slot_definitions[i].y;
        def.slot = static_cast<TArtifactSlot>(i);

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
    // DC line 446 invokes the generated
    // default constructor, whose base call supplies TArtifact(-1). Line 444
    // initializes item_count before that constructor, and DC line 455 stores
    // -1 to the offering's id once more after construction. j is a
    // function-scope local in DC's CodeView.
    type_artifact_offering artifact_offering;
    artifact_offering.type = eArtifactNone;
    textWidget* text_widget;
    long j;
    for (j = 0; j < 5; ++j) {
        long itemX = row_start[j].x;
        int item_y = row_start[j].y;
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
        DATA_COMPGEN(0x00682a08, artifactZeroText, "0"),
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

    // CodeWarrior resolves the overloaded handler name only in an initializer.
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

VA(0x005610f0, 0xE73)
DC_ADDRESS(0x124e60, 0x76a)
MAC_ADDRESS(0x157428, 0x14c8)
DC_LOC(536, 150)
void type_sacrifice_window::create_creature_widgets(
    long& widget_id, int cur_player)
{
    DATA(0x006830a8) static POINT const_creature_sources[2] = {
        {45, 109}, {128, 305}
    };
    DATA(0x006830b8) static POINT const_source_sizes[2] = {
        {3, 2}, {1, 1}
    };
    DATA(0x006830c8) static POINT const_creature_offerings[2] = {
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
            const_creature_sources[defIndex].x,
            const_creature_sources[defIndex].y,
            const_source_sizes[defIndex].x,
            const_source_sizes[defIndex].y, itemNumber, widget_id,
            new_icon_widgets, selection_frames, new_text_widgets, 1);
        for (long i = 0; i < count; ++i) {
            creature_offerings[itemNumber + i].m_sourceIconWidget =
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
            const_creature_offerings[defIndex].x,
            const_creature_offerings[defIndex].y,
            const_source_sizes[defIndex].x,
            const_source_sizes[defIndex].y, itemNumber, widget_id,
            new_icon_widgets, selection_frames, new_text_widgets, 0);
        for (long i = 0; i < count; ++i) {
            type_creature_offering& offering =
                creature_offerings[itemNumber + i];
            offering.m_offeringIconWidget = new_icon_widgets[i];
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

    current_creature.m_sourceIconWidget = new type_army_slot_widget(
        149, 421, 58, 64, -1, widget_id++, "Twcrport.def", 1);
    current_creature.m_sourceIconWidget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_SOURCE_CREATURE].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_sourceIconWidget);
    creature_widgets.push_back(current_creature.m_sourceIconWidget);
    current_creature.m_sourceSelectionFrame = NULL;

    current_creature.m_experienceText = new textWidget(
        391, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED, 0, 8);
    current_creature.m_experienceText->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_AMOUNT].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_experienceText);
    creature_widgets.push_back(current_creature.m_experienceText);

    current_creature.m_offeringIconWidget = new type_army_slot_widget(
        395, 421, 58, 64, -2, widget_id++, "TwCrPort.def", 0);
    current_creature.m_offeringIconWidget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_CREATURE].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_offeringIconWidget);
    creature_widgets.push_back(current_creature.m_offeringIconWidget);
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

VA(0x00561f70, 0x427)
DC_ADDRESS(0x1255cc, 0x258)
MAC_ADDRESS(0x1588f0, 0x46c)
OD_ADDRESS(0x64e650, 0x32b)
DC_LOC(699, 47)
long type_sacrifice_window::create_creature_icons(
    long icon_x, long icon_y, long columns, long rows, long item_number,
    long& widget_id, iconWidget** icon_widgets,
    iconWidget** selection_widgets, textWidget** text_widgets,
    unsigned char left_pane)
{
    long textX;
    long text_y;
    long row;
    long column;
    long count = 0;
    textX = icon_x - 4;
    text_y = icon_y + 68;

    for (row = 0; row < rows; ++row) {
        for (column = 0; column < columns; ++column) {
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

// The deleting wrapper for the destructor below.
VA_COMPGEN(0x00560350, 0x21, SCALAR_DELETING_DTOR,
           type_sacrifice_window)

VA(0x005623a0, 0x15b)
DC_ADDRESS(0x125824, 0x88)
MAC_ADDRESS(0x158d5c, 0x148)
OD_ADDRESS(0x64ea50, 0xe9)
DC_LOC(752, 3)
type_sacrifice_window::~type_sacrifice_window()
{
    delete_widgets();
}

// Dreamcast emits convert_with_commas, update_artifact_widget and
// sacrifice_value as S_LPROC32 file-static helpers of this compiland.
DC_ADDRESS(0x1258ac, 0xec)
DC_LOC(760, 18)
static std::string convert_with_commas(long value)
{
    long position;
    long digits = 0;
    std::string result;
    result = format_string(
        DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), value);

    position = result.length();
    while (position--) {
        if (++digits == 4) {
            result.insert(result.begin() + position + 1, ',');
            digits = 1;
        }
    }
    return result;
}

VA(0x00562500, 0x15a)
DC_ADDRESS(0x125998, 0xb2)
MAC_ADDRESS(0x158f98, 0x118)
OD_ADDRESS(0x64eb80, 0x13e)
DC_LOC(784, 11)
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

VA(0x00562660, 0x1d5)
MAC_ADDRESS(0x158ea4, 0xf4)
OD_ADDRESS(0x64ed10, 0xfb)
static std::string convert_with_commas(long value);

DC_ADDRESS(0x125a4c, 0x5e)
DC_LOC(800, 13)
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

VA(0x00562840, 0x166)
DC_ADDRESS(0x125b3c, 0xf6)
MAC_ADDRESS(0x159248, 0x144)
OD_ADDRESS(0x64ee50, 0x166)
DC_LOC(841, 19)
void type_sacrifice_window::update_slot(TArtifactSlot slot)
{
    type_artifact artifact = current_hero->get_artifact(slot);

    if (holding_artifact.type != eArtifactNone
        && current_hero->canReplaceArtifactInSlot(
               holding_artifact.type, slot)) {
        update_artifact_widget(slot_back_widgets[slot], artifact);

        slot_widgets[slot]->set_visible(true);
        // The drop target follows the artifact frames in the same sprite.
        slot_widgets[slot]->SetIconFrame(kNumArtifacts);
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

VA(0x005629e0, 0x33)
DC_ADDRESS(0x125c34, 0x2a)
MAC_ADDRESS(0x15938c, 0x7c)  // MAC_ABSTRACTION_FROM(tokens1:9acbb51c4bc7,94.3548): canonical game::getGameVersion replaces the direct version read; same instructions, but the inline boundary grows the CW frame by 16 bytes.
DC_LOC(865, 8)
void type_sacrifice_window::update_all_slots()
{
    long slotCount = gpGame->getGameVersion() >= 2 ? 19 : 18;
    for (long slot = 0; slot < slotCount; ++slot)
        update_slot(TArtifactSlot(slot));
}

VA(0x00562a20, 0x24e)
DC_ADDRESS(0x125c60, 0x17e)
MAC_ADDRESS(0x159408, 0x1d8)
OD_ADDRESS(0x64f100, 0x1da)
DC_LOC(880, 29)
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

// DC update_offering (static, line 821) takes const type_artifact_offering&
// and passes it straight to update_artifact_widget at line 822.
VA(0x00562c70, 0x124)
DC_ADDRESS(0x125aac, 0x90)
MAC_ADDRESS(0x159150, 0xf8)
OD_ADDRESS(0x64f350, 0xe8)
DC_LOC(821, 15)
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

// Inlined at both callers: the AI value at +0x40, divided by forty, times
// five.
DC_ADDRESS(0x125de0, 0x28)
MAC_ADDRESS(0x1595e0, 0x34)
DC_LOC(914, 2)
static long sacrifice_value(TCreatureType creature)
{
    return akCreatureTypeTraits[creature].AI_value / 40 * 5;
}

// The two general-text indices are rows 0x7b and 0x1e2 of gpGeneralText's
// pointer table. DC's parameter record names type_creature_offering&
// creature. Complete's three return paths are source returns, and the
// rollover-help arm is a straight-line tail.
VA(0x00562da0, 0x3a2)
DC_ADDRESS(0x125e08, 0x25a)
MAC_ADDRESS(0x159614, 0x3a8)  // dc order/name/signature + retail field graph
DC_LOC(924, 60)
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
        creature.m_sourceIconWidget->set_visible(false);
        creature.m_creatureCountText->set_visible(false);
        creature.m_offeringIconWidget->set_visible(false);
        creature.m_experienceText->set_visible(false);
    } else {
        long total_hits = static_cast<long>(
            (sacrifice_value(creatureType) * creature.m_amount)
            * current_hero->GetExperienceBonusFactor());
        std::string result;

        creature.m_sourceIconWidget->SetIconFrame(creatureType + 2);
        creature.m_sourceIconWidget->set_visible(true);
        if (!creature.m_sourceSelectionFrame) {
            result = convert_with_commas(creature.m_amount);
        } else {
            result = convert_with_commas(available);
        }
        creature.m_creatureCountText->SetText(result.c_str());
        creature.m_creatureCountText->set_visible(true);

        creature.m_offeringIconWidget->SetIconFrame(creatureType + 2);
        creature.m_offeringIconWidget->set_visible(creature.m_amount > 0);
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
        (*GameText)[GENERAL_TEXT_SACRIFICE_SELECT_FORMAT],
        GetArmyName(creatureType, 0));
    creature.m_sourceSelectionFrame->set_help_text(help_text.c_str(), NULL, true);
    creature.m_offeringSelectionFrame->set_help_text(help_text.c_str(), NULL, true);
}

VA(0x00563150, 0x141)
DC_ADDRESS(0x126064, 0x180)
MAC_ADDRESS(0x1599bc, 0x1f4)
OD_ADDRESS(0x64f9a0, 0x20a)
DC_LOC(990, 39)
void type_sacrifice_window::set_creature_mode()
{
    long i;
    for (i = 0; i < artifact_widgets.size(); ++i)
        artifact_widgets[i]->hide();
    for (i = 0; i < creature_widgets.size(); ++i)
        creature_widgets[i]->show();

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        creature_offerings[i].m_amount = 0;
        creature_offerings[i].m_group = i;
        update_creature_offering(creature_offerings[i]);
        creature_offerings[i].m_sourceSelectionFrame->set_visible(false);
        creature_offerings[i].m_offeringSelectionFrame->set_visible(false);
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

// Inlined at the click sites; the DC line map fixes the source order and
// argument ABI.
DC_ADDRESS(0x1261e4, 0x70)
MAC_ADDRESS(0x159bb0, 0xc4)
DC_LOC(1036, 12)
void type_sacrifice_window::pick_up_artifact(
    type_artifact artifact, TArtifactSlot slot, bool new_artifact)
{
    holding_artifact.set(artifact, slot, current_hero);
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

// The Dreamcast line table and xref graph prove this helper boundary at each
// artifact-drop site; Complete folds the false change-experience arm into
// sacrifice.
DC_ADDRESS(0x126254, 0x90)
MAC_ADDRESS(0x159c74, 0xa4)
DC_LOC(1053, 12)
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

VA(0x005632a0, 0x417)
DC_ADDRESS(0x1262e4, 0x13a)
MAC_ADDRESS(0x159d18, 0x1d4)
DC_LOC(1071, 50)
void type_sacrifice_window::artifact_click(
    TArtifactSlot slot, bool right_click)
{
    type_artifact old_artifact = current_hero->get_artifact(slot);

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

// Inlined in set_artifact_mode and both halves of backpack_click; Dreamcast
// names update_backpack on source line 895.
DC_ADDRESS(0x126420, 0xba)
MAC_ADDRESS(0x159eec, 0xb8)
DC_LOC(1127, 17)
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
VA(0x005636c0, 0x31a)
DC_ADDRESS(0x1264dc, 0xdc)
MAC_ADDRESS(0x159fa4, 0x13c)  // widget call edge + dc name/order
DC_LOC(1150, 32)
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
                pick_up_artifact(old_artifact,
                                 TArtifactSlot(kNumArtifactSlots + 1), true);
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

VA(0x005639e0, 0x5b)
MAC_ADDRESS(0x1590b0, 0xa0)
OD_ADDRESS(0x64f010, 0x62)
static void update_artifact_widget(iconWidget* slot_widget, type_artifact artifact);

VA(0x00563a40, 0x31)
DC_ADDRESS(0x1265b8, 0x88)
MAC_ADDRESS(0x15a0e0, 0x40)
OD_ADDRESS(0x6502f0, 0x5a)
DC_LOC(1189, 5)
void type_sacrifice_window::update_artifact_offering(long slot)
{
    update_offering(artifact_offering_widgets[slot],
                    artifact_value_widgets[slot],
                    artifact_offerings[slot]);
}

VA(0x00563a80, 0x31b)
DC_ADDRESS(0x126640, 0xdc)
MAC_ADDRESS(0x15a120, 0x118)
DC_LOC(1200, 31)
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
                    old_artifact, TArtifactSlot(old_artifact.source), false);
            }
        }
    } else if (!right_click) {
        artifact_offerings[slot] = holding_artifact;
        update_artifact_offering(slot);
        put_down_artifact(false);
        if (old_artifact.type != eArtifactNone)
            pick_up_artifact(old_artifact, TArtifactSlot(old_artifact.source), false);
    }
}

VA(0x00563da0, 0x152)
DC_ADDRESS(0x12671c, 0x90)
MAC_ADDRESS(0x15a238, 0xd4)
DC_LOC(1236, 18)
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

VA(0x00563f00, 0x152)
DC_ADDRESS(0x1267ac, 0x6e)
MAC_ADDRESS(0x15a30c, 0xd4)
DC_LOC(1262, 18)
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

// Inlined in both artifact-batch callbacks. It fills the first empty
// offering, adds that record's scaled value, and refreshes the corresponding
// pair of offering widgets.
DC_ADDRESS(0x12681c, 0x88)
MAC_ADDRESS(0x15a3e0, 0xd4)
DC_LOC(1289, 14)
bool type_sacrifice_window::add_artifact(
    type_artifact artifact, TArtifactSlot source)
{
    // DC 0x12681c records the offering index as signed long.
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

// Inlined at each callback (Mac
// retains it): scan the fixed 64-record backpack for its next occupied slot
// and stop if the offering pane fills.
DC_ADDRESS(0x1268a4, 0xa0)
MAC_ADDRESS(0x15a4b4, 0x158)
DC_LOC(1310, 22)
void type_sacrifice_window::empty_backpack()
{
    long i;
    type_artifact artifact;
    while (current_hero->get_number_in_backpack(true) > 0) {
        for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
            artifact = current_hero->get_backpack(i);
            if (artifact.type != eArtifactNone)
                break;
        }
        if (!add_artifact(artifact, TArtifactSlot(kNumArtifactSlots + 1)))
            break;
        current_hero->remove_backpack_artifact(i);
    }
    update_backpack();
}

VA(0x00564060, 0x2d3)
DC_ADDRESS(0x126944, 0x68)
MAC_ADDRESS(0x15a60c, 0xd4)
DC_LOC(1338, 18)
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

// The all-artifacts callback first offers each of the sixteen admissible doll
// slots, then expands empty_backpack to fill whatever offering slots remain.
// all_artifacts inlines UpdateBackpack after empty_backpack's nested
// add_artifact; the unbraced empty_backpack loop body, `m_value *=` and the
// const-reference update_offering keep set, update_artifact_offering and
// UpdateBackpack's size call out of line there (docs/vc6/inliner.md).
VA(0x00564340, 0x35f)
DC_ADDRESS(0x1269ac, 0xc4)
MAC_ADDRESS(0x15a6e0, 0x154)  // callback address-take + dc name/signature/order
OD_ADDRESS(0x650900, 0x120)
DC_LOC(1365, 34)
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
        long slot;
        type_artifact artifact;
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        for (slot = 0; slot < eArtifactSlotWarMachine4; ++slot) {
            artifact = window->current_hero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone) {
                if (!window->add_artifact(artifact, TArtifactSlot(slot)))
                    break;
                window->current_hero->remove_artifact(TArtifactSlot(slot));
                window->update_slot(TArtifactSlot(slot));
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

VA(0x005646a0, 0x269)
DC_ADDRESS(0x126a70, 0x1ec)
MAC_ADDRESS(0x15a834, 0x2a8)
OD_ADDRESS(0x650a70, 0x29c)
DC_LOC(1407, 57)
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
        long i;
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        if (window->sacrificing_artifacts) {
            for (i = 0;
                 i < window->artifact_offerings.size(); ++i) {
                window->artifact_offerings[i].type = eArtifactNone;
                window->update_artifact_offering(i);
            }
            if (window->holding_artifact.type != eArtifactNone)
                window->put_down_artifact(false);
        } else {
            armyGroup* army = &window->current_hero->heroArmy;
            for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
                type_creature_offering& offering = window->creature_offerings[i];
                army->numTroops[i] -= offering.m_amount;
                if (army->numTroops[i] <= 0)
                    army->Dismiss(i);
                offering.m_amount = 0;
                window->update_creature_offering(offering);
                offering.m_sourceSelectionFrame->set_visible(false);
                offering.m_offeringSelectionFrame->set_visible(false);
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

VA(0x00564910, 0x164)
DC_ADDRESS(0x126c5c, 0x66)
MAC_ADDRESS(0x15aadc, 0xd4)
DC_LOC(1472, 18)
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

// The Dreamcast line map places this one-purpose helper at source line 1499.
// Inlined into clear. ExitDialog repeats the same order: original equipped
// slot, any legal equipped slot, backpack, then a final arbitrary
// equipped-slot fallback.
DC_ADDRESS(0x126cc4, 0x5a)
MAC_ADDRESS(0x15abb0, 0x94)
DC_LOC(1499, 16)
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

// The Dreamcast line map places clear at source line 1521; inlined into
// sacrifice_artifacts.
DC_ADDRESS(0x126d20, 0x78)
MAC_ADDRESS(0x15ac44, 0xb0)
DC_LOC(1521, 18)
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

VA(0x00564a80, 0x171)
DC_ADDRESS(0x126d98, 0x8a)
MAC_ADDRESS(0x15acf4, 0xc8)
OD_ADDRESS(0x651010, 0xa2)
DC_LOC(1544, 18)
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

VA(0x00564c00, 0xe6)
DC_ADDRESS(0x126e24, 0xb2)
MAC_ADDRESS(0x15adbc, 0x110)
DC_LOC(1572, 21)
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

// Inlined at both callers (Mac retains it). The scan preserves one troop
// only when every other army slot has already been offered to its limit.
DC_ADDRESS(0x126ed8, 0x54)
MAC_ADDRESS(0x15aecc, 0x114)
DC_LOC(1599, 20)
long type_sacrifice_window::get_max_amount(long slot) const
{
    long other;
    long amount = current_hero->heroArmy.numTroops[slot];
    if (amount <= 0)
        return 0;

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

VA(0x00564cf0, 0xe9)
DC_ADDRESS(0x126f2c, 0xbe)
MAC_ADDRESS(0x15afe0, 0x120)
OD_ADDRESS(0x6512f0, 0x102)
DC_LOC(1626, 28)
int type_sacrifice_window::all_creatures(message& msg)
{
    long slot;
    long amount;

    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].RightClick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        // Dead in retail (never read; SoD 3.1 /Od 0x6512f0, unconfirmed in
        // Complete): a flag cleared here that nothing reads (name not
        // recovered).
        bool unused = false;
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        slot = armyGroup::ARMY_GROUP_SLOT_COUNT;
        while (slot--) {
            amount = window->get_max_amount(slot);
            window->set_creature_sacrifice(slot, amount);
        }
        amount = window->creature_slider->get_maximum();
        window->creature_slider->SetState(amount);
        window->update_experience();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00564de0, 0x88)
DC_ADDRESS(0x126fec, 0x78)
MAC_ADDRESS(0x15b100, 0xd0)
OD_ADDRESS(0x651470, 0xac)
DC_LOC(1663, 20)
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
        int maximum = window->creature_slider->get_maximum();
        window->creature_slider->SetState(maximum);
        creature_slider_change(maximum, window);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00564e70, 0x164)
DC_ADDRESS(0x127064, 0x8c)
MAC_ADDRESS(0x15b1d0, 0xd4)
DC_LOC(1692, 18)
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

VA(0x00564fe0, 0x394)
DC_ADDRESS(0x1270f0, 0x29e)
MAC_ADDRESS(0x15b2a4, 0x374)
DC_LOC(1721, 69)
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
                (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURE_FORMAT],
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

VA(0x00565380, 0x2e)
DC_ADDRESS(0x127390, 0x74)
MAC_ADDRESS(0x15b618, 0x68)
DC_LOC(1796, 13)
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

VA(0x005653b0, 0x37)
DC_ADDRESS(0x127404, 0x38)
MAC_ADDRESS(0x15b680, 0x60)
OD_ADDRESS(0x651b70, 0x3f)
DC_LOC(1815, 10)
void type_sacrifice_window::DoModal(bool fadeIn)
{
    if (can_sacrifice_artifacts)
        set_artifact_mode();
    else
        set_creature_mode();
    heroWindow::DoModal(fadeIn);
}

VA(0x005653f0, 0x3b)
DC_ADDRESS(0x12743c, 0x48)
MAC_ADDRESS(0x15b6e0, 0x8c)
OD_ADDRESS(0x651bc0, 0x76)
DC_LOC(1830, 9)
void type_sacrifice_window::handle_widget_hover(widget* current_widget)
{
    const char* helpText = current_widget->get_help_text();
    if (!helpText)
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(helpText);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// DC source line 1846.
// The retail slot is the skeleton window's identical override; both source
// methods stay, with one RVA claim.
DC_ADDRESS(0x127484, 0x36)
MAC_ADDRESS(0x15b76c, 0x5c)
DC_LOC(1846, 8)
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
// DC line 1866 calls return_artifact (inlined).
VA(0x00565430, 0x80)
DC_ADDRESS(0x1274bc, 0x38)
MAC_ADDRESS(0x15b7c8, 0x70)  // anchor-vtable slot 14
DC_LOC(1859, 13)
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

// The transformer dialog's creature slots. Retail 0x5654c0 forwards TWO
// dwords, +0x48 then +0x4c, ahead of right_click - creature_click's
// (side, slot, right_click) - and the Dreamcast constructor takes exactly
// that pair as (new_group, new_slot).
class type_transformer_slot : public iconWidget {
public:
    long m_group;
    long m_slot;

    type_transformer_slot(long new_x, long new_y, long new_w, long new_h,
                          long new_group, long new_slot, long new_id,
                          const char* image);

    virtual bool handle_click(bool down_click, bool right_click);
};
SIZE(type_transformer_slot, 0x50);

// Inlined at both calls in the transformer icon grid.
DC_ADDRESS(0x1274f4, 0xa4)
MAC_ADDRESS(0x15b838, 0x80)
DC_LOC(1891, 4)
type_transformer_slot::type_transformer_slot(
    long new_x, long new_y, long new_w, long new_h, long new_group,
    long new_slot, long new_id, const char* image)
    : iconWidget(new_x, new_y, new_w, new_h, new_id, image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = new_slot;
    m_group = new_group;
}

// The slot widgets share this deleting destructor.
VA_COMPGEN(0x0055fd70, 0x21, SCALAR_DELETING_DTOR, type_transformer_slot)

VA_COMPGEN(0x005654b0, 0x5, IMPLICIT_DTOR, type_transformer_slot)  // dc 0x128764
MAC_COMPGEN_ADDRESS(0x15d484, 0x60, IMPLICIT_DTOR, type_transformer_slot)

// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x005654c0, 0x2a)
DC_ADDRESS(0x127598, 0x26)
MAC_ADDRESS(0x15b8b8, 0x48)  // linkorder + the +0x48/+0x4c pair
OD_ADDRESS(0x651e40, 0x4a)
DC_LOC(1900, 8)
bool type_transformer_slot::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_skeleton_window* window = static_cast<type_skeleton_window*>(parentWindow);
        window->creature_click(m_group, m_slot, right_click);
        return true;
    }
    return false;
}

// Skeleton transformer targets, indexed by creature type; retail .rdata
// 0x6412fc directly after create_artifact_widgets' row_size (read by
// update, creature_click, all_creatures and sacrifice). Defined with the
// transformer code: at the top of the file VC6 would place it ahead of
// that function's local statics.
DATA(0x006412fc) static const TCreatureType g_deathCreature[kNumCreatureTypes] = {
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

// The transformer dialog's own deleting-destructor/destructor pair.
VA_COMPGEN(0x00565f30, 0x21, SCALAR_DELETING_DTOR, type_skeleton_window)

// DC proves push_back; its text subscripts forward to getText.
VA(0x005654f0, 0xA3C)
DC_ADDRESS(0x1275c0, 0x448)
MAC_ADDRESS(0x15b900, 0x99c)
DC_LOC(2056, 68)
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

    // DC shows push_back; this is an end insert through a reference.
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

VA(0x00565f60, 0xC2)
DC_ADDRESS(0x127a08, 0x84)
MAC_ADDRESS(0x15c320, 0xd8)
OD_ADDRESS(0x6527f0, 0xd2)
DC_LOC(2129, 10)
type_skeleton_window::~type_skeleton_window()
{
    for (unsigned int i = 0; i < death_samples.size(); i++) {
        gpSoundManager->StopSample(death_samples[i]->memSample.memHSample);
        // The preceding dereference and Complete release are unguarded.
        ResourceManager::Dispose(static_cast<resource*>(death_samples[i]));
    }
    delete_widgets();
}

// Source line 2144
// CreatureClick also hides a border but interleaves update/hover
// operations; no call here.
DC_ADDRESS(0x127a8c, 0x3e)
DC_LOC(2144, 8)
void type_skeleton_window::unselect()
{
    if (selected_group < 0)
        return;
    select_border[selected_group][selected_index]->set_visible(false);
    selected_group = -1;
    selected_index = -1;
}

// All Complete callers inline this ordinary source helper (Mac retains it):
// the transformed-army scan and the two terminal button states.
DC_ADDRESS(0x127acc, 0x9c)
MAC_ADDRESS(0x15c3f8, 0x178)
DC_LOC(2157, 10)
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

VA(0x00566030, 0x45D)
DC_ADDRESS(0x127b68, 0x2e8)
MAC_ADDRESS(0x15c570, 0x3e4)
DC_LOC(2172, 39)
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
        DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
        armies[group]->numTroops[index]);
    army_label[group][index]->SetText(result.c_str());
    army_widget[group][index]->set_visible(true);
    army_label[group][index]->set_visible(true);

    if (group == 0) {
        result = format_string(
            (*GameText)[GENERAL_TEXT_SACRIFICE_SELECT_FORMAT], name);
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
        DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
        armies[group]->numTroops[index], name);
    army_label[group][index]->set_help_text(result.c_str(), NULL, true);
}

VA(0x00566490, 0x258)
DC_ADDRESS(0x127e50, 0x1f6)
MAC_ADDRESS(0x15c954, 0x294)
DC_LOC(2216, 51)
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

// Slot 9, after creature_click in the Dreamcast roster's order.
VA(0x005666f0, 0x2e)
DC_ADDRESS(0x128048, 0x36)
MAC_ADDRESS(0x15cbe8, 0x5c)  // anchor-callee (CAdvPopup slot 9) + linkorder
DC_LOC(2281, 8)
int type_skeleton_window::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

// Source line 2293
// The retail slot is the identical body claimed by
// type_university_window::ExitDialog; both classes own this override.
DC_ADDRESS(0x128080, 0x16)
MAC_ADDRESS(0x15cc44, 0x2c)
DC_LOC(2293, 4)
int type_skeleton_window::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x00566720, 0x38)
DC_ADDRESS(0x128098, 0x48)
MAC_ADDRESS(0x15cc70, 0x8c)
OD_ADDRESS(0x6534e0, 0x6a)
DC_LOC(2306, 9)
void type_skeleton_window::handle_widget_hover(widget* current_widget)
{
    const char* helpText = current_widget->get_help_text();
    if (!helpText)
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(helpText);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA(0x00566760, 0x28f)
DC_ADDRESS(0x1280e0, 0x1ce)
MAC_ADDRESS(0x15ccfc, 0x32c)
OD_ADDRESS(0x653570, 0x2c6)
DC_LOC(2326, 44)
void type_skeleton_window::create_creature_icons(
    long icon_x, long icon_y, long columns, long rows,
    long group_number, long item_number, long& widget_id,
    iconWidget** icon_widgets, iconWidget** selection_widgets,
    textWidget** text_widgets)
{
    long textX;
    long text_y;
    long row;
    long column;
    long count = 0;
    textX = icon_x - 5;
    text_y = icon_y + 68;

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

// DC records move_all_armies as file-static and both transformer callbacks
// as callers; inlined in both. Occupied source slots move into the same
// destination slot when free, otherwise armyGroup::Add chooses a slot.
DC_ADDRESS(0x1282b0, 0x5e)
MAC_ADDRESS(0x15d028, 0x84)
DC_LOC(2385, 15)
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

VA(0x005669f0, 0x137)
DC_ADDRESS(0x128310, 0x9a)
MAC_ADDRESS(0x15d0ac, 0x11c)
OD_ADDRESS(0x6538f0, 0xfa)
DC_LOC(2407, 26)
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
        long i;
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        move_all_armies(window->armies[0], window->armies[1]);
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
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

VA(0x00566b30, 0xE4)
DC_ADDRESS(0x1283ac, 0xbc)
MAC_ADDRESS(0x15d1c8, 0xdc)
OD_ADDRESS(0x653ad0, 0xc4)
DC_LOC(2441, 20)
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

VA(0x00566c20, 0x15F)
DC_ADDRESS(0x128468, 0x134)
MAC_ADDRESS(0x15d2a4, 0x1e0)
OD_ADDRESS(0x653bd0, 0x16f)
DC_LOC(2471, 38)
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
        long i;
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType creatureType = window->armies[1]->armies[i];
            if (creatureType == eCreatureNone)
                continue;
            if (creatureType == g_deathCreature[creatureType])
                continue;

            sprintf(gText,
                    DATA_COMPGEN(0x006609e0, transformerKillSampleFormat,
                                 "%skill.82M"),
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
