// quest.h - retail's seer-hut quest interface (compiland seerhut.obj).

// Retail replaced the Dreamcast port's TSeerHut::Do*Dialog / GetRewardType
// monolith with a virtual `type_quest` family: ten classes, each with its own
// 15-slot vtable at 0x64174c, 0x641788, 0x6417c4, 0x641800, 0x64183c,
// 0x641878, 0x6418b4, 0x6418f0, 0x64192c and 0x641968. The base occupies
// the first 0x40 bytes of each quest.

// The nine derived vtables follow the base in address order. Their
// slot-8 bodies return 1..9 in that
// same order (0x49a680=1, 0x49a9b0=2, 0x56e3d0=3, 0x56ebc0=4, 0x49acf0=5,
// 0x49af30=6, 0x49b180=7, 0x5721f0=8, 0x572810=9), which is exactly the h3m
// quest-type enumeration - level, primary skills, defeat hero, defeat
// monster, artifacts, creatures, resources, be hero, belong to player.

// Map updates use the base through type_quest pointers. The nine concrete
// quests are constructed by the Seer Hut factory and the legacy readers.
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

// Retail's factory at 0x573240 switches on the nine type_quest_type values
// (questtype.h). The class mapping is independently fixed by the slot-8
// constants in the nine derived vtables (see the file header).

// Chinese SoD's incremental jumps constrain the name and signature of
// each slot across the hierarchy. AI_cost and complete_quest fit all four
// bodies each, can_complete_quest, get_goal_text and get_rollover_text
// all nine each, and read all ten. The protected const getter signatures
// fit together at 0x65d680 and 0x65d760. Original spelling is inferred.
//
// The const rollover text calls the text selectors and the discriminator.
// Both text selectors return const references. Their names and return
// types fit the SoD jumps for 0x41f420 and 0x41f460. They remain inferred.
//
class type_quest {
public:
    // Native Mac ctor 0x163ff4 places the vptr before selector +4 and texts
    // +8/+c/+10. CodeWarrior follows the first virtual declaration's position;
    // declaring this existing slot before fields restores that layout. Windows
    // keeps its original vptr-first layout and all current byte matches.
    virtual ~type_quest();

    // Proven by the family's slot-13 serializer, which
    // writes every one of these in this order and is the only body in
    // the image that touches all of them: a byte at +0x04, a byte
    // NARROWED from the dword at +0x38, the dword at +0x3c, and then
    // three std::strings as (int length, length bytes) pairs. The three
    // 16-byte containers close on +0x38 exactly, which is what fixes the
    // whole run.

    // +0x04 is a two-valued selector: slot 7 and slot 14 pick between
    // the two text tables at 0x68320c and 0x683210 on it and on nothing
    // else. +0x38 is the COLUMN record (one seerhut.txt column) of
    // whichever table that picks, scaled by 832. TSeerHut::get_AI_value
    // proves +0x3c is the quest deadline;
    // NH3API supplies its reference name, limit.
    // Inferred bool interface: native load normalizes an unsigned file byte
    // before storing +4 (Mac 0x1641b0..0x1641cc; Windows load 0x56cd00).
    // The constructor stores its argument unchanged, and every construction
    // path supplies either the guard's false or the seer hut's true selector.
    // Complete has no Dreamcast declaration to distinguish bool from byte.
    bool m_seerHut;
    // Retail serialization skips +0x05..+0x07.
    // The order slot 13 writes them is the h3m quest record's own
    // firstVisitText / nextVisitText / completedText order, and slot 14
    // back-fills each one from its own string of the text table when it
    // is empty. The readers confirm the roles: do_proposal_dialog reads the
    // proposal (through get_proposal_text), do_progress_dialog the
    // progress text, and get_completion_text, for the completion yes/no
    // dialog, the completion text.

    std::string m_proposalText;    // +0x08

    std::string m_progressText;    // +0x18

    std::string m_completionText;  // +0x28

public:
    int m_textVariant;
    // NH3API type_quest::limit at +0x3c. Retail deadline_expired (0x56ccb0)
    // returns false for a negative limit, otherwise compares it with the current turn.

    int m_limit;

    type_quest(bool seerHut);

    //   0x64174c 0056cbe0 004ec560 00617d9a 00485d80 00617d9a 00617d9a
    //            00617d9a 00617d9a 00617d9a 005bc7e0 005bc7e0 0056cd00
    //            0056ce50 0056cf70 00617d9a

    // 0x617d9a is `__purecall` (`push 0x19 / call __amsg_exit`), so every
    // slot holding it is PURE in the base; the four slots that are not
    // (1, 3, 9, 10) are the four whose base bodies the file header already
    // priced. All nine leaves override slots 4, 5, 13 and 14.

