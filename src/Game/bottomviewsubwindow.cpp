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
#include "resourcemanager.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"

// The adventure screen reuses this rectangle below the hero and town
// lists. Each panel owns the widgets it adds to the parent window.
type_bottom_view_window::type_bottom_view_window(heroWindow* parent_window)
{
    initialize(614, 400, 176, 166, parent_window);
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

// Day one announces a new week except on the game's opening turn.
TBottomViewNewTurn::TBottomViewNewTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int id = BOTTOM_VIEW_BACKGROUND_ID;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatOt.pcx", widget::BITMAP_BORDER));

    m_frame = 0;

    std::string text;
    static char* names[4] = {
        "NewWeek1.def", "NewWeek2.def", "NewWeek3.def", "NewWeek4.def"
    };
    const char* iconName;
    if (gpGame->day == 1
        && !(gpGame->week == 1 && gpGame->month == 1)) {
        iconName = names[static_cast<unsigned short>(gpGame->week) - 1];
        text = format_string("%s %d", (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
            static_cast<unsigned short>(gpGame->week));
    } else {
        iconName = "NewDay.def";
        text = format_string("%s %d", (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
            static_cast<unsigned short>(gpGame->day));
        launch_sample("newday.wav", CALENDAR_SAMPLE_TIMEOUT_MS);
    }

    m_icon = new iconWidget(0, 0, 175, 166, id++, iconName, 0, 0, false, 0,
        widget::ICON_WIDGET);
    m_icon->SetIconFrame(0);
    Widgets.push_back(m_icon);

    m_frameDelay = 100;
    m_caption = new textWidget(10, 10, 148, 146, text.c_str(), "medfont.fnt",
        font::WHITE, id++, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
    Widgets.push_back(m_caption);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }

    m_lastStepTime = GameTime::Get();
}

void TBottomViewNewTurn::animate()
{
    if (m_frame == m_icon->Sprite->GetNumFrames(0) - 1)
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
    heroWindow* parent, int res, int quantity,
    const std::string& message)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(5);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(10, 10, 156, 146,
        message.c_str(), "smalfont.fnt", font::WHITE, BOTTOM_VIEW_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    if (res >= 0) {
        CSprite* sprite = ResourceManager::GetSprite("resour82.def");

        Widgets.push_back(new iconWidget((Width - sprite->GetWidth()) / 2, 50,
            sprite->GetWidth(), sprite->GetHeight(),
            BOTTOM_VIEW_RESOURCE_ICON_ID, "resour82.def", res,
            0, false, 0, widget::ICON_WIDGET));

        std::ostrstream quantityText;
        quantityText << quantity << std::ends;

        int textWidth = smallFont->LineWidth(quantityText.str());
        int fontHeight = smallFont->fs.height;

        Widgets.push_back(new textWidget((Width - textWidth) / 2,
            sprite->GetHeight() + 55, textWidth, fontHeight,
            quantityText.str(), "smalfont.fnt", font::PRIMARY,
            BOTTOM_VIEW_RESOURCE_QUANTITY_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

        quantityText.freeze(false);
        ResourceManager::Dispose(sprite);
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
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
        BOTTOM_VIEW_TEXT_ID, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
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
    static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    int i;

    Widgets.reserve(25);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatHr.pcx", widget::BITMAP_BORDER));

    hero* who = gpGame->GetCurrHero();

    Widgets.push_back(new bitmapBorder(3, 2, 58, 64,
        BOTTOM_VIEW_HERO_PORTRAIT_ID,
        akHeroTraits[who->portrait].m_large_portrait_name, widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(66, 2, 107, 17, who->name,
        "smalfont.fnt", font::WHITE, BOTTOM_VIEW_HERO_NAME_ID,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    // Never read. A running x position, stepped by 28 beside the table.
    int x = 65;
    int id = BOTTOM_VIEW_HERO_ATTACK_ID;
    for (i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", who->GetPrimarySkill(i));
        Widgets.push_back(new textWidget(primary_loc[i].x,
            primary_loc[i].y, 23, 16, gText, "smalfont.fnt",
            font::WHITE, id, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        x += 28;
        id++;
    }

    sprintf(gText, "%d", who->mana);
    Widgets.push_back(new textWidget(145, 93, 27, 14, gText, "tiny.fnt",
        font::WHITE, BOTTOM_VIEW_HERO_SPELL_POINTS_ID, font::CENTER_JUSTIFIED,
        0, widget::TEXT_WIDGET));

    Widgets.push_back(new iconWidget(5, 74, 22, 12,
        BOTTOM_VIEW_HERO_MORALE_ID, "imrl22.def",
        who->GetMorale(NULL, false, true) + 3, 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new iconWidget(5, 91, 22, 12,
        BOTTOM_VIEW_HERO_LUCK_ID, "ilck22.def",
        who->GetLuck(NULL, false, true) + 3, 0, false, 0,
        widget::ICON_WIDGET));

    int numStacks = 0;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (who->heroArmy.armies[i] != eCreatureNone)
            numStacks++;
    }

    if (numStacks > 0) {
        int pos = 0;
        id = BOTTOM_VIEW_HERO_ARMY_1_SPRITE_ID;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            pos = i;
            TCreatureType type = who->heroArmy.armies[i];
            if (type == eCreatureNone)
                continue;

            Widgets.push_back(new iconWidget(army_pos[pos][0],
                army_pos[pos][1], 32, 32, id++, "cprsmall.def",
                type + 2, 0, false, 0, widget::ICON_WIDGET));

            std::string quantity_text;
            if (who->heroArmy.numTroops[i] < 10000)
                quantity_text = format_string("%d", who->heroArmy.numTroops[i]);
            else
                quantity_text = format_string("%dk", who->heroArmy.numTroops[i] / 1000);

            Widgets.push_back(new textWidget(army_pos[pos][0],
                army_pos[pos][1] + 34, 32, 13, quantity_text.c_str(),
                "tiny.fnt", font::WHITE, id++,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
            pos++;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

// The town panel shares the portrait, hall, fort and income widget IDs
// with TQuickTownWindow.
TBottomViewTown::TBottomViewTown(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    int i;

    Widgets.reserve(25);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatCs.pcx", widget::BITMAP_BORDER));

    town* which = gpGame->GetCurrTown();

    Widgets.push_back(new iconWidget(3, 2, 58, 64, 0x7d1, "itpt.def",
        which->GetPortraitFrame(false), 0, false, 0,
        widget::ICON_WIDGET));
    Widgets.push_back(new textWidget(66, 1, 107, 16, which->cName.c_str(),
        "smalfont.fnt", font::WHITE, 0x7d2, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    int level = 0;
    if (which->HasBuilding(HALL_TOWN_ID, false))
        level = 1;
    else if (which->HasBuilding(HALL_CITY_ID, false))
        level = 2;
    else if (which->HasBuilding(HALL_CAPITOL_ID, false))
        level = 3;

    // Never read.
    // The panel constructs the hall name but only displays the icon.
    std::string town_size_name = gTownSizeNames[level];

    Widgets.push_back(new iconWidget(67, 31, 34, 34, 0x7d3, "itmtls.def",
        level, 0, false, 0, widget::ICON_WIDGET));

    if (which->HasBuilding(CASTLE_FORT_ID, false))
        level = 0;
    else if (which->HasBuilding(CASTLE_CITADEL_ID, false))
        level = 1;
    else if (which->HasBuilding(CASTLE_CASTLE_ID, false))
        level = 2;
    else
        level = 3;

    Widgets.push_back(new iconWidget(105, 31, 34, 34, 0x7d4, "itmcls.def",
        level, 0, false, 0, widget::ICON_WIDGET));

    if (which->garrisonHero != eHeroNone)
        Widgets.push_back(new bitmapBorder(149, 76, 22, 30, 0x7d8,
            "townqkgh.pcx", widget::BITMAP_BORDER));

    if (which->HasBuilding(MARKETPLACE_SILO_ID, true)) {
        int* income = which->get_silo_income();
        // Slot zero scans the income array. Slots one and two hold the icons.
        EGameResource resource[1 + BOTTOM_VIEW_SILO_TWO_RESOURCES];
        int found = 0;
        for (resource[0] = WOOD; resource[0] <= GOLD;
             resource[0] = static_cast<EGameResource>(resource[0] + 1)) {
            if (income[resource[0]] != 0) {
                ++found;
                resource[found] = resource[0];
            }
        }
        if (found == BOTTOM_VIEW_SILO_TWO_RESOURCES) {
            iconWidget* icon = new iconWidget(6, 75, 20, 18, 0x7d7,
                "smalres.def", resource[1], 0, false, 0,
                widget::ICON_WIDGET);
            Widgets.push_back(icon);
            icon = new iconWidget(6, 87, 20, 18, 0x7d7,
                "smalres.def", resource[2], 0, false, 0,
                widget::ICON_WIDGET);
            Widgets.push_back(icon);
        } else if (found == BOTTOM_VIEW_SILO_ONE_RESOURCE) {
            iconWidget* icon = new iconWidget(6, 81, 20, 18, 0x7d7,
                "smalres.def", resource[1], 0, false, 0,
                widget::ICON_WIDGET);
            Widgets.push_back(icon);
        }
    }

    sprintf(gText, "%d", which->get_gold_income(true));
    Widgets.push_back(new textWidget(144, 54, 28, 12, gText, "tiny.fnt",
        font::WHITE, 0x7d6, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    int numArmies = which->get_army().GetNumArmies();
    if (numArmies > 0) {
        // Only nonempty stacks advance the display position.
        int displaySlot = 0;
        int id = 0x7d9;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            TCreatureType creature = which->get_army().armies[i];
            if (creature == eCreatureNone)
                continue;

            Widgets.push_back(new iconWidget(army_pos[displaySlot][0],
                army_pos[displaySlot][1],
                32, 32, id++, "cprsmall.def", creature + 2, 0, false, 0,
                widget::ICON_WIDGET));

            std::ostrstream quantityText;
            if (which->get_army().numTroops[i] < 10000)
                quantityText << which->get_army().numTroops[i] << std::ends;
            else
                quantityText << which->get_army().numTroops[i] / 1000 << "k"
                              << std::ends;

            Widgets.push_back(new textWidget(army_pos[displaySlot][0],
                army_pos[displaySlot][1] + 34, 32, 13,
                quantityText.str(), "tiny.fnt",
                font::WHITE, id++, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

            quantityText.freeze(false);
            ++displaySlot;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

// Count towns by their best hall. The two flag rows show living players,
// with the viewer's own flag among the allies.
TBottomViewKingdom::TBottomViewKingdom(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(8);

    int id = BOTTOM_VIEW_BACKGROUND_ID;
    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatin.pcx", widget::BITMAP_BORDER));

    const int hallLevels = HALL_CAPITOL_ID - HALL_VILLAGE_ID + 1;
    int town_count[hallLevels];
    memset(town_count, 0, sizeof(town_count));

    int i;
    for (i = 0; i < gpCurPlayer->numTowns; i++) {
        town* which = gpGame->GetTown(gpCurPlayer->towns[i]);
        if (which->HasBuilding(HALL_CAPITOL_ID, true))
            town_count[3]++;
        else if (which->HasBuilding(HALL_CITY_ID, true))
            town_count[2]++;
        else if (which->HasBuilding(HALL_TOWN_ID, true))
            town_count[1]++;
        else
            town_count[0]++;
    }

    std::string text;

    for (i = 0; i < hallLevels; i++) {
        Widgets.push_back(new iconWidget(42 * i + 6, 11, 38, 38, id++,
            "itmtl.def", i, 0, false, 0, widget::ICON_WIDGET));
        if (town_count[i] > 0)
            Widgets.push_back(new textWidget(42 * i + 7, 56, 37, 17,
                format_string("%d", town_count[i]).c_str(), "smalfont.fnt",
                font::WHITE, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    }

    text = format_string("%s:", (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(10, 103, 57, 20, text.c_str(),
        "smalfont.fnt", font::WHITE, -1, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    text = format_string("%s:", (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(10, 134, 57, 20, text.c_str(),
        "smalfont.fnt", font::WHITE, -1, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));

    int enemies = 0;
    int allies = 0;
    for (i = 0; i < kNumPlayers; i++) {
        if (gpGame->playerDead[i])
            continue;
        if (gpGame->OnSameTeam(i, giCurWatchPlayer)) {
            Widgets.push_back(new iconWidget(67 + allies * 15, 102, 15, 20,
                id++, "itgflags.def", i, 0, false, 0,
                widget::ICON_WIDGET));
            allies++;
        } else {
            Widgets.push_back(new iconWidget(67 + enemies * 15, 133, 15, 20,
                id++, "itgflags.def", i, 0, false, 0,
                widget::ICON_WIDGET));
            enemies++;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

// The active player's crest sits beside two superimposed sprites.
// HourSand loops, while HourGlas tracks how much movement has been used.
TBottomViewEnemyTurn::TBottomViewEnemyTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int id = BOTTOM_VIEW_ENEMY_TURN_ID;
    int i;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatNx.pcx", widget::BITMAP_BORDER));

    m_crest = new iconWidget(20, 51, 58, 64, id++, "crest58.def",
        giCurPlayer, 0, false, 0, widget::ICON_WIDGET);
    Widgets.push_back(m_crest);

    m_sand = new iconWidget(98, 51, 58, 64, id++, "HourSand.def",
        0, 0, false, 0, widget::ICON_WIDGET);
    m_sand->SetIconFrame(0);
    Widgets.push_back(m_sand);

    m_frame = 0;
    m_frameDelay = 50;

    m_hourGlass = new iconWidget(98, 51, 58, 64, id++, "HourGlas.def",
        0, 0, false, 0, widget::ICON_WIDGET);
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
            -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new textWidget(0, 123, 176, 31,
            gpCurPlayer->cName, "medfont.fnt", font::PRIMARY,
            -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    }

    for (i = 0; i < Widgets.size(); i++)
        AddWidget(Widgets[i], -1);

    m_lastStepTime = GameTime::Get();
}

// The initial movement budget includes an extra 1000 points per player.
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

    numFrames = m_hourGlass->Sprite->GetNumFrames(0);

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
    if (m_frame >= m_sand->Sprite->GetNumFrames(0))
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
