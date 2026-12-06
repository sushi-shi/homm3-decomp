// Only the slots this file needs are declared.

// SeerHut.h's QuestActiveforPlayer body calls this interface, so that
// header includes the complete quest type as well as its own layouts.
#ifndef HOMM3_QUEST_H
#define HOMM3_QUEST_H

#include "abstractfile.h"
#include "seerhuttext.h"

#include <string>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
#include "questtype.h"

class hero;

// The two adventure-object names the TQuestGuard / TSeerHut text builders
// read directly. Both are elements of advmgr.h's gAdventureObjectNames.
// They are declared HERE, in the header only seerhut.cpp includes, rather
// than in seerhut.h (which game.h pulls into most of the tree) or by
// including advmgr.h; the two existing declarators of exactly this shape -
// gTreeOfKnowledgeName at index 102 and gWitchHutName at index 113 - are
// the precedent.

// The quest reader cells and the loader's typed storage are declared together.
typedef type_point TQuestPosition;

// The class mapping is independently fixed by the slot-8 constants in
// the nine derived vtables (see the file header).

class type_quest {
public:
    virtual ~type_quest();

    // NH3API supplies its reference name, limit.
    bool m_seerHut;

    std::string m_proposalText;

    std::string m_progressText;

    std::string m_completionText;

public:
    int m_textVariant;

    int m_limit;

public:
    type_quest(bool seerHut);

    // Slots 4, 5, 13 and 14 are overridden by all ten leaves and nothing in
    // this tree reaches them yet, so they are placeholders whose only job
    // is to hold the offsets.

    // Slot 1: the AI's valuation of the quest for one player.
    virtual int getAIPaymentValue(int player) { return 0; }
    virtual bool isSatisfied(hero* currentHero) = 0;
    // Slot 3: take the quest's price off the hero.
    virtual void takePayment(hero* currentHero) {}
    bool hasExpired() const;
    // Slots 4 and 5: the family's two dialog entry points. Every leaf body
    // is the same shape - take a string off one of the two base getters
    // below, hand it to NormalDialog with iMBType 1 and whatever picture
    // that quest type shows - and the only difference between the two slots
    // is which getter and whether the caller passes a hero. Slot 4 takes
    // one. Complete's DoSeerEvent and TQuestGuard::doEvent call slot 5 when
    // the player has no information yet and slot 4, with the hero, when the
    // quest is known but unsatisfied; slot 5 shows the first h3m string and
    // slot 4 the second. Complete moved the hero argument to the progress
    // dialog because it lists the requirements this hero still lacks.
    virtual void doProgressDialog(hero* currentHero) = 0;
    virtual void doProposalDialog() = 0;
    // Slot 6. Pure in the base and overridden everywhere.
    virtual std::string getRequirementText() = 0;
    // Slot 7: the second string-returning virtual, and the one the four
    // TQuestGuard / TSeerHut quick-info and rollover builders call on
    // `TQuestGuard::quest`. The belong-to-player leaf is 413 B against its
    // 32-byte slot-6 sibling, and it indexes the player-name table with the
    // quest's own `required_owner`, so slot 7 is the long, player-facing
    // description where slot 6 is the short requirement line.
    virtual std::string getQuestDescription() = 0;
    // Slot 8: the quest-type discriminator.
    virtual int questType() = 0;
    // Slot 9 / slot 10: the "this target was defeated" notifications.
    virtual void notifyHeroDefeated(int heroId, int player) {}
    virtual void notifyMonsterDefeated(TQuestPosition where, int player) {}
    // Slot 11 / slot 12: the two deserializers. Both are loads - every body
    // in the family calls TAbstractFile slot 1 and then stores what came back
    // into the object - and they differ in format, not direction: slot 11
    // takes a savegame version and reads the wider savegame encodings (a
    // short hero id, a short level), slot 12 takes no version and reads the
    // h3m encodings (a byte hero id, a dword level).
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    // Each quest text writes its length, then its current payload.
    static int writeText(TAbstractFile* file, const std::string& text)
    {
        int length = text.length();
        writeLittleEndianValue(file, length);
        return file->write(text.c_str(), text.length());
    }
    virtual void save(TAbstractFile* file);
    // Slot 14: every leaf back-fills the three strings above from
    // columns 0/1/2 of its own text group, and only where the string is
    // still empty.
    virtual void setDefaultText() = 0;

    // The one way into the two text tables above, and the shape of every
    // read: the column is the only thing that varies between the two
    // slots that use it.
    enum {
        QUEST_TEXT_PROPOSAL = 0,
        QUEST_TEXT_PROGRESS = 1,
        QUEST_TEXT_COMPLETION = 2,
        QUEST_TEXT_DESCRIPTION = 3,
        QUEST_TEXT_LOG = 4,
        QUEST_TEXT_COLUMNS = 5,
        // One row-wide line follows the ten five-column quest groups.
        QUEST_TEXT_EXPIRED = 50,
        // Column 51, the last of the row's 52 strings and the deadline
        // suffix's format line.
        QUEST_TEXT_TIME_LIMIT = 51
    };

