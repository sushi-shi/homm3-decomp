#include <string.h>

#include "questlogwindow.h"

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "armygrp.h"
#include "border.h"
#include "era.h"
#include "era_quest_log.h"
#include "button.h"
#include "creaturetype.h"
#include "csprite.h"
#include "dialogbox.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "herotraits.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "screengeometry.h"
#include "seerhut.h"
#include "slider.h"
#include "terrain.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

static TQuestLogWindow* g_questLogWnd;
static bool DoQuestList(i32 player);

static void QuestSliderCallback(i32 state, heroWindow* parent_window)
{
    g_questLogWnd->m_firstVisibleQuest = state;
    g_questLogWnd->UpdateQuestLocators();
    g_questLogWnd->DrawWindow(true);
}

TQuestLogWindow::TQuestLogWindow()
  : CAdvPopup(gScreen.originX + 205, gScreen.originY + 32, 389, 535, SAVEBACK),
    m_firstVisibleQuest(0)
{
    Widgets.reserve(20);
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, "QuestLog.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(
        45, 122, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 1, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 142, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 2, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 162, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 3, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 182, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 4, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 202, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 5, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 222, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 6, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 242, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 7, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 262, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 8, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 282, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 9, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 302, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 10, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 322, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 11, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 342, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 12, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 362, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 13, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 382, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 14, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 402, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 15, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        45, 422, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 16, font::CENTER_JUSTIFIED));

    Widgets.push_back(new slider(
        335, 112, SLIDER_FRAME_SIZE, 343, QUEST_LOG_SLIDER_ID, 10, QuestSliderCallback,
        slider::BROWN, QUEST_LOG_VISIBLE_ROWS));
    Widgets.push_back(new button(
        324, 470, 32, 32, DIALOG_RETURN_OK, "QLexit.def",
        button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER));

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TQuestLogWindow::~TQuestLogWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The slider gives the top entry in the filtered list. Decode the
// map object at that position plus the visible row number.
void TQuestLogWindow::UpdateQuestLocator(i32 i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    if (m_firstVisibleQuest + i < m_questLogList.size()) {
        i32 quest = m_questLogList[m_firstVisibleQuest + i];

        if (quest >= gpGame->worldMap.SeerHutList.size()) {
            quest -= gpGame->worldMap.SeerHutList.size();
            type_quest_guard& guard = gpGame->worldMap.m_questGuardList[quest];
            strcpy(gText, guard.get_log_text().c_str());
        } else {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[quest];
            strcpy(gText, hut.get_log_text().c_str());
        }

        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = i + 1;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        BroadcastMessage(msg);
    }
}

void TQuestLogWindow::UpdateQuestLocators()
{
    for (i32 i = 0; i < QUEST_LOG_VISIBLE_ROWS; ++i)
        UpdateQuestLocator(i);
}

i32 TQuestLogWindow::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    return TrueFalseDialogHandler(msg);
}

