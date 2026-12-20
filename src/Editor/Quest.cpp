// What a Seer's Hut or a Quest Guard asks of a hero. Quests are cloned and
// compared through their visitors: the cloner, and an equivalency tester
// that dispatches on the left quest and then on the right one.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/Quest.h"

namespace {
template<class T>
class TQuestRHSEquivalencyTester : private TQuest::TVisitor {
    friend class TQuestEquivalencyTester;

public:
    TQuestRHSEquivalencyTester(const T& lhs) : _m_lhs(lhs), _m_bEquivalent(false) {}

    bool getBEquivalent() const { return _m_bEquivalent; }

    virtual void visit(const T& rhs) { _m_bEquivalent = _m_lhs == rhs; }

private:
    const T& _m_lhs;
    bool _m_bEquivalent;
};

class TQuestEquivalencyTester : private TQuest::TVisitor {
    friend class TQuest;

public:
    TQuestEquivalencyTester(const TQuest& rhs) : _m_rhs(rhs), _m_bEquivalent(false) {}

    bool getBEquivalent() const { return _m_bEquivalent; }

private:
    template<class T>
    void _test(const T& lhs)
    {
        TQuestRHSEquivalencyTester<T> tester(lhs);
        _m_rhs.accept(tester);
        _m_bEquivalent = tester.getBEquivalent();
    }

public:
    virtual void visit(const TQuestAchieveExperienceLevel& lhs) { _test(lhs); }
    virtual void visit(const TQuestAchievePrimarySkillLevel& lhs) { _test(lhs); }
    virtual void visit(const TQuestDefeatHero& lhs) { _test(lhs); }
    virtual void visit(const TQuestDefeatMonster& lhs) { _test(lhs); }
    virtual void visit(const TQuestBringArtifacts& lhs) { _test(lhs); }
    virtual void visit(const TQuestBringCreatures& lhs) { _test(lhs); }
    virtual void visit(const TQuestBringResources& lhs) { _test(lhs); }
    virtual void visit(const TQuestBeASpecificHero& lhs) { _test(lhs); }
    virtual void visit(const TQuestBelongToASpecificPlayer& lhs) { _test(lhs); }

private:
    const TQuest& _m_rhs;
    bool _m_bEquivalent;
};

class TQuestCloner : private TQuest::TVisitor {
public:
    std::auto_ptr<TQuest> clone(const TQuest& quest)
    {
        quest.accept(*this);
        return _m_pClone;
    }

private:
    template<class T>
    void _clone(const T& quest)
    {
        _m_pClone = std::auto_ptr<TQuest>(new T(quest));
    }

public:
    virtual void visit(const TQuestAchieveExperienceLevel& quest) { _clone(quest); }
    virtual void visit(const TQuestAchievePrimarySkillLevel& quest) { _clone(quest); }
    virtual void visit(const TQuestDefeatHero& quest) { _clone(quest); }
    virtual void visit(const TQuestDefeatMonster& quest) { _clone(quest); }
    virtual void visit(const TQuestBringArtifacts& quest) { _clone(quest); }
    virtual void visit(const TQuestBringCreatures& quest) { _clone(quest); }
    virtual void visit(const TQuestBringResources& quest) { _clone(quest); }
    virtual void visit(const TQuestBeASpecificHero& quest) { _clone(quest); }
    virtual void visit(const TQuestBelongToASpecificPlayer& quest) { _clone(quest); }

private:
    std::auto_ptr<TQuest> _m_pClone;
};
}  // namespace

bool TQuest::equivalent(const TQuest& lhs, const TQuest& rhs)
{
    TQuestEquivalencyTester tester(rhs);
    lhs.accept(tester);
    return tester.getBEquivalent();
}

std::auto_ptr<TQuest> TQuest::clone() const
{
    TQuestCloner cloner;
    return cloner.clone(*this);
}

TQuestAchieveExperienceLevel::TQuestAchieveExperienceLevel(int level) : _m_level(level)
{
}

TQuestAchievePrimarySkillLevel::TQuestAchievePrimarySkillLevel(const TArray<int, kNumPrimarySkills>& aLevel)
    : _m_aLevel(aLevel)
{
}

int TQuestAchievePrimarySkillLevel::getLevel(TPrimarySkill primarySkill) const
{
    return _m_aLevel[primarySkill];
}

TQuestDefeatHero::TQuestDefeatHero(unsigned int heroLinkID) : _m_heroLinkID(heroLinkID)
{
}

unsigned int TQuestDefeatHero::getLinkID() const
{
    return getHeroLinkID();
}

TQuestDefeatMonster::TQuestDefeatMonster(unsigned int monsterLinkID) : _m_monsterLinkID(monsterLinkID)
{
}

unsigned int TQuestDefeatMonster::getLinkID() const
{
    return getMonsterLinkID();
}

TQuestBringArtifacts::TQuestBringArtifacts(const std::multiset<TArtifact>& artifacts) : _m_artifacts(artifacts)
{
}

TQuestBringCreatures::TQuestBringCreatures(const TCreatures& creatures) : _m_creatures(creatures)
{
}

TQuestBringResources::TQuestBringResources(const TArray<unsigned int, kNumGameResourceTypes>& aQuantity)
    : _m_aQuantity(aQuantity)
{
}

unsigned int TQuestBringResources::getQuantity(TGameResourceType type) const
{
    return _m_aQuantity[type];
}

TQuestBeASpecificHero::TQuestBeASpecificHero(int heroID) : _m_heroID(heroID)
{
}

TQuestBelongToASpecificPlayer::TQuestBelongToASpecificPlayer(TPlayer player) : _m_player(player)
{
}