    // Slot 1: the AI's valuation of the quest for one player. The base body
    // at 0x4ec560 is a bare `xor eax,eax / ret 4`, so the default is 0.
    virtual int AI_cost(int player) const;
    // Slot 2 of every quest vtable: does this hero satisfy the quest? It
    // returns a BYTE - the defeat-hero body ends `xor al,al` on its guard
    // path and the monster body `mov al,dl`. The nine Chinese SoD jumps
    // all fit a bool result and a pointer to a const hero.
    virtual bool can_complete_quest(const hero* currentHero) = 0;
    // Slot 3: take the quest's price off the hero. The base body at
    // 0x485d80 is a bare `ret 4`; the artifact leaf removes the artifacts
    // and the resource leaf debits the player's treasury.
    virtual void complete_quest(hero* currentHero);
    bool deadline_expired() const;
    // Slots 4 and 5: the family's two dialog
    // entry points. Every leaf body is the same shape - take a string
    // off one of the two base getters below, hand it to NormalDialog
    // with iMBType 1 and whatever picture that quest type shows - and
    // the only difference between the two slots is which getter and
    // whether the caller passes a hero. Slot 4 takes one; the skill
    // leaf 0x56dad0 is what types it, reading `[arg + 0x476]`, which is
    // hero::stats.
    // Naming follows Dreamcast TSeerHut::DoSeerEvent (seerhut.cpp:148):
    // DoProposalDialog is the first visit, before the quest is active for
    // the player, and DoProgressDialog the return visit that is not yet
    // complete. Complete's TSeerHut::do_event and type_quest_guard::do_event call slot 5
    // when the player has no information yet and slot 4, with the hero,
    // when the quest is known but unsatisfied; slot 5 shows the first h3m
    // string (m_proposalText, via get_proposal_text 0x56d310) and slot 4
    // the second (m_progressText, via get_progress_text 0x56d240).
    // Complete moved the hero argument to the progress dialog because it
    // lists the requirements this hero still lacks.
    virtual void do_progress_dialog(const hero* currentHero) = 0;
    virtual void do_proposal_dialog() = 0;
    // Slot 6. Pure in the base and overridden everywhere.
    virtual std::string get_goal_text() const = 0;
    // Slot 7: the second string-returning virtual, and the one the four
    // type_quest_guard / TSeerHut quick-info and rollover builders call on
    // `type_quest_guard::quest` (0x572e40, 0x573040, 0x5741b0 and 0x5743e0 all
    // reach it as `mov edx,[esi] / call dword ptr [edx+0x1c]` with a hidden
    // std::string return buffer and no argument). The belong-to-player leaf
    // at 0x572670 is 413 B against its 32-byte slot-6 sibling, and it
    // indexes the player-name table at 0x6a7df8 with the quest's own
    // `required_owner`, so slot 7 is the long, player-facing description
    // where slot 6 is the short requirement line.
    virtual std::string get_rollover_text() const = 0;
    // Slot 8: the quest-type discriminator. Retail's leaf bodies return a
    // bare constant; see the enumeration proof in the file header.
    virtual type_quest_type get_type() const = 0;
    // Slot 9 / slot 10: the "this target was defeated" notifications. Both
    // default to the shared `ret 8` stub at 0x5bc7e0, so both take two dword
    // arguments and return nothing.
    virtual void hero_defeated(THeroID heroId, int player);
    // Chinese SoD 0x65d190 and 0x65eb10 accept THeroID. The monster
    // notifications at 0x65d1b0 and 0x65f290 pass a type_point by value.
    virtual void monster_defeated(type_point where, int player);
    // Slot 11 / slot 12: the two deserializers. Both are loads - every body
    // in the family calls TAbstractFile slot 1 and then stores what came back
    // into the object - and they differ in format, not direction: slot 11
    // takes a savegame version and reads the wider savegame encodings (a
    // short hero id, a short level), slot 12 takes no version and reads the
    // h3m encodings (a byte hero id, a dword level). The base bodies agree:
    // 0x56cd00 reads a visited flag and two extra fields that 0x56ce50 does
    // not. The ten savegame readers all fit read(TAbstractFile*, int).
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    // Slot 14: every leaf back-fills the three
    // strings above from columns 0/1/2 of its own text group, and only
    // where the string is still empty.
    //
    // Evidence: the SoD 3.1 jumps to all nine leaf bodies fit update()
    // (0x65dc50 2154..2157 through 0x662750 3726..3726); set_default_text,
    // update_text, initialize, setup and reset fit none.
    virtual void update() = 0;

    // Complete's shared row selector: the quest-log caller keeps the call
    // while the adventure-window predicates inline it. Header ownership is
    // inferred from that cross-TU use; Complete added this interface after
    // the Dreamcast quest representation.
    VA(0x0052e6b0, 0x2E)
    const type_quest_text_set& get_text() const
    {
        if (m_seerHut)
            return g_seerHutQuestText[m_textVariant];
        return g_questGuardText[m_textVariant];
    }
    // The five-column text group for this quest type. Keep the selector
    // call and virtual discriminator in the same expression: retail's
    // retained and expanded instances evaluate their operands differently.
    // Return the selected group directly; a redundant reference local changes
    // VC6 nested expansion in the creature and artifact dialogs.
    const type_quest_text& get_quest_text() const
    {
        return get_text().m_quest[get_type()];
    }
protected:
    std::string get_progress_text() const;
    std::string get_proposal_text() const;

public:
    // The HD structural twin maps this accessor; its body copies the base's
    // +0x28 completionText member.
    MAC_ADDRESS(0x169418, 0x24)
    std::string get_completion_text() const { return m_completionText; }

protected:
    // The exact HD structural twin maps this deadline suffix builder to
    // retail 0x56d040. The two dated dialog getters and the complex skill /
    // creature dialogs are its four callers.
    std::string get_deadline_text() const;
};

#endif  // HOMM3_QUEST_H