// Collect the player's visible quests in map order, huts before guards.
// For a map with three huts and two guards the entry numbers are
//
//       hut 0    hut 1    hut 2    guard 0    guard 1
//         0        1        2         3          4
//
// A player who knows only hut 2 and guard 0 sees entries 2 and 3.
// The slider clamps a nonpositive resolution to a single position.
bool DoQuestLog(i32 player)
{
    if (gHDOptions.active)
        return DoQuestList(player);

    if (Era::plugins()) {
        Era::questLog(player);
        return Era::questChosen();
    }

    i32 i;
    message msg;

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    g_questLogWnd = new TQuestLogWindow;
    if (!g_questLogWnd)
        MemError();

    i32 numberSeerHuts = gpGame->worldMap.SeerHutList.size();
    for (i = 0; i < numberSeerHuts; ++i) {
        TSeerHut& hut = gpGame->worldMap.SeerHutList[i];
        if (hut.has_log_text() && hut.has_quest(player))
            g_questLogWnd->m_questLogList.push_back(i);
    }

    for (i = 0; i < gpGame->worldMap.m_questGuardList.size(); ++i) {
        type_quest_guard& guard = gpGame->worldMap.m_questGuardList[i];
        if (guard.has_log_text() && guard.has_quest(player))
            g_questLogWnd->m_questLogList.push_back(i + numberSeerHuts);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_SLIDER_RESOLUTION;
    msg.codeY = TQuestLogWindow::QUEST_LOG_SLIDER_ID;
    msg.extra = g_questLogWnd->m_questLogList.size()
        - (TQuestLogWindow::QUEST_LOG_VISIBLE_ROWS - 1);
    g_questLogWnd->BroadcastMessage(msg);

    g_questLogWnd->UpdateQuestLocators();
    g_questLogWnd->DoModal(false);
    delete g_questLogWnd;
    return false;
}

// The HD edition's quest log, in window pixels.
enum {
    QUEST_LIST_TITLE_HEIGHT = 64,
    // The first frame's row and the distance between rows. A frame
    // starts 6 rows down its row and is 92 high, so neighbours share
    // two rows.
    QUEST_LIST_FIRST_ROW = 54,
    QUEST_LIST_ROW_HEIGHT = 90,
    QUEST_LIST_FRAME_X = 30,
    QUEST_LIST_FRAME_Y = 6,
    QUEST_LIST_FRAME_HEIGHT = 92,
    QUEST_LIST_PLACE_X = 29,
    // The name stands on the bottom of its box, the days left at the top
    // of theirs.
    QUEST_LIST_NAME_X = 131,
    QUEST_LIST_NAME_WIDTH = 112,
    QUEST_LIST_NAME_HEIGHT = 82,
    QUEST_LIST_DAYS_Y = 44,
    QUEST_LIST_DAYS_HEIGHT = 46,
    // The requirement starts here. Level, skill and artifact slots are
    // 54 apart; creatures, resources and the single pictures take 62.
    QUEST_LIST_GOAL_X = 291,
    QUEST_LIST_SLOT_STEP = 54,
    QUEST_LIST_WIDE_SLOT_STEP = 62,
    // A slot with a figure under it ends this far down its row.
    QUEST_LIST_LABELLED_SLOT_BOTTOM = 74,
    QUEST_LIST_LABEL_HEIGHT = 18,
    // The mark in the corner of a defeated hero's or monster's picture.
    QUEST_LIST_MARK_SIZE = 18,
    QUEST_LIST_MARK_FRAME = 1,
    QUEST_LIST_RESOURCE_X = 13,
    QUEST_LIST_RESOURCE_Y = 33,
    QUEST_LIST_RESOURCE_LABEL_Y = 72,
    // An artifact's or a skill's picture stands this far inside its slot.
    QUEST_LIST_SLOT_RIM = 2,
    // The frame of a row's pictures until ShowEntry gives them a quest's.
    QUEST_LIST_START_FRAME = 0,
    // TwCrPort.def starts its creatures at this frame.
    QUEST_LIST_FIRST_CREATURE_FRAME = 2,
    // The window and a frame are wider than the widest requirement by
    // these; the window is 92 high a row and 152 more.
    QUEST_LIST_WINDOW_MARGIN = 368,
    QUEST_LIST_FRAME_MARGIN = 294,
    QUEST_LIST_HEIGHT_BASE = 152,
    QUEST_LIST_SLIDER_FROM_RIGHT = 46,
    QUEST_LIST_SLIDER_Y = 60,
    QUEST_LIST_SLIDER_PAGE = 18,
    // The close button is under the slider, its box one pixel larger.
    QUEST_LIST_CLOSE_FROM_RIGHT = 93,
    QUEST_LIST_CLOSE_GAP = 12,
    QUEST_LIST_STATUS_X = 8,
    QUEST_LIST_STATUS_FROM_BOTTOM = 26,
    // The window is centred on the screen less its shadow, then raised.
    QUEST_LIST_RAISE = 16,
    // The slider is usable from this many quests, whatever the rows.
    QUEST_LIST_SCROLL_FROM = 5
};

static TQuestListWindow* g_questListWindow;

// An icon the size of its picture.
static iconWidget* NewQuestIcon(i32 x, i32 y, i32 id, const char* name,
                                i32 frame)
{
    iconWidget* icon = new iconWidget(x, y, 0, 0, id, name, frame);
    if (icon->Sprite) {
        icon->width = static_cast<i16>(icon->Sprite->GetWidth());
        icon->height = static_cast<i16>(icon->Sprite->GetHeight());
    }
    return icon;
}

// A picture the size of its bitmap.
static bitmapBorder* NewQuestPicture(i32 x, i32 y, i32 id, const char* name)
{
    bitmapBorder* picture =
        new bitmapBorder(x, y, 0, 0, id, name, widget::BITMAP_BORDER);
    picture->width = static_cast<i16>(picture->GetRealWidth());
    picture->height = static_cast<i16>(picture->GetRealHeight());
    return picture;
}

static textWidget* NewQuestLabel(i32 x, i32 y, i32 width, const char* fontName,
                                 u32 justify)
{
    return new textWidget(x, y, width, QUEST_LIST_LABEL_HEIGHT, "", fontName,
                          font::PRIMARY, NO_WIDGET_ID, justify);
}

// The requirement pictures of a quest are this wide; at most eight
// artifacts and seven creature stacks are shown.
i32 TQuestListWindow::GoalWidth(const type_quest* quest)
{
    i32 count = 0;
    i32 i;
    switch (quest->get_type()) {
    case eQuestAchieveExperienceLevel:
        return QUEST_LIST_SLOT_STEP;
    case eQuestAchievePrimarySkillLevel: {
        const type_skill_quest* skills =
            static_cast<const type_skill_quest*>(quest);
        for (i = 0; i < kNumPrimarySkills; ++i) {
            if (skills->m_requiredSkills[i] != 0)
                ++count;
        }
        return count * QUEST_LIST_SLOT_STEP;
    }
    case eQuestDefeatHero:
    case eQuestDefeatMonster:
    case eQuestBeASpecificHero:
    case eQuestBelongToASpecificPlayer:
        return QUEST_LIST_WIDE_SLOT_STEP;
    case eQuestBringArtifacts:
        count = static_cast<i32>(
            static_cast<const type_artifact_quest*>(quest)->m_artifacts.size());
        return min(count, static_cast<i32>(ARTIFACT_SLOTS)) * QUEST_LIST_SLOT_STEP;
    case eQuestBringCreatures:
        count = static_cast<i32>(
            static_cast<const type_creature_quest*>(quest)->m_counts.size());
        return min(count, static_cast<i32>(CREATURE_SLOTS))
            * QUEST_LIST_WIDE_SLOT_STEP;
    case eQuestBringResources: {
        const type_resource_quest* resources =
            static_cast<const type_resource_quest*>(quest);
        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (resources->m_resources[i] != 0)
                ++count;
        }
        return count * QUEST_LIST_WIDE_SLOT_STEP;
    }
    default:
        return 0;
    }
}

