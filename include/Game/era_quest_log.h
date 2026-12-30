#ifndef HOMM3_ERA_QUEST_LOG_H
#define HOMM3_ERA_QUEST_LOG_H
#include <string>
#include "era_none.h"
struct type_point;
class type_quest_guard;
class TSeerHut;

namespace Era {
// The hut and guard lists each start at index zero.
bool findQuestSite(bool hut, int index, type_point& place);
// Use the same eligibility for the adventure button and the task list.
bool questRow(const type_quest_guard& post, int player, std::string* label = NULL);
bool questRow(const TSeerHut& post, int player, std::string* label = NULL);

// A scrolling viewport keeps its own widget IDs, regardless of task count.
class QuestPage {
    int m_count;
    int m_first;
public:
    enum { Rows = 16, FirstRow = 50 };
    explicit QuestPage(int count) : m_count(count), m_first(0) {}
    int positions() const { return m_count > Rows ? m_count - Rows + 1 : 1; }
    void scroll(int first) { if (first >= 0 && first < positions()) m_first = first; }
    int task(int id) const
    {
        if (id < FirstRow || id >= FirstRow + Rows)
            return NoRow;
        const int row = m_first + (id - FirstRow);
        return row < m_count ? row : NoRow;
    }
};
void questLog(int player);
bool questChosen();
void showChosenQuest();
}
#endif
