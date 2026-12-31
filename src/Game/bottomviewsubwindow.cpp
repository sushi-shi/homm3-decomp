#include "game.h"
#include "Platform/Rect.h"

#include <sstream>
#include <stdio.h>
#include <string.h>

#include "bottomviewsubwindow.h"

#include "border.h"
#include "advmgr.h"
#include "hdoptions.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "quickherowindow.h"
#include "quicktownwindow.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "era.h"
#include "era_repairs.h"
#include "era_town_marks.h"

// The adventure screen reuses this rectangle below the hero and town
// lists. Each panel owns the widgets it adds to the parent window.
type_bottom_view_window::type_bottom_view_window(heroWindow* parent_window)
{
    // Beside the right-hand panel, which keeps to the right edge, and
    // below its lists, which a taller panel lengthens.
    initialize(gScreen.stretchX + BOTTOM_VIEW_X, BOTTOM_VIEW_Y + gScreen.panelExtraHeight,
               BOTTOM_VIEW_WIDTH, BOTTOM_VIEW_HEIGHT, parent_window);
}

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
void type_bottom_view_window::animate()
{
}

void type_bottom_view_window::ArmySlotPosition(i32 slot, i32& x, i32& y)
{
    static const i32 places[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };
    x = places[slot][0];
    y = places[slot][1];
}

void type_bottom_view_window::AddArmySelection(i32 slot, i32 id)
{
    i32 x;
    i32 y;
    ArmySlotPosition(slot, x, y);
    // The mark is a frame round the stack's icon.
    const i32 rim = 2;
    const i32 size = SMALL_STACK_ICON_SIZE + 2 * rim;
    Widgets.push_back(new bitmapBorder(x - rim, y - rim, size, size, id,
        "tradesel.pcx", widget::BITMAP_BORDER));
}