// Every hut and guard whose quest the player has heard and can still
// finish, in the order of the map's objects. A hut or guard is found by
// the cell its object is entered from.
void TQuestListWindow::CollectQuests(i32 player)
{
    NewfullMap& map = gpGame->worldMap;
    const i32 lowestLevel = gpGame->GetNumMapLevels() - 1;
    for (i32 i = 0; i < static_cast<i32>(map.Objects.size()); ++i) {
        const CObject& object = map.Objects[i];
        i32 x;
        i32 y;
        object.FindTrigger(x, y);
        const i32 z = object.z < lowestLevel ? object.z : lowestLevel;
        if (!map.contains(x, y, z))
            continue;
        const NewmapCell* cell = map.cell(x, y, z);
        const u32 index = cell->get_map_extraInfo();
        TEntry entry;
        if (cell->get_map_object() == SEER && index < map.SeerHutList.size()) {
            const TSeerHut& hut = map.SeerHutList[index];
            if (!hut.has_quest(player))
                continue;
            entry.quest = hut.get_quest();
            entry.name = format_string(
                (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT], hut.GetName());
        } else if (cell->get_map_object() == QUEST_GUARD
                   && index < map.m_questGuardList.size()) {
            const type_quest_guard& guard = map.m_questGuardList[index];
            if (!guard.has_quest(player))
                continue;
            entry.quest = guard.get_quest();
            entry.name = gQuickViewText[QUEST_GUARD];
        } else {
            continue;
        }
        if (entry.quest->deadline_expired())
            continue;
        entry.picture = map.ObjectTypes[object.TypeID].ImageName;
        entry.place = type_point(x, y, z);
        m_entries.push_back(entry);
    }
}

