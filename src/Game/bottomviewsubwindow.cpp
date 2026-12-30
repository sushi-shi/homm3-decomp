#include "va.h"
#include "game.h"

#include <stdio.h>
#include <string.h>
#include <strstream>

#include "bottomviewsubwindow.h"

#include "border.h"
#include "advmgr.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "quickherowindow.h"
#include "quicktownwindow.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"

// The adventure screen reuses this rectangle below the hero and town
// lists. Each panel owns the widgets it adds to the parent window.
DC_ADDRESS(0x0550b8, 0x5c)
MAC_ADDRESS(0x05f188, 0x68)
DC_LOC(39, 3)
type_bottom_view_window::type_bottom_view_window(heroWindow* parent_window)
{
    initialize(614, 400, 176, 166, parent_window);
}

VA_COMPGEN(0x00450d20, 0x21, SCALAR_DELETING_DTOR, type_bottom_view_window)

VA(0x00450d50, 0x78)
DC_ADDRESS(0x055114, 0x74)
MAC_ADDRESS(0x05f1f0, 0xcc)
OD_ADDRESS(0x4978a0, 0xc3)
DC_LOC(47, 11)
type_bottom_view_window::~type_bottom_view_window()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        widget* item = *it;
        if (item) {
            ParentWindow->RemoveWidget(item);
            delete item;
        }
    }
}

// Only the new-turn and enemy-turn panels animate.
DC_ADDRESS(0x055188, 0x4)
DC_LOC(64, 2)  // DC stub
void type_bottom_view_window::animate()
{
}

