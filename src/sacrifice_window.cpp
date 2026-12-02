#include "va.h"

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

// DC update_offering is a (static) procedure of this file; the window's
// mode switches call it before its body.
static void updateOffering(iconWidget* artifactWidget,
                           textWidget* valueWidget,
                           const type_artifact_offering& offering);

// Complete adds the nineteenth SoD equipment slot to DC's 18-pair table.
DATA(0x00641228) static const long g_slotDefinitions[kNumArtifactSlots + 1][2] = {
    {143, 18}, {202, 230}, {143, 68}, {17, 57}, {196, 172},
    {143, 119}, {65, 57}, {244, 172}, {149, 283}, {17, 131},
    {33, 181}, {49, 232}, {65, 283}, {198, 18}, {244, 18},
    {244, 64}, {244, 110}, {244, 299}, {15, 283}
};

DATA(0x006412c0) static const long g_rowStart[5][2] = {
    {314, 50}, {314, 120}, {314, 190}, {314, 260}, {395, 330}
};
DATA(0x006412e8) static const long g_rowSize[5] = {5, 5, 5, 5, 2};

// Skeleton transformer targets, indexed by creature type; retail .rdata
// 0x6412fc directly after the row sizes (read by update, creatureClick,
// allCreatures and sacrifice).
DATA(0x006412fc) static const TCreatureType g_deathCreature[145] = {
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_BONE_DRAGON, CREATURE_BONE_DRAGON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_BONE_DRAGON, CREATURE_BONE_DRAGON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_BONE_DRAGON, CREATURE_BONE_DRAGON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_BONE_DRAGON, CREATURE_BONE_DRAGON, CREATURE_BONE_DRAGON,
    CREATURE_BONE_DRAGON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON,
    CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON, CREATURE_SKELETON
};

DATA(0x006830a8) static long g_constCreatureSources[2][2] = {
    {45, 109}, {128, 305}
};
DATA(0x006830b8) static long g_constSourceSizes[2][2] = {
    {3, 2}, {1, 1}
};
DATA(0x006830c8) static long g_constCreatureOfferings[2][2] = {
    {334, 109}, {417, 305}
};

VA(0x0055fc30, 0xab)
DC_ADDRESS(0x123e8c, 0x7c)
MAC_ADDRESS(0x1552ec, 0xe0)
// DC records const type_artifact& and TArtifactSlot.
void type_artifact_offering::set(const type_artifact& artifact, TArtifactSlot slot,
                                 const hero* owner)
{
    long artifactClass =
        akArtifactTraits[artifact.m_artifactId].m_class;
    m_artifactId = artifact.m_artifactId;
    m_extra = artifact.m_extra;
    m_source = slot;
    m_value = 0;

    // These are the shared ARTRAITS.TXT masks, read directly from m_class.
    switch (artifactClass) {
    case ArtifactClassTreasure:
        m_value = 1000;
        break;
    case ArtifactClassMinor:
        m_value = 1500;
        break;
    case ArtifactClassMajor:
        m_value = 3000;
        break;
    case ArtifactClassRelic:
        m_value = 6000;
        break;
    }
    // DC 151 reloads m_value after the factor call and multiplies in single
    // precision, as the compound form does.
    m_value *= owner->getExperienceBonusFactor();
}

// E:\gamedcs\sacrifice_window.cpp:170
// Inlined in the artifact widget builder.
DC_ADDRESS(0x123f08, 0x80)
MAC_ADDRESS(0x1553cc, 0x80)
inline type_doll_slot_widget::type_doll_slot_widget(
    const type_doll_slot_definition& def, long id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, id, def.m_image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = def.m_slot;
}

// E:\gamedcs\sacrifice_window.cpp:204
// Inlined in the artifact widget builder.
DC_ADDRESS(0x123fb0, 0x78)
MAC_ADDRESS(0x15548c, 0x80)
inline type_backpack_slot_widget::type_backpack_slot_widget(
    const type_icon_definition& def, long newSlot, long id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, id, def.m_image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = newSlot;
}

// E:\gamedcs\sacrifice_window.cpp:235
// Inlined in the artifact widget builder.
DC_ADDRESS(0x124050, 0x74)
MAC_ADDRESS(0x15554c, 0x6c)
inline type_artifact_offering_widget::type_artifact_offering_widget(
    long x, long y, long width, long height, long newItemNumber,
    long id, const char* image)
    : iconWidget(x, y, width, height, id, image, 0, 0, false, 0,
                 iconWidget::ICON_STYLE_PLAIN)
{
    m_itemNumber = newItemNumber;
}

// E:\gamedcs\sacrifice_window.cpp:178
// The doll-slot twin of the two below, in the Dreamcast roster's own order
// (doll, backpack, offering, army), forwarding to artifact_click - the
// equipped-slot handler.
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fce0, 0x26)
DC_ADDRESS(0x123f88, 0x28)
MAC_ADDRESS(0x15544c, 0x40)  // linkorder + iconWidget parent/+0x48 read
bool type_doll_slot_widget::handleClick(
    bool downClick, bool rightClick)
{
    if (downClick) {
        static_cast<type_sacrifice_window*>(m_parentWindow)->artifactClick(
            m_slot, rightClick);
        return true;
    }
    return false;
}

// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fd10, 0x26)
DC_ADDRESS(0x124028, 0x28)
MAC_ADDRESS(0x15550c, 0x40)
bool type_backpack_slot_widget::handleClick(
    bool downClick, bool rightClick)
{
    if (downClick) {
        static_cast<type_sacrifice_window*>(m_parentWindow)->backpackClick(
            m_slot, rightClick);
        return true;
    }
    return false;
}

// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fd40, 0x26)
DC_ADDRESS(0x1240c4, 0x28)
MAC_ADDRESS(0x1555b8, 0x40)
bool type_artifact_offering_widget::handleClick(
    bool downClick, bool rightClick)
{
    if (downClick) {
        static_cast<type_sacrifice_window*>(m_parentWindow)->offeringClick(
            m_itemNumber, rightClick);
        return true;
    }
    return false;
}

// The slot-widget handler several slot classes share; it forwards to
// type_transformer_slot::handle_click.
// E:\gamedcs\sacrifice_window.cpp:1894
VA_COMPGEN(0x0055fd70, 0x21, SCALAR_DELETING_DTOR,
           type_transformer_slot)

// E:\gamedcs\sacrifice_window.cpp:272
// The army-slot member of the same family; it forwards a THIRD value, the
// byte at +0x4c alongside the dword at +0x48: creature_click's (slot,
// right_click, left_pane), matching the Dreamcast constructor's (new_slot,
// _left_pane).
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x0055fda0, 0x2a)
DC_ADDRESS(0x12416c, 0x30)
MAC_ADDRESS(0x155674, 0x44)  // linkorder + the +0x48/+0x4c pair
bool type_army_slot_widget::handleClick(
    bool downClick, bool rightClick)
{
    if (downClick) {
        static_cast<type_sacrifice_window*>(m_parentWindow)->creatureClick(
            m_slot, rightClick, m_leftPane);
        return true;
    }
    return false;
}

// E:\gamedcs\sacrifice_window.cpp:263
// Inlined at both calls in create_creature_icons.
DC_ADDRESS(0x1240ec, 0x80)
MAC_ADDRESS(0x1555f8, 0x7c)
type_army_slot_widget::type_army_slot_widget(
    long newX, long newY, long newW, long newH, long newSlot,
    long newId, const char* image, unsigned char newLeftPane)
    : iconWidget(newX, newY, newW, newH, newId, image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = newSlot;
    m_leftPane = newLeftPane;
}

VA(0x0055fdd0, 0x574)
DC_ADDRESS(0x12419c, 0x51c)
MAC_ADDRESS(0x1556b8, 0x820)
type_sacrifice_window::type_sacrifice_window(hero* newHero, int curPlayer)
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    m_currentHero = newHero;
    m_x = 100;
    m_y = 2;
    m_width = 600;
    m_height = 593;
    m_type = WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED;

    long widgetId = 100;
    widget* newWidget;
    m_widgets.reserve(150);
    createArtifactWidgets(widgetId, curPlayer);
    createCreatureWidgets(widgetId, curPlayer);

    m_widgets.push_back(new textWidget(
        24, 414, 104, 50,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_NEXT_LEVEL],
        "smalfont.fnt", font::HEADING, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8));

    m_experienceWidget = new textWidget(
        44, 468, 66, 16, "0", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_experienceWidget);

    m_widgets.push_back(new textWidget(
        24, 492, 104, 42,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_TOTAL_EXPERIENCE],
        "smalfont.fnt", font::HEADING, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8));

    m_experienceTotalWidget = new textWidget(
        41, 536, 66, 16, "0", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_experienceTotalWidget);

    m_sacrificeButton = new type_func_button(
        269, 520, 64, 32, widgetId++, "AltSacr.def",
        sacrifice, 0, 1);
    m_widgets.push_back(m_sacrificeButton);

    newWidget = new type_func_button(
        515, 520, 64, 30, widgetId++, "iOkay.def",
        exitClick, 0, 1);
    static_cast<type_func_button*>(newWidget)->setHotkey(KEYCODE_ENTER);
    newWidget->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_EXIT_BUTTON].m_text, NULL, true);
    m_widgets.push_back(newWidget);

    m_rolloverText = new textWidget(
        8, 567, 584, 18, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_rolloverText);

    int townType = akHeroClassTraits[m_currentHero->hero_class].m_townType;
    m_canSacrificeArtifacts =
        !(townType > TOWN_TOWER && townType < TOWN_STRONGHOLD);
    m_canSacrificeCreatures = townType > TOWN_TOWER;
    m_totalExperience = 0;

    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

