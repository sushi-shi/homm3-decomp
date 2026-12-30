// The list of quests with the place and the reward of each, "quest dialog.era" (0x10002310).
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herotraits.h"
#include "kb.h"
#include "seerhut.h"
#include "slider.h"
#include "text.h"
#include "textresource.h"
#include "textwdgt.h"
#include "era.h"
#include "era_none.h"
#include "era_quest_log.h"
#include "era_cells.h"
#include "era_frame.h"

#include <string>
#include <vector>

namespace Era {

// Resolve only an entrance, never a roof tile. A visitor obscures all
// three fields, so read the type, index and trigger from the same layer.
bool findQuestSite(bool hut, int index, type_point& place)
{
    const TAdventureObjectType type = hut ? SEER : QUEST_GUARD;
    if (index < 0)
        return false;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                const type_point point(x, y, z);
                const NewmapCell* cell = gpGame->get_cell(point);
                if (canUncover(cell) && cell->get_map_object() == type &&
                    cell->get_map_extraInfo() == unsigned(index) && cell->cell_is_trigger()) {
                    place = point;
                    return true;
                }
            }
    return false;
}

template<class Post>
static bool questEntry(const Post& post, int player, std::string* label)
{
    if (!post.has_quest(player))
        return false;
    if (post.has_log_text()) {
        if (label)
            *label = post.get_log_text();
        return true;
    }
    // The bundled player-color quest has a rollover description but no log
    // format. Leave other blank quests out, including the hero journal.
    const type_quest* quest = post.get_quest();
    if (!plugins() || quest->get_type() != eQuestBelongToASpecificPlayer)
        return false;
    const int color = static_cast<const type_belong_to_player_quest*>(quest)->m_requiredOwner;
    if (unsigned(color) >= kNumPlayers || !gColors[color] || !gColors[color][0])
        return false;
    if (label) {
        *label = quest->get_rollover_text();
        if (label->empty())
            *label = gColors[color];
    }
    return true;
}

bool questRow(const type_quest_guard& post, int player, std::string* label)
{
    return questEntry(post, player, label);
}

bool questRow(const TSeerHut& post, int player, std::string* label)
{
    return questEntry(post, player, label);
}

namespace {

struct Task {
    const type_quest_guard* post;
    int index;                      // among the huts or among the guards
    bool hut;
    std::string text;

    Task(const type_quest_guard& post_, int index_, bool hut_, const std::string& text_)
        : post(&post_), index(index_), hut(hut_), text(text_) {}
};

// The place that was clicked, until the map is on the screen again.
bool s_chosen;
type_point s_place;

std::string portrait(int id)
{
    const hero* who = gpGame->GetHero(THeroID(id));
    return who ? "\n\n" + font::PictureText(akHeroTraits[who->portrait].m_large_portrait_name, 0, 0, "block") : "";
}

void show(const std::string& text, EGameResource kind, int value)
{
    NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER, kind, value);
}

void show(const std::string& text, std::vector<type_dialog_resource>& pictures)
{
    extended_dialog(text.c_str(), pictures, DIALOG_CENTER, DIALOG_CENTER, NORMAL_DIALOG_POPUP << 16);
}

// 0x10001B90: the text of a right click on the map, with what the quest asks for.
void explain(const Task& task, int player)
{
    const type_quest* quest = task.post->get_quest();
    std::string text = task.hut ? static_cast<const TSeerHut*>(task.post)->get_right_click_text(player)
                                : task.post->get_right_click_text(player);
    if (quest->m_limit > 0)
        text += " \n\n " + quest->get_deadline_text();
    std::vector<type_dialog_resource> pictures;
    type_dialog_resource picture;
    int i;
    switch (quest->get_type()) {
    case eQuestAchieveExperienceLevel:
        show(text, RES_EXPERIENCE, static_cast<const type_experience_quest*>(quest)->m_requiredLevel);
        break;
    case eQuestAchievePrimarySkillLevel:
        for (i = 0; i < kNumPrimarySkills; ++i) {
            picture.resource = EGameResource(RES_PRIMARY_SKILL_ATTACK + i);
            picture.qualifier = static_cast<const type_skill_quest*>(quest)->m_requiredSkills[i];
            if (picture.qualifier > 0)
                pictures.push_back(picture);
        }
        show(text, pictures);
        break;
    case eQuestDefeatHero:
        text += portrait(static_cast<const type_defeat_hero_quest*>(quest)->m_targetHero);
        NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP);
        break;
    case eQuestDefeatMonster: {
        const type_monster_quest* target = static_cast<const type_monster_quest*>(quest);
        char place[128];
        sprintf(place, ".\n\n %s %d/%d/%d", (*GameText)[GENERAL_TEXT_CREATURES],
                target->m_position.x, target->m_position.y, target->m_position.z);
        text += place;
        text += "\n\n" + font::PictureText("TwCrPort.def", 0,
                                           target->m_creatureType + CREATURE_PORTRAIT_FIRST_FRAME, "block");
        NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP);
        break;
    }
    case eQuestBringArtifacts: {
        const std::vector<TArtifact>& wanted = static_cast<const type_artifact_quest*>(quest)->m_artifacts;
        picture.resource = RES_ARTIFACT;
        for (i = 0; i < wanted.size(); ++i) {
            picture.qualifier = wanted[i];
            pictures.push_back(picture);
        }
        show(text, pictures);
        break;
    }
    case eQuestBringCreatures: {
        const type_creature_quest* wanted = static_cast<const type_creature_quest*>(quest);
        picture.resource = RES_MONSTER;
        for (i = 0; i < wanted->m_types.size(); ++i) {
            picture.qualifier = MAKELONG(wanted->m_types[i], wanted->m_counts[i]);
            pictures.push_back(picture);
        }
        show(text, pictures);
        break;
    }
    case eQuestBringResources:
        for (i = 0; i < NUM_RESOURCES; ++i) {
            picture.resource = EGameResource(i);
            picture.qualifier = static_cast<const type_resource_quest*>(quest)->m_resources[i];
            if (picture.qualifier > 0)
                pictures.push_back(picture);
        }
        show(text, pictures);
        break;
    case eQuestBeASpecificHero:
        text += portrait(static_cast<const type_be_hero_quest*>(quest)->m_requiredHero);
        NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP);
        break;
    case eQuestBelongToASpecificPlayer:
        show(text, RES_COLOR, static_cast<const type_belong_to_player_quest*>(quest)->m_requiredOwner);
        break;
    default:
        break;
    }
}

