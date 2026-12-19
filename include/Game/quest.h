// Seer huts and quest guards share the nine quest kinds in seerhut.h.
// Map updates use the base pointers to report defeated targets.
//
// Evidence: the ten 15-entry vtables run from 0x64174c to 0x641968.
// The nine derived classes return map tags 1..9 in that order. The
// Dreamcast version handled quests directly inside TSeerHut.
#ifndef HOMM3_QUEST_H
#define HOMM3_QUEST_H

#include "va.h"
#include "abstractfile.h"
#include "seerhuttext.h"

#include <string>

#include "heroid.h"
#include "questtype.h"

class hero;
struct type_point;

// Evidence: the SoD incremental jumps agree across all nine overrides
// of can_complete_quest, get_goal_text and get_rollover_text and the
// ten save readers. AI_cost and complete_quest each fit four bodies.
// The two const text selectors fit 0x41f420 and 0x41f460, and the
// protected getters fit 0x65d680 and 0x65d760.
class type_quest {
public:
    // Evidence: Mac 0x163ff4 places the virtual table pointer first.
    // CodeWarrior uses the position of the first virtual declaration.
    virtual ~type_quest();

    // A hut and a guard use different sets of default text. The
    // constructor chooses one of three variants from the selected set.
    //
    // Evidence: the Windows reader at 0x56cd00 and Mac 0x1641b0
    // normalize the first save byte. The bool type is inferred.
    bool m_seerHut;
    std::string m_proposalText;    // +0x08
    std::string m_progressText;    // +0x18
    std::string m_completionText;  // +0x28

    int m_textVariant;
    // Last turn on which the quest can be completed. A negative
    // limit disables the deadline.
    int m_limit;

    type_quest(bool seerHut);

    // The default AI cost is zero. Only quests that consume something
    // need to override complete_quest.
    virtual int AI_cost(int player) const;
    virtual bool can_complete_quest(const hero* currentHero) = 0;
    virtual void complete_quest(hero* currentHero);
    bool deadline_expired() const;

    // The first visit shows the proposal. A later visit with unmet
    // requirements shows progress for the visiting hero.
    virtual void do_progress_dialog(const hero* currentHero) = 0;
    virtual void do_proposal_dialog() = 0;

    // The quest log uses the short goal. Map popups and hover text
    // use the longer description.
    virtual std::string get_goal_text() const = 0;
    virtual std::string get_rollover_text() const = 0;
    virtual type_quest_type get_type() const = 0;

    // Only the two target quests need to act on defeat notifications.
    virtual void hero_defeated(THeroID heroId, int player);
    virtual void monster_defeated(type_point where, int player);

    // Each quest reads its own requirement first, then the common
    // fields. The two formats differ even in some requirement widths.
    //
    //                 hero ID    level    common fields in file order
    //   map           1 byte     4 bytes  deadline, three strings
    //   saved game    2 bytes    2 bytes  hut flag, variant, deadline,
    //                                      three strings
    //
    // The flag and variant take one byte each. A four-byte deadline
    // precedes the proposal, progress and completion strings, each
    // prefixed by a four-byte length.
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);

    // Fill missing messages from the selected defaults, preserving
    // the map author's text.
    //
    // Evidence: update() fits the nine SoD incremental jumps, including
    // the single possible bucket 3726 at 0x662750.
    virtual void update() = 0;

    // The log and the adventure map use the same text selection.
    VA(0x0052e6b0, 0x2E)
    const type_quest_text_set& get_text() const
    {
        if (m_seerHut)
            return g_seerHutQuestText[m_textVariant];
        return g_questGuardText[m_textVariant];
    }

    // Evidence: returning the selected entry directly preserves the
    // nested calls in the creature and artifact dialogs.
    const type_quest_text& get_quest_text() const
    {
        return get_text().m_quest[get_type()];
    }
protected:
    std::string get_progress_text() const;
    std::string get_proposal_text() const;

public:
    MAC_ADDRESS(0x169418, 0x24)
    std::string get_completion_text() const { return m_completionText; }

protected:
    // Suffix giving the number of days left to finish the quest.
    std::string get_deadline_text() const;
};

#endif  // HOMM3_QUEST_H
