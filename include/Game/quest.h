// Seer huts and quest guards share the nine quest kinds in seerhut.h.
// Map updates use the base pointers to report defeated targets.
#ifndef HOMM3_QUEST_H
#define HOMM3_QUEST_H

#include "fixed_ints.h"

struct TMapInput;
#include "abstractfile.h"
#include "seerhuttext.h"

#include "Platform/Utf8.h"

#include "heroid.h"
#include "maptext.h"
#include "questtype.h"

class hero;
struct type_point;

class type_quest {
public:
    virtual ~type_quest();

    // A hut and a guard use different sets of default text. The
    // constructor chooses one of three variants from the selected set.
    bool m_seerHut;
    MapText m_proposalText;
    MapText m_progressText;
    MapText m_completionText;

    i32 m_textVariant;
    // Last turn on which the quest can be completed. A negative
    // limit disables the deadline.
    i32 m_limit;

    type_quest(bool seerHut);

    // The default AI cost is zero. Only quests that consume something
    // need to override complete_quest.
    virtual i32 AI_cost(i32 player) const;
    virtual bool can_complete_quest(const hero* currentHero) = 0;
    virtual void complete_quest(hero* currentHero);
    bool deadline_expired() const;

    // The first visit shows the proposal. A later visit with unmet
    // requirements shows progress for the visiting hero.
    virtual void do_progress_dialog(const hero* currentHero) = 0;
    virtual void do_proposal_dialog() = 0;

    // The quest log uses the short goal. Map popups and hover text
    // use the longer description.
    virtual utf8::Text get_goal_text() const = 0;
    virtual utf8::Text get_rollover_text() const = 0;
    virtual type_quest_type get_type() const = 0;

    // Only the two target quests need to act on defeat notifications.
    virtual void hero_defeated(THeroID heroId, i32 player);
    virtual void monster_defeated(type_point where, i32 player);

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
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TMapInput input);
    virtual void save(TAbstractFile* file);

    // Fill missing messages from the selected defaults, preserving
    // the map author's text.
    virtual void update() = 0;

    // The log and the adventure map use the same text selection.
    const type_quest_text_set& get_text() const
    {
        if (m_seerHut)
            return g_seerHutQuestText[m_textVariant];
        return g_questGuardText[m_textVariant];
    }

    const type_quest_text& get_quest_text() const
    {
        return get_text().m_quest[get_type()];
    }
protected:
    utf8::Text get_progress_text() const;
    utf8::Text get_proposal_text() const;

public:
    utf8::Text get_completion_text() const { return shown_text(MAP_TEXT_COMPLETION); }

protected:
    // One of the formats of seerhut.txt with what this quest asks for.
    virtual utf8::Text fill(const utf8::Text& format) const = 0;
    // The proposal, progress or completion on the screen: the author's, or
    // the default in the selected language, although the saved game holds it in
    // that of the game's start.
    utf8::Text shown_text(EMapText kind) const;

    // Suffix giving the number of days left to finish the quest.
    utf8::Text get_deadline_text() const;
};

#endif