// The widgets of row r, hidden until ShowRows fills them. The pictures
// stand on the row's bottom line, 90 rows down; the quest's frame goes
// over the requirement, and the place and monster pictures, which take
// clicks, over the frame.
void TQuestListWindow::AddRow(i32 r, i32 frameWidth)
{
    TRow& row = m_row[r];
    const i32 id = (r + 1) * ROW_ID_STEP;
    const i32 top = QUEST_LIST_FIRST_ROW + r * QUEST_LIST_ROW_HEIGHT;
    const i32 bottom = top + QUEST_LIST_ROW_HEIGHT;
    i32 i;

    row.place = NewQuestIcon(QUEST_LIST_PLACE_X, top, id + PLACE_ID,
                             "AVXseer0.def", QUEST_LIST_START_FRAME);
    row.place->y = static_cast<i16>(bottom - row.place->height);
    row.name = new textWidget(QUEST_LIST_NAME_X, top, QUEST_LIST_NAME_WIDTH,
        QUEST_LIST_NAME_HEIGHT, "", "smalfont.fnt", font::PRIMARY,
        id + NAME_ID, font::BOTTOM_JUSTIFIED);
    Widgets.push_back(row.name);
    row.days = new textWidget(QUEST_LIST_NAME_X, top + QUEST_LIST_DAYS_Y,
        QUEST_LIST_NAME_WIDTH, QUEST_LIST_DAYS_HEIGHT, "", "smalfont.fnt",
        font::PRIMARY, id + DAYS_ID, font::LEFT_JUSTIFIED);
    Widgets.push_back(row.days);

    // The level and the skills: a slot, the figure under it and the
    // skill's picture in it.
    const i32 levelSlot = -1;
    for (i = levelSlot; i < SKILL_SLOTS; ++i) {
        const i32 x = QUEST_LIST_GOAL_X + (i < 0 ? 0 : i * QUEST_LIST_SLOT_STEP);
        bitmapBorder* slot = NewQuestPicture(x, top, NO_WIDGET_ID, "artslot.pcx");
        slot->y = static_cast<i16>(
            top + QUEST_LIST_LABELLED_SLOT_BOTTOM - slot->height);
        textWidget* label = NewQuestLabel(x, slot->y + slot->height - 1,
            slot->width, "smalfont.fnt",
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        iconWidget* icon = NewQuestIcon(x + QUEST_LIST_SLOT_RIM,
            slot->y + QUEST_LIST_SLOT_RIM, NO_WIDGET_ID,
            "PSKIL42.def", i < 0 ? i32(PRIMARY_ICON_EXPERIENCE) : i);
        if (i < 0) {
            row.levelSlot = slot;
            row.level = label;
            row.levelIcon = icon;
        } else {
            row.skillSlots[i] = slot;
            row.skills[i] = label;
            row.skillIcons[i] = icon;
        }
        Widgets.push_back(slot);
        Widgets.push_back(label);
        Widgets.push_back(icon);
    }

    // Any hero's portrait gives the size.
    row.enemyHero = NewQuestPicture(QUEST_LIST_GOAL_X, top, NO_WIDGET_ID,
                                    akHeroTraits[eHeroGier].m_large_portrait_name);
    row.enemyHero->y = static_cast<i16>(bottom - row.enemyHero->height);
    row.enemyHeroMark = NewQuestIcon(
        QUEST_LIST_GOAL_X + row.enemyHero->width - QUEST_LIST_MARK_SIZE,
        row.enemyHero->y + row.enemyHero->height - QUEST_LIST_MARK_SIZE,
        NO_WIDGET_ID, "tpthchk.def", QUEST_LIST_MARK_FRAME);
    Widgets.push_back(row.enemyHero);
    Widgets.push_back(row.enemyHeroMark);

    row.monster = NewQuestIcon(QUEST_LIST_GOAL_X, top, id + MONSTER_ID,
                               "TwCrPort.def", QUEST_LIST_START_FRAME);
    row.monster->y = static_cast<i16>(bottom - row.monster->height);
    row.monsterMark = NewQuestIcon(
        QUEST_LIST_GOAL_X + row.monster->width - QUEST_LIST_MARK_SIZE,
        row.monster->y + row.monster->height - QUEST_LIST_MARK_SIZE,
        id + MONSTER_MARK_ID, "tpthchk.def", QUEST_LIST_MARK_FRAME);

    for (i = 0; i < ARTIFACT_SLOTS; ++i) {
        const i32 x = QUEST_LIST_GOAL_X + i * QUEST_LIST_SLOT_STEP;
        row.artifactSlots[i] = NewQuestPicture(x, top, NO_WIDGET_ID,
                                               "artslot.pcx");
        row.artifactSlots[i]->y =
            static_cast<i16>(bottom - row.artifactSlots[i]->height);
        row.artifacts[i] = NewQuestIcon(x + QUEST_LIST_SLOT_RIM, top, NO_WIDGET_ID,
                                        "Artifact.def", QUEST_LIST_START_FRAME);
        row.artifacts[i]->y = static_cast<i16>(
            bottom - QUEST_LIST_SLOT_RIM - row.artifacts[i]->height);
        Widgets.push_back(row.artifactSlots[i]);
        Widgets.push_back(row.artifacts[i]);
    }

    for (i = 0; i < CREATURE_SLOTS; ++i) {
        const i32 x = QUEST_LIST_GOAL_X + i * QUEST_LIST_WIDE_SLOT_STEP;
        row.creatures[i] = NewQuestIcon(x, top, NO_WIDGET_ID,
                                        "TwCrPort.def", QUEST_LIST_START_FRAME);
        row.creatures[i]->y =
            static_cast<i16>(bottom - row.creatures[i]->height);
        row.creatureCounts[i] = NewQuestLabel(x,
            bottom - QUEST_LIST_LABEL_HEIGHT, row.creatures[i]->width,
            "verd10b.fnt", font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        Widgets.push_back(row.creatures[i]);
        Widgets.push_back(row.creatureCounts[i]);
    }

    for (i = 0; i < RESOURCE_SLOTS; ++i) {
        const i32 x = QUEST_LIST_GOAL_X + i * QUEST_LIST_WIDE_SLOT_STEP;
        row.resources[i] = NewQuestIcon(x + QUEST_LIST_RESOURCE_X,
            top + QUEST_LIST_RESOURCE_Y, NO_WIDGET_ID, "RESOURCE.def", i);
        row.resourceAmounts[i] = NewQuestLabel(x,
            top + QUEST_LIST_RESOURCE_LABEL_Y, QUEST_LIST_WIDE_SLOT_STEP,
            "smalfont.fnt", font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        Widgets.push_back(row.resources[i]);
        Widgets.push_back(row.resourceAmounts[i]);
    }

    row.playerHero = NewQuestPicture(QUEST_LIST_GOAL_X, top, NO_WIDGET_ID,
                                     akHeroTraits[eHeroGier].m_large_portrait_name);
    row.playerHero->y = static_cast<i16>(bottom - row.playerHero->height);
    Widgets.push_back(row.playerHero);
    row.crest = NewQuestIcon(QUEST_LIST_GOAL_X, top, NO_WIDGET_ID,
                             "CREST58.def", QUEST_LIST_START_FRAME);
    row.crest->y = static_cast<i16>(bottom - row.crest->height);
    Widgets.push_back(row.crest);

    // The frame's picture is a box for the place and a box for the
    // requirement, transparent inside; it is cut to the window's width.
    row.frame = new bitmapBorder(QUEST_LIST_FRAME_X, top + QUEST_LIST_FRAME_Y,
        frameWidth, QUEST_LIST_FRAME_HEIGHT, id + FRAME_ID, "QuesLoFr.pcx",
        widget::BITMAP_BORDER);
    if (row.frame->width > row.frame->GetRealWidth())
        row.frame->width = static_cast<i16>(row.frame->GetRealWidth());
    if (row.frame->height > row.frame->GetRealHeight())
        row.frame->height = static_cast<i16>(row.frame->GetRealHeight());
    Widgets.push_back(row.frame);

    Widgets.push_back(row.place);
    Widgets.push_back(row.monster);
    Widgets.push_back(row.monsterMark);
}

TQuestListWindow::TQuestListWindow(i32 player)
    : CAdvPopup(0, 0, 0, 0, SAVEBACK | DROP_SHADOW),
      m_rows(gScreen.height < kHDFullExtensionsHeight ? ROWS_SHORT_SCREEN
                                                      : ROWS_TALL_SCREEN),
      m_top(0), m_status(NULL), m_chosen(false), m_origin(0, 0, 0)
{
    g_questListWindow = this;
    CollectQuests(player);
    const i32 count = static_cast<i32>(m_entries.size());
    i32 goalWidth = QUEST_LIST_SLOT_STEP;
    i32 i;
    for (i = 0; i < count; ++i)
        goalWidth = max(goalWidth, GoalWidth(m_entries[i].quest));

    // Seven creatures or resources ask for 802 pixels: on a screen 800
    // wide the window, and its frames with it, end 10 pixels sooner.
    width = goalWidth + QUEST_LIST_WINDOW_MARGIN;
    if (width > gScreen.width - DropShadowXOffset)
        width = gScreen.width - DropShadowXOffset;
    height = m_rows * QUEST_LIST_FRAME_HEIGHT + QUEST_LIST_HEIGHT_BASE;
    x = max(0, CenteredPopupX(width));
    y = max(0, CenteredPopupY(height) - QUEST_LIST_RAISE);

    AddPlayerFrame(Widgets, width, height, gpGame->GetLocalPlayerGamePos(),
                   FRAME_FIRST_ID, true);
    Widgets.push_back(new textWidget(0, 0, width, QUEST_LIST_TITLE_HEIGHT,
        gAdventureWindowHelp[TAdventureMapWindow::HELP_QUEST_LOG].Rollover,
        "bigfont.fnt", font::PRIMARY, TITLE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    for (i = 0; i < m_rows; ++i)
        AddRow(i, width - (QUEST_LIST_WINDOW_MARGIN - QUEST_LIST_FRAME_MARGIN));

    // From the top of the first frame to the bottom of the last one.
    const i32 sliderHeight = m_rows * QUEST_LIST_ROW_HEIGHT
        + (QUEST_LIST_FRAME_HEIGHT - QUEST_LIST_ROW_HEIGHT);
    slider* scroll = new slider(width - QUEST_LIST_SLIDER_FROM_RIGHT,
        QUEST_LIST_SLIDER_Y, SLIDER_FRAME_SIZE, sliderHeight, SLIDER_ID,
        max(0, count - m_rows + 1), SliderMoved, slider::BROWN,
        QUEST_LIST_SLIDER_PAGE);
    Widgets.push_back(scroll);
    const i32 closeX = width - QUEST_LIST_CLOSE_FROM_RIGHT;
    const i32 closeY = QUEST_LIST_SLIDER_Y + sliderHeight + QUEST_LIST_CLOSE_GAP;
    Widgets.push_back(NewQuestPicture(closeX - 1, closeY - 1, NO_WIDGET_ID,
                                      "box64x32.pcx"));
    button* close = new button(closeX, closeY, 0, 0, DIALOG_RETURN_CANCEL,
        "ICN6432.def", button::eButtonNormal, button::eButtonSelected, false,
        KEYCODE_ESCAPE);
    close->FitToImage();
    Widgets.push_back(close);
    m_status = new bitmapBackedTextWidget(QUEST_LIST_STATUS_X,
        height - QUEST_LIST_STATUS_FROM_BOTTOM, width - 2 * QUEST_LIST_STATUS_X,
        QUEST_LIST_LABEL_HEIGHT, "", "smalfont.fnt", "HD_TStat.pcx",
        font::PRIMARY, STATUS_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
        widget::TEXT_WIDGET);
    Widgets.push_back(m_status);

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
    scroll->enable(count >= QUEST_LIST_SCROLL_FROM);
    ShowRows();
}

TQuestListWindow::~TQuestListWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
    g_questListWindow = NULL;
}

bool TQuestListWindow::Choose(type_point& origin)
{
    DoModal(false);
    origin = m_origin;
    return m_chosen;
}

// Everything but the frame.
void TQuestListWindow::HideRow(TRow& row)
{
    i32 i;
    row.place->hide();
    row.name->hide();
    row.days->hide();
    row.levelSlot->hide();
    row.level->hide();
    row.levelIcon->hide();
    for (i = 0; i < SKILL_SLOTS; ++i) {
        row.skillSlots[i]->hide();
        row.skills[i]->hide();
        row.skillIcons[i]->hide();
    }
    row.enemyHero->hide();
    row.enemyHeroMark->hide();
    row.monster->hide();
    row.monsterMark->hide();
    for (i = 0; i < ARTIFACT_SLOTS; ++i) {
        row.artifactSlots[i]->hide();
        row.artifacts[i]->hide();
    }
    for (i = 0; i < CREATURE_SLOTS; ++i) {
        row.creatures[i]->hide();
        row.creatureCounts[i]->hide();
    }
    for (i = 0; i < RESOURCE_SLOTS; ++i) {
        row.resources[i]->hide();
        row.resourceAmounts[i]->hide();
    }
    row.playerHero->hide();
    row.crest->hide();
}

// The place's picture, name and days left, and the requirement: the
// level; the skills asked for, left to right; the hero or monster to
// defeat, marked; up to eight artifacts; up to seven creature stacks
// with their counts; the resources asked for with their amounts; the
// hero to be; the flag to fly.
void TQuestListWindow::ShowEntry(TRow& row, const TEntry& entry)
{
    const type_quest* quest = entry.quest;
    i32 i;
    i32 shown;

    const i32 bottom = row.place->y + row.place->height;
    row.place->SetSprite(entry.picture.c_str());
    if (row.place->Sprite) {
        row.place->width = static_cast<i16>(row.place->Sprite->GetWidth());
        row.place->height = static_cast<i16>(row.place->Sprite->GetHeight());
    }
    row.place->y = static_cast<i16>(bottom - row.place->height);
    row.place->show();
    row.name->SetText(entry.name.c_str());
    row.name->show();
    if (quest->m_limit < 0) {
        row.days->SetText("");
    } else {
        row.days->SetText(format_string(HDText("QuestLog.Days", "{Days left: %d}"),
            quest->m_limit - gpGame->get_current_turn()).c_str());
    }
    row.days->show();

    switch (quest->get_type()) {
    case eQuestAchieveExperienceLevel:
        row.levelSlot->show();
        row.level->SetText(format_string("%d",
            static_cast<const type_experience_quest*>(quest)->m_requiredLevel)
                               .c_str());
        row.level->show();
        row.levelIcon->show();
        break;
    case eQuestAchievePrimarySkillLevel: {
        const type_skill_quest* skills =
            static_cast<const type_skill_quest*>(quest);
        shown = 0;
        for (i = 0; i < kNumPrimarySkills; ++i) {
            if (skills->m_requiredSkills[i] == 0)
                continue;
            row.skillSlots[shown]->show();
            row.skills[shown]->SetText(
                format_string("%d", skills->m_requiredSkills[i]).c_str());
            row.skills[shown]->show();
            row.skillIcons[shown]->SetIconFrame(
                i == ePriSkillKnowledge ? PSKIL42_KNOWLEDGE_FRAME : i);
            row.skillIcons[shown]->show();
            ++shown;
        }
        break;
    }
    case eQuestDefeatHero: {
        const THeroID target =
            static_cast<const type_defeat_hero_quest*>(quest)->m_targetHero;
        if (target >= 0 && target < kNumHeroes) {
            row.enemyHero->SetImage(
                akHeroTraits[gpGame->GetHero(target)->portrait].m_large_portrait_name);
            row.enemyHero->show();
        }
        row.enemyHeroMark->show();
        break;
    }
    case eQuestDefeatMonster:
        row.monster->SetIconFrame(QUEST_LIST_FIRST_CREATURE_FRAME
            + static_cast<const type_monster_quest*>(quest)->m_creatureType);
        row.monster->show();
        row.monsterMark->show();
        break;
    case eQuestBringArtifacts: {
        const std::vector<TArtifact>& artifacts =
            static_cast<const type_artifact_quest*>(quest)->m_artifacts;
        for (i = 0; i < static_cast<i32>(artifacts.size()) && i < ARTIFACT_SLOTS;
             ++i) {
            row.artifactSlots[i]->show();
            row.artifacts[i]->SetIconFrame(artifacts[i]);
            row.artifacts[i]->show();
        }
        break;
    }
    case eQuestBringCreatures: {
        const type_creature_quest* creatures =
            static_cast<const type_creature_quest*>(quest);
        for (i = 0; i < static_cast<i32>(creatures->m_counts.size())
                    && i < static_cast<i32>(creatures->m_types.size())
                    && i < CREATURE_SLOTS;
             ++i) {
            row.creatures[i]->SetIconFrame(
                QUEST_LIST_FIRST_CREATURE_FRAME + creatures->m_types[i]);
            row.creatures[i]->show();
            row.creatureCounts[i]->SetText(
                format_string("%d", creatures->m_counts[i]).c_str());
            row.creatureCounts[i]->show();
        }
        break;
    }
    case eQuestBringResources: {
        const type_resource_quest* resources =
            static_cast<const type_resource_quest*>(quest);
        shown = 0;
        for (i = 0; i < NUM_RESOURCES; ++i) {
            if (resources->m_resources[i] == 0)
                continue;
            row.resources[shown]->SetIconFrame(i);
            row.resources[shown]->show();
            row.resourceAmounts[shown]->SetText(
                format_string("%d", resources->m_resources[i]).c_str());
            row.resourceAmounts[shown]->show();
            ++shown;
        }
        break;
    }
    case eQuestBeASpecificHero: {
        const THeroID wanted =
            static_cast<const type_be_hero_quest*>(quest)->m_requiredHero;
        if (wanted >= 0 && wanted < kNumHeroes) {
            row.playerHero->SetImage(
                akHeroTraits[gpGame->GetHero(wanted)->portrait].m_large_portrait_name);
            row.playerHero->show();
        }
        break;
    }
    case eQuestBelongToASpecificPlayer:
        row.crest->SetIconFrame(
            static_cast<const type_belong_to_player_quest*>(quest)->m_requiredOwner);
        row.crest->show();
        break;
    default:
        break;
    }
}

// The quests from m_top; frames without a quest stay empty.
void TQuestListWindow::ShowRows()
{
    for (i32 r = 0; r < m_rows; ++r) {
        HideRow(m_row[r]);
        if (m_top + r < static_cast<i32>(m_entries.size()))
            ShowEntry(m_row[r], m_entries[m_top + r]);
    }
}

void TQuestListWindow::SliderMoved(i32 position, heroWindow*)
{
    if (!g_questListWindow)
        return;
    g_questListWindow->m_top = position;
    g_questListWindow->ShowRows();
    g_questListWindow->DrawWindow(true);
}

// The status line: a place, or a monster to defeat, says that a click
// shows it; a frame gives its quest's requirement as the map's hover
// text has it, without the brackets.
const char* TQuestListWindow::HoverText(const widget* hit)
{
    if (!hit || hit->id < ROW_ID_STEP)
        return "";
    const i32 row = hit->id / ROW_ID_STEP - 1;
    const i32 entry = m_top + row;
    if (row >= m_rows || entry >= static_cast<i32>(m_entries.size()))
        return "";
    const type_quest* quest = m_entries[entry].quest;
    const char* showOnMap = HDText("QuestLog.ShowOnMap", "Click to show on map");
    switch (hit->id % ROW_ID_STEP) {
    case PLACE_ID:
        m_statusText = format_string("%s. %s.", m_entries[entry].name.c_str(),
                                     showOnMap);
        return m_statusText.c_str();
    case MONSTER_ID:
    case MONSTER_MARK_ID:
        if (quest->get_type() != eQuestDefeatMonster)
            return "";
        m_statusText = format_string("%s. %s.", GetArmyName(
            static_cast<const type_monster_quest*>(quest)->m_creatureType),
            showOnMap);
        return m_statusText.c_str();
    case FRAME_ID: {
        const std::string text = quest->get_rollover_text();
        m_statusText.erase();
        for (std::string::const_iterator c = text.begin(); c != text.end(); ++c) {
            if (*c != '(' && *c != ')')
                m_statusText += *c;
        }
        return m_statusText.c_str();
    }
    default:
        return "";
    }
}

i32 TQuestListWindow::WindowHandler(message& msg)
{
    const i32 result = CAdvPopup::WindowHandler(msg);
    if (msg.id == MESSAGE_MOUSE_MOVE) {
        const char* text = HoverText(findWidgetPtr(msg.mouseX, msg.mouseY));
        if (strcmp(text, m_status->GetText()) != 0) {
            m_status->SetText(text);
            m_status->Draw();
            gpWindowManager->UpdateScreen(x + m_status->x, y + m_status->y,
                                          m_status->width, m_status->height);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_DESELECT)
        return result;
    if (msg.codeY == DIALOG_RETURN_CANCEL)
        return ExitDialog(msg);

    // A place, its name or its days show the hut or guard; the monster
    // of a monster quest shows the monster.
    const i32 row = msg.codeY / ROW_ID_STEP - 1;
    if (msg.codeY < ROW_ID_STEP || row >= m_rows
        || m_top + row >= static_cast<i32>(m_entries.size()))
        return result;
    const TEntry& entry = m_entries[m_top + row];
    type_point place;
    switch (msg.codeY % ROW_ID_STEP) {
    case PLACE_ID:
    case NAME_ID:
    case DAYS_ID:
        place = entry.place;
        break;
    case MONSTER_ID:
    case MONSTER_MARK_ID:
        if (entry.quest->get_type() != eQuestDefeatMonster)
            return result;
        place = static_cast<const type_monster_quest*>(entry.quest)->m_position;
        break;
    default:
        return result;
    }
    m_origin = type_point(place.x - gScreen.heroColumn,
                          place.y - gScreen.heroRow, place.z);
    m_chosen = true;
    return ExitDialog(msg);
}

// The pointer is the arrow while the window is open and comes back as it
// was. A chosen place becomes the map's view at once: the selected hero
// stops as when the level is switched, and the level button follows the
// view; the caller redraws the map.
static bool DoQuestList(i32 player)
{
    const i32 pointerFrame = gpMouseManager->GetFrame();
    const mouseManager::EPointerSet pointerSet = gpMouseManager->GetSet();
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    TQuestListWindow* window = new TQuestListWindow(player);
    if (!window)
        MemError();
    type_point origin;
    const bool chosen = window->Choose(origin);
    delete window;

    if (chosen) {
        gpAdvManager->DemobilizeCurrHero(false, false);
        gpAdvManager->map_origin = origin;
        gpAdvManager->advWindow->PresetElevationToggleImage(origin.z);
    }
    gpMouseManager->SetPointer(pointerFrame, pointerSet);
    return chosen;
}