// These labels use the public text subscript (DC names operator[] in both
// widget builders).
// E:\gamedcs\sacrifice_window.cpp:360
VA(0x00560380, 0xD67)
DC_ADDRESS(0x1246b8, 0x7a8)
MAC_ADDRESS(0x155fc0, 0x1468)  // ctor caller + dc name/order/locals
void type_sacrifice_window::createArtifactWidgets(
    long& widgetId, int curPlayer)
{
    m_artifactWidgets.reserve(80);

    bitmapBorder* background = new bitmapBorder(
        0, 0, 600, 593, widgetId++,
        gpGame->m_gameVersion >= GAME_VERSION_SOD ? "AltrArt2.pcx" : "AltarArt.pcx",
        0x800);
    background->setPlayerPaletteColors(curPlayer);
    m_widgets.push_back(background);
    m_artifactWidgets.push_back(background);

    type_doll_slot_definition def;
    iconWidget* currentIconWidget;
    def.m_width = 44;
    def.m_height = 44;
    def.m_image = "artifact.def";
    long count = gpGame->m_gameVersion >= GAME_VERSION_SOD
        ? kNumArtifactSlots + 1 : kNumArtifactSlots;
    long i;
    for (i = 0; i < count; ++i) {
        def.m_x = g_slotDefinitions[i][0];
        def.m_y = g_slotDefinitions[i][1];
        def.m_slot = i;

        currentIconWidget = new iconWidget(
            def.m_x, def.m_y, def.m_width, def.m_height, widgetId++, def.m_image,
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        m_widgets.push_back(currentIconWidget);
        m_slotBackWidgets.push_back(currentIconWidget);

        currentIconWidget = new type_doll_slot_widget(def, widgetId++);
        m_widgets.push_back(currentIconWidget);
        m_slotWidgets.push_back(currentIconWidget);
        m_artifactWidgets.push_back(currentIconWidget);
    }

    def.m_x = 43;
    def.m_y = 352;
    for (i = 0; i < 5; ++i) {
        currentIconWidget = new type_backpack_slot_widget(def, i, widgetId++);
        def.m_x += 44;
        m_widgets.push_back(currentIconWidget);
        m_backpackWidgets.push_back(currentIconWidget);
        m_artifactWidgets.push_back(currentIconWidget);
    }

    m_leftBackpackButton = new type_func_button(
        20, 352, 22, 46, widgetId++, "hsbtns3.def",
        scrollBackpackLeft, 0, 1);
    m_widgets.push_back(m_leftBackpackButton);
    m_artifactWidgets.push_back(m_leftBackpackButton);

    m_rightBackpackButton = new type_func_button(
        264, 352, 22, 46, widgetId++, "hsbtns5.def",
        scrollBackpackRight, 0, 1);
    m_widgets.push_back(m_rightBackpackButton);
    m_artifactWidgets.push_back(m_rightBackpackButton);

    long itemCount = 0;
    // Original local: artifact_offering; DC line 446 invokes the generated
    // default constructor, whose base call supplies TArtifact(-1). Line 444
    // initializes item_count before that constructor, and DC line 455 stores
    // -1 to the offering's id once more after construction. j is a
    // function-scope local in DC's CodeView.
    type_artifact_offering artifactOffering;
    artifactOffering.m_artifactId = ARTIFACT_NONE;
    textWidget* currentTextWidget;
    long j;
    for (j = 0; j < 5; ++j) {
        long itemX = g_rowStart[j][0];
        int itemY = g_rowStart[j][1];
        long textX = itemX - 2;
        long textY = itemY + 47;
        for (count = g_rowSize[j]; count > 0; --count) {
            currentTextWidget = new textWidget(
                textX, textY, 48, 16, "",
                "smalfont.fnt", font::PRIMARY, widgetId++,
                font::CENTER_JUSTIFIED, 0, 8);
            m_widgets.push_back(currentTextWidget);
            m_artifactWidgets.push_back(currentTextWidget);
            m_artifactValueWidgets.push_back(currentTextWidget);

            currentIconWidget = new type_artifact_offering_widget(
                itemX, itemY, 44, 44, itemCount++,
                widgetId++, "artifact.def");
            m_widgets.push_back(currentIconWidget);
            m_artifactWidgets.push_back(currentIconWidget);
            m_artifactOfferingWidgets.push_back(currentIconWidget);
            m_artifactOfferings.push_back(artifactOffering);

            textX += 54;
            itemX += 54;
        }
    }

    m_currentArtifactValue = new textWidget(
        269, 492, 66, 16,
        DATA_COMPGEN(0x00682a08, artifactZeroText, "0"),
        "smalfont.fnt", font::PRIMARY, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_currentArtifactValue);
    m_artifactWidgets.push_back(m_currentArtifactValue);

    m_currentArtifactWidget = new iconWidget(
        279, 440, 44, 44, widgetId++, "artifact.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    m_currentArtifactWidget->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_CURRENT_ARTIFACT].m_text, NULL, true);
    m_widgets.push_back(m_currentArtifactWidget);
    m_artifactWidgets.push_back(m_currentArtifactWidget);

    // CodeWarrior resolves the overloaded handler name only in an initializer.
    type_func_button::handler_type emptyBackpackHandler = emptyBackpack;
    m_emptyBackpackButton = new type_func_button(
        146, 520, 64, 32, widgetId++, "AltEmBk.def",
        emptyBackpackHandler, 0, 1);
    m_emptyBackpackButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_EMPTY_BACKPACK].m_text, NULL, true);
    m_widgets.push_back(m_emptyBackpackButton);
    m_artifactWidgets.push_back(m_emptyBackpackButton);

    m_allArtifactsButton = new type_func_button(
        392, 520, 64, 32, widgetId++, "AltFill.def",
        allArtifacts, 0, 1);
    m_allArtifactsButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_ALL_ARTIFACTS].m_text, NULL, true);
    m_widgets.push_back(m_allArtifactsButton);
    m_artifactWidgets.push_back(m_allArtifactsButton);

    m_creaturesButton = new type_func_button(
        515, 421, 64, 32, widgetId++, "AltSacC.def",
        sacrificeCreatures, 0, 1);
    m_creaturesButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON].m_text,
        NULL, true);
    m_widgets.push_back(m_creaturesButton);
    m_artifactWidgets.push_back(m_creaturesButton);

    currentTextWidget = new textWidget(
        317, 23, 256, 18,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_ARTIFACTS_TITLE],
        "smalfont.fnt", font::HEADING, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(currentTextWidget);
    m_artifactWidgets.push_back(currentTextWidget);

    currentTextWidget = new textWidget(
        159, 415, 283, 18,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_CREATURES_TITLE],
        "smalfont.fnt", font::HEADING, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(currentTextWidget);
    m_artifactWidgets.push_back(currentTextWidget);
}