// Day one announces a new week except on the game's opening turn.
VA(0x00450dd0, 0x319)
DC_ADDRESS(0x05518c, 0x2bc)
MAC_ADDRESS(0x05f2c0, 0x400)
OD_ADDRESS(0x4979c0, 0x3c2)
DC_LOC(77, 42)
TBottomViewNewTurn::TBottomViewNewTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int id = BOTTOM_VIEW_BACKGROUND_ID;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatOt.pcx", widget::BITMAP_BORDER));

    m_frame = 0;

    std::string text;
    DATA(0x00660ba0)
    static char* names[WEEKS_PER_MONTH] = {
        "NewWeek1.def", "NewWeek2.def", "NewWeek3.def", "NewWeek4.def"
    };
    const char* iconName;
    if (gpGame->day == DAY_OF_WEEK_MONDAY
        && !(gpGame->week == 1 && gpGame->month == 1)) {
        iconName = names[static_cast<unsigned short>(gpGame->week) - 1];
        text = format_string("%s %d", (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
            static_cast<unsigned short>(gpGame->week));
    } else {
        iconName = "NewDay.def";
        text = format_string("%s %d", (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
            static_cast<unsigned short>(gpGame->day));
        // Retail bug: the panel starts the sound each time it is built. The
        // start of a turn builds it, and selecting the first hero or town
        // right afterwards builds it again, so two copies of the sound play
        // over each other.
        launch_sample("newday.wav", CALENDAR_SAMPLE_TIMEOUT_MS);
    }

    m_icon = new iconWidget(0, 0, 175, 166, id++, iconName);
    m_icon->SetIconFrame(0);
    Widgets.push_back(m_icon);

    m_frameDelay = 100;
    m_caption = new textWidget(10, 10, 148, 146, text.c_str(), "medfont.fnt",
        font::WHITE, id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(m_caption);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    m_lastStepTime = GameTime::Get();
}

VA_COMPGEN(0x004510f0, 0x21, SCALAR_DELETING_DTOR, TBottomViewNewTurn)

// Implicit: Dreamcast (0x056ea4) attributes it to line 118, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x00451120, 0x78, IMPLICIT_DTOR, TBottomViewNewTurn)
MAC_COMPGEN_ADDRESS(0x062898, 0x60, IMPLICIT_DTOR, TBottomViewNewTurn)

VA(0x004511a0, 0x79)
DC_ADDRESS(0x055448, 0x64)
MAC_ADDRESS(0x05f6c0, 0xe4)
OD_ADDRESS(0x497f00, 0xa2)
DC_LOC(121, 11)
void TBottomViewNewTurn::animate()
{
    if (m_frame == m_icon->Sprite->GetNumFrames() - 1)
        return;

    if (GameTime::ElapsedSince(m_lastStepTime) < m_frameDelay)
        return;

    ++m_frame;
    m_icon->SetIconFrame(m_frame);
    m_icon->Draw();
    m_caption->Draw();
    m_icon->force_update();
    m_lastStepTime = GameTime::Get();
}

// A negative resource leaves just the message. Otherwise center the icon
// at y=50 and place the measured quantity five pixels below its bottom.
VA(0x00451220, 0x393)
DC_ADDRESS(0x0554ac, 0x2bc)
MAC_ADDRESS(0x05f7a4, 0x41c)  // anchor-vtable 0x63bb1c + advManager::UpdBottomViewResMsg
OD_ADDRESS(0x498000, 0x3cd)
DC_LOC(146, 38)
TBottomViewResourceMessage::TBottomViewResourceMessage(
    heroWindow* parent, int res, int quantity,
    const std::string& message)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(5);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(10, 10, 156, 146,
        message.c_str(), "smalfont.fnt", font::WHITE, BOTTOM_VIEW_TEXT_ID, font::CENTER_JUSTIFIED));

    if (res >= 0) {
        CSprite* sprite = ResourceManager::GetSprite("resour82.def");

        Widgets.push_back(new iconWidget((Width - sprite->GetWidth()) / 2, 50,
            sprite->GetWidth(), sprite->GetHeight(),
            BOTTOM_VIEW_RESOURCE_ICON_ID, "resour82.def", res));

        std::ostrstream quantityText;
        quantityText << quantity << std::ends;

        int textWidth = smallFont->LineWidth(quantityText.str());
        int fontHeight = smallFont->fs.height;

        Widgets.push_back(new textWidget((Width - textWidth) / 2,
            sprite->GetHeight() + 55, textWidth, fontHeight,
            quantityText.str(), "smalfont.fnt", font::PRIMARY,
            BOTTOM_VIEW_RESOURCE_QUANTITY_ID, font::CENTER_JUSTIFIED));

        quantityText.freeze(false);
        ResourceManager::Dispose(sprite);
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x00453DD0, 0x16B, OSTREAM_PUT, char)

VA_COMPGEN(0x00454450, 0x284, OSTREAM_INSERT_CSTR, char)

VA_COMPGEN(0x00454150, 0xA4, STREAMBUF_XSPUTN, char)

VA_COMPGEN(0x004515c0, 0x10, CLASS_CTOR, ios_base)

VA_COMPGEN(0x004515d0, 0x21, SCALAR_DELETING_DTOR, ios_base)

VA_COMPGEN(0x00451600, 0xE5, CLASS_CTOR, strstreambuf)

VA_COMPGEN(0x004516f0, 0x21, SCALAR_DELETING_DTOR, strstreambuf)

VA_COMPGEN(0x00451720, 0x30, SCALAR_DELETING_DTOR, ostrstream)

VA_COMPGEN(0x00451750, 0x14, VBASE_DTOR, ostrstream)

VA_COMPGEN(0x00451770, 0x21, SCALAR_DELETING_DTOR, TBottomViewResourceMessage)

// Implicit: Dreamcast (0x056ef0) attributes it to line 183, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x004517a0, 0x78, IMPLICIT_DTOR, TBottomViewResourceMessage)
MAC_COMPGEN_ADDRESS(0x062838, 0x60, IMPLICIT_DTOR, TBottomViewResourceMessage)

// Evidence: both bottom-view message constructors fit the SoD 3.1 jump table
// taking the text by const reference.
VA(0x00451820, 0x1DC)
DC_ADDRESS(0x055768, 0x140)
MAC_ADDRESS(0x05fbc0, 0x214)
OD_ADDRESS(0x498850, 0x184)
DC_LOC(197, 13)
TBottomViewMessage::TBottomViewMessage(heroWindow* parent,
                                       const std::string& message)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(2);

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        10, 10, 148, 146, message.c_str(), "smalfont.fnt", font::WHITE,
        BOTTOM_VIEW_TEXT_ID, font::CENTER_JUSTIFIED));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x00451a00, 0x21, SCALAR_DELETING_DTOR, TBottomViewMessage)

// Implicit: Dreamcast (0x056f3c) attributes it to line 209, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x00451a30, 0x78, IMPLICIT_DTOR, TBottomViewMessage)
MAC_COMPGEN_ADDRESS(0x0627d8, 0x60, IMPLICIT_DTOR, TBottomViewMessage)