    const TSeerHutTextColumn* getTextColumn()
    {
        if (m_seerHut)
            return &g_seerHutQuestText[m_textVariant];
        return &g_questGuardText[m_textVariant];
    }
    // The five-column text group for this quest type. Return the selected
    // group directly.
    const TSeerHutQuestText& questTexts()
    {
        return getTextColumn()->m_quest[questType()];
    }
    const std::string& questText(int column)
    {
        const TSeerHutQuestText& texts = questTexts();
        switch (column) {
        case QUEST_TEXT_PROPOSAL: return texts.m_text0;
        case QUEST_TEXT_PROGRESS: return texts.m_text1;
        case QUEST_TEXT_COMPLETION: return texts.m_text2;
        case QUEST_TEXT_DESCRIPTION: return texts.m_text3;
        default: return texts.m_text4;
        }
    }

    std::string getProgressDialogText();
    std::string getProposalDialogText();

    // The HD structural twin maps this accessor.
    std::string getCompletionText() { return m_completionText; }
    // The two dated dialog getters and the complex skill / creature dialogs
    // are its four callers.
    std::string getTimeLimitText();
};

class type_experience_quest : public type_quest {
public:
    virtual int questType() { return 1; }

    int m_requiredLevel;

public:
    type_experience_quest(bool seerHut);

    virtual bool isSatisfied(hero* currentHero);
    virtual std::string getRequirementText();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual void setDefaultText();
};

// Quest type 2. The payload is four bytes read as one block by both
// deserializers - the four primary skills, in the h3m order.
class type_skill_quest : public type_quest {
public:
    virtual int questType() { return 2; }

    signed char m_requiredSkills[4];

public:
    type_skill_quest(bool seerHut);

    std::string skillRequirementText(
        const signed char (&skills)[4]);
    void showSkillRequirementsDialog(const char* text, const signed char* skills);

    virtual bool isSatisfied(hero* currentHero);
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual std::string getRequirementText();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual void setDefaultText();
};

class type_defeat_hero_quest : public type_quest {
public:
    int m_mapHero;         // the h3m identity slot 12 fills

    int m_defeatedHero;

public:
    int m_satisfiedMask;   // one bit per player

    type_defeat_hero_quest(bool seerHut);

    virtual bool isSatisfied(hero* currentHero);
    virtual int questType();
    virtual void notifyHeroDefeated(int heroId, int player);
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual std::string getRequirementText();
    virtual void setDefaultText();
};

class type_monster_quest : public type_quest {
public:
    int m_mapMonster;             // the h3m identity slot 12 fills
    TQuestPosition m_position;

    int m_monsterId;

public:
    int m_defeatedBy;      // -1 until some player kills it

    type_monster_quest(bool seerHut);

    virtual bool isSatisfied(hero* currentHero);
    virtual int questType();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual void notifyMonsterDefeated(TQuestPosition where, int player);
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual std::string getRequirementText();
    virtual void setDefaultText();
};

// Quest type 5: the artifacts the hero must hand over.
class type_artifact_quest : public type_quest {
public:
    virtual int questType() { return 5; }

    std::vector<TArtifact> m_artifacts;

public:
    type_artifact_quest(bool seerHut);
    type_artifact_quest(TArtifact artifact, int textRow);

    virtual int getAIPaymentValue(int player);
    virtual bool isSatisfied(hero* currentHero);
    virtual void takePayment(hero* currentHero);
    unsigned char hasExpired() const;
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual std::string getRequirementText();
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual void setDefaultText();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    void showArtifactRequirementsDialog(const char* text,
                              const std::vector<TArtifact>& artifacts);
};

// Quest type 6: parallel creature-type and creature-count vectors.
class type_creature_quest : public type_quest {
public:
    virtual int questType() { return 6; }

    std::vector<int> m_counts;

    std::vector<TCreatureType> m_types;

public:
    type_creature_quest(bool seerHut);

    virtual int getAIPaymentValue(int player);
    virtual bool isSatisfied(hero* currentHero);
    virtual void takePayment(hero* currentHero);
    unsigned char hasExpired() const;
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual std::string getRequirementText();
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual void setDefaultText();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
};

// Quest type 7: seven resource amounts, read as one 0x1c-byte block.
class type_resource_quest : public type_quest {
public:
    virtual int questType() { return 7; }

    int m_resources[NUM_RESOURCES];

public:
    type_resource_quest(bool seerHut);

    virtual int getAIPaymentValue(int player);
    virtual bool isSatisfied(hero* currentHero);
    virtual void takePayment(hero* currentHero);
    unsigned char hasExpired() const;
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual std::string getRequirementText();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual std::string getQuestDescription();
    virtual void setDefaultText();
};

class type_be_hero_quest : public type_quest {
public:
    int m_requiredHero;

public:
    type_be_hero_quest(bool seerHut);

    virtual bool isSatisfied(hero* currentHero);
    virtual int questType();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual std::string getQuestDescription();
    virtual std::string getRequirementText();
    virtual void setDefaultText();
};

class type_belong_to_player_quest : public type_quest {
public:
    int m_requiredOwner;

public:
    type_belong_to_player_quest(bool seerHut);

    virtual bool isSatisfied(hero* currentHero);
    virtual int questType();
    virtual std::string getRequirementText();
    virtual std::string getQuestDescription();
    virtual void load(TAbstractFile* file, int version);
    virtual void loadFromMap(TAbstractFile* file);
    virtual void doProgressDialog(hero* currentHero);
    virtual void doProposalDialog();
    virtual void save(TAbstractFile* file);
    virtual void setDefaultText();
};

#endif