VA(0x005610f0, 0xE73)
DC_ADDRESS(0x124e60, 0x76a)
MAC_ADDRESS(0x157428, 0x14c8)
void type_sacrifice_window::createCreatureWidgets(
    long& widgetId, int curPlayer)
{
    std::string buffer;
    long count;
    m_creatureWidgets.reserve(60);

    bitmapBorder* background = new bitmapBorder(
        0, 0, 600, 593, widgetId++, "AltarMon.pcx", 0x800);
    background->setPlayerPaletteColors(curPlayer);
    m_widgets.push_back(background);
    m_creatureWidgets.push_back(background);

    buffer = formatString(
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_HERO_NAME],
        m_currentHero->name);

    textWidget* currentTextWidget = new textWidget(
        28, 21, 256, 18, buffer.c_str(), "smalfont.fnt",
        font::HEADING, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(currentTextWidget);
    m_creatureWidgets.push_back(currentTextWidget);

    m_creatureNameWidget = new textWidget(
        29, 56, 256, 42, "", "medfont.fnt",
        font::HEADING, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_creatureNameWidget);
    m_creatureWidgets.push_back(m_creatureNameWidget);

    currentTextWidget = new textWidget(
        317, 21, 256, 18,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_SOURCE_CREATURES],
        "smalfont.fnt", font::HEADING, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(currentTextWidget);
    m_creatureWidgets.push_back(currentTextWidget);

    currentTextWidget = new textWidget(
        318, 56, 256, 42,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_OFFERED_CREATURES],
        "smalfont.fnt", font::HEADING, widgetId++,
        font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(currentTextWidget);
    m_creatureWidgets.push_back(currentTextWidget);

    iconWidget* newIconWidgets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    iconWidget* selectionFrames[armyGroup::ARMY_GROUP_SLOT_COUNT];
    textWidget* newTextWidgets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    long itemNumber = 0;

    long defIndex;
    for (defIndex = 0; defIndex < 2; ++defIndex) {
        count = createCreatureIcons(
            g_constCreatureSources[defIndex][0],
            g_constCreatureSources[defIndex][1],
            g_constSourceSizes[defIndex][0],
            g_constSourceSizes[defIndex][1], itemNumber, widgetId,
            newIconWidgets, selectionFrames, newTextWidgets, 1);
        for (long i = 0; i < count; ++i) {
            m_creatureOfferings[itemNumber + i].m_iconWidget =
                newIconWidgets[i];
            m_creatureOfferings[itemNumber + i].m_creatureCountText =
                newTextWidgets[i];
            m_creatureOfferings[itemNumber + i].m_sourceSelectionFrame =
                selectionFrames[i];
        }
        itemNumber += count;
    }

    itemNumber = 0;
    for (defIndex = 0; defIndex < 2; ++defIndex) {
        count = createCreatureIcons(
            g_constCreatureOfferings[defIndex][0],
            g_constCreatureOfferings[defIndex][1],
            g_constSourceSizes[defIndex][0],
            g_constSourceSizes[defIndex][1], itemNumber, widgetId,
            newIconWidgets, selectionFrames, newTextWidgets, 0);
        for (long i = 0; i < count; ++i) {
            type_creature_offering& offering =
                m_creatureOfferings[itemNumber + i];
            offering.m_selectionWidget = newIconWidgets[i];
            offering.m_experienceText = newTextWidgets[i];
            offering.m_offeringSelectionFrame = selectionFrames[i];
        }
        itemNumber += count;
    }

    m_currentCreature.m_creatureCountText = new textWidget(
        145, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_currentCreature.m_creatureCountText->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_CURRENT_CREATURE_AMOUNT].m_text,
        NULL, true);
    m_widgets.push_back(m_currentCreature.m_creatureCountText);
    m_creatureWidgets.push_back(m_currentCreature.m_creatureCountText);

    m_currentCreature.m_iconWidget = new type_army_slot_widget(
        149, 421, 58, 64, -1, widgetId++, "Twcrport.def", 1);
    m_currentCreature.m_iconWidget->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_CURRENT_SOURCE_CREATURE].m_text,
        NULL, true);
    m_widgets.push_back(m_currentCreature.m_iconWidget);
    m_creatureWidgets.push_back(m_currentCreature.m_iconWidget);
    m_currentCreature.m_sourceSelectionFrame = NULL;

    m_currentCreature.m_experienceText = new textWidget(
        391, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_currentCreature.m_experienceText->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_AMOUNT].m_text,
        NULL, true);
    m_widgets.push_back(m_currentCreature.m_experienceText);
    m_creatureWidgets.push_back(m_currentCreature.m_experienceText);

    m_currentCreature.m_selectionWidget = new type_army_slot_widget(
        395, 421, 58, 64, -2, widgetId++, "TwCrPort.def", 0);
    m_currentCreature.m_selectionWidget->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_CREATURE].m_text,
        NULL, true);
    m_widgets.push_back(m_currentCreature.m_selectionWidget);
    m_creatureWidgets.push_back(m_currentCreature.m_selectionWidget);
    m_currentCreature.m_offeringSelectionFrame = NULL;

    m_creatureSlider = new slider(
        230, 479, 138, 16, widgetId++, 1, creatureSliderChange,
        slider::BROWN, 0, false);
    m_creatureSlider->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_CREATURE_SLIDER].m_text, NULL, true);
    m_widgets.push_back(m_creatureSlider);
    m_creatureWidgets.push_back(m_creatureSlider);

    m_maxCreaturesButton = new type_func_button(
        146, 520, 64, 32, widgetId++, "IrcBtns.def",
        maxCreatures, 0, 1);
    m_maxCreaturesButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_MAX_CREATURES].m_text, NULL, true);
    m_widgets.push_back(m_maxCreaturesButton);
    m_creatureWidgets.push_back(m_maxCreaturesButton);

    m_allCreaturesButton = new type_func_button(
        392, 520, 64, 32, widgetId++, "AltArmy.def",
        allCreatures, 0, 1);
    m_allCreaturesButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].m_text, NULL, true);
    m_widgets.push_back(m_allCreaturesButton);
    m_creatureWidgets.push_back(m_allCreaturesButton);

    m_artifactsButton = new type_func_button(
        515, 421, 54, 32, widgetId++, "AltArt.def",
        sacrificeArtifacts, 0, 1);
    m_artifactsButton->setHelpText(
        g_sacrificeWindowHelp[
            SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON].m_text,
        NULL, true);
    m_widgets.push_back(m_artifactsButton);
    m_creatureWidgets.push_back(m_artifactsButton);
}

VA(0x00561f70, 0x427)
DC_ADDRESS(0x1255cc, 0x258)
MAC_ADDRESS(0x1588f0, 0x46c)
long type_sacrifice_window::createCreatureIcons(
    long iconX, long iconY, long columns, long rows, long itemNumber,
    long& widgetId, iconWidget** iconWidgets,
    iconWidget** selectionWidgets, textWidget** textWidgets,
    unsigned char leftPane)
{
    long count = 0;
    long textX = iconX - 4;
    long textY = iconY + 68;

    for (long row = 0; row < rows; ++row) {
        for (long column = 0; column < columns; ++column) {
            textWidgets[count] = new textWidget(
                textX, textY, 66, 16, "",
                "smalfont.fnt", font::PRIMARY, widgetId++,
                font::CENTER_JUSTIFIED, 0, 8);
            textWidgets[count]->setHelpText(
                g_sacrificeWindowHelp[SACRIFICE_HELP_CREATURE_SLOT].m_text,
                NULL, true);
            m_widgets.push_back(textWidgets[count]);
            m_creatureWidgets.push_back(textWidgets[count]);

            iconWidgets[count] = new type_army_slot_widget(
                iconX, iconY, 58, 64, itemNumber + count, widgetId++,
                "twcrport.def", leftPane);
            m_widgets.push_back(iconWidgets[count]);
            m_creatureWidgets.push_back(iconWidgets[count]);

            selectionWidgets[count] = new type_army_slot_widget(
                iconX, iconY, 58, 64, itemNumber + count, widgetId++,
                "TwCrPort.def", leftPane);
            m_widgets.push_back(selectionWidgets[count]);
            m_creatureWidgets.push_back(selectionWidgets[count]);
            selectionWidgets[count]->setIconFrame(1);

            ++count;
            textX += 83;
            iconX += 83;
        }
        textX -= columns * 83;
        iconX -= columns * 83;
        textY += 98;
        iconY += 98;
    }
    return count;
}

// The deleting wrapper for the destructor below.
VA_COMPGEN(0x00560350, 0x21, SCALAR_DELETING_DTOR,
           type_sacrifice_window)

VA(0x005623a0, 0x15b)
DC_ADDRESS(0x125824, 0x88)
MAC_ADDRESS(0x158d5c, 0x148)
type_sacrifice_window::~type_sacrifice_window()
{
    deleteWidgets();
}

// Dreamcast emits convert_with_commas, update_artifact_widget and
// sacrifice_value as S_LPROC32 file-static helpers of this compiland.
DC_ADDRESS(0x1258ac, 0xec)
static std::string convertWithCommas(long value)
{
    long digits = 0;
    std::string result;
    result = formatString(
        DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), value);

    long position = result.length();
    while (position--) {
        if (++digits == COMMA_DIGIT_THRESHOLD) {
            result.insert(result.begin() + position + 1, ',');
            digits = 1;
        }
    }
    return result;
}

VA(0x00562500, 0x15a)
DC_ADDRESS(0x125998, 0xb2)
MAC_ADDRESS(0x158f98, 0x118)
void type_sacrifice_window::updateExperience()
{
    std::string text;
    text = convertWithCommas(
        hero::getExperience(m_currentHero->Level + 1)
        - m_currentHero->experience);
    m_experienceWidget->setText(text.c_str());

    text = convertWithCommas(m_totalExperience);
    m_experienceTotalWidget->setText(text.c_str());
    m_sacrificeButton->enable(m_totalExperience > 0);
}

VA(0x00562660, 0x1d5)
MAC_ADDRESS(0x158ea4, 0xf4)
static std::string convertWithCommas(long value);

DC_ADDRESS(0x125a4c, 0x5e)
static void updateArtifactWidget(iconWidget* slotWidget, type_artifact artifact)
{
    if (artifact.m_artifactId == ARTIFACT_NONE) {
        slotWidget->setVisible(false);
        slotWidget->setHelpText(NULL, NULL, true);
    } else {
        slotWidget->setIconFrame(artifact.m_artifactId);
        slotWidget->setVisible(true);
        slotWidget->setHelpText(
            akArtifactTraits[artifact.m_artifactId].m_name, NULL, true);
    }
}

VA(0x00562840, 0x166)
DC_ADDRESS(0x125b3c, 0xf6)
MAC_ADDRESS(0x159248, 0x144)
void type_sacrifice_window::updateSlot(long slot)
{
    TArtifactSlot artifactSlot;
    memcpy(&artifactSlot, &slot, sizeof artifactSlot);
    type_artifact artifact = m_currentHero->getArtifact(artifactSlot);

    if (m_holdingArtifact.m_artifactId != ARTIFACT_NONE
        && m_currentHero->canReplaceArtifactInSlot(
               m_holdingArtifact.m_artifactId, slot)) {
        updateArtifactWidget(m_slotBackWidgets[slot], artifact);

        m_slotWidgets[slot]->setVisible(true);
        m_slotWidgets[slot]->setIconFrame(SACRIFICE_ARTIFACT_SLOT_DROP_FRAME);
        m_slotWidgets[slot]->setHelpText(
            m_slotBackWidgets[slot]->getHelpText(), NULL, true);
    } else {
        m_slotBackWidgets[slot]->setVisible(false);
        updateArtifactWidget(m_slotWidgets[slot], artifact);
    }

    if (artifact.m_artifactId == ARTIFACT_NONE) {
        m_slotWidgets[slot]->setHelpText(
            akArtifactSlotTraits[slot].m_name, NULL, true);
    }
}

VA(0x005629e0, 0x33)
DC_ADDRESS(0x125c34, 0x2a)
MAC_ADDRESS(0x15938c, 0x7c)  // MAC_ABSTRACTION_FROM(tokens1:9acbb51c4bc7,94.3548): canonical game::getGameVersion replaces the direct version read; same instructions, but the inline boundary grows the CW frame by 16 bytes.
void type_sacrifice_window::updateAllSlots()
{
    long slotCount = gpGame->getGameVersion() >= 2 ? 19 : 18;
    for (long slot = 0; slot < slotCount; ++slot)
        updateSlot(slot);
}