// +--------------------------------+
// |             Quest            ^ |
// |              Log             | |
// | ---------------------------- | |
// |     Bring 5 Griffins to ...  |#|
// | ---------------------------- | |
// |              ...             | |
// | ---------------------------- v |
// |             [OK]               |
// +--------------------------------+
class QuestWindow : public FrameWindow {
    enum { RowHeight = 26, FirstLine = 60, Slider = 4, HeroTitle = 110 };
    const std::vector<Task>& m_tasks;
    QuestPage m_page;
    textWidget* m_rows[QuestPage::Rows];
    int m_player;

    static void scrolled(int state, heroWindow* window)
    {
        static_cast<QuestWindow*>(window)->place(state);
        window->DrawWindow(true);
    }

    void line(int x, int y, int color)
    {
        outline(x, y, 345, 1, NO_WIDGET_ID, color);
        Widgets.back()->status &= ~widget::WIDGET_ACTIVE;
    }

    void place(int first)
    {
        m_page.scroll(first);
        for (int i = 0; i < QuestPage::Rows && i < m_tasks.size(); ++i) {
            const Task& task = m_tasks[m_page.task(QuestPage::FirstRow + i)];
            m_rows[i]->x = task.hut ? 40 : 41;
            m_rows[i]->SetText(task.text.c_str());
        }
    }

public:
    QuestWindow(int player, const std::vector<Task>& tasks)
        : FrameWindow(DIALOG_CENTER, DIALOG_CENTER, 440, 536), m_tasks(tasks), m_page(int(tasks.size())),
          m_player(player)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        int i;
        for (i = 0; i <= QuestPage::Rows; ++i) {
            line(35, FirstLine + RowHeight * i, dark());
            line(36, FirstLine + 1 + RowHeight * i, dull());
        }
        append(new textWidget(24, 20, 380, 40, "", "bigfont.fnt", font::HEADING, HeroTitle,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        SetWinText(this, WIN_TEXT_HERO);
        for (i = 0; i < QuestPage::Rows && i < tasks.size(); ++i) {
            m_rows[i] = new textWidget(40, FirstLine + 2 + RowHeight * i, 340, RowHeight, "",
                                       "smalfont.fnt", font::PRIMARY, QuestPage::FirstRow + i,
                                       font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            append(m_rows[i]);
        }
        place(0);
        append(new slider(402, 30, 16, 476, Slider, m_page.positions(), scrolled, slider::BROWN));
        if (m_page.positions() == 1)
            Widgets.back()->enable(false);
        okay(180, height - 50, DIALOG_RETURN_ACCEPT, "iOkay.def", KEYCODE_ENTER);
    }

    virtual int handle_message(message& msg)
    {
        const int row = msg.id == MESSAGE_WIDGET ? m_page.task(msg.codeY) : NoRow;
        if (row >= 0) {
            const Task& task = m_tasks[row];
            if (msg.codeX == widget::WIDGET_SELECT && findQuestSite(task.hut, task.index, s_place)) {
                s_chosen = true;
                return finish(msg, DIALOG_RETURN_CLOSE);
            }
            if (msg.codeX == widget::WIDGET_RIGHT_SELECT)
                explain(task, m_player);
        }
        return FrameWindow::handle_message(msg);
    }

    void run() { show(); }
};

template <class Post>
void collect(std::vector<Task>& tasks, const std::vector<Post>& posts, int player, bool hut)
{
    for (int i = 0; i < posts.size(); ++i) {
        const Post& post = posts[i];
        std::string label;
        if (questRow(post, player, &label))
            tasks.push_back(Task(post, i, hut, label));
    }
}

}

// Quest dialog.era 0x1000250C to 0x1000284F reads only the huts and guards.
// WoG's QW messages from the Adventure Cave stay in the hero's journal.
void questLog(int player)
{
    std::vector<Task> tasks;
    collect(tasks, gpGame->worldMap.SeerHutList, player, true);
    collect(tasks, gpGame->worldMap.m_questGuardList, player, false);
    s_chosen = false;
    QuestWindow window(player, tasks);
    window.run();
}

bool questChosen() { return s_chosen; }

// 0x10002AD0. A click on a quest closes the windows and shows its place on the map.
void showChosenQuest()
{
    if (!s_chosen)
        return;
    s_chosen = false;
    // Put the moving hero back on the map before changing the view.
    // The radar's outline follows the quest even on the other level.
    gpAdvManager->DemobilizeCurrHero();
    gpAdvManager->map_origin = type_point(s_place.x - advManager::HERO_VIEW_TILE_X,
                                          s_place.y - advManager::HERO_VIEW_TILE_Y, s_place.z);
    gpAdvManager->CompleteDraw(false);
    gpAdvManager->UpdateRadar(true, true, false, false, false);
    gpAdvManager->UpdateScreen();
}
}
