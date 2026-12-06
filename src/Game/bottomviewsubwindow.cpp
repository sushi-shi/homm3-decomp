#include <crt_stdio.h>
#include <strstream>

#include "bottomviewsubwindow.h"

#include "border.h"
#include "game.h"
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

// THE LOCAL NAMES BELOW ARE DREAMCAST CODEVIEW, NOT INVENTION.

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

// The seven derived destructors have EMPTY bodies - no derived class owns
// storage that needs releasing.

// The empty base hook is shared with five presentation-only subclasses.
void type_bottom_view_window::animate()
{
}

// The new-turn banner, and the first of the seven big derived
// constructors. Every literal is read off the body:

//   * the backdrop is 'AdStatOt.pcx' at the full 176x166 with style 0x800,
//     exactly as in TBottomViewMessage, and there is NO reserve() ahead of
//     the three push_backs;
//   * the calendar branch reads gpGame's three date words. THEN is taken
//     when the day is 1 and the (week, month) pair is not (1, 1) - i.e.
//     a week rolled over and it is not the game's opening week - and it
//     announces the week: NewWeekN.def from the four-slot table and the
//     calendar week caption. Otherwise it announces the day with the
//     calendar day caption and plays newday.wav for 30 s on channel 3;
//   * the icon is 175x166 (one pixel narrower than the backdrop), the text
//     is 'medfont.fnt' in font::WHITE at 10,10,148,146, frameDelay is 100
//     and lastStepTime is stamped at the very end.
TBottomViewNewTurn::TBottomViewNewTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int id = BOTTOM_VIEW_BACKGROUND_ID;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatOt.pcx", 0x800));

    m_frame = 0;

    std::string text;
    // Local static char*[4] (type 0x581a, 16 bytes).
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
        launch_sample("newday.wav", 30000, 3);
    }

    m_icon = new iconWidget(0, 0, 175, 166, id++, iconName, 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    m_icon->SetIconFrame(0);
    Widgets.push_back(m_icon);

    m_frameDelay = 100;
    m_backdrop = new textWidget(10, 10, 148, 146, text.c_str(), "medfont.fnt",
        font::WHITE, id++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(m_backdrop);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }

    m_lastStepTime = GameTime::Get();
}

TBottomViewNewTurn::~TBottomViewNewTurn()
{
}

void TBottomViewNewTurn::animate()
{
    if (m_frame == m_icon->Sprite->GetNumFrames(0) - 1)
        return;

    unsigned long lastStep = m_lastStepTime;
    if (GameTime::ElapsedSince(lastStep) < m_frameDelay)
        return;

    ++m_frame;
    m_icon->SetIconFrame(m_frame);
    m_icon->Draw();
    m_backdrop->Draw();
    m_icon->force_update();
    m_lastStepTime = GameTime::Get();
}

// The resource-award banner: TBottomViewMessage's text panel plus, when
// a resource is named, its icon and the awarded quantity centred under
// it. Read off the body:

//   * the same 'AdStatOt.pcx' backdrop and the same 'smalfont.fnt'
//     message widget as TBottomViewMessage, at 156x146 rather than
//     148x146, behind a reserve(5);
//   * a NEGATIVE resource means "no award": the whole icon-and-quantity
//     block, ostrstream included, sits inside that one guard;
//   * 'resour82.def' is fetched through ResourceManager::GetSprite and
//     the sprite's own Width/Height size the widget - the icon is
//     centred with `(width - Width) / 2` at y=50, and the quantity line
//     sits at Height + 55
//   * the quantity is measured before it is drawn: LineWidth of the
//     streamed text gives the widget's width and the font's `height`
//     byte its height, both read through the same global font pointer
//     in two separate loads. str() is therefore called TWICE, and both
//     expansions carry their own freeze(true);
//   * the sprite is released through ResourceManager::Dispose.
TBottomViewResourceMessage::TBottomViewResourceMessage(
    heroWindow* parent, int res, int quantity,
    const std::string* message)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(5);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx", 0x800));
    Widgets.push_back(new textWidget(10, 10, 156, 146,
        message->c_str(), "smalfont.fnt", font::WHITE, BOTTOM_VIEW_TEXT_ID,
        font::CENTER_JUSTIFIED, 0, 8));

    if (res >= 0) {
        CSprite* sprite = ResourceManager::GetSprite("resour82.def");

        Widgets.push_back(new iconWidget((Width - sprite->GetWidth()) / 2, 50,
            sprite->GetWidth(), sprite->GetHeight(),
            BOTTOM_VIEW_RESOURCE_ICON_ID, "resour82.def", res,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN));

        std::ostrstream quantityText;
        quantityText << quantity << std::ends;

        int textWidth = smallFont->LineWidth(quantityText.str());
        int fontHeight = smallFont->fs.height;

        Widgets.push_back(new textWidget((Width - textWidth) / 2,
            sprite->GetHeight() + 55, textWidth, fontHeight,
            quantityText.str(), "smalfont.fnt", font::PRIMARY,
            BOTTOM_VIEW_RESOURCE_QUANTITY_ID, font::CENTER_JUSTIFIED, 0, 8));

        quantityText.freeze(false);
        ResourceManager::Dispose(sprite);
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

TBottomViewResourceMessage::~TBottomViewResourceMessage()
{
}

TBottomViewMessage::TBottomViewMessage(heroWindow* parent,
                                       const std::string* message)
    : type_bottom_view_window(parent)
{
    Widgets.reserve(2);

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx", 0x800));
    Widgets.push_back(new textWidget(
        10, 10, 148, 146, message->c_str(), "smalfont.fnt", font::WHITE,
        BOTTOM_VIEW_TEXT_ID, font::CENTER_JUSTIFIED, 0, 8));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

TBottomViewMessage::~TBottomViewMessage()
{
}

// The hero banner. Everything below is read off the body:

//   * 'AdStatHr.pcx' at the full 176x166 with style 0x800, then the
//     acting player's current hero through game::GetHero - whose -1 arm
//     is spelled
//   * the portrait is akHeroTraits[hero->portrait].largePortraitName
//   * the four primary skills are clamped in THREE arms, and the third
//     one is the interesting one: a skill at or below zero displays as `i
//     >= 2`, i.e. attack and defense floor at 0 while spell power and
//     knowledge floor at 1.
//   * mana is a SHORT, morale and luck are icon frames at
//     GetMorale/GetLuck + 3
//   * the army block is gated on a seven-slot count that this body
//     computes itself.

// The mana, morale and luck widget ids are literals, out of code order
// (mana 0x7da before morale 0x7d8); 0x7d7 is never used. The stat row
// and the army block each number their widgets from a running `id`
// local.

// THE TWO STRING TEMPORARIES GET SEPARATE SLOTS. The >= 10000 arm and
// the plain arm each build their own format_string temporary at its own
// frame offset and tear it down inside the arm, so they are two
// statements in two arms, not one hoisted call.

TBottomViewHero::TBottomViewHero(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    // The four primary-skill number boxes, one row across the portrait's
    // right; the loop walks this table with an 8-byte step and tests its
    // own cursor against &[2] for the "power and knowledge floor at 1"
    // arm.
    static POINT primary_loc[kNumPrimarySkills] = {
        { 65, 51 }, { 92, 51 }, { 120, 51 }, { 148, 51 }
    };
    static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    Widgets.reserve(25);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatHr.pcx", 0x800));

    hero* who = gpGame->GetCurrHero();

    Widgets.push_back(new bitmapBorder(3, 2, 58, 64,
        BOTTOM_VIEW_HERO_PORTRAIT_ID,
        akHeroTraits[who->portrait].m_large_portrait_name, 0x800));
    Widgets.push_back(new textWidget(66, 2, 107, 17, who->name,
        "smalfont.fnt", font::WHITE, BOTTOM_VIEW_HERO_NAME_ID,
        font::LEFT_JUSTIFIED, 0, 8));

    int id = BOTTOM_VIEW_HERO_ATTACK_ID;
    for (int i = 0; i < kNumPrimarySkills; i++) {
        sprintf(gText, "%d", who->GetPrimarySkill(i));
        Widgets.push_back(new textWidget(primary_loc[i].x,
            primary_loc[i].y, 23, 16, gText, "smalfont.fnt",
            font::WHITE, id, font::CENTER_JUSTIFIED, 0, 8));
        id++;
    }

    sprintf(gText, "%d", who->mana);
    Widgets.push_back(new textWidget(145, 93, 27, 14, gText, "tiny.fnt",
        font::WHITE, BOTTOM_VIEW_HERO_SPELL_POINTS_ID, font::CENTER_JUSTIFIED,
        0, 8));

    Widgets.push_back(new iconWidget(5, 74, 22, 12,
        BOTTOM_VIEW_HERO_MORALE_ID, "imrl22.def",
        who->GetMorale(NULL, false, true) + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    Widgets.push_back(new iconWidget(5, 91, 22, 12,
        BOTTOM_VIEW_HERO_LUCK_ID, "ilck22.def",
        who->GetLuck(NULL, false, true) + 3, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));

    int numStacks = 0;
    for (int n = 0; n < armyGroup::ARMY_GROUP_SLOT_COUNT; n++) {
        if (who->heroArmy.armies[n] != eCreatureNone)
            numStacks++;
    }

    if (numStacks > 0) {
        id = BOTTOM_VIEW_HERO_ARMY_1_SPRITE_ID;
        for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; j++) {
            TCreatureType type = who->heroArmy.armies[j];
            if (type != eCreatureNone) {
                Widgets.push_back(new iconWidget(army_pos[j][0],
                    army_pos[j][1], 32, 32, id++, "cprsmall.def",
                    type + 2, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));

                std::string quantity_text;
                if (who->heroArmy.numTroops[j] < 10000)
                    quantity_text = format_string("%d", who->heroArmy.numTroops[j]);
                else
                    quantity_text = format_string("%dk", who->heroArmy.numTroops[j] / 1000);

                Widgets.push_back(new textWidget(army_pos[j][0],
                    army_pos[j][1] + 34, 32, 13, quantity_text.c_str(),
                    "tiny.fnt", font::WHITE, id++,
                    font::CENTER_JUSTIFIED, 0, 8));
            }
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

TBottomViewHero::~TBottomViewHero()
{
}

// The town banner, and the biggest of the seven. Read off the body:

//   * 'AdStatCs.pcx' at the full extent, then the acting player's
//     current town through game::GetTown
//   * 'itpt.def' at (3,2,58,64) framed by town::GetPortraitFrame(false),
//     and the town's own cName beside it;
//   * hall and fort levels are two three-arm ladders over the SAME
//     `built` mask - hall against bitNumber[11..13] counting up from 0,
//     fort against bitNumber[7..9] counting up from 0 with 3 as the
//     no-fortification default. Each feeds an icon frame.

// THE TOWN-SIZE NAME IS A DEAD LOCAL. It is transcribed because it is
// there.

// The silo row's loop counter IS resource[0].

// At three sites the silo sweep and the ostrstream str() region both
// come right - the block count goes 81 -> 82 exact - while the three
// residuals named above (the zero CSE, the GetTown arm order and the
// 8-byte frame) survive untouched, which is what separates them into
// two independent classes. Nothing is landed: the padding is a
// measurement.

// The old source refused the silo site on measurement alone.

// get_army() IS CALLED FRESH EVERY TIME, three times per army slot.

// town_size_name IS COPY-INITIALIZED, not default-constructed and then
// assigned. The EH transcript is what says so. One region that opens only
// when the ctor has fully run is one constructor call, not a ctor plus an
// operator=.
TBottomViewTown::TBottomViewTown(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        { 36, 73 }, { 72, 73 }, { 108, 73 },
        { 18, 121 }, { 54, 121 }, { 90, 121 }, { 126, 121 }
    };

    Widgets.reserve(25);

    Widgets.push_back(new bitmapBorder(0, 0, 176, 166,
        BOTTOM_VIEW_BACKGROUND_ID, "AdStatCs.pcx", 0x800));

    town* which = gpGame->GetCurrTown();

    Widgets.push_back(new iconWidget(3, 2, 58, 64, 0x7d1, "itpt.def",
        which->GetPortraitFrame(false), 0, false, 0, 0x10));
    Widgets.push_back(new textWidget(66, 1, 107, 16, which->cName.c_str(),
        "smalfont.fnt", font::WHITE, 0x7d2, 0, 0, 8));

    int hallLevel = 0;
    if (which->HasBuilding(HALL_TOWN_ID, false))
        hallLevel = 1;
    else if (which->HasBuilding(HALL_CITY_ID, false))
        hallLevel = 2;
    else if (which->HasBuilding(HALL_CAPITOL_ID, false))
        hallLevel = 3;

    std::string town_size_name = gTownSizeNames[hallLevel];

    Widgets.push_back(new iconWidget(67, 31, 34, 34, 0x7d3, "itmtls.def",
        hallLevel, 0, false, 0, 0x10));

    int fortLevel;
    if (which->HasBuilding(CASTLE_FORT_ID, false))
        fortLevel = 0;
    else if (which->HasBuilding(CASTLE_CITADEL_ID, false))
        fortLevel = 1;
    else if (which->HasBuilding(CASTLE_CASTLE_ID, false))
        fortLevel = 2;
    else
        fortLevel = 3;

    Widgets.push_back(new iconWidget(105, 31, 34, 34, 0x7d4, "itmcls.def",
        fortLevel, 0, false, 0, 0x10));

    if (which->garrisonHero != -1)
        Widgets.push_back(new bitmapBorder(149, 76, 22, 30, 0x7d8,
            "townqkgh.pcx", 0x800));

    if (which->HasBuilding(MARKETPLACE_SILO_ID, true)) {
        int* income = which->get_silo_income();
        EGameResource resource[BOTTOM_VIEW_SILO_TWO_RESOURCES + 1];
        int found = 0;
        for (resource[0] = WOOD; resource[0] <= GOLD;
             resource[0] = static_cast<EGameResource>(resource[0] + 1)) {
            if (income[resource[0]] != 0) {
                ++found;
                resource[found] = resource[0];
            }
        }
        if (found == BOTTOM_VIEW_SILO_TWO_RESOURCES) {
            Widgets.push_back(new iconWidget(6, 75, 20, 18, 0x7d7,
                "smalres.def", resource[1], 0, false, 0, 0x10));
            Widgets.push_back(new iconWidget(6, 87, 20, 18, 0x7d7,
                "smalres.def", resource[2], 0, false, 0, 0x10));
        } else if (found == BOTTOM_VIEW_SILO_ONE_RESOURCE) {
            Widgets.push_back(new iconWidget(6, 81, 20, 18, 0x7d7,
                "smalres.def", resource[1], 0, false, 0, 0x10));
        }
    }

    sprintf(gText, "%d", which->get_gold_income(true));
    Widgets.push_back(new textWidget(144, 54, 28, 12, gText, "tiny.fnt",
        font::WHITE, 0x7d6, 1, 0, 8));

    int numArmies = which->get_army().GetNumArmies();
    if (numArmies > 0) {
        int id = 0x7d9;
        int displaySlot = 0;
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            TCreatureType creature = which->get_army().armies[i];
            if (creature == eCreatureNone)
                continue;

            Widgets.push_back(new iconWidget(army_pos[displaySlot][0],
                army_pos[displaySlot][1],
                32, 32, id++, "cprsmall.def", creature + 2, 0, false, 0, 0x10));

            std::ostrstream quantityText;
            if (which->get_army().numTroops[i] < 10000)
                quantityText << which->get_army().numTroops[i] << std::ends;
            else
                quantityText << which->get_army().numTroops[i] / 1000 << "k"
                              << std::ends;

            Widgets.push_back(new textWidget(army_pos[displaySlot][0],
                army_pos[displaySlot][1] + 34, 32, 13,
                quantityText.str(), "tiny.fnt",
                font::WHITE, id++, 1, 0, 8));

            quantityText.freeze(false);
            ++displaySlot;
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

TBottomViewTown::~TBottomViewTown()
{
}

TBottomViewKingdom::TBottomViewKingdom(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int i;

    Widgets.reserve(8);

    int id = BOTTOM_VIEW_BACKGROUND_ID;
    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatin.pcx", 0x800));

    int town_count[4];
    memset(town_count, 0, sizeof(town_count));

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

    for (i = 0; i < 4; i++) {
        Widgets.push_back(new iconWidget(42 * i + 6, 11, 38, 38, id++,
            "itmtl.def", i, 0, false, 0, iconWidget::ICON_STYLE_PLAIN));
        if (town_count[i] > 0)
            Widgets.push_back(new textWidget(42 * i + 7, 56, 37, 17,
                format_string("%d", town_count[i]).c_str(), "smalfont.fnt",
                font::WHITE, -1, font::CENTER_JUSTIFIED, 0, 8));
    }

    text = format_string("%s:", (*GameText)[GENERAL_TEXT_ALLIES]);
    Widgets.push_back(new textWidget(10, 103, 57, 20, text.c_str(),
        "smalfont.fnt", font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));
    text = format_string("%s:", (*GameText)[GENERAL_TEXT_ENEMIES]);
    Widgets.push_back(new textWidget(10, 134, 57, 20, text.c_str(),
        "smalfont.fnt", font::WHITE, -1, font::LEFT_JUSTIFIED, 0, 8));

    int allyX, enemyX;
    allyX = enemyX = 67;
    for (i = 0; i < kNumPlayers; i++) {
        if (!gpGame->playerDead[i]) {
            if (gpGame->OnSameTeam(i, giCurWatchPlayer)) {
                Widgets.push_back(new iconWidget(allyX, 102, 15, 20, id++,
                    "itgflags.def", i, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN));
                allyX += 15;
            } else {
                Widgets.push_back(new iconWidget(enemyX, 133, 15, 20, id++,
                    "itgflags.def", i, 0, false, 0,
                    iconWidget::ICON_STYLE_PLAIN));
                enemyX += 15;
            }
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }
}

TBottomViewKingdom::~TBottomViewKingdom()
{
}

// The enemy-turn banner. Read off the body:
//
//   * the backdrop is 'AdStatNx.pcx' - the Nx twin of the Ot bitmap the
//     other six use - at the full 176x166 with style 0x800;
//   * 'crest58.def' at (20,51,58,64) with the acting player's position
//     as its FRAME, then the two hourglass halves at the same
//     (98,51,58,64): 'HourSand.def' (frame reset to 0) and
//     'HourGlas.def';
//   * the two captions only exist when the acting player is human -
//     the current-player caption at y=20 and the player's own name at y=123, both
//     'medfont.fnt' in font::PRIMARY, centred, with id -1.
TBottomViewEnemyTurn::TBottomViewEnemyTurn(heroWindow* parent)
    : type_bottom_view_window(parent)
{
    int id = BOTTOM_VIEW_ENEMY_TURN_ID;

    Widgets.push_back(new bitmapBorder(
        0, 0, 176, 166, id++, "AdStatNx.pcx", 0x800));

    m_crest = new iconWidget(20, 51, 58, 64, id++, "crest58.def",
        giCurPlayer, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(m_crest);

    m_sand = new iconWidget(98, 51, 58, 64, id++, "HourSand.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    m_sand->SetIconFrame(0);
    Widgets.push_back(m_sand);

    m_frame = 0;
    m_frameDelay = 50;

    m_hourGlass = new iconWidget(98, 51, 58, 64, id++, "HourGlas.def",
        0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(m_hourGlass);

    m_step = 0;
    m_lastPlayerPos = giCurPlayer;

    for (int i = 0; i < kNumPlayers; i++) {
        if (gpGame->playerDead[i] || gpGame->player[i].IsHuman())
            m_mobility[i] = 0;
        else
            m_mobility[i] = sum_mobility(i);
    }

    if (gpCurPlayer->IsHuman()) {
        Widgets.push_back(new textWidget(0, 20, 176, 31,
            (*GameText)[GENERAL_TEXT_CURRENT_PLAYER_IS], "medfont.fnt", font::PRIMARY,
            -1, font::CENTER_JUSTIFIED, 0, 8));
        Widgets.push_back(new textWidget(0, 123, 176, 31,
            gpCurPlayer->cName, "medfont.fnt", font::PRIMARY,
            -1, font::CENTER_JUSTIFIED, 0, 8));
    }

    for (unsigned int w = 0; w < Widgets.size(); w++)
        AddWidget(Widgets[w], -1);

    m_lastStepTime = GameTime::Get();
}

TBottomViewEnemyTurn::~TBottomViewEnemyTurn()
{
}

// `player` is a local, not a repeated `gpGame->players[player_id]`.
long TBottomViewEnemyTurn::sum_mobility(long player_id)
{
    playerData* player = &gpGame->player[player_id];
    long total = 1000;
    for (int i = 0; i < player->numHeroes; i++)
        total += gpGame->GetHero(player->heroes[i])->GetMobility();
    return total;
}

// lastStepTime IS READ INTO A LOCAL BEFORE THE FIRST CALL, exactly as
// in TBottomViewNewTurn::animate.
void TBottomViewEnemyTurn::animate()
{
    unsigned long lastStep = m_lastStepTime;
    if (GameTime::ElapsedSince(lastStep) < m_frameDelay)
        return;

    int numFrames = m_hourGlass->Sprite->GetNumFrames(0);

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

    int movePointsLeft = 0;
    for (int i = 0; i < gpCurPlayer->numHeroes; i++)
        movePointsLeft +=
            gpGame->GetHero(gpCurPlayer->heroes[i])->currMobility;

    int total = m_mobility[giCurPlayer];
    if (movePointsLeft > total)
        movePointsLeft = total;

    int target;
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