// Day one announces a new week except on the game's opening turn.
#if HOMM3_FIX_BUGS
TBottomViewNewTurn::TBottomViewNewTurn(heroWindow* parent, bool playSound)
#else
TBottomViewNewTurn::TBottomViewNewTurn(heroWindow* parent)
#endif
    : type_bottom_view_window(parent)
{
    i32 id = BOTTOM_VIEW_BACKGROUND_ID;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatOt.pcx", widget::BITMAP_BORDER));

    m_frame = 0;

    std::string text;
    static const char* const names[WEEKS_PER_MONTH] = {
        "NewWeek1.def", "NewWeek2.def", "NewWeek3.def", "NewWeek4.def"
    };
    const char* iconName;
    if (gpGame->day == DAY_OF_WEEK_MONDAY
        && !(gpGame->week == 1 && gpGame->month == 1)) {
        iconName = names[static_cast<u16>(gpGame->week) - 1];
        text = format_string("%s %d", (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
            static_cast<u16>(gpGame->week));
    } else {
        iconName = "NewDay.def";
        text = format_string("%s %d", (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
            static_cast<u16>(gpGame->day));
        // Retail bug: the panel starts the sound each time it is built. The
        // start of a turn builds it, and selecting the first hero or town
        // right afterwards builds it again, so two copies of the sound play
        // over each other.
#if HOMM3_FIX_BUGS
        if (playSound)
#endif
            launch_sample("newday.wav", CALENDAR_SAMPLE_TIMEOUT_MS);
    }

    m_icon = new iconWidget(0, 0, 175, 166, id++, iconName);
    m_icon->SetIconFrame(0);
    Widgets.push_back(m_icon);

    m_frameDelay = 100;
    m_caption = new textWidget(10, 10, 148, 146, text.c_str(), "medfont.fnt",
        font::WHITE, id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(m_caption);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    m_lastStepTime = GameTime::Get();
}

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
TBottomViewResourceMessage::TBottomViewResourceMessage(
    heroWindow* parent, i32 res, i32 quantity,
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

        std::ostringstream quantityText;
        quantityText << quantity;

        i32 textWidth = smallFont->LineWidth(quantityText.str().c_str());
        i32 fontHeight = smallFont->fs.height;

        Widgets.push_back(new textWidget((Width - textWidth) / 2,
            sprite->GetHeight() + 55, textWidth, fontHeight,
            quantityText.str().c_str(), "smalfont.fnt", font::PRIMARY,
            BOTTOM_VIEW_RESOURCE_QUANTITY_ID, font::CENTER_JUSTIFIED));

        ResourceManager::Dispose(sprite);
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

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

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

// The layouts are drawn in advmgr.h (TObjectPanelMessage). The text
// starts 10 pixels in, as in the resource message. A single icon sits
// 4 pixels above the panel's middle; two share the width in three equal
// gaps and are centred on the middle. Captions start under the lowest
// icon, each centred in its icon's half, or across the panel for one.
TBottomViewObjectMessage::TBottomViewObjectMessage(
    heroWindow* parent, const TObjectPanelMessage& message)
    : type_bottom_view_window(parent)
{
    const i32 panelWidth = BOTTOM_VIEW_WIDTH;
    const i32 panelHeight = BOTTOM_VIEW_HEIGHT;
    const i32 inset = 4;
    const u32 centred =
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;

    Widgets.reserve(6);
    Widgets.push_back(new bitmapBorder(0, 0, panelWidth, panelHeight,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx", widget::BITMAP_BORDER));

    if (message.layout == TObjectPanelMessage::LAYOUT_TEXT) {
        Widgets.push_back(new textWidget(inset, inset,
            panelWidth - 2 * inset, panelHeight - 2 * inset,
            message.text.c_str(), "tiny.fnt", font::WHITE,
            BOTTOM_VIEW_TEXT_ID, centred));
    } else {
        const i32 textInset = 10;
        Widgets.push_back(new textWidget(textInset, textInset,
            panelWidth - 2 * textInset, panelHeight - 2 * textInset,
            message.text.c_str(), "smalfont.fnt", font::WHITE,
            BOTTOM_VIEW_TEXT_ID, font::CENTER_JUSTIFIED));
    }

    if (message.layout == TObjectPanelMessage::LAYOUT_CAPTION) {
        Widgets.push_back(new textWidget(inset, inset,
            panelWidth - 2 * inset, panelHeight - 2 * inset,
            message.icons[0].m_text.c_str(), "smalfont.fnt", font::PRIMARY,
            BOTTOM_VIEW_RESOURCE_QUANTITY_ID, centred));
    } else if (message.layout == TObjectPanelMessage::LAYOUT_ICONS) {
        const i32 iconDrop = 8;
        const i32 singleIconLift = 12;
        const i32 count =
            message.icons[1].m_resource == const_no_resource ? 1 : 2;
        i32 width[TObjectPanelMessage::ICON_COUNT];
        i32 height[TObjectPanelMessage::ICON_COUNT];
        i32 i;
        for (i = 0; i < count; ++i) {
            CSprite* sprite = ResourceManager::GetSprite(
                message.icons[i].m_spriteName.c_str());
            width[i] = sprite->GetWidth();
            height[i] = sprite->GetHeight();
            ResourceManager::Dispose(sprite);
        }

        i32 captionTop = 0;
        const i32 gap = count == 1 ? 0 : (panelWidth - width[0] - width[1]) / 3;
        for (i = 0; i < count; ++i) {
            i32 x;
            i32 y = (panelHeight - height[i]) / 2 + iconDrop;
            if (count == 1) {
                x = (panelWidth - width[i]) / 2;
                y -= singleIconLift;
            } else {
                x = i == 0 ? gap : 2 * gap + width[0];
            }
            Widgets.push_back(new iconWidget(x, y, width[i], height[i],
                i == 0 ? BOTTOM_VIEW_RESOURCE_ICON_ID : BOTTOM_VIEW_SECOND_ICON_ID,
                message.icons[i].m_spriteName.c_str(),
                message.icons[i].m_spriteFrameIndex));
            captionTop = max(captionTop, y + height[i]);
        }

        const i32 captionWidth = panelWidth / count;
        for (i = 0; i < count; ++i) {
            Widgets.push_back(new textWidget(i * captionWidth, captionTop,
                captionWidth, panelHeight - captionTop,
                message.icons[i].m_text.c_str(), "smalfont.fnt", font::PRIMARY,
                i == 0 ? BOTTOM_VIEW_RESOURCE_QUANTITY_ID
                       : BOTTOM_VIEW_SECOND_CAPTION_ID,
                font::CENTER_JUSTIFIED));
        }
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

// The hero keeps empty army slots in place. The town packs its stacks
// into the same seven positions, skipping empty slots.
//
//   Army slots    A . B . C D .
//   Hero panel                  Town panel
//       A   .   B                  A   B   C
//     .   C   D   .              D   .   .   .
TBottomViewHero::TBottomViewHero(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    // Primary skills run across the right side of the portrait.
    static POINT primary_loc[kNumPrimarySkills] = {
        { 65, 51 }, { 92, 51 }, { 120, 51 }, { 148, 51 }
    };
    static i32 army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    i32 i;

    Widgets.reserve(TQuickHeroWindow::NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatHr.pcx", widget::BITMAP_BORDER));

    hero* who = gpGame->GetCurrHero();

    Widgets.push_back(new bitmapBorder(
        3, 2, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        TQuickHeroWindow::PORTRAIT_ID,
        akHeroTraits[who->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(66, 2, 107, 17, who->get_name(),
        "smalfont.fnt", font::WHITE, TQuickHeroWindow::NAME_ID, font::LEFT_JUSTIFIED));

    i32 id = TQuickHeroWindow::ATTACK_ID;
    for (i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", who->GetPrimarySkill(i));
        Widgets.push_back(new textWidget(primary_loc[i].x,
            primary_loc[i].y, 23, 16, gText, "smalfont.fnt",
            font::WHITE, id, font::CENTER_JUSTIFIED));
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

    i32 numStacks = 0;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (who->heroArmy.armies[i] != eCreatureNone)
            numStacks++;
    }

    if (numStacks > 0) {
        i32 pos = 0;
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
            else if (Era::plugins())
                quantity_text = Era::shortCount(who->heroArmy.numTroops[i]);
            else
                quantity_text = format_string("%dk", who->heroArmy.numTroops[i] / 1000);

            Widgets.push_back(new textWidget(army_pos[pos][0],
                army_pos[pos][1] + SMALL_STACK_COUNT_OFFSET,
                SMALL_STACK_ICON_SIZE, 13, quantity_text.c_str(),
                "tiny.fnt", font::WHITE, id++, font::CENTER_JUSTIFIED));
            pos++;
        }
    }

    if (gpAdvManager->BottomArmySelection() >= 0)
        AddArmySelection(gpAdvManager->BottomArmySelection(),
                         BOTTOM_VIEW_ARMY_SELECTION_ID);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

// The town panel shares the portrait, hall, fort and income widget IDs
// with TQuickTownWindow.
TBottomViewTown::TBottomViewTown(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    static i32 army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    i32 i;

    Widgets.reserve(TQuickTownWindow::NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatCs.pcx", widget::BITMAP_BORDER));

    town* which = gpGame->GetCurrTown();

    Widgets.push_back(new iconWidget(
        3, 2, TOWN_PORTRAIT_WIDTH, TOWN_PORTRAIT_HEIGHT,
        TQuickTownWindow::PORTRAIT_ID, "itpt.def",
        which->GetPortraitFrame(false)));
    Widgets.push_back(new textWidget(66, 1, 107, 16, which->get_name(),
        "smalfont.fnt", font::WHITE, TQuickTownWindow::NAME_ID, font::LEFT_JUSTIFIED));

    i32 level = HALL_FRAME_VILLAGE;
    if (which->HasBuilding(HALL_TOWN_ID, false))
        level = HALL_FRAME_TOWN;
    else if (which->HasBuilding(HALL_CITY_ID, false))
        level = HALL_FRAME_CITY;
    else if (which->HasBuilding(HALL_CAPITOL_ID, false))
        level = HALL_FRAME_CAPITOL;

    // Never read.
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
        i32* income = which->get_silo_income();
        // Slot zero scans the income array. Slots one and two hold the icons.
        EGameResource resource[1 + TQuickTownWindow::SILO_TWO_RESOURCES];
        i32 found = 0;
        for (resource[0] = WOOD; resource[0] <= GOLD;
             resource[0] = static_cast<EGameResource>(resource[0] + 1)) {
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

    i32 numArmies = which->get_army().GetNumArmies();
    if (numArmies > 0) {
        // Only nonempty stacks advance the display position.
        i32 displaySlot = 0;
        i32 id = TQuickTownWindow::ARMY_1_SPRITE_ID;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            TCreatureType creature = which->get_army().armies[i];
            if (creature == eCreatureNone)
                continue;

            // The HD edition keeps each stack in its own place, as the
            // hero panel does, so it can be picked there.
            const i32 place = gHDOptions.active ? i : displaySlot;
            Widgets.push_back(new iconWidget(army_pos[place][0],
                army_pos[place][1],
                SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE, id++, "cprsmall.def",
                creature + CREATURE_PORTRAIT_FIRST_FRAME));

            std::ostringstream quantityText;
            if (which->get_army().numTroops[i] < STACK_COUNT_ABBREVIATION_THRESHOLD)
                quantityText << which->get_army().numTroops[i];
            else if (Era::plugins())
                quantityText << Era::shortCount(which->get_army().numTroops[i]).c_str();
            else
                quantityText << which->get_army().numTroops[i] / 1000 << "k";

            Widgets.push_back(new textWidget(army_pos[place][0],
                army_pos[place][1] + SMALL_STACK_COUNT_OFFSET,
                SMALL_STACK_ICON_SIZE, 13,
                quantityText.str().c_str(), "tiny.fnt",
                font::WHITE, id++, font::CENTER_JUSTIFIED));

            ++displaySlot;
        }
    }

    if (gpAdvManager->BottomArmySelection() >= 0)
        AddArmySelection(gpAdvManager->BottomArmySelection(),
                         BOTTOM_VIEW_ARMY_SELECTION_ID);

    enum { TownMarkId = 2023 };
    if (!gbAllBlack)
        Era::markPicture(Widgets, TownMarkId, 3, 2, which->id);
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

// Count towns by their best hall. The two flag rows show living players,
// with the viewer's own flag among the allies.
TBottomViewKingdom::TBottomViewKingdom(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(8);

    i32 id = BOTTOM_VIEW_BACKGROUND_ID;
    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatin.pcx", widget::BITMAP_BORDER));

    i32 town_count[HALL_FRAME_COUNT];
    memset(town_count, 0, sizeof(town_count));

    i32 i;
    const playerData& player = gpGame->player[InformedPlayer()];
    for (i = 0; i < player.numTowns; i++) {
        town* which = gpGame->GetTown(player.towns[i]);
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

    i32 enemies = 0;
    i32 allies = 0;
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

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

// The active player's crest sits beside two superimposed sprites.
// HourSand loops, while HourGlas tracks how much movement has been used.
TBottomViewEnemyTurn::TBottomViewEnemyTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    i32 id = BOTTOM_VIEW_ENEMY_TURN_ID;
    i32 i;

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
            gpCurPlayer->get_shown_name(), "medfont.fnt", font::PRIMARY,
            NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    }

    for (i = 0; i < Widgets.size(); i++)
        AddWidget(Widgets[i], APPEND_PRIORITY);

    m_lastStepTime = GameTime::Get();
}

// The initial movement budget includes an extra 1000 points per player.
i32 TBottomViewEnemyTurn::sum_mobility(i32 player_id)
{
    i32 total = 1000;
    playerData* player = &gpGame->player[player_id];
    hero* this_hero;
    for (i32 i = 0; i < player->numHeroes; i++) {
        this_hero = gpGame->GetHero(player->heroes[i]);
        total += this_hero->GetMobility();
    }
    return total;
}

// Every tick can advance the glass by one frame toward its target.
// Gaining movement points during a turn never turns the glass back.
void TBottomViewEnemyTurn::animate()
{
    i32 numFrames;
    i32 i;
    i32 movePointsLeft;
    i32 total;
    hero* thisHero;
    i32 target;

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