VA(0x00562a20, 0x24e)
DC_ADDRESS(0x125c60, 0x17e)
MAC_ADDRESS(0x159408, 0x1d8)
void type_sacrifice_window::setArtifactMode()
{
    unsigned long i;
    for (i = 0; i < m_creatureWidgets.size(); ++i)
        m_creatureWidgets[i]->hide();
    for (i = 0; i < m_artifactWidgets.size(); ++i)
        m_artifactWidgets[i]->show();

    m_holdingArtifact.m_artifactId = ARTIFACT_NONE;
    updateAllSlots();

    for (i = 0; i < m_artifactOfferingWidgets.size(); ++i)
        updateArtifactOffering(i);

    updateBackpack();

    updateOffering(m_currentArtifactWidget, m_currentArtifactValue,
                    m_holdingArtifact);
    m_sacrificingArtifacts = 1;
    m_emptyBackpackButton->enable(
        m_currentHero->getNumberInBackpack(true) > 0);
    m_sacrificeButton->enable(0);
    m_sacrificeButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_ARTIFACTS].m_text,
        NULL, true);
    m_allArtifactsButton->enable(
        m_currentHero->getNumberInBackpack(true) > 0
        || m_currentHero->getEquippedArtifacts(true) > 0);
    m_creaturesButton->enable(m_canSacrificeCreatures);
    updateExperience();
}

// DC update_offering (static, line 821) takes const type_artifact_offering&
// and passes it straight to update_artifact_widget at line 822.
VA(0x00562c70, 0x124)
DC_ADDRESS(0x125aac, 0x90)
MAC_ADDRESS(0x159150, 0xf8)
static void updateOffering(iconWidget* artifactWidget,
                           textWidget* valueWidget,
                           const type_artifact_offering& offering)
{
    updateArtifactWidget(artifactWidget, offering);

    if (offering.m_artifactId == ARTIFACT_NONE) {
        artifactWidget->setHelpText(
            g_sacrificeWindowHelp[SACRIFICE_HELP_EMPTY_ARTIFACT_OFFERING].m_text,
            NULL, true);
        valueWidget->setVisible(false);
        valueWidget->setHelpText(NULL, NULL, true);
    } else {
        valueWidget->setText(convertWithCommas(offering.m_value).c_str());
        valueWidget->setVisible(true);
        valueWidget->setHelpText(
            g_sacrificeWindowHelp[SACRIFICE_HELP_ARTIFACT_OFFERING_VALUE].m_text,
            NULL, true);
    }
}

// E:\gamedcs\sacrifice_window.cpp:914
// Inlined at both callers: the AI value at +0x40, divided by forty, times
// five.
DC_ADDRESS(0x125de0, 0x28)
MAC_ADDRESS(0x1595e0, 0x34)
static long sacrificeValue(TCreatureType creature)
{
    return akCreatureTypeTraits[creature].AI_value / 40 * 5;
}

// E:\gamedcs\sacrifice_window.cpp:924
// The two general-text indices are rows 0x7b and 0x1e2 of gpGeneralText's
// pointer table. DC's parameter record names type_creature_offering&
// creature. Complete's three return paths are source returns, and the
// rollover-help arm is a straight-line tail.
VA(0x00562da0, 0x3a2)
DC_ADDRESS(0x125e08, 0x25a)
MAC_ADDRESS(0x159614, 0x3a8)  // dc order/name/signature + retail field graph
void type_sacrifice_window::updateCreatureOffering(
    type_creature_offering& creature)
{
    TCreatureType creatureType;
    long available;
    if (creature.m_group < 0) {
        creatureType = CREATURE_NONE;
        creature.m_amount = 0;
    } else {
        creatureType = m_currentHero->heroArmy.m_armyTypes[creature.m_group];
        available = m_currentHero->heroArmy.m_numTroops[creature.m_group];
    }

    if (creatureType == CREATURE_NONE) {
        creature.m_iconWidget->setVisible(false);
        creature.m_creatureCountText->setVisible(false);
        creature.m_selectionWidget->setVisible(false);
        creature.m_experienceText->setVisible(false);
    } else {
        long totalHits = static_cast<long>(
            (sacrificeValue(creatureType) * creature.m_amount)
            * m_currentHero->getExperienceBonusFactor());
        std::string result;

        creature.m_iconWidget->setIconFrame(creatureType + 2);
        creature.m_iconWidget->setVisible(true);
        if (!creature.m_sourceSelectionFrame) {
            result = convertWithCommas(creature.m_amount);
        } else {
            result = convertWithCommas(available);
        }
        creature.m_creatureCountText->setText(result.c_str());
        creature.m_creatureCountText->setVisible(true);

        creature.m_selectionWidget->setIconFrame(creatureType + 2);
        creature.m_selectionWidget->setVisible(creature.m_amount > 0);
        result = convertWithCommas(totalHits);
        result = formatString(
            (*g_generalText)[SACRIFICE_GENERAL_TEXT_EXPERIENCE],
            result.c_str());
        creature.m_experienceText->setText(result.c_str());
        creature.m_experienceText->setVisible(creature.m_amount > 0);
    }

    if (!creature.m_sourceSelectionFrame)
        return;

    if (creatureType == CREATURE_NONE) {
        creature.m_sourceSelectionFrame->setHelpText(NULL, NULL, true);
        creature.m_offeringSelectionFrame->setHelpText(NULL, NULL, true);
        return;
    }

    std::string helpText;
    helpText = formatString(
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_CREATURE],
        getArmyName(creatureType, 0));
    creature.m_sourceSelectionFrame->setHelpText(helpText.c_str(), NULL, true);
    creature.m_offeringSelectionFrame->setHelpText(helpText.c_str(), NULL, true);
}

VA(0x00563150, 0x141)
DC_ADDRESS(0x126064, 0x180)
MAC_ADDRESS(0x1599bc, 0x1f4)
void type_sacrifice_window::setCreatureMode()
{
    unsigned long i;
    for (i = 0; i < m_artifactWidgets.size(); ++i)
        m_artifactWidgets[i]->hide();
    for (i = 0; i < m_creatureWidgets.size(); ++i)
        m_creatureWidgets[i]->show();

    for (long group = 0; group < armyGroup::ARMY_GROUP_SLOT_COUNT; ++group) {
        m_creatureOfferings[group].m_amount = 0;
        m_creatureOfferings[group].m_group = group;
        updateCreatureOffering(m_creatureOfferings[group]);
        m_creatureOfferings[group].m_sourceSelectionFrame->setVisible(false);
        m_creatureOfferings[group].m_offeringSelectionFrame->setVisible(false);
    }

    m_currentCreature.m_group = -1;
    updateCreatureOffering(m_currentCreature);
    m_sacrificingArtifacts = 0;
    m_maxCreaturesButton->enable(0);
    m_creatureSlider->enable(0);
    m_sacrificeButton->enable(0);
    m_sacrificeButton->setHelpText(
        g_sacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_CREATURES].m_text,
        NULL, true);
    m_creatureNameWidget->setVisible(false);
    m_allCreaturesButton->enable(
        m_currentHero->heroArmy.getCreatureTotal() > 1);
    m_artifactsButton->enable(m_canSacrificeArtifacts);
    updateExperience();
}