// The hero keeps empty army slots in place. The town packs its stacks
// into the same seven positions, skipping empty slots.
//
//   Army slots    A . B . C D .
//   Hero panel                  Town panel
//       A   .   B                  A   B   C
//     .   C   D   .              D   .   .   .
//
// Evidence: DC counts occupied slots inline here, but the town calls
// GetNumArmies. Mac 0x60448..0x604c8 confirms the separate count.
VA(0x00451ab0, 0x68A)
DC_ADDRESS(0x0558a8, 0x54c)
MAC_ADDRESS(0x05fdd4, 0x9b4)  // anchor-vtable 0x63bb2c + advManager::UpdBottomViewHero
OD_ADDRESS(0x498ac0, 0x793)
DC_LOC(222, 118)
TBottomViewHero::TBottomViewHero(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    // Primary skills run across the right side of the portrait.
    DATA(0x00660bb0)
    static POINT primary_loc[kNumPrimarySkills] = {
        { 65, 51 }, { 92, 51 }, { 120, 51 }, { 148, 51 }
    };
    DATA(0x00660bd0)
    static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    int i;

    Widgets.reserve(TQuickHeroWindow::NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatHr.pcx", widget::BITMAP_BORDER));

    hero* who = gpGame->GetCurrHero();

    Widgets.push_back(new bitmapBorder(
        3, 2, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        TQuickHeroWindow::PORTRAIT_ID,
        akHeroTraits[who->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(66, 2, 107, 17, who->name,
        "smalfont.fnt", font::WHITE, TQuickHeroWindow::NAME_ID, font::LEFT_JUSTIFIED));

    // Dead in retail (never read; SoD 3.1 /Od 0x498ac0, unconfirmed in
    // Complete): a running x position, stepped by 28 beside the table.
    int x = 65;
    int id = TQuickHeroWindow::ATTACK_ID;
    for (i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", who->GetPrimarySkill(i));
        Widgets.push_back(new textWidget(primary_loc[i].x,
            primary_loc[i].y, 23, 16, gText, "smalfont.fnt",
            font::WHITE, id, font::CENTER_JUSTIFIED));
        x += 28;
        id++;
    }

    sprintf(gText, "%d", who->mana);
    Widgets.push_back(new textWidget(145, 93, 27, 14, gText, "tiny.fnt",
        font::WHITE, TQuickHeroWindow::SPELL_POINTS_ID, font::CENTER_JUSTIFIED));

    Widgets.push_back(new iconWidget(5, 74, 22, 12,
        TQuickHeroWindow::MORALE_ID, "imrl22.def",
        who->GetMorale(NULL, false, true) + MORALE_LUCK_NEUTRAL_FRAME));
    Widgets.push_back(new iconWidget(5, 91, 22, 12,
        TQuickHeroWindow::LUCK_ID, "ilck22.def",
        who->GetLuck(NULL, false, true) + MORALE_LUCK_NEUTRAL_FRAME));

    int numStacks = 0;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (who->heroArmy.armies[i] != eCreatureNone)
            numStacks++;
    }

    if (numStacks > 0) {
        int pos = 0;
        id = TQuickHeroWindow::ARMY_1_SPRITE_ID;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            pos = i;
            TCreatureType type = who->heroArmy.armies[i];
            if (type == eCreatureNone)
                continue;

            Widgets.push_back(new iconWidget(army_pos[pos][0],
                army_pos[pos][1], SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE,
                id++, "cprsmall.def",
                type + CREATURE_PORTRAIT_FIRST_FRAME));

            std::string quantity_text;
            if (who->heroArmy.numTroops[i] < STACK_COUNT_ABBREVIATION_THRESHOLD)
                quantity_text = format_string("%d", who->heroArmy.numTroops[i]);
            else
                quantity_text = format_string("%dk", who->heroArmy.numTroops[i] / 1000);

            Widgets.push_back(new textWidget(army_pos[pos][0],
                army_pos[pos][1] + SMALL_STACK_COUNT_OFFSET,
                SMALL_STACK_ICON_SIZE, 13, quantity_text.c_str(),
                "tiny.fnt", font::WHITE, id++, font::CENTER_JUSTIFIED));
            pos++;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x00452140, 0x21, SCALAR_DELETING_DTOR, TBottomViewHero)

// Implicit: Dreamcast (0x056f88) attributes it to line 339, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x00452170, 0x78, IMPLICIT_DTOR, TBottomViewHero)
MAC_COMPGEN_ADDRESS(0x062778, 0x60, IMPLICIT_DTOR, TBottomViewHero)

// The town panel shares the portrait, hall, fort and income widget IDs
// with TQuickTownWindow.
//
// Evidence: DC keeps the silo cursor in resource[0]. Mac calls the
// mutable town::get_army throughout, starting at 0x61174.
VA(0x004521f0, 0x8D4)
DC_ADDRESS(0x055df4, 0x5c4)
MAC_ADDRESS(0x060788, 0xcac)  // anchor-vtable 0x63bb34 + advManager::UpdBottomViewTown
OD_ADDRESS(0x4994c0, 0xa3b)
DC_LOC(352, 152)
TBottomViewTown::TBottomViewTown(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    DATA(0x00660c08)
    static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    int i;

    Widgets.reserve(TQuickTownWindow::NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatCs.pcx", widget::BITMAP_BORDER));

    town* which = gpGame->GetCurrTown();

    Widgets.push_back(new iconWidget(
        3, 2, TOWN_PORTRAIT_WIDTH, TOWN_PORTRAIT_HEIGHT,
        TQuickTownWindow::PORTRAIT_ID, "itpt.def",
        which->GetPortraitFrame(false)));
    Widgets.push_back(new textWidget(66, 1, 107, 16, which->cName.c_str(),
        "smalfont.fnt", font::WHITE, TQuickTownWindow::NAME_ID, font::LEFT_JUSTIFIED));

    int level = HALL_FRAME_VILLAGE;
    if (which->HasBuilding(HALL_TOWN_ID, false))
        level = HALL_FRAME_TOWN;
    else if (which->HasBuilding(HALL_CITY_ID, false))
        level = HALL_FRAME_CITY;
    else if (which->HasBuilding(HALL_CAPITOL_ID, false))
        level = HALL_FRAME_CAPITOL;

    // Dead in retail (never read; SoD 3.1 /Od 0x4994c0, confirmed in Complete):
    // The panel constructs the hall name but only displays the icon.
    std::string town_size_name = gTownSizeNames[level];

    Widgets.push_back(new iconWidget(67, 31, 34, 34,
        TQuickTownWindow::HALL_LEVEL_ID, "itmtls.def", level));

    if (which->HasBuilding(CASTLE_FORT_ID, false))
        level = FORT_FRAME_FORT;
    else if (which->HasBuilding(CASTLE_CITADEL_ID, false))
        level = FORT_FRAME_CITADEL;
    else if (which->HasBuilding(CASTLE_CASTLE_ID, false))
        level = FORT_FRAME_CASTLE;
    else
        level = FORT_FRAME_NONE;

    Widgets.push_back(new iconWidget(105, 31, 34, 34,
        TQuickTownWindow::CASTLE_LEVEL_ID, "itmcls.def", level));

    if (which->garrisonHero != eHeroNone)
        Widgets.push_back(new bitmapBorder(149, 76, 22, 30,
            TQuickTownWindow::GARRISON_HERO_ID, "townqkgh.pcx",
            widget::BITMAP_BORDER));

    if (which->HasBuilding(MARKETPLACE_SILO_ID, true)) {
        int* income = which->get_silo_income();
        // Slot zero scans the income array. Slots one and two hold the icons.
        EGameResource resource[1 + TQuickTownWindow::SILO_TWO_RESOURCES];
        int found = 0;
        for (resource[0] = WOOD; resource[0] <= GOLD;
             resource[0] = static_cast<EGameResource>(resource[0] + 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */) {
            if (income[resource[0]] != 0) {
                ++found;
                resource[found] = resource[0];
            }
        }
        if (found == TQuickTownWindow::SILO_TWO_RESOURCES) {
            iconWidget* icon = new iconWidget(6, 75, 20, 18,
                TQuickTownWindow::RESOURCE_BONUS_ID, "smalres.def", resource[1]);
            Widgets.push_back(icon);
            icon = new iconWidget(6, 87, 20, 18,
                TQuickTownWindow::RESOURCE_BONUS_ID, "smalres.def", resource[2]);
            Widgets.push_back(icon);
        } else if (found == TQuickTownWindow::SILO_ONE_RESOURCE) {
            iconWidget* icon = new iconWidget(6, 81, 20, 18,
                TQuickTownWindow::RESOURCE_BONUS_ID, "smalres.def", resource[1]);
            Widgets.push_back(icon);
        }
    }

    sprintf(gText, "%d", which->get_gold_income(true));
    Widgets.push_back(new textWidget(144, 54, 28, 12, gText, "tiny.fnt",
        font::WHITE, TQuickTownWindow::GOLD_PER_DAY_ID, font::CENTER_JUSTIFIED));

    int numArmies = which->get_army().GetNumArmies();
    if (numArmies > 0) {
        // Only nonempty stacks advance the display position.
        int displaySlot = 0;
        int id = TQuickTownWindow::ARMY_1_SPRITE_ID;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            TCreatureType creature = which->get_army().armies[i];
            if (creature == eCreatureNone)
                continue;

            Widgets.push_back(new iconWidget(army_pos[displaySlot][0],
                army_pos[displaySlot][1],
                SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE, id++, "cprsmall.def",
                creature + CREATURE_PORTRAIT_FIRST_FRAME));

            std::ostrstream quantityText;
            if (which->get_army().numTroops[i] < STACK_COUNT_ABBREVIATION_THRESHOLD)
                quantityText << which->get_army().numTroops[i] << std::ends;
            else
                quantityText << which->get_army().numTroops[i] / 1000 << "k"
                              << std::ends;

            Widgets.push_back(new textWidget(army_pos[displaySlot][0],
                army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                SMALL_STACK_ICON_SIZE, 13,
                quantityText.str(), "tiny.fnt",
                font::WHITE, id++, font::CENTER_JUSTIFIED));

            quantityText.freeze(false);
            ++displaySlot;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x00452ad0, 0x21, SCALAR_DELETING_DTOR, TBottomViewTown)

// Implicit: Dreamcast (0x056fd4) attributes it to line 503, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x00452b00, 0x78, IMPLICIT_DTOR, TBottomViewTown)
MAC_COMPGEN_ADDRESS(0x062718, 0x60, IMPLICIT_DTOR, TBottomViewTown)

// Count towns by their best hall. The two flag rows show living players,
// with the viewer's own flag among the allies.
VA(0x00452b80, 0x620)
DC_ADDRESS(0x0563b8, 0x4c8)
MAC_ADDRESS(0x061434, 0x8a4)  // anchor-vtable 0x63bb3c + advManager::UpdBottomViewKingdom
OD_ADDRESS(0x49a210, 0x744)
DC_LOC(515, 72)
TBottomViewKingdom::TBottomViewKingdom(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(8);

    int id = BOTTOM_VIEW_BACKGROUND_ID;
    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatin.pcx", widget::BITMAP_BORDER));

    int town_count[HALL_FRAME_COUNT];
    memset(town_count, 0, sizeof(town_count));

    int i;
    for (i = 0; i < gpCurPlayer->numTowns; i++) {
        town* which = gpGame->GetTown(gpCurPlayer->towns[i]);
        if (which->HasBuilding(HALL_CAPITOL_ID, true))
            town_count[HALL_FRAME_CAPITOL]++;
        else if (which->HasBuilding(HALL_CITY_ID, true))
            town_count[HALL_FRAME_CITY]++;
        else if (which->HasBuilding(HALL_TOWN_ID, true))
            town_count[HALL_FRAME_TOWN]++;
        else
            town_count[HALL_FRAME_VILLAGE]++;
    }

    std::string text;

    for (i = 0; i < HALL_FRAME_COUNT; i++) {
        Widgets.push_back(new iconWidget(42 * i + 6, 11, 38, 38, id++,
            "itmtl.def", i));
        if (town_count[i] > 0)
            Widgets.push_back(new textWidget(42 * i + 7, 56, 37, 17,
                format_string("%d", town_count[i]).c_str(), "smalfont.fnt",
                font::WHITE, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    }

    text = format_string("%s:", (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(10, 103, 57, 20, text.c_str(),
        "smalfont.fnt", font::WHITE, NO_WIDGET_ID, font::LEFT_JUSTIFIED));
    text = format_string("%s:", (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(10, 134, 57, 20, text.c_str(),
        "smalfont.fnt", font::WHITE, NO_WIDGET_ID, font::LEFT_JUSTIFIED));

    int enemies = 0;
    int allies = 0;
    for (i = 0; i < kNumPlayers; i++) {
        if (gpGame->playerDead[i])
            continue;
        if (gpGame->OnSameTeam(i, giCurWatchPlayer)) {
            Widgets.push_back(new iconWidget(67 + allies * FLAG_WIDTH, 102,
                FLAG_WIDTH, FLAG_HEIGHT, id++, "itgflags.def", i));
            allies++;
        } else {
            Widgets.push_back(new iconWidget(67 + enemies * FLAG_WIDTH, 133,
                FLAG_WIDTH, FLAG_HEIGHT, id++, "itgflags.def", i));
            enemies++;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x004531a0, 0x21, SCALAR_DELETING_DTOR, TBottomViewKingdom)

// Implicit: Dreamcast (0x057020) attributes it to line 586, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x004531d0, 0x78, IMPLICIT_DTOR, TBottomViewKingdom)
MAC_COMPGEN_ADDRESS(0x0626b8, 0x60, IMPLICIT_DTOR, TBottomViewKingdom)

// The active player's crest sits beside two superimposed sprites.
// HourSand loops, while HourGlas tracks how much movement has been used.
VA(0x00453250, 0x3EE)
DC_ADDRESS(0x056880, 0x33c)
MAC_ADDRESS(0x061cd8, 0x5fc)
OD_ADDRESS(0x49abb0, 0x468)
DC_LOC(599, 45)
TBottomViewEnemyTurn::TBottomViewEnemyTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int id = BOTTOM_VIEW_ENEMY_TURN_ID;
    int i;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatNx.pcx", widget::BITMAP_BORDER));

    m_crest = new iconWidget(
        20, 51, PLAYER_CREST_WIDTH, PLAYER_CREST_HEIGHT, id++, "crest58.def", giCurPlayer);
    Widgets.push_back(m_crest);

    m_sand = new iconWidget(98, 51, 58, 64, id++, "HourSand.def");
    m_sand->SetIconFrame(0);
    Widgets.push_back(m_sand);

    m_frame = 0;
    m_frameDelay = 50;

    m_hourGlass = new iconWidget(98, 51, 58, 64, id++, "HourGlas.def");
    Widgets.push_back(m_hourGlass);

    m_step = 0;
    m_lastPlayerPos = giCurPlayer;

    for (i = 0; i < kNumPlayers; i++) {
        if (gpGame->playerDead[i] || gpGame->player[i].IsHuman())
            m_mobility[i] = 0;
        else
            m_mobility[i] = sum_mobility(i);
    }

    if (gpCurPlayer->IsHuman()) {
        Widgets.push_back(new textWidget(0, 20, 176, 31,
            (*GameText)[GENERAL_TEXT_CURRENT_PLAYER_IS], "medfont.fnt", font::PRIMARY,
            NO_WIDGET_ID, font::CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(0, 123, 176, 31,
            gpCurPlayer->cName, "medfont.fnt", font::PRIMARY,
            NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    }

    for (i = 0; i < Widgets.size(); i++)
        AddWidget(Widgets[i], APPEND_PRIORITY);

    m_lastStepTime = GameTime::Get();
}

VA_COMPGEN(0x00453640, 0x21, SCALAR_DELETING_DTOR, TBottomViewEnemyTurn)

VA_COMPGEN(0x00453970, 0xAE, CLASS_CTOR, basic_ostream)

VA_COMPGEN(0x00455820, 0x10B, CLASS_CTOR, numpunct)

// Implicit: Dreamcast (0x05706c) attributes it to line 643, the constructor's
// closing line, and SoD 3.1 /Od emits it without a vptr store.
VA_COMPGEN(0x00453670, 0x78, IMPLICIT_DTOR, TBottomViewEnemyTurn)
MAC_COMPGEN_ADDRESS(0x062658, 0x60, IMPLICIT_DTOR, TBottomViewEnemyTurn)

// The initial movement budget includes an extra 1000 points per player.
DC_ADDRESS(0x056bbc, 0x58)
MAC_ADDRESS(0x0622d4, 0x98)
DC_LOC(646, 12)
long TBottomViewEnemyTurn::sum_mobility(long player_id)
{
    long total = 1000;
    playerData* player = &gpGame->player[player_id];
    hero* this_hero;
    for (int i = 0; i < player->numHeroes; i++) {
        this_hero = gpGame->GetHero(player->heroes[i]);
        total += this_hero->GetMobility();
    }
    return total;
}

// Every tick can advance the glass by one frame toward its target.
// Gaining movement points during a turn never turns the glass back.
VA(0x004536f0, 0x271)
DC_ADDRESS(0x056c14, 0x1e4)
MAC_ADDRESS(0x06236c, 0x2ec)
OD_ADDRESS(0x49b270, 0x29d)
DC_LOC(661, 63)
void TBottomViewEnemyTurn::animate()
{
    int numFrames;
    int i;
    int movePointsLeft;
    int total;
    hero* thisHero;
    int target;

    if (GameTime::ElapsedSince(m_lastStepTime) < m_frameDelay)
        return;

    numFrames = m_hourGlass->Sprite->GetNumFrames();

    m_lastStepTime = GameTime::Get();

    if (m_lastPlayerPos != giCurPlayer) {
        m_lastPlayerPos = giCurPlayer;
        m_crest->SetIconFrame(giCurPlayer);
        m_crest->Draw();
        m_crest->force_update();
        if (gpCurPlayer->IsHuman()) {
            m_hourGlass->set_visible(false);
            m_sand->set_visible(false);
            return;
        }
        m_hourGlass->set_visible(true);
        m_sand->set_visible(true);
        m_mobility[giCurPlayer] = sum_mobility(giCurPlayer);
        m_step = 0;
    }

    if (gpCurPlayer->IsHuman())
        return;

    movePointsLeft = 0;
    total = 0;
    for (i = 0; i < gpCurPlayer->numHeroes; i++) {
        thisHero = gpGame->GetHero(gpCurPlayer->heroes[i]);
        movePointsLeft += thisHero->currMobility;
    }

    total = m_mobility[giCurPlayer];
    if (movePointsLeft > m_mobility[giCurPlayer])
        movePointsLeft = m_mobility[giCurPlayer];

    if (total == 0)
        target = numFrames - 1;
    else
        target = (total - movePointsLeft) * (numFrames - 1) / total;

    if (m_step < target)
        m_step++;

    m_frame++;
    if (m_frame >= m_sand->Sprite->GetNumFrames())
        m_frame = 0;

    m_hourGlass->SetIconFrame(m_step);
    m_sand->SetIconFrame(m_frame);
    m_sand->Draw();
    m_hourGlass->Draw();
    m_hourGlass->force_update();
    m_crest->SetIconFrame(giCurPlayer);
    m_crest->Draw();
    m_crest->force_update();
}

// COMDAT pairing: basic_streambuf::1?$basic_streambuf.
VA_COMPGEN(0x00454000, 0x50, IMPLICIT_DTOR, basic_streambuf)

// COMDAT pairing: numpunct::1?$numpunct.
VA_COMPGEN(0x00455bf0, 0x2F, IMPLICIT_DTOR, numpunct)

// COMDAT pairing: basic_streambuf::0?$basic_streambuf.
VA_COMPGEN(0x00453f50, 0xA9, CLASS_CTOR, basic_streambuf)

// COMDAT pairing: num_put::0?$num_put.
VA_COMPGEN(0x004546e0, 0x5C, CLASS_CTOR, num_put)

// COMDAT pairing: sentry::1sentry.
VA_COMPGEN(0x00454320, 0x63, IMPLICIT_DTOR, sentry)

// COMDAT pairing: fpos::0?$fpos.
VA_COMPGEN(0x00454390, 0x3C, CLASS_CTOR, fpos)

// COMDAT pairing: _Iput on the char instantiation.
VA_COMPGEN(0x004552d0, 0x3FE, NUM_PUT_IPUT, char)

// COMDAT pairing: _Fput on the char instantiation.
VA_COMPGEN(0x00454f20, 0x3A1, NUM_PUT_FPUT, char)

// COMDAT pairing: xsgetn on the char instantiation.
VA_COMPGEN(0x004540b0, 0x98, STREAMBUF_XSGETN, char)

// COMDAT pairing: _Rep on the char instantiation.
VA_COMPGEN(0x004556d0, 0x82, NUM_PUT_REP, char)

// COMDAT pairing: opfx on the char instantiation.
VA_COMPGEN(0x004543d0, 0x74, OSTREAM_OPFX, char)

// COMDAT pairing: sputc on the char instantiation.
VA_COMPGEN(0x00454a30, 0x4B, STREAMBUF_SPUTC, char)

// COMDAT pairing: _Decref on the char instantiation.
VA_COMPGEN(0x00453d30, 0x3B, LOCALE_FACET_DECREF, char)

// COMDAT pairing: num_put::do_put(bool); six do_put overloads share one key.
VA_COMPGEN(0x00454770, 0x292, NUM_PUT_DO_PUT, char)

// COMDAT pairing: num_put::do_put(long).
VA_COMPGEN(0x00454a80, 0x9F, NUM_PUT_DO_PUT, char)

// COMDAT pairing: num_put::do_put(unsigned long).
VA_COMPGEN(0x00454b20, 0x9F, NUM_PUT_DO_PUT, char)

// COMDAT pairing: num_put::do_put(double).
VA_COMPGEN(0x00454bc0, 0xCA, NUM_PUT_DO_PUT, char)

// COMDAT pairing: num_put::do_put(long double).
VA_COMPGEN(0x00454c90, 0xCE, NUM_PUT_DO_PUT, char)

// COMDAT pairing: num_put::do_put(const void*).
VA_COMPGEN(0x00454d60, 0x1B2, NUM_PUT_DO_PUT, char)

// COMDAT pairing: bad_cast::_Doraise.
VA_COMPGEN(0x00453c80, 0x1D, EXCEPTION_DORAISE, bad_cast)

VA_COMPGEN(0x00453c70, 0xB, IMPLICIT_DTOR, bad_cast)

VA_COMPGEN(0x00453ca0, 0x21, SCALAR_DELETING_DTOR, bad_cast)

VA_COMPGEN(0x00453f40, 0xB, IMPLICIT_DTOR, basic_ios)

VA_COMPGEN(0x004542c0, 0x21, SCALAR_DELETING_DTOR, basic_ios)

VA_COMPGEN(0x004542f0, 0x21, SCALAR_DELETING_DTOR, basic_streambuf)

VA_COMPGEN(0x00455bc0, 0x21, SCALAR_DELETING_DTOR, numpunct)

// COMDAT pairing: bad_cast::bad_cast(const&).
VA_COMPGEN(0x00453cd0, 0x1C, CLASS_CTOR, bad_cast)

// COMDAT pairing: ios_base::getloc.
VA_COMPGEN(0x00453d90, 0x3B, IOS_BASE_GETLOC, char)

// COMDAT pairing: bad_cast::bad_cast(const char*), the second half of the
// ctor overload group.
VA_COMPGEN(0x00454a10, 0x1C, CLASS_CTOR, bad_cast)

VA_COMPGEN(0x00455930, 0x4, NUMPUNCT_DO_DECIMAL_POINT, char)

VA_COMPGEN(0x00455940, 0x4, NUMPUNCT_DO_THOUSANDS_SEP, char)

VA_COMPGEN(0x00455950, 0xCF, NUMPUNCT_DO_GROUPING, char)

VA_COMPGEN(0x00455a20, 0xCF, NUMPUNCT_DO_FALSENAME, char)

VA_COMPGEN(0x00455af0, 0xCF, NUMPUNCT_DO_TRUENAME, char)

VA_COMPGEN(0x00455760, 0x1E, NUMPUNCT_FALSENAME, char)

VA_COMPGEN(0x00455780, 0x1E, NUMPUNCT_TRUENAME, char)

VA_COMPGEN(0x00455800, 0x1E, NUMPUNCT_GROUPING, char)

// COMDAT pairing: _Tidyfac's two instantiations (num_put<char> and
// numpunct<char>), each pair sharing one static `_Ptr`.
VA_COMPGEN(0x00455c20, 0x7B, TIDYFAC_NUM_PUT_SAVE, char)

VA_COMPGEN(0x00455ca0, 0x7B, TIDYFAC_NUMPUNCT_SAVE, char)

VA_COMPGEN(0x00455d20, 0x92, TIDYFAC_NUM_PUT_TIDY, char)

VA_COMPGEN(0x00455dc0, 0x92, TIDYFAC_NUMPUNCT_TIDY, char)

// COMDAT pairing: basic_streambuf<char>::uflow, a defaulted virtual of the
// stream base (installed in four vtables, among them TGzInflateBuf's).
VA_COMPGEN(0x00454080, 0x2B, STREAMBUF_UFLOW, char)

// COMDAT pairing: ostreambuf_iterator<char>::operator=(char).
VA_COMPGEN(0x004557a0, 0x5C, OSTREAMBUF_ITERATOR_ASSIGN, char)

VA_COMPGEN(0x00453a20, 0xF, IMPLICIT_DTOR, basic_ostream)

// COMDAT pairing: basic_ostream<char>::operator<<(int) - the MEMBER
// overload.
VA_COMPGEN(0x00453a30, 0x238, OSTREAM_INSERT_INT, char)

// COMDAT pairing: locale::id::operator size_t and locale::~locale.
VA_COMPGEN(0x00453cf0, 0x32, LOCALE_ID_CAST, char)

VA_COMPGEN(0x00453d70, 0x18, IMPLICIT_DTOR, locale)

// COMDAT pairing: basic_streambuf<char>::seekoff and ::seekpos - the BASE
// class defaults.
VA_COMPGEN(0x00454200, 0x28, STREAMBUF_SEEKOFF, char)

VA_COMPGEN(0x00454230, 0x28, STREAMBUF_SEEKPOS, char)

VA_COMPGEN(0x00454740, 0x23, SCALAR_DELETING_DTOR, facet)

VA_COMPGEN(0x00454050, 0x6, STREAMBUF_OVERFLOW, char)

VA_COMPGEN(0x00454060, 0x3, STREAMBUF_SHOWMANYC, char)

VA_COMPGEN(0x00454070, 0x4, STREAMBUF_UNDERFLOW, char)

VA_COMPGEN(0x00454260, 0x5, STREAMBUF_SETBUF, char)

VA_COMPGEN(0x00454270, 0x3, STREAMBUF_IMBUE, char)

// COMDAT pairing: basic_ostream<char>'s scalar deleting destructor.
VA_COMPGEN(0x00454280, 0x32, SCALAR_DELETING_DTOR, basic_ostream)