// E:\gamedcs\sacrifice_window.cpp:1036
// Inlined at the click sites; the DC line map fixes the source order and
// argument ABI.
DC_ADDRESS(0x1261e4, 0x70)
MAC_ADDRESS(0x159bb0, 0xc4)
void type_sacrifice_window::pickUpArtifact(
    type_artifact artifact, long slot, unsigned char newArtifact)
{
    m_holdingArtifact.set(artifact, TArtifactSlot(slot), m_currentHero);
    if (newArtifact) {
        m_totalExperience += m_holdingArtifact.m_value;
        updateExperience();
    }
    updateOffering(m_currentArtifactWidget, m_currentArtifactValue,
                    m_holdingArtifact);
    gpMouseManager->setPointer(m_holdingArtifact.m_artifactId,
                               mouseManager::ARTIFACT_SET);
    updateAllSlots();
    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

// E:\gamedcs\sacrifice_window.cpp:1053
// The Dreamcast line table and xref graph prove this helper boundary at each
// artifact-drop site; Complete folds the false change-experience arm into
// sacrifice.
DC_ADDRESS(0x126254, 0x90)
MAC_ADDRESS(0x159c74, 0xa4)
void type_sacrifice_window::putDownArtifact(
    unsigned char changeExperience)
{
    if (changeExperience) {
        m_totalExperience -= m_holdingArtifact.m_value;
        updateExperience();
    }
    m_holdingArtifact.m_artifactId = ARTIFACT_NONE;
    updateOffering(m_currentArtifactWidget, m_currentArtifactValue,
                    m_holdingArtifact);
    gpMouseManager->setPointer(0, mouseManager::DEFAULT_SET);
    updateAllSlots();
    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

VA(0x005632a0, 0x417)
DC_ADDRESS(0x1262e4, 0x13a)
MAC_ADDRESS(0x159d18, 0x1d4)
void type_sacrifice_window::artifactClick(
    long slot, unsigned char rightClick)
{
    type_artifact oldArtifact = m_currentHero->getArtifact(TArtifactSlot(slot));

    if (m_holdingArtifact.m_artifactId == ARTIFACT_NONE) {
        if (oldArtifact.m_artifactId == ARTIFACT_NONE)
            return;

        if (rightClick) {
            m_currentHero->viewArtifact(oldArtifact, rightClick);
            return;
        }

        if (oldArtifact.m_artifactId == ARTIFACT_SPELLBOOK) {
            TSpellbookWindow spellbook(
                *m_currentHero, NULL, TSpellbookWindow::eContextNeither,
                m_currentHero->getSpecialTerrain());
            spellbook.doModal(false);
            return;
        }

        if (oldArtifact.m_artifactId == ARTIFACT_CATAPULT) {
            normalDialog(
                (*g_generalText)[SACRIFICE_GENERAL_TEXT_CANNOT_SACRIFICE_ARTIFACT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }

        m_currentHero->removeArtifact(slot);
        updateSlot(slot);
        pickUpArtifact(oldArtifact, slot, 1);
        return;
    }

    if (rightClick)
        return;
    if (!m_currentHero->canReplaceArtifactInSlot(
            m_holdingArtifact.m_artifactId, slot))
        return;

    if (oldArtifact.m_artifactId != ARTIFACT_NONE)
        m_currentHero->removeArtifact(slot);
    m_currentHero->equipArtifact(m_holdingArtifact, slot);
    updateSlot(slot);
    putDownArtifact(1);
    if (oldArtifact.m_artifactId != ARTIFACT_NONE)
        pickUpArtifact(oldArtifact, slot, 1);
}

// E:\gamedcs\sacrifice_window.cpp:1127
// Inlined in setArtifactMode and both halves of backpackClick; Dreamcast
// names update_backpack on source line 895.
DC_ADDRESS(0x126420, 0xba)
MAC_ADDRESS(0x159eec, 0xb8)
void type_sacrifice_window::updateBackpack()
{
    for (unsigned long i = 0; i < m_backpackWidgets.size(); ++i)
        updateArtifactWidget(m_backpackWidgets[i],
                               m_currentHero->getBackpack(i));

    unsigned char scrollBackpack =
        m_currentHero->getLastBackpackIndex() + 1
        > m_backpackWidgets.size();
    m_leftBackpackButton->enable(scrollBackpack);
    m_rightBackpackButton->enable(scrollBackpack);
}

// Picking up an artifact removes its backpack record. Putting one down inserts
// it or displays the backpack error.
// E:\gamedcs\sacrifice_window.cpp:1150
VA(0x005636c0, 0x31a)
DC_ADDRESS(0x1264dc, 0xdc)
MAC_ADDRESS(0x159fa4, 0x13c)  // widget call edge + dc name/order
void type_sacrifice_window::backpackClick(
    long slot, unsigned char rightClick)
{
    type_artifact oldArtifact = m_currentHero->getBackpack(slot);

    if (m_holdingArtifact.m_artifactId == ARTIFACT_NONE) {
        if (oldArtifact.m_artifactId != ARTIFACT_NONE) {
            if (rightClick) {
                m_currentHero->viewArtifact(
                    oldArtifact, rightClick);
            } else {
                m_currentHero->removeBackpackArtifact(slot);
                updateBackpack();
                pickUpArtifact(oldArtifact, SACRIFICE_BACKPACK_SOURCE_SLOT, 1);
            }
        }
    } else if (!rightClick) {
        if (!m_currentHero->addToBackpack(m_holdingArtifact, slot)) {
            normalDialog(
                m_currentHero
                    ->getBackpackError(
                        m_holdingArtifact.m_artifactId)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            updateBackpack();
            putDownArtifact(1);
        }
    }
}

VA(0x005639e0, 0x5b)
MAC_ADDRESS(0x1590b0, 0xa0)
static void updateArtifactWidget(iconWidget* slotWidget, type_artifact artifact);

VA(0x00563a40, 0x31)
DC_ADDRESS(0x1265b8, 0x88)
MAC_ADDRESS(0x15a0e0, 0x40)
void type_sacrifice_window::updateArtifactOffering(long slot)
{
    updateOffering(m_artifactOfferingWidgets[slot],
                    m_artifactValueWidgets[slot],
                    m_artifactOfferings[slot]);
}

VA(0x00563a80, 0x31b)
DC_ADDRESS(0x126640, 0xdc)
MAC_ADDRESS(0x15a120, 0x118)
void type_sacrifice_window::offeringClick(
    long slot, unsigned char rightClick)
{
    type_artifact_offering oldArtifact = m_artifactOfferings[slot];

    if (m_holdingArtifact.m_artifactId == ARTIFACT_NONE) {
        if (oldArtifact.m_artifactId != ARTIFACT_NONE) {
            if (rightClick) {
                m_currentHero->viewArtifact(
                    oldArtifact, rightClick);
            } else {
                m_artifactOfferings[slot].m_artifactId = ARTIFACT_NONE;
                updateArtifactOffering(slot);
                pickUpArtifact(
                    oldArtifact, oldArtifact.m_source, 0);
            }
        }
    } else if (!rightClick) {
        m_artifactOfferings[slot] = m_holdingArtifact;
        updateArtifactOffering(slot);
        putDownArtifact(0);
        if (oldArtifact.m_artifactId != ARTIFACT_NONE)
            pickUpArtifact(oldArtifact, oldArtifact.m_source, 0);
    }
}

VA(0x00563da0, 0x152)
DC_ADDRESS(0x12671c, 0x90)
MAC_ADDRESS(0x15a238, 0xd4)
int type_sacrifice_window::scrollBackpackLeft(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[
                SACRIFICE_HELP_SCROLL_BACKPACK_LEFT].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        window->m_currentHero->rotateBackpackLeft();
        window->updateBackpack();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00563f00, 0x152)
DC_ADDRESS(0x1267ac, 0x6e)
MAC_ADDRESS(0x15a30c, 0xd4)
int type_sacrifice_window::scrollBackpackRight(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[
                SACRIFICE_HELP_SCROLL_BACKPACK_RIGHT].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        window->m_currentHero->rotateBackpackRight();
        window->updateBackpack();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// E:\gamedcs\sacrifice_window.cpp:1289
// Inlined in both artifact-batch callbacks. It fills the first empty
// offering, adds that record's scaled value, and refreshes the corresponding
// pair of offering widgets. DC's native decoration proves bool (_N) and
// TArtifactSlot for source:
// add_artifact@@AAA_NUtype_artifact@@W4TArtifactSlot.
DC_ADDRESS(0x12681c, 0x88)
MAC_ADDRESS(0x15a3e0, 0xd4)
bool type_sacrifice_window::addArtifact(
    type_artifact artifact, TArtifactSlot source)
{
    // DC 0x12681c records the offering index as signed long.
    long i;
    for (i = 0; i < m_artifactOfferings.size(); ++i)
        if (m_artifactOfferings[i].m_artifactId == ARTIFACT_NONE)
            break;
    if (i == m_artifactOfferings.size())
        return false;

    m_artifactOfferings[i].set(artifact, source, m_currentHero);
    m_totalExperience += m_artifactOfferings[i].m_value;
    updateArtifactOffering(i);
    return true;
}

// E:\gamedcs\sacrifice_window.cpp:1310. Inlined at each callback (Mac
// retains it): scan the fixed 64-record backpack for its next occupied slot
// and stop if the offering pane fills.
DC_ADDRESS(0x1268a4, 0xa0)
MAC_ADDRESS(0x15a4b4, 0x158)
void type_sacrifice_window::emptyBackpack()
{
    type_artifact artifact;
    while (m_currentHero->getNumberInBackpack(true) > 0) {
        long i;
        for (i = 0; i < SACRIFICE_BACKPACK_ARTIFACT_COUNT; ++i) {
            artifact = m_currentHero->getBackpack(i);
            if (artifact.m_artifactId != ARTIFACT_NONE)
                break;
        }
        if (!addArtifact(artifact,
                TArtifactSlot(SACRIFICE_BACKPACK_SOURCE_SLOT)))
            break;
        m_currentHero->removeBackpackArtifact(i);
    }
    updateBackpack();
}

VA(0x00564060, 0x2d3)
DC_ADDRESS(0x126944, 0x68)
MAC_ADDRESS(0x15a60c, 0xd4)
int type_sacrifice_window::emptyBackpack(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[SACRIFICE_HELP_EMPTY_BACKPACK].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        window->emptyBackpack();
        window->updateExperience();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// E:\gamedcs\sacrifice_window.cpp:1365
// The all-artifacts callback first offers each of the sixteen admissible doll
// slots, then expands empty_backpack to fill whatever offering slots remain.
// allArtifacts inlines updateBackpack after emptyBackpack's nested
// addArtifact; the unbraced emptyBackpack loop body, `m_value *=` and the
// const-reference updateOffering keep set, updateArtifactOffering and
// updateBackpack's size call out of line there (docs/vc6/inliner.md).
VA(0x00564340, 0x35f)
DC_ADDRESS(0x1269ac, 0xc4)
MAC_ADDRESS(0x15a6e0, 0x154)  // callback address-take + dc name/signature/order
int type_sacrifice_window::allArtifacts(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[SACRIFICE_HELP_ALL_ARTIFACTS].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        type_artifact artifact;
        for (long slot = 0; slot < SACRIFICE_EQUIPPED_SLOT_COUNT; ++slot) {
            artifact = window->m_currentHero->getArtifact(TArtifactSlot(slot));
            if (artifact.m_artifactId != ARTIFACT_NONE) {
                if (!window->addArtifact(artifact, TArtifactSlot(slot)))
                    break;
                window->m_currentHero->removeArtifact(slot);
                window->updateSlot(slot);
            }
        }
        window->emptyBackpack();
        window->updateExperience();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x005646a0, 0x269)
DC_ADDRESS(0x126a70, 0x1ec)
MAC_ADDRESS(0x15a834, 0x2a8)
int type_sacrifice_window::sacrifice(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_ARTIFACTS].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        if (window->m_sacrificingArtifacts) {
            for (unsigned long i = 0;
                 i < window->m_artifactOfferings.size(); ++i) {
                window->m_artifactOfferings[i].m_artifactId = ARTIFACT_NONE;
                window->updateArtifactOffering(i);
            }
            if (window->m_holdingArtifact.m_artifactId != ARTIFACT_NONE)
                window->putDownArtifact(0);
        } else {
            armyGroup* army = &window->m_currentHero->heroArmy;
            long group;
            for (group = 0;
                 group < armyGroup::ARMY_GROUP_SLOT_COUNT; ++group) {
                army->m_numTroops[group] -=
                    window->m_creatureOfferings[group].m_amount;
                if (army->m_numTroops[group] <= 0)
                    army->dismiss(group);
                window->m_creatureOfferings[group].m_amount = 0;
                window->updateCreatureOffering(
                    window->m_creatureOfferings[group]);
                window->m_creatureOfferings[group].m_sourceSelectionFrame->setVisible(false);
                window->m_creatureOfferings[group].m_offeringSelectionFrame->setVisible(false);
            }
            window->m_currentCreature.m_group = -1;
            window->updateCreatureOffering(window->m_currentCreature);
            window->m_creatureNameWidget->setVisible(false);
            window->m_allCreaturesButton->enable(
                army->getCreatureTotal() > 1);
            window->m_creatureSlider->setResolution(1);
            window->m_creatureSlider->setState(0);
            window->m_creatureSlider->enable(0);
            window->m_maxCreaturesButton->enable(0);
        }

        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        window->m_currentHero->giveExperience(
            window->m_totalExperience, 1, true);
        window->m_totalExperience = 0;
        window->updateExperience();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00564910, 0x164)
DC_ADDRESS(0x126c5c, 0x66)
MAC_ADDRESS(0x15aadc, 0xd4)
int type_sacrifice_window::sacrificeCreatures(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        window->clear();
        window->setCreatureMode();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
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
void type_sacrifice_window::returnArtifact(
    const type_artifact_offering& artifact)
{
    if (artifact.m_source < kNumArtifactSlots + 1) {
        if (m_currentHero->equipArtifact(artifact, artifact.m_source))
            return;
        if (m_currentHero->equipArtifact(artifact, -1))
            return;
    }
    if (m_currentHero->addToBackpack(artifact, -1))
        return;
    m_currentHero->equipArtifact(artifact, -1);
}

// The Dreamcast line map places clear at source line 1521; inlined into
// sacrifice_artifacts.
DC_ADDRESS(0x126d20, 0x78)
MAC_ADDRESS(0x15ac44, 0xb0)
void type_sacrifice_window::clear()
{
    for (unsigned long i = 0; i < m_artifactOfferings.size(); ++i) {
        if (m_artifactOfferings[i].m_artifactId != ARTIFACT_NONE) {
            returnArtifact(m_artifactOfferings[i]);
            m_artifactOfferings[i].m_artifactId = ARTIFACT_NONE;
        }
    }

    if (m_holdingArtifact.m_artifactId != ARTIFACT_NONE) {
        returnArtifact(m_holdingArtifact);
        m_holdingArtifact.m_artifactId = ARTIFACT_NONE;
    }
    m_totalExperience = 0;
}

VA(0x00564a80, 0x171)
DC_ADDRESS(0x126d98, 0x8a)
MAC_ADDRESS(0x15acf4, 0xc8)
int type_sacrifice_window::exitClick(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[SACRIFICE_HELP_EXIT_BUTTON].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        window->clear();
        msg.m_id = MESSAGE_WIDGET;
        gpWindowManager->m_dialogReturn = 0;
        msg.m_codeY = widget::WIDGET_END_DIALOG;
        msg.m_codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

VA(0x00564c00, 0xe6)
DC_ADDRESS(0x126e24, 0xb2)
MAC_ADDRESS(0x15adbc, 0x110)
void type_sacrifice_window::setCreatureSacrifice(long slot, long newAmount)
{
    if (m_creatureOfferings[slot].m_amount == newAmount)
        return;

    TCreatureType creatureType = m_currentHero->heroArmy.m_armyTypes[slot];
    long value = sacrificeValue(creatureType);
    long oldExperience = static_cast<long>(
        (value * m_creatureOfferings[slot].m_amount)
        * m_currentHero->getExperienceBonusFactor());
    m_totalExperience += static_cast<long>(
        (value * newAmount) * m_currentHero->getExperienceBonusFactor())
        - oldExperience;

    m_creatureOfferings[slot].m_amount = newAmount;
    updateCreatureOffering(m_creatureOfferings[slot]);
    if (m_currentCreature.m_group == slot) {
        m_currentCreature.m_amount = newAmount;
        updateCreatureOffering(m_currentCreature);
    }
}

// E:\gamedcs\sacrifice_window.cpp:1599
// Inlined at both callers (Mac retains it). The scan preserves one troop
// only when every other army slot has already been offered to its limit.
DC_ADDRESS(0x126ed8, 0x54)
MAC_ADDRESS(0x15aecc, 0x114)
long type_sacrifice_window::getMaxAmount(long slot) const
{
    long amount = m_currentHero->heroArmy.m_numTroops[slot];
    if (amount <= 0)
        return 0;

    long other;
    for (other = 0; other < armyGroup::ARMY_GROUP_SLOT_COUNT; ++other) {
        if (other != slot
            && m_creatureOfferings[other].m_amount
                < m_currentHero->heroArmy.m_numTroops[other])
            break;
    }
    if (other == armyGroup::ARMY_GROUP_SLOT_COUNT)
        --amount;
    return amount;
}

VA(0x00564cf0, 0xe9)
DC_ADDRESS(0x126f2c, 0xbe)
MAC_ADDRESS(0x15afe0, 0x120)
int type_sacrifice_window::allCreatures(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        long slot = armyGroup::ARMY_GROUP_SLOT_COUNT;
        while (slot--)
            window->setCreatureSacrifice(slot, window->getMaxAmount(slot));
        window->m_creatureSlider->setState(
            window->m_creatureSlider->getMaximum() - 1);
        window->updateExperience();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00564de0, 0x88)
DC_ADDRESS(0x126fec, 0x78)
MAC_ADDRESS(0x15b100, 0xd0)
int type_sacrifice_window::maxCreatures(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[SACRIFICE_HELP_MAX_CREATURES].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        int maximum = window->m_creatureSlider->getMaximum() - 1;
        window->m_creatureSlider->setState(maximum);
        creatureSliderChange(maximum, window);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00564e70, 0x164)
DC_ADDRESS(0x127064, 0x8c)
MAC_ADDRESS(0x15b1d0, 0xd4)
int type_sacrifice_window::sacrificeArtifacts(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
        normalDialog(
            g_sacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.m_window);
        window->clear();
        window->setArtifactMode();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00564fe0, 0x394)
DC_ADDRESS(0x1270f0, 0x29e)
MAC_ADDRESS(0x15b2a4, 0x374)
void type_sacrifice_window::creatureClick(
    long slot, unsigned char rightClick, unsigned char leftPane)
{
    if (rightClick || slot == m_currentCreature.m_group || slot < 0) {
        if (slot < 0)
            slot = m_currentCreature.m_group;
        if (slot < 0) {
            if (rightClick) {
                normalDialog(
                    (*g_generalText)[SACRIFICE_GENERAL_TEXT_EMPTY_CREATURE],
                    NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
            return;
        }

        TCreatureType creatureType = m_currentHero->heroArmy.m_armyTypes[slot];
        long amount = m_creatureOfferings[slot].m_amount;
        if (leftPane)
            amount = m_currentHero->heroArmy.m_numTroops[slot] - amount;
        if (creatureType != CREATURE_NONE && amount > 0) {
            TViewArmyWindow viewArmyWindow(
                creatureType, 0x77, 0x20,
                static_cast<unsigned char>(!rightClick));
            viewArmyWindow.centerWindow(-1, -1);
            if (rightClick)
                viewArmyWindow.quickView();
            else
                viewArmyWindow.doModal();
        }
    } else {
        if (m_currentCreature.m_group >= 0) {
            m_creatureOfferings[m_currentCreature.m_group].m_offeringSelectionFrame->setVisible(false);
            m_creatureOfferings[m_currentCreature.m_group].m_sourceSelectionFrame->setVisible(false);
        }

        m_currentCreature.m_group = slot;
        m_currentCreature.m_amount = m_creatureOfferings[slot].m_amount;
        updateCreatureOffering(m_currentCreature);
        updateCreatureOffering(m_creatureOfferings[slot]);

        if (m_currentHero->heroArmy.m_armyTypes[slot] == CREATURE_NONE) {
            m_creatureNameWidget->setVisible(false);
        } else {
            std::string buffer;
            buffer = formatString(
                (*g_generalText)[SACRIFICE_GENERAL_TEXT_CREATURE_NAME],
                getArmyName(m_currentHero->heroArmy.m_armyTypes[slot], 0));
            m_creatureNameWidget->setText(buffer.c_str());
            m_creatureNameWidget->setVisible(true);
            m_creatureOfferings[slot].m_offeringSelectionFrame->setVisible(true);
            m_creatureOfferings[slot].m_sourceSelectionFrame->setVisible(true);
        }

        long maximum = getMaxAmount(slot);
        m_creatureSlider->setResolution(maximum + 1);
        m_creatureSlider->setState(m_currentCreature.m_amount);
        m_creatureSlider->enable(maximum > 0);
        m_maxCreaturesButton->enable(maximum > 0);
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    }
}

VA(0x00565380, 0x2e)
DC_ADDRESS(0x127390, 0x74)
MAC_ADDRESS(0x15b618, 0x68)
void type_sacrifice_window::creatureSliderChange(
    int state, heroWindow* parentWindow)
{
    type_sacrifice_window* window =
        static_cast<type_sacrifice_window*>(parentWindow);
    window->setCreatureSacrifice(window->m_currentCreature.m_group, state);
    window->updateExperience();
    window->drawWindow(
        true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

VA(0x005653b0, 0x37)
DC_ADDRESS(0x127404, 0x38)
MAC_ADDRESS(0x15b680, 0x60)
void type_sacrifice_window::doModal(bool fadeIn)
{
    if (m_canSacrificeArtifacts)
        setArtifactMode();
    else
        setCreatureMode();
    heroWindow::doModal(fadeIn);
}

VA(0x005653f0, 0x3b)
DC_ADDRESS(0x12743c, 0x48)
MAC_ADDRESS(0x15b6e0, 0x8c)
void type_sacrifice_window::handleWidgetHover(widget* currentWidget)
{
    if (!currentWidget->getHelpText())
        m_rolloverText->setText("");
    else
        m_rolloverText->setText(currentWidget->getHelpText());
    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

// Original: type_sacrifice_window::WindowHandler; DC source line 1846.
// The retail slot is the skeleton window's identical override; both source
// methods stay, with one RVA claim.
DC_ADDRESS(0x127484, 0x36)
int type_sacrifice_window::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;
    if (msg.m_id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->convertToHover(msg);
    return 0;
}

// E:\gamedcs\sacrifice_window.cpp:1859
// Complete returns any held artifact to its original equipped slot where
// possible, then tries an arbitrary equipped slot, the backpack, and finally
// the arbitrary equipped path once more before closing the modal dialog.
// DC line 1866 calls return_artifact (inlined).
VA(0x00565430, 0x80)
DC_ADDRESS(0x1274bc, 0x38)
MAC_ADDRESS(0x15b7c8, 0x70)  // anchor-vtable slot 14
int type_sacrifice_window::exitDialog(message& msg)
{
    type_artifact_offering* artifact = &m_holdingArtifact;
    msg.m_id = MESSAGE_WIDGET;
    gpWindowManager->m_dialogReturn = 0;
    msg.m_codeY = widget::WIDGET_END_DIALOG;
    msg.m_codeX = widget::WIDGET_END_DIALOG;

    if (artifact->m_artifactId != ARTIFACT_NONE) {
        returnArtifact(*artifact);
        artifact->m_artifactId = ARTIFACT_NONE;
    }
    return MESSAGE_DISPATCH_FORWARD;
}

VA_COMPGEN(0x005654b0, 0x5, IMPLICIT_DTOR, type_transformer_slot)  // dc 0x128764

// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x005654c0, 0x2a)
DC_ADDRESS(0x127598, 0x26)
MAC_ADDRESS(0x15b8b8, 0x48)  // linkorder + the +0x48/+0x4c pair
bool type_transformer_slot::handleClick(
    bool downClick, bool rightClick)
{
    if (downClick) {
        static_cast<type_skeleton_window*>(m_parentWindow)->creatureClick(
            m_group, m_slot, rightClick);
        return true;
    }
    return false;
}

// E:\gamedcs\sacrifice_window.cpp:1891
// Inlined at both calls in the transformer icon grid.
DC_ADDRESS(0x1274f4, 0xa4)
MAC_ADDRESS(0x15b838, 0x80)
type_transformer_slot::type_transformer_slot(
    long newX, long newY, long newW, long newH, long newGroup,
    long newSlot, long newId, const char* image)
    : iconWidget(newX, newY, newW, newH, newId, image,
                 0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN)
{
    m_slot = newSlot;
    m_group = newGroup;
}

// The transformer dialog's own deleting-destructor/destructor pair.
VA_COMPGEN(0x00565f30, 0x21, SCALAR_DELETING_DTOR, type_skeleton_window)

// DC proves push_back; its text subscripts forward to getText.
VA(0x005654f0, 0xA3C)
DC_ADDRESS(0x1275c0, 0x448)
MAC_ADDRESS(0x15b900, 0x99c)
type_skeleton_window::type_skeleton_window(armyGroup* newArmy)
    : CAdvPopup(100, 67, 600, 485,
                WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    long widgetId = 100;
    m_selectedCreatures.initialize();
    m_armies[0] = newArmy;
    m_armies[1] = &m_selectedCreatures;
    m_selectedGroup = -1;
    m_selectedIndex = -1;

    bitmapBorder* background = new bitmapBorder(
        0, 0, 600, 485, widgetId++, "SkTrnBk.pcx", 0x800);
    background->setPlayerPaletteColors(
        gpGame->getLocalPlayerGamePos());
    m_widgets.push_back(background);

    // DC shows push_back; this is an end insert through a reference.
    std::vector<widget*>& widgets = m_widgets;
    widgets.insert(widgets.end(), new textWidget(
        25, 21, 257, 18,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_TRANSFORMER_SOURCE_TITLE],
        "smalfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        320, 21, 257, 18,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_TRANSFORMER_DESTINATION_TITLE],
        "smalfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        25, 55, 257, 42,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_TRANSFORMER_SOURCE_DESCRIPTION],
        "medfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));
    m_widgets.push_back(new textWidget(
        320, 55, 257, 42,
        (*g_generalText)[SACRIFICE_GENERAL_TEXT_TRANSFORMER_DESTINATION_DESCRIPTION],
        "medfont.fnt", font::HEADING, -1, font::CENTER_JUSTIFIED, 0, 8));

    createCreatureIcons(
        45, 109, 3, 2, 0, 0, widgetId,
        &m_armyWidget[0][0], &m_selectBorder[0][0], &m_armyLabel[0][0]);
    createCreatureIcons(
        128, 305, 1, 1, 0, 6, widgetId,
        &m_armyWidget[0][6], &m_selectBorder[0][6], &m_armyLabel[0][6]);
    createCreatureIcons(
        334, 109, 3, 2, 1, 0, widgetId,
        &m_armyWidget[1][0], &m_selectBorder[1][0], &m_armyLabel[1][0]);
    createCreatureIcons(
        417, 305, 1, 1, 1, 6, widgetId,
        &m_armyWidget[1][6], &m_selectBorder[1][6], &m_armyLabel[1][6]);

    m_allCreaturesButton = new type_func_button(
        146, 416, 64, 32, widgetId++, "AltArmy.def",
        allCreatures, 0, 1);
    m_allCreaturesButton->setHelpText(
        g_transformerWindowHelp[TRANSFORMER_HELP_ALL_CREATURES].m_text,
        NULL, true);
    m_widgets.push_back(m_allCreaturesButton);

    m_sacrificeButton = new type_func_button(
        269, 416, 64, 32, widgetId++, "AltSacr.def",
        sacrifice, 0, 1);
    m_sacrificeButton->setHelpText(
        g_transformerWindowHelp[TRANSFORMER_HELP_SACRIFICE].m_text,
        NULL, true);
    m_sacrificeButton->enable(0);
    m_widgets.push_back(m_sacrificeButton);

    type_func_button* exitButton = new type_func_button(
        392, 416, 64, 32, widgetId++, "iCancel.def",
        exitClick, 0, 1);
    exitButton->setHelpText(
        g_transformerWindowHelp[TRANSFORMER_HELP_EXIT].m_text, NULL, true);
    m_widgets.push_back(exitButton);

    m_rolloverText = new textWidget(
        8, 459, 585, 19, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(m_rolloverText);

    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        update(0, i);
    addWidgetsToMessageStream();
}

VA(0x00565f60, 0xC2)
DC_ADDRESS(0x127a08, 0x84)
MAC_ADDRESS(0x15c320, 0xd8)
type_skeleton_window::~type_skeleton_window()
{
    for (unsigned int i = 0; i < m_deathSamples.size(); i++) {
        gpSoundManager->stopSample(m_deathSamples[i]->memSample.memHSample);
        // The preceding dereference and Complete release are unguarded.
        ResourceManager::Dispose(static_cast<resource*>(m_deathSamples[i]));
    }
    deleteWidgets();
}

// Original: type_skeleton_window::unselect; source line 2144
// CreatureClick also hides a border but interleaves update/hover
// operations; no call here.
DC_ADDRESS(0x127a8c, 0x3e)
void type_skeleton_window::unselect()
{
    if (m_selectedGroup < 0)
        return;
    m_selectBorder[m_selectedGroup][m_selectedIndex]->setVisible(false);
    m_selectedGroup = -1;
    m_selectedIndex = -1;
}

// E:\gamedcs\sacrifice_window.cpp:2157
// All Complete callers inline this ordinary source helper (Mac retains it):
// the transformed-army scan and the two terminal button states.
DC_ADDRESS(0x127acc, 0x9c)
MAC_ADDRESS(0x15c3f8, 0x178)
void type_skeleton_window::updateButtons()
{
    long i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        long type = m_armies[1]->m_armyTypes[i];
        if (type == CREATURE_NONE)
            continue;
        if (type != g_deathCreature[type])
            break;
    }
    m_sacrificeButton->enable(i < armyGroup::ARMY_GROUP_SLOT_COUNT);
    m_allCreaturesButton->enable(m_armies[0]->hasCreatures());
}

VA(0x00566030, 0x45D)
DC_ADDRESS(0x127b68, 0x2e8)
MAC_ADDRESS(0x15c570, 0x3e4)
void type_skeleton_window::update(long group, long index)
{
    TCreatureType type = m_armies[group]->m_armyTypes[index];
    if (type == CREATURE_NONE) {
        m_armyWidget[group][index]->setVisible(false);
        m_armyLabel[group][index]->setVisible(false);
        m_selectBorder[group][index]->setHelpText(NULL, NULL, true);
        m_armyWidget[group][index]->setHelpText(NULL, NULL, true);
        m_armyLabel[group][index]->setHelpText(NULL, NULL, true);
        return;
    }

    std::string result;
    const char* name = getArmyName(
        type, m_armies[group]->m_numTroops[index]);

    m_armyWidget[group][index]->setIconFrame(type + 2);
    result = formatString(
        DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
        m_armies[group]->m_numTroops[index]);
    m_armyLabel[group][index]->setText(result.c_str());
    m_armyWidget[group][index]->setVisible(true);
    m_armyLabel[group][index]->setVisible(true);

    if (group == 0) {
        result = formatString(
            (*g_generalText)[SACRIFICE_GENERAL_TEXT_CREATURE], name);
    } else {
        int transformed = g_deathCreature[type];
        if (transformed != type) {
            result = formatString(
                (*g_generalText)[SACRIFICE_GENERAL_TEXT_TRANSFORM_CREATURE],
                name, getArmyName(
                    transformed, m_armies[group]->m_numTroops[index]));
        } else if (m_armies[group]->m_numTroops[index] == 1) {
            result = formatString(
                (*g_generalText)[SACRIFICE_GENERAL_TEXT_ALREADY_TRANSFORMED_ONE],
                name);
        } else {
            result = formatString(
                (*g_generalText)[SACRIFICE_GENERAL_TEXT_ALREADY_TRANSFORMED_MANY],
                name);
        }
    }

    m_armyWidget[group][index]->setHelpText(result.c_str(), NULL, true);
    m_selectBorder[group][index]->setHelpText(result.c_str(), NULL, true);
    result = formatString(
        DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
        m_armies[group]->m_numTroops[index], name);
    m_armyLabel[group][index]->setHelpText(result.c_str(), NULL, true);
}

VA(0x00566490, 0x258)
DC_ADDRESS(0x127e50, 0x1f6)
MAC_ADDRESS(0x15c954, 0x294)
void type_skeleton_window::creatureClick(
    long side, long slot, unsigned char rightClick)
{
    TCreatureType creatureType = m_armies[side]->m_armyTypes[slot];

    if (rightClick
        || (slot == m_selectedIndex && side == m_selectedGroup)) {
        if (creatureType != CREATURE_NONE) {
            TViewArmyWindow viewArmyWindow(
                creatureType, 0x77, 0x20,
                static_cast<unsigned char>(!rightClick));
            viewArmyWindow.centerWindow(-1, -1);
            if (rightClick)
                viewArmyWindow.quickView();
            else
                viewArmyWindow.doModal();
        }
    } else if (m_selectedGroup < 0) {
        m_selectedIndex = slot;
        m_selectedGroup = side;
        m_selectBorder[side][slot]->setVisible(true);
        m_selectBorder[side][slot]->draw();
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    } else {
        if (creatureType
            == m_armies[m_selectedGroup]->m_armyTypes[m_selectedIndex]) {
            m_armies[side]->add(
                creatureType,
                m_armies[m_selectedGroup]->m_numTroops[m_selectedIndex], slot);
            m_armies[m_selectedGroup]->dismiss(m_selectedIndex);
        } else {
            long troops = m_armies[side]->m_numTroops[slot];
            m_armies[side]->m_armyTypes[slot] =
                m_armies[m_selectedGroup]->m_armyTypes[m_selectedIndex];
            m_armies[side]->m_numTroops[slot] =
                m_armies[m_selectedGroup]->m_numTroops[m_selectedIndex];
            m_armies[m_selectedGroup]->m_armyTypes[m_selectedIndex] = creatureType;
            m_armies[m_selectedGroup]->m_numTroops[m_selectedIndex] = troops;
        }
        m_selectBorder[m_selectedGroup][m_selectedIndex]->setVisible(false);
        update(side, slot);
        update(m_selectedGroup, m_selectedIndex);

        widget::clearHoverWidget();
        m_selectedGroup = -1;
        m_selectedIndex = -1;

        updateButtons();
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    }
}

// E:\gamedcs\sacrifice_window.cpp:2281
// Slot 9, after creature_click in the Dreamcast roster's order.
VA(0x005666f0, 0x2e)
DC_ADDRESS(0x128048, 0x36)
MAC_ADDRESS(0x15cbe8, 0x5c)  // anchor-callee (CAdvPopup slot 9) + linkorder
int type_skeleton_window::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;
    if (msg.m_id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->convertToHover(msg);
    return 0;
}

// Original: type_skeleton_window::ExitDialog; source line 2293
// The retail slot is the identical body claimed by
// type_university_window::exitDialog; both classes own this override.
DC_ADDRESS(0x128080, 0x16)
MAC_ADDRESS(0x15cc44, 0x2c)
int type_skeleton_window::exitDialog(message& msg)
{
    msg.m_id = MESSAGE_WIDGET;
    gpWindowManager->m_dialogReturn = 0;
    msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x00566720, 0x38)
DC_ADDRESS(0x128098, 0x48)
MAC_ADDRESS(0x15cc70, 0x8c)
void type_skeleton_window::handleWidgetHover(widget* currentWidget)
{
    if (!currentWidget->getHelpText())
        m_rolloverText->setText("");
    else
        m_rolloverText->setText(currentWidget->getHelpText());
    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

VA(0x00566760, 0x28f)
DC_ADDRESS(0x1280e0, 0x1ce)
MAC_ADDRESS(0x15ccfc, 0x32c)
void type_skeleton_window::createCreatureIcons(
    long iconX, long iconY, long columns, long rows,
    long groupNumber, long itemNumber, long& widgetId,
    iconWidget** iconWidgets, iconWidget** selectionWidgets,
    textWidget** textWidgets)
{
    long row;
    long count = 0;
    long column;
    long textX = iconX - 5;
    long textY = iconY + 68;

    for (row = 0; row < rows; ++row) {
        for (column = 0; column < columns; ++column) {
            textWidgets[count] = new textWidget(
                textX, textY, 66, 16, "",
                "smalfont.fnt", font::PRIMARY, widgetId++,
                font::CENTER_JUSTIFIED, 0, 8);
            m_widgets.push_back(textWidgets[count]);

            iconWidgets[count] = new type_transformer_slot(
                iconX, iconY, 58, 64, groupNumber, itemNumber + count,
                widgetId++, "twcrport.def");
            m_widgets.push_back(iconWidgets[count]);

            selectionWidgets[count] = new type_transformer_slot(
                iconX, iconY, 58, 64, groupNumber, itemNumber + count,
                widgetId++, "TwCrPort.def");
            m_widgets.push_back(selectionWidgets[count]);
            selectionWidgets[count]->setIconFrame(1);
            selectionWidgets[count]->setVisible(false);

            ++count;
            textX += 83;
            iconX += 83;
        }
        textX -= columns * 83;
        iconX -= columns * 83;
        textY += 98;
        iconY += 98;
    }
}

// E:\gamedcs\sacrifice_window.cpp:2385
// DC records move_all_armies as file-static and both transformer callbacks
// as callers; inlined in both. Occupied source slots move into the same
// destination slot when free, otherwise armyGroup::Add chooses a slot.
DC_ADDRESS(0x1282b0, 0x5e)
MAC_ADDRESS(0x15d028, 0x84)
static void moveAllArmies(armyGroup* source, armyGroup* dest)
{
    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->m_armyTypes[i] == CREATURE_NONE)
            continue;
        long destIndex = i;
        if (dest->m_armyTypes[i] != CREATURE_NONE)
            destIndex = -1;
        dest->add(source->m_armyTypes[i], source->m_numTroops[i], destIndex);
        source->dismiss(i);
    }
}

VA(0x005669f0, 0x137)
DC_ADDRESS(0x128310, 0x9a)
MAC_ADDRESS(0x15d0ac, 0x11c)
int type_skeleton_window::allCreatures(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        normalDialog(
            g_transformerWindowHelp[TRANSFORMER_HELP_ALL_CREATURES].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.m_window);
        moveAllArmies(window->m_armies[0], window->m_armies[1]);
        for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            window->update(0, i);
            window->update(1, i);
        }
        window->updateButtons();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

VA(0x00566b30, 0xE4)
DC_ADDRESS(0x1283ac, 0xbc)
MAC_ADDRESS(0x15d1c8, 0xdc)
int type_skeleton_window::exitClick(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        normalDialog(
            g_transformerWindowHelp[TRANSFORMER_HELP_EXIT].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.m_window);
        moveAllArmies(window->m_armies[1], window->m_armies[0]);
        msg.m_id = MESSAGE_WIDGET;
        gpWindowManager->m_dialogReturn = 0;
        msg.m_codeY = widget::WIDGET_END_DIALOG;
        msg.m_codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

VA(0x00566c20, 0x15F)
DC_ADDRESS(0x128468, 0x134)
MAC_ADDRESS(0x15d2a4, 0x1e0)
int type_skeleton_window::sacrifice(message& msg)
{
    if (msg.m_codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        normalDialog(
            g_transformerWindowHelp[TRANSFORMER_HELP_SACRIFICE].m_rclick,
            NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.m_codeX == widget::WIDGET_DESELECT
        && !(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.m_window);
        for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType type = window->m_armies[1]->m_armyTypes[i];
            if (type == CREATURE_NONE)
                continue;
            if (type == g_deathCreature[type])
                continue;

            sprintf(gText,
                    DATA_COMPGEN(0x006609e0, transformerKillSampleFormat,
                                 "%skill.82M"),
                    akCreatureTypeTraits[type].cSamplePrefix);
            sample* newSample = ResourceManager::GetSample(gText);
            window->m_deathSamples.push_back(newSample);
            gpSoundManager->memorySample(newSample);
            window->m_armies[1]->m_armyTypes[i] = g_deathCreature[type];
            window->update(1, i);
        }
        window->updateButtons();
        window->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}
