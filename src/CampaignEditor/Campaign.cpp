// The campaign model: the copy-on-write campaign and its scenarios, the
// starting options and bonuses a scenario offers, what crosses over from
// the previous scenario, and the export and import of the campaign's texts.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <string.h>

#include <algorithm>
#include <istream>
#include <map>
#include <ostream>

#include "armygrp.h"
#include "artifact.h"
#include "CampaignEditor/BitsetIterator.h"
#include "campaignmap.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/RawStream.h"
#include "CampaignEditor/GameMapHeader.h"
#include "mapformat.h"
#include "herotraits.h"

class TCampaign::_TImpl {
public:
    explicit _TImpl(i32 type);

    u32 getNumScenarios() const { return getNumRegions(akCampaignMapTraits[m_type]); }

    void setName(const string& newName);
    void setDescription(const string& newDescription);
    void setMusic(i32 newMusic);
    void setScenarioMap(i32 scenario, auto_ptr<TCampaignScenarioMap> pMap);
    void removeScenarioMap(i32 scenario);
    void setBPrerequisite(i32 scenario, i32 prerequisite, bool bPrerequisite);
    void setScenarioStartingOptions(i32 scenario, auto_ptr<TScenarioStartingOptions> pOptions);
    bool getBPrerequisite(i32 scenario, i32 prerequisite) const;
    bool getBDirectPrerequisite(i32 scenario, i32 prerequisite) const;
    void importText(istream& stream, i32 version);
    void exportText(ostream& stream, i32 version) const;

    i32 m_type;
    string m_name;
    string m_description;
    bool m_bDifficultyChoice;
    i32 m_music;
    vector<TScenario> m_scenarios;
};

// Two bonuses, or two option sets, are equal when they have the same type
// and the same fields. The left one's visit picks the type, and a tester of
// that type then visits the right one.
namespace {
template<class T>
class TScenarioStartingBonusRHSEquivalencyTester : private TScenarioStartingBonus::TVisitor {
    friend class TScenarioStartingBonusEquivalencyTester;

public:
    explicit TScenarioStartingBonusRHSEquivalencyTester(const T& lhs)
        : m_pLhs(&lhs), m_bEquivalent(false) {}

    virtual void visit(const T& rhs) { m_bEquivalent = *m_pLhs == rhs; }

    bool isEquivalent() const { return m_bEquivalent; }

private:
    const T* m_pLhs;
    bool m_bEquivalent;
};

class TScenarioStartingBonusEquivalencyTester : private TScenarioStartingBonus::TVisitor {
public:
    TScenarioStartingBonusEquivalencyTester() : m_pRhs(NULL), m_bEquivalent(false) {}

    bool test(const TScenarioStartingBonus& lhs, const TScenarioStartingBonus& rhs);

    virtual void visit(const TScenarioBonusSpell& lhs);
    virtual void visit(const TScenarioBonusCreature& lhs);
    virtual void visit(const TScenarioBonusBuilding& lhs);
    virtual void visit(const TScenarioBonusArtifact& lhs);
    virtual void visit(const TScenarioBonusSpellScroll& lhs);
    virtual void visit(const TScenarioBonusPrimarySkill& lhs);
    virtual void visit(const TScenarioBonusSecondarySkill& lhs);
    virtual void visit(const TScenarioBonusResource& lhs);

private:
    // Visit the right-hand side with a tester of the left one's type.
    template<class T>
    void setEquivalent(const T& lhs)
    {
        TScenarioStartingBonusRHSEquivalencyTester<T> rhsTester(lhs);
        m_pRhs->accept(rhsTester);
        m_bEquivalent = rhsTester.isEquivalent();
    }

    const TScenarioStartingBonus* m_pRhs;
    bool m_bEquivalent;
};

// Copies a bonus of any type.
class TScenarioStartingBonusCloner : private TScenarioStartingBonus::TVisitor {
public:
    virtual void visit(const TScenarioBonusSpell& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusCreature& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusBuilding& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusArtifact& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusSpellScroll& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusPrimarySkill& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusSecondarySkill& bonus) { setClone(bonus); }
    virtual void visit(const TScenarioBonusResource& bonus) { setClone(bonus); }

    auto_ptr<TScenarioStartingBonus> clone(const TScenarioStartingBonus& bonus)
    {
        bonus.accept(*this);
        return m_pClone;
    }

private:
    template<class T>
    void setClone(const T& bonus)
    {
        m_pClone = auto_ptr<TScenarioStartingBonus>(new T(bonus));
    }

    auto_ptr<TScenarioStartingBonus> m_pClone;
};

template<class T>
class TScenarioStartingOptionsRHSEquivalencyTester : private TScenarioStartingOptions::TVisitor {
    friend class TScenarioStartingOptionsEquivalencyTester;

public:
    explicit TScenarioStartingOptionsRHSEquivalencyTester(const T& lhs)
        : m_pLhs(&lhs), m_bEquivalent(false) {}

    virtual void visit(const T& rhs) { m_bEquivalent = *m_pLhs == rhs; }

    bool isEquivalent() const { return m_bEquivalent; }

private:
    const T* m_pLhs;
    bool m_bEquivalent;
};

class TScenarioStartingOptionsEquivalencyTester : private TScenarioStartingOptions::TVisitor {
public:
    TScenarioStartingOptionsEquivalencyTester() : m_pRhs(NULL), m_bEquivalent(false) {}

    bool test(const TScenarioStartingOptions& lhs, const TScenarioStartingOptions& rhs);

    virtual void visit(const TScenarioOptionsBonus& lhs);
    virtual void visit(const TScenarioOptionsCrossoverScenario& lhs);
    virtual void visit(const TScenarioOptionsStartingHero& lhs);

private:
    // Dispatches on the right-hand side, like the bonus tester's.
    template<class T>
    void setEquivalent(const T& lhs)
    {
        TScenarioStartingOptionsRHSEquivalencyTester<T> rhsTester(lhs);
        m_pRhs->accept(rhsTester);
        m_bEquivalent = rhsTester.isEquivalent();
    }

    const TScenarioStartingOptions* m_pRhs;
    bool m_bEquivalent;
};

// Copies a starting option set of any type.
class TScenarioStartingOptionsCloner : private TScenarioStartingOptions::TVisitor {
public:
    virtual void visit(const TScenarioOptionsBonus& options) { setClone(options); }
    virtual void visit(const TScenarioOptionsCrossoverScenario& options) { setClone(options); }
    virtual void visit(const TScenarioOptionsStartingHero& options) { setClone(options); }

    auto_ptr<TScenarioStartingOptions> clone(const TScenarioStartingOptions& options)
    {
        options.accept(*this);
        return m_pClone;
    }

private:
    template<class T>
    void setClone(const T& options)
    {
        m_pClone = auto_ptr<TScenarioStartingOptions>(new T(options));
    }

    auto_ptr<TScenarioStartingOptions> m_pClone;
};

// Reads a run of a constant bitset as a range.
template<size_t N>
class const_bitset_iterator {
public:
    typedef std::forward_iterator_tag iterator_category;
    typedef bool value_type;
    typedef ptrdiff_t difference_type;
    typedef void pointer;
    typedef bool reference;

    const_bitset_iterator(const bitset<N>& bits, size_t position = 0)
        : m_bits(&bits), m_position(position) {}

    bool operator*() const { return (*m_bits)[m_position]; }

    const_bitset_iterator& operator++()
    {
        ++m_position;
        return *this;
    }

    // A copy of the iterator, advanced by offset bits.
    friend const_bitset_iterator operator+(const const_bitset_iterator& left, size_t offset)
    {
        const_bitset_iterator result = left;
        result.m_position += offset;
        return result;
    }

    friend bool operator!=(const const_bitset_iterator& left, const const_bitset_iterator& right)
    {
        return left.m_bits != right.m_bits || left.m_position != right.m_position;
    }

private:
    const bitset<N>* m_bits;
    size_t m_position;
};
}

bool TScenarioStartingBonusEquivalencyTester::test(const TScenarioStartingBonus& lhs,
                                                    const TScenarioStartingBonus& rhs)
{
    m_pRhs = &rhs;
    lhs.accept(*this);
    bool bEquivalent = m_bEquivalent;
    m_pRhs = NULL;
    m_bEquivalent = false;
    return bEquivalent;
}

bool operator==(const TScenarioStartingBonus& lhs, const TScenarioStartingBonus& rhs)
{
    TScenarioStartingBonusEquivalencyTester tester;
    return tester.test(lhs, rhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusSpell& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusCreature& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusBuilding& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusArtifact& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusSpellScroll& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusPrimarySkill& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusSecondarySkill& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusResource& lhs)
{
    setEquivalent(lhs);
}

auto_ptr<TScenarioStartingBonus> TScenarioStartingBonus::clone() const
{
    TScenarioStartingBonusCloner cloner;
    return cloner.clone(*this);
}

TStartingBonusPtr::TStartingBonusPtr(const TStartingBonusPtr& other)
    : m_pBonus(other->clone())
{
    if (m_pBonus.get() == NULL)
        throw TAllocationFailure();
}

TStartingBonusPtr& TStartingBonusPtr::operator=(const TStartingBonusPtr& other)
{
    std::auto_ptr<TScenarioStartingBonus> pBonus = other->clone();
    if (pBonus.get() == NULL)
        throw TAllocationFailure();
    m_pBonus = pBonus;
    return *this;
}

TScenarioBonusPrimarySkill::TScenarioBonusPrimarySkill(i32 hero,
                                                       const TArray<u32, kNumPrimarySkills>& skills)
    : TScenarioHeroBonus(hero), m_skills(skills)
{
}

TScenarioBonusSecondarySkill::TScenarioBonusSecondarySkill(i32 hero, i32 skill, i32 level)
    : TScenarioHeroBonus(hero), m_skill(skill), m_level(level)
{
}

TScenarioBonusResource::TScenarioBonusResource(i32 resource, i32 amount)
    : m_resource(resource), m_amount(amount)
{
}

bool TScenarioStartingOptionsEquivalencyTester::test(const TScenarioStartingOptions& lhs,
                                                     const TScenarioStartingOptions& rhs)
{
    m_pRhs = &rhs;
    lhs.accept(*this);
    bool bEquivalent = m_bEquivalent;
    m_pRhs = NULL;
    m_bEquivalent = false;
    return bEquivalent;
}

bool operator==(const TScenarioStartingOptions& lhs, const TScenarioStartingOptions& rhs)
{
    TScenarioStartingOptionsEquivalencyTester tester;
    return tester.test(lhs, rhs);
}

void TScenarioStartingOptionsEquivalencyTester::visit(const TScenarioOptionsBonus& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingOptionsEquivalencyTester::visit(const TScenarioOptionsCrossoverScenario& lhs)
{
    setEquivalent(lhs);
}

void TScenarioStartingOptionsEquivalencyTester::visit(const TScenarioOptionsStartingHero& lhs)
{
    setEquivalent(lhs);
}

auto_ptr<TScenarioStartingOptions> TScenarioStartingOptions::clone() const
{
    TScenarioStartingOptionsCloner cloner;
    return cloner.clone(*this);
}

TScenarioOptionsBonus::TScenarioOptionsBonus(const TScenarioOptionsBonus& other)
    : m_player(other.m_player)
{
    m_bonuses.reserve(other.m_bonuses.size());
    for (vector<TStartingBonusPtr>::const_iterator it = other.m_bonuses.begin();
         it != other.m_bonuses.end(); ++it) {
        auto_ptr<TScenarioStartingBonus> pBonus = (*it)->clone();
        if (pBonus.get() == NULL)
            throw TAllocationFailure();
        m_bonuses.push_back(pBonus);
    }
}

TScenarioOptionsBonus::TScenarioOptionsBonus(i32 player,
                                             const vector<TStartingBonusPtr>& bonuses)
    : m_player(player), m_bonuses(bonuses)
{
}

void TScenarioOptionsBonus::removeBonus(i32 index)
{
    m_bonuses.erase(m_bonuses.begin() + index);
}

bool operator==(const TScenarioOptionsBonus& lhs, const TScenarioOptionsBonus& rhs)
{
    if (lhs.getPlayer() != rhs.getPlayer() || lhs.getBonuses().size() != rhs.getBonuses().size())
        return false;
    for (u32 i = 0; i < lhs.getBonuses().size(); i++) {
        if (!(*lhs.getBonuses()[i] == *rhs.getBonuses()[i]))
            return false;
    }
    return true;
}

TScenarioOptionsCrossoverScenario::TScenarioOptionsCrossoverScenario(const vector<TChoice>& choices)
    : m_choices(choices)
{
}

void TScenarioOptionsCrossoverScenario::removeChoice(i32 index)
{
    m_choices.erase(m_choices.begin() + index);
}

TScenarioOptionsStartingHero::TScenarioOptionsStartingHero(const vector<TChoice>& choices)
    : m_choices(choices)
{
}

void TScenarioOptionsStartingHero::removeChoice(i32 index)
{
    m_choices.erase(m_choices.begin() + index);
}

// A new campaign plays GoodTheme.
TCampaign::_TImpl::_TImpl(i32 type)
    : m_type(type), m_bDifficultyChoice(false), m_music(CAMPAIGN_MUSIC_DEFAULT_CUE)
{
    u32 numScenarios = getNumRegions(akCampaignMapTraits[type]);
    m_scenarios.resize(numScenarios, TScenario(numScenarios));
}

// Read the campaign's texts back in the layout exportText writes, for
// translation. A file that does not follow it fails, and texts longer than
// the editor's limits are cut. Line breaks inside a text are tabs. Only the
// scenarios with a map have a block.
//
//     <kNameStr>:
//     campaign name
//     (empty line)
//     <kDescriptionStr>:
//     description
//     (empty line)
//                            then for each scenario with a map:
//     (empty line)
//     map name - region name
//     (empty line)
//     <kRightClickTextStr>:
//     region text
//     (empty line)           } only when the scenario
//     <kPrologueStr>:        } has a prologue
//     prologue text          }
//     (empty line)           } only when the scenario
//     <kEpilogueStr>:        } has an epilogue
//     epilogue text          }
//     (empty line)
void TCampaign::_TImpl::importText(istream& stream, i32 version)
{
    string line;
    getline(stream, line);
    if (line != string(kNameStr) + ':')
        throw TImportTextFailure();
    getline(stream, line);
    if (line.size() > s_kMaxNameLen)
        line.erase(s_kMaxNameLen);
    setName(line);
    getline(stream, line);
    if (!line.empty())
        throw TImportTextFailure();
    getline(stream, line);
    if (line != string(kDescriptionStr) + ':')
        throw TImportTextFailure();
    getline(stream, line);
    if (line.size() > s_kMaxDescriptionLen)
        line.erase(s_kMaxDescriptionLen);
    replace(line.begin(), line.end(), '\t', '\n');
    setDescription(line);
    getline(stream, line);
    if (!line.empty())
        throw TImportTextFailure();
    for (i32 scenario = 0; scenario < getNumScenarios(); scenario++) {
        TScenario& rScenario = m_scenarios[scenario];
        if (rScenario.getMap() == NULL)
            continue;
        const TCampaignScenarioMap* pMap = rScenario.getMap();
        getline(stream, line);
        if (!line.empty())
            throw TImportTextFailure();
        getline(stream, line);
        if (line != pMap->m_name + " - " + akCampaignMapTraits[m_type].m_akRegionTraits[scenario].m_name)
            throw TImportTextFailure();
        getline(stream, line);
        if (!line.empty())
            throw TImportTextFailure();
        getline(stream, line);
        if (line != string(kRightClickTextStr) + ':')
            throw TImportTextFailure();
        getline(stream, line);
        if (line.size() > TScenario::s_kMaxRegionDescLen)
            line.erase(TScenario::s_kMaxRegionDescLen);
        replace(line.begin(), line.end(), '\t', '\n');
        rScenario.setRegionDesc(line);
        if (rScenario.getPrologue() != NULL) {
            const TScenarioPrologue* pPrologue = rScenario.getPrologue();
            getline(stream, line);
            if (!line.empty())
                throw TImportTextFailure();
            getline(stream, line);
            if (line != string(kPrologueStr) + ':')
                throw TImportTextFailure();
            getline(stream, line);
            replace(line.begin(), line.end(), '\t', '\n');
            auto_ptr<TScenarioPrologue> pNewPrologue(
                new TScenarioPrologue(pPrologue->getMovie(), pPrologue->getMusic(), line));
            if (pNewPrologue.get() == NULL)
                throw TAllocationFailure();
            rScenario.setPrologue(pNewPrologue);
        }
        if (rScenario.getEpilogue() != NULL) {
            const TScenarioPrologue* pEpilogue = rScenario.getEpilogue();
            getline(stream, line);
            if (!line.empty())
                throw TImportTextFailure();
            getline(stream, line);
            if (line != string(kEpilogueStr) + ':')
                throw TImportTextFailure();
            getline(stream, line);
            replace(line.begin(), line.end(), '\t', '\n');
            auto_ptr<TScenarioPrologue> pNewEpilogue(
                new TScenarioPrologue(pEpilogue->getMovie(), pEpilogue->getMusic(), line));
            if (pNewEpilogue.get() == NULL)
                throw TAllocationFailure();
            rScenario.setEpilogue(pNewEpilogue);
        }
        getline(stream, line);
        if (!line.empty())
            throw TImportTextFailure();
    }
}

// Write the campaign's texts in the layout importText reads.
void TCampaign::_TImpl::exportText(ostream& stream, i32 version) const
{
    stream << kNameStr << ':' << '\n' << m_name << '\n' << '\n';
    {
        string description = m_description;
        replace(description.begin(), description.end(), '\n', '\t');
        stream << kDescriptionStr << ':' << '\n' << description << '\n' << '\n';
    }
    for (u32 scenario = 0; scenario < getNumScenarios(); scenario++) {
        const TScenario& rScenario = m_scenarios[scenario];
        if (rScenario.getMap() == NULL)
            continue;
        const TCampaignScenarioMap* pMap = rScenario.getMap();
        stream << '\n' << pMap->m_name << " - " << akCampaignMapTraits[m_type].m_akRegionTraits[scenario].m_name
               << '\n' << '\n';
        {
            string regionDesc = rScenario.getRegionDesc();
            replace(regionDesc.begin(), regionDesc.end(), '\n', '\t');
            stream << kRightClickTextStr << ':' << '\n' << regionDesc << '\n';
        }
        if (rScenario.getPrologue() != NULL) {
            const TScenarioPrologue* pPrologue = rScenario.getPrologue();
            string text = pPrologue->getText();
            replace(text.begin(), text.end(), '\n', '\t');
            stream << '\n' << kPrologueStr << ':' << '\n' << text << '\n';
        }
        if (rScenario.getEpilogue() != NULL) {
            const TScenarioPrologue* pEpilogue = rScenario.getEpilogue();
            string text = pEpilogue->getText();
            replace(text.begin(), text.end(), '\n', '\t');
            stream << '\n' << kEpilogueStr << ':' << '\n' << text << '\n';
        }
        stream << '\n';
    }
}

void TCampaign::_TImpl::setName(const string& newName)
{
    m_name = newName;
}

void TCampaign::_TImpl::setDescription(const string& newDescription)
{
    m_description = newDescription;
}

void TCampaign::_TImpl::setMusic(i32 newMusic)
{
    m_music = newMusic;
}

void TCampaign::_TImpl::setScenarioMap(i32 scenario, auto_ptr<TCampaignScenarioMap> pMap)
{
    m_scenarios[scenario].setMap(pMap);
}

// Removing a scenario's map also removes the scenario from every
// prerequisite relation and drops the crossover choices that bring heroes
// from it.
void TCampaign::_TImpl::removeScenarioMap(i32 scenario)
{
    TScenario& rScenario = m_scenarios[scenario];
    rScenario.removeMap();
    for (u32 other = 0; other < getNumScenarios(); other++) {
        if (other == scenario)
            continue;
        if (getBPrerequisite(scenario, other))
            rScenario.setBPrerequisite(other, false);
        TScenario& rOther = m_scenarios[other];
        if (!getBPrerequisite(other, scenario))
            continue;
        rOther.setBPrerequisite(scenario, false);
        const TScenarioOptionsCrossoverScenario* pCrossover =
            dynamic_cast<const TScenarioOptionsCrossoverScenario*>(rOther.getStartingOptions());
        if (pCrossover == NULL)
            continue;
        for (u32 choice = pCrossover->getChoices().size(); choice > 0;) {
            --choice;
            if (pCrossover->getChoices()[choice].getScenario() == scenario) {
                rOther.removeStartingOptionsChoice(choice);
                break;
            }
        }
    }
}

// Prerequisites stay transitive. Adding one also adds it to every scenario
// that directly requires this one, and gives this scenario the
// prerequisite's own prerequisites. Removing one drops the crossover choice
// that brings heroes from it.
void TCampaign::_TImpl::setBPrerequisite(i32 scenario, i32 prerequisite, bool bPrerequisite)
{
    TScenario& rScenario = m_scenarios[scenario];
    if (bPrerequisite == rScenario.getBPrerequisite(prerequisite))
        return;
    if (bPrerequisite) {
        u32 other;
        for (other = 0; other < getNumScenarios(); other++) {
            if (other != scenario && other != prerequisite && getBDirectPrerequisite(other, scenario))
                setBPrerequisite(other, prerequisite, true);
        }
        for (other = 0; other < getNumScenarios(); other++) {
            if (other != scenario && other != prerequisite && getBPrerequisite(prerequisite, other))
                rScenario.setBPrerequisite(other, true);
        }
    } else {
        const TScenarioOptionsCrossoverScenario* pCrossover =
            dynamic_cast<const TScenarioOptionsCrossoverScenario*>(rScenario.getStartingOptions());
        if (pCrossover != NULL) {
            for (u32 choice = pCrossover->getChoices().size(); choice > 0;) {
                --choice;
                if (pCrossover->getChoices()[choice].getScenario() == prerequisite) {
                    rScenario.removeStartingOptionsChoice(choice);
                    break;
                }
            }
        }
    }
    rScenario.setBPrerequisite(prerequisite, bPrerequisite);
}

void TCampaign::_TImpl::setScenarioStartingOptions(i32 scenario, auto_ptr<TScenarioStartingOptions> pOptions)
{
    m_scenarios[scenario].setStartingOptions(pOptions);
}

bool TCampaign::_TImpl::getBPrerequisite(i32 scenario, i32 prerequisite) const
{
    return m_scenarios[scenario].getBPrerequisite(prerequisite);
}

// A prerequisite that no other prerequisite of the scenario already
// requires. The campaign file stores only these.
bool TCampaign::_TImpl::getBDirectPrerequisite(i32 scenario, i32 prerequisite) const
{
    if (!getBPrerequisite(scenario, prerequisite))
        return false;
    for (u32 other = 0; other < getNumScenarios(); other++) {
        if (other != scenario && other != prerequisite && getBPrerequisite(scenario, other)
            && getBPrerequisite(other, prerequisite))
            return false;
    }
    return true;
}

TCampaign::TCampaign(const TCampaign& other)
    : _m_pImpl(other._m_pImpl)
{
}

TCampaign::TCampaign(i32 type)
    : _m_pImpl(_TImpl(type))
{
}

TCampaign::~TCampaign()
{
}

TCampaign& TCampaign::operator=(const TCampaign& other)
{
    _m_pImpl = other._m_pImpl;
    return *this;
}

void TCampaign::importText(istream& stream, i32 version)
{
    _m_pImpl->importText(stream, version);
}

void TCampaign::setName(const string& newName)
{
    _m_pImpl->setName(newName);
}

void TCampaign::setDescription(const string& newDescription)
{
    _m_pImpl->setDescription(newDescription);
}

void TCampaign::setBDifficultyChoice(bool bDifficultyChoice)
{
    _m_pImpl->m_bDifficultyChoice = bDifficultyChoice;
}

void TCampaign::setMusic(i32 newMusic)
{
    _m_pImpl->setMusic(newMusic);
}

void TCampaign::setScenarioMap(i32 scenario, auto_ptr<TCampaignScenarioMap> pMap)
{
    _m_pImpl->setScenarioMap(scenario, pMap);
}

void TCampaign::removeScenarioMap(i32 scenario)
{
    _m_pImpl->removeScenarioMap(scenario);
}

void TCampaign::setBPrerequisite(i32 scenario, i32 prerequisite, bool bPrerequisite)
{
    _m_pImpl->setBPrerequisite(scenario, prerequisite, bPrerequisite);
}

void TCampaign::setScenarioStartingOptions(i32 scenario, auto_ptr<TScenarioStartingOptions> pOptions)
{
    _m_pImpl->setScenarioStartingOptions(scenario, pOptions);
}

TScenario& TCampaign::modifyScenario(i32 scenario)
{
    return _m_pImpl->m_scenarios[scenario];
}

void TCampaign::exportText(ostream& stream, i32 version) const
{
    _m_pImpl->exportText(stream, version);
}

i32 TCampaign::getType() const
{
    return _m_pImpl->m_type;
}

const string& TCampaign::getName() const
{
    return _m_pImpl->m_name;
}

const string& TCampaign::getDescription() const
{
    return _m_pImpl->m_description;
}

bool TCampaign::getBDifficultyChoice() const
{
    return _m_pImpl->m_bDifficultyChoice;
}

i32 TCampaign::getMusic() const
{
    return _m_pImpl->m_music;
}

const TScenario& TCampaign::getScenario(i32 scenario) const
{
    return _m_pImpl->m_scenarios[scenario];
}

bool TCampaign::getBPrerequisite(i32 scenario, i32 prerequisite) const
{
    return _m_pImpl->getBPrerequisite(scenario, prerequisite);
}

bool TCampaign::getBDirectPrerequisite(i32 scenario, i32 prerequisite) const
{
    return _m_pImpl->getBDirectPrerequisite(scenario, prerequisite);
}

// By default the heroes keep their experience, primary and secondary
// skills and spells, but not their artifacts.
TScenarioCrossover::TScenarioCrossover()
{
    setBRetained(eRetainExperience);
    setBRetained(eRetainPrimarySkills);
    setBRetained(eRetainSecondarySkills);
    setBRetained(eRetainSpells);
}

// Older campaign files hold shorter planes, which fill the start of the
// current ones: the creatures before file version 4 (a Restoration of
// Erathia campaign), and the artifacts before version 6 (Armageddon's
// Blade's plane). The original artifact plane belongs to file versions
// before 3, which the document no longer accepts.
void TScenarioCrossover::read(TRawIStream& stream, i32 version)
{
    readBitset(stream, &m_retained);
    if (version >= CAMPAIGN_FORMAT_EXPANDED_CREATURES) {
        readBitset(stream, &m_creatures);
    } else {
        bitset<kNumOldCreatures> oldCreatures;
        readBitset(stream, &oldCreatures);
        copy(bitset_iterator<kNumOldCreatures>(oldCreatures),
             bitset_iterator<kNumOldCreatures>(oldCreatures, kNumOldCreatures),
             bitset_iterator<kNumCreatures>(m_creatures));
    }
    if (version >= CAMPAIGN_FORMAT_SOD) {
        readBitset(stream, &m_artifacts);
    } else if (version >= CAMPAIGN_FORMAT_ROE) {
        bitset<kNumOldArtifacts> oldArtifacts;
        readBitset(stream, &oldArtifacts);
        copy(bitset_iterator<kNumOldArtifacts>(oldArtifacts),
             bitset_iterator<kNumOldArtifacts>(oldArtifacts, kNumOldArtifacts),
             bitset_iterator<kNumArtifacts>(m_artifacts));
    } else {
        bitset<kNumOriginalArtifacts> originalArtifacts;
        readBitset(stream, &originalArtifacts);
        copy(bitset_iterator<kNumOriginalArtifacts>(originalArtifacts),
             bitset_iterator<kNumOriginalArtifacts>(originalArtifacts, kNumOriginalArtifacts),
             bitset_iterator<kNumArtifacts>(m_artifacts));
    }
}

// Restoration of Erathia and Armageddon's Blade campaigns store
// Armageddon's Blade's artifact plane, the first kNumOldArtifacts bits.
//
// Retail bug: saving a Restoration of Erathia campaign (one opened from a
// file of version 3) writes the full 145-creature plane, 19 bytes, where
// read() expects the 138-creature plane of 18, so each scenario record of
// the saved file is read a further byte out of step (see saveCampaign).
void TScenarioCrossover::write(TRawOStream& stream, i32 version) const
{
    writeBitset(stream, m_retained);
    writeBitset(stream, m_creatures);
    if (version >= eCampaignVersionShadowOfDeath) {
        writeBitset(stream, m_artifacts);
    } else {
        bitset<kNumOldArtifacts> oldArtifacts;
        copy(const_bitset_iterator<kNumArtifacts>(m_artifacts),
             const_bitset_iterator<kNumArtifacts>(m_artifacts) + kNumOldArtifacts,
             bitset_iterator<kNumOldArtifacts>(oldArtifacts));
        writeBitset(stream, oldArtifacts);
    }
}

TScenarioPrologue::TScenarioPrologue()
    : m_movie(0), m_music(0)
{
}

TScenarioPrologue::TScenarioPrologue(i32 movie, i32 music, const string& text)
    : m_movie(movie), m_music(music), m_text(text)
{
}

// A prologue record: the movie byte, the music byte, then the text.
TRawIStream& operator>>(TRawIStream& stream, TScenarioPrologue& prologue)
{
    string text;
    i32 movie = readValue<i8>(stream);
    i32 music = readValue<i8>(stream);
    stream >> text;
    prologue = TScenarioPrologue(movie, music, text);
    return stream;
}

TRawOStream& operator<<(TRawOStream& stream, const TScenarioPrologue& prologue)
{
    stream << static_cast<ubyte>(prologue.getMovie());
    stream << static_cast<ubyte>(prologue.getMusic());
    stream << prologue.getText();
    return stream;
}

class TScenario::_TImpl {
public:
    explicit _TImpl(i32 numScenarios);
    _TImpl(const _TImpl& other);

    void setMap(auto_ptr<TCampaignScenarioMap> pMap);
    // Without a map the scenario keeps only its region color; the campaign
    // clears its prerequisites.
    void removeMap()
    {
        m_pMap = auto_ptr<TCampaignScenarioMap>();
        m_difficulty = TScenario::eDifficultyNormal;
        m_regionDesc = string();
        m_pPrologue = auto_ptr<TScenarioPrologue>();
        m_pEpilogue = auto_ptr<TScenarioPrologue>();
        m_crossover = TScenarioCrossover();
        m_pStartingOptions = auto_ptr<TScenarioStartingOptions>();
    }
    void setStartingOptions(auto_ptr<TScenarioStartingOptions> pOptions);
    void removeStartingOptionsChoice(i32 index);
    void setPrologue(auto_ptr<TScenarioPrologue> pPrologue) { m_pPrologue = pPrologue; }
    void removePrologue() { m_pPrologue = auto_ptr<TScenarioPrologue>(); }
    void setEpilogue(auto_ptr<TScenarioPrologue> pEpilogue) { m_pEpilogue = pEpilogue; }
    void removeEpilogue() { m_pEpilogue = auto_ptr<TScenarioPrologue>(); }

    TRefCountingAutoPtr<TCampaignScenarioMap> m_pMap;
    vector<bool> m_prerequisites;
    i32 m_regionColor;
    i32 m_difficulty;
    string m_regionDesc;
    auto_ptr<TScenarioPrologue> m_pPrologue;
    auto_ptr<TScenarioPrologue> m_pEpilogue;
    TScenarioCrossover m_crossover;
    auto_ptr<TScenarioStartingOptions> m_pStartingOptions;
};

TScenario::_TImpl::_TImpl(const _TImpl& other)
    : m_pMap(other.m_pMap), m_prerequisites(other.m_prerequisites),
      m_regionColor(other.m_regionColor), m_difficulty(other.m_difficulty),
      m_regionDesc(other.m_regionDesc), m_crossover(other.m_crossover)
{
    if (m_pMap.get() == NULL)
        return;
    if (other.m_pPrologue.get() != NULL) {
        m_pPrologue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*other.m_pPrologue));
        if (m_pPrologue.get() == NULL)
            throw TAllocationFailure();
    }
    if (other.m_pEpilogue.get() != NULL) {
        m_pEpilogue = auto_ptr<TScenarioPrologue>(new TScenarioPrologue(*other.m_pEpilogue));
        if (m_pEpilogue.get() == NULL)
            throw TAllocationFailure();
    }
    m_pStartingOptions = other.m_pStartingOptions->clone();
    if (m_pStartingOptions.get() == NULL)
        throw TAllocationFailure();
}

TScenario::_TImpl::_TImpl(i32 numScenarios)
    : m_pMap(auto_ptr<TCampaignScenarioMap>()), m_prerequisites(numScenarios),
      m_regionColor(0), m_difficulty(TScenario::eDifficultyNormal)
{
}

// A new map keeps what of the starting options still applies to it: a
// bonus moves to a playable player and loses the buildings of another town
// and the heroes the player no longer has; crossover choices move to a
// playable player; starting hero choices drop heroes the map does not offer.
// Options left without a choice become an empty bonus list.
//
// Retail bug: a bonus for the hero generated at the main town is always
// lost. Its number, kGeneratedHero, is looked for among the player's own
// heroes too, so even reading the same map again drops the bonus.
void TScenario::_TImpl::setMap(auto_ptr<TCampaignScenarioMap> pMap)
{
    TRefCountingAutoPtr<TCampaignScenarioMap> pOldMap(m_pMap);
    m_pMap = pMap;
    i32 firstPlayer = 0;
    while (!m_pMap.get()->getPlayer(firstPlayer).isHumanPlayable())
        firstPlayer++;
    if (m_pStartingOptions.get() != NULL) {
        if (dynamic_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get()) != NULL) {
            TScenarioOptionsBonus* pBonusOptions = static_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get());
            i32 oldTownType = pOldMap.get()->getPlayer(pBonusOptions->getPlayer()).getMainTownType();
            const TCampaignScenarioMap::TPlayerInfo* pPlayer = &m_pMap.get()->getPlayer(pBonusOptions->getPlayer());
            if (!pPlayer->isHumanPlayable()) {
                pBonusOptions = static_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get());
                pBonusOptions->setPlayer(firstPlayer);
                pPlayer = &m_pMap.get()->getPlayer(firstPlayer);
            }
            i32 newTownType = pPlayer->getMainTownType();
            if (oldTownType != eTownNeutral && newTownType != oldTownType) {
                u32 i = pBonusOptions->getNumBonuses();
                while (i > 0) {
                    i--;
                    if (dynamic_cast<TScenarioBonusBuilding*>(pBonusOptions->getBonuses()[i].get()) != NULL)
                        pBonusOptions->removeBonus(i);
                }
            }
            u32 i = pBonusOptions->getBonuses().size();
            while (i > 0) {
                i--;
                TScenarioHeroBonus* pHeroBonus = dynamic_cast<TScenarioHeroBonus*>(pBonusOptions->getBonuses()[i].get());
                if (pHeroBonus != NULL && pHeroBonus->getHero() != kMostPowerfulHero) {
                    i32 hero = pHeroBonus->getHero();
#if HOMM3_FIX_BUGS
                    // The generated hero is not among the player's own heroes.
                    if (hero == kGeneratedHero && pPlayer->getBGenerateHeroAtMainTown())
                        continue;
#endif
                    if (hero == kGeneratedHero && !pPlayer->getBGenerateHeroAtMainTown()) {
                        pBonusOptions->removeBonus(i);
                    } else {
                        const map<i32, string>& heroes = pPlayer->getHeroes();
                        if (heroes.find(hero) == heroes.end())
                            pBonusOptions->removeBonus(i);
                    }
                }
            }
        } else {
            if (dynamic_cast<TScenarioOptionsCrossoverScenario*>(m_pStartingOptions.get()) != NULL) {
                TScenarioOptionsCrossoverScenario* pCrossoverOptions
                    = static_cast<TScenarioOptionsCrossoverScenario*>(m_pStartingOptions.get());
                for (u32 i = 0; i < pCrossoverOptions->getChoices().size(); i++) {
                    TScenarioOptionsCrossoverScenario::TChoice& choice = pCrossoverOptions->m_choices[i];
                    if (!m_pMap.get()->getPlayer(pCrossoverOptions->getChoices()[i].getPlayer()).isHumanPlayable())
                        choice.m_player = firstPlayer;
                }
            } else {
                u32 playerIndex;
                for (playerIndex = 0; playerIndex < TCampaignScenarioMap::kNumPlayers; playerIndex++) {
                    const TCampaignScenarioMap::TPlayerInfo& player = m_pMap.get()->getPlayer(playerIndex);
                    if (player.isHumanPlayable() && (player.getBGenerateHeroAtMainTown() || player.getBHasRandomHero()))
                        break;
                }
                i32 heroPlayer = playerIndex;
                if (heroPlayer < TCampaignScenarioMap::kNumPlayers) {
                    TScenarioOptionsStartingHero* pHeroOptions
                        = static_cast<TScenarioOptionsStartingHero*>(m_pStartingOptions.get());
                    u32 i = pHeroOptions->getChoices().size();
                    while (i > 0) {
                        i--;
                        TScenarioOptionsStartingHero::TChoice& choice = pHeroOptions->m_choices[i];
                        i32 hero = choice.getHero();
                        if (hero != TScenarioOptionsStartingHero::kRandomHero && !m_pMap.get()->getHeroes()[hero]) {
                            pHeroOptions->removeChoice(i);
                            continue;
                        }
                        const TCampaignScenarioMap::TPlayerInfo& player
                            = m_pMap.get()->getPlayer(choice.getPlayer());
                        if (!player.isHumanPlayable() || !(player.getBGenerateHeroAtMainTown() || player.getBHasRandomHero())) {
                            choice = TScenarioOptionsStartingHero::TChoice(choice.getHero(), heroPlayer);
                        }
                    }
                    if (pHeroOptions->getChoices().empty())
                        m_pStartingOptions = auto_ptr<TScenarioStartingOptions>();
                } else {
                    m_pStartingOptions = auto_ptr<TScenarioStartingOptions>();
                }
            }
        }
    }
    if (m_pStartingOptions.get() == NULL) {
        m_pStartingOptions = auto_ptr<TScenarioStartingOptions>(
            new TScenarioOptionsBonus(firstPlayer, vector<TStartingBonusPtr>()));
        if (m_pStartingOptions.get() == NULL)
            throw TAllocationFailure();
    }
}

void TScenario::_TImpl::setStartingOptions(auto_ptr<TScenarioStartingOptions> pOptions)
{
    m_pStartingOptions = pOptions;
}

// Removing the last crossover choice leaves the scenario an empty bonus list
// for its first playable player.
void TScenario::_TImpl::removeStartingOptionsChoice(i32 index)
{
    TScenarioOptionsCrossoverScenario* pOptions
        = static_cast<TScenarioOptionsCrossoverScenario*>(m_pStartingOptions.get());
    pOptions->removeChoice(index);
    if (pOptions->getChoices().size() != 0)
        return;
    i32 player = 0;
    while (!m_pMap.get()->getPlayer(player).isHumanPlayable())
        player++;
    m_pStartingOptions = auto_ptr<TScenarioStartingOptions>(
        new TScenarioOptionsBonus(player, vector<TStartingBonusPtr>()));
    if (m_pStartingOptions.get() == NULL)
        throw TAllocationFailure();
}

TScenario::TScenario(i32 numScenarios)
    : _m_pImpl(_TImpl(numScenarios))
{
}

void TScenario::setRegionColor(i32 newRegionColor)
{
    _m_pImpl->m_regionColor = newRegionColor;
}

void TScenario::setDifficulty(i32 newDifficulty)
{
    _m_pImpl->m_difficulty = newDifficulty;
}

void TScenario::setRegionDesc(const string& newRegionDesc)
{
    _m_pImpl->m_regionDesc = newRegionDesc;
}

void TScenario::setPrologue(auto_ptr<TScenarioPrologue> pPrologue)
{
    _m_pImpl->setPrologue(pPrologue);
}

void TScenario::removePrologue()
{
    _m_pImpl->removePrologue();
}

void TScenario::setEpilogue(auto_ptr<TScenarioPrologue> pEpilogue)
{
    _m_pImpl->setEpilogue(pEpilogue);
}

void TScenario::removeEpilogue()
{
    _m_pImpl->removeEpilogue();
}

void TScenario::setCrossover(const TScenarioCrossover& newCrossover)
{
    _m_pImpl->m_crossover = newCrossover;
}

const TCampaignScenarioMap* TScenario::getMap() const
{
    return _m_pImpl->m_pMap.get();
}

i32 TScenario::getRegionColor() const
{
    return _m_pImpl->m_regionColor;
}

i32 TScenario::getDifficulty() const
{
    return _m_pImpl->m_difficulty;
}

const string& TScenario::getRegionDesc() const
{
    return _m_pImpl->m_regionDesc;
}

const TScenarioPrologue* TScenario::getPrologue() const
{
    return _m_pImpl->m_pPrologue.get();
}

const TScenarioPrologue* TScenario::getEpilogue() const
{
    return _m_pImpl->m_pEpilogue.get();
}

const TScenarioCrossover& TScenario::getCrossover() const
{
    return _m_pImpl->m_crossover;
}

const TScenarioStartingOptions* TScenario::getStartingOptions() const
{
    return _m_pImpl->m_pStartingOptions.get();
}

void TScenario::setMap(auto_ptr<TCampaignScenarioMap> pMap)
{
    _m_pImpl->setMap(pMap);
}

void TScenario::removeMap()
{
    _m_pImpl->removeMap();
}

void TScenario::setBPrerequisite(i32 scenario, bool bPrerequisite)
{
    _m_pImpl->m_prerequisites[scenario] = bPrerequisite;
}

void TScenario::setStartingOptions(auto_ptr<TScenarioStartingOptions> pOptions)
{
    _m_pImpl->setStartingOptions(pOptions);
}

void TScenario::removeStartingOptionsChoice(i32 index)
{
    _m_pImpl->removeStartingOptionsChoice(index);
}

bool TScenario::getBPrerequisite(i32 scenario) const
{
    return _m_pImpl->m_prerequisites[scenario];
}

// A player that is not in the map is no human's and has no main town.
void TCampaignScenarioMap::TPlayerInfo::setBPresent(bool bPresent)
{
    if (!bPresent) {
        m_bHumanPlayable = false;
        m_bHasMainTown = false;
        m_numPlaceholders = 0;
        m_mainTownType = eTownNeutral;
    }
    m_bPresent = bPresent;
}

void TCampaignScenarioMap::TPlayerInfo::setMainTown(i32 townType)
{
    m_bHasMainTown = true;
    m_mainTownType = townType;
}

void TCampaignScenarioMap::TPlayerInfo::setHeroes(const map<i32, string>& newHeroes)
{
    m_heroes = newHeroes;
}

// bAnyVersion admits intermediate formats. The map must still be old
// enough for the edition the campaign targets.
TCampaignScenarioMap::TCampaignScenarioMap(const string& fileName, streambuf* pStreamBuf, i32 campaignVersion,
                                           bool bAnyVersion)
    : m_fileName(fileName)
{
    i32 maxVersion = campaignVersion == eCampaignVersionShadowOfDeath
        ? MAP_FORMAT_SHADOW_OF_DEATH
        : campaignVersion == eCampaignVersionArmageddonsBlade
            ? MAP_FORMAT_ARMAGEDDONS_BLADE
            : MAP_FORMAT_RESTORATION_OF_ERATHIA;
    TRawIStream stream(pStreamBuf);
    try {
        i32 version = readValue<i32>(stream);
        if (version > maxVersion
            || (!bAnyVersion && version != MAP_FORMAT_SHADOW_OF_DEATH
                && version != MAP_FORMAT_ARMAGEDDONS_BLADE
                && version != MAP_FORMAT_RESTORATION_OF_ERATHIA))
            throw TMapFileIsIncorrectVersion(maxVersion, version);
        TGameMapHeader header(stream, version);
        if (!header.m_bPlayable)
            throw TMapIsUnplayable();
        m_name = header.m_name;
        m_heroes = header.m_availableHeroes;
        const map<i32, TGameMapHeader::TCustomHero>& customHeroes = header.m_customHeroes;
        for (map<i32, TGameMapHeader::TCustomHero>::const_iterator pHero = customHeroes.begin();
             pHero != customHeroes.end(); ++pHero) {
            if (!pHero->second.m_name.empty())
                m_heroNames.insert(map<i32, string>::value_type(pHero->first, pHero->second.m_name));
        }
        for (u32 player = 0; player < kNumPlayers; player++) {
            const TGameMapHeader::TPlayerSlot& slot = header.m_aPlayer[player];
            TPlayerInfo& info = m_aPlayer[player];
            if (slot.m_bHumanPlayable || slot.m_bComputerPlayable) {
                info.setBPresent(true);
                info.setBHumanPlayable(slot.m_bHumanPlayable);
                info.setNumPlaceholders(slot.m_numPlaceholders);
                if (slot.m_bHasMainTown) {
                    info.setMainTown(slot.m_mainTownType);
                    info.setBGenerateHeroAtMainTown(slot.m_bGenerateHero);
                }
                map<i32, string> heroes;
                for (vector<TGameMapHeader::THeroIdentity>::const_iterator pHero = slot.m_heroes.begin();
                     pHero != slot.m_heroes.end(); ++pHero) {
                    string name = pHero->m_name;
                    if (name.empty())
                        name = getHeroName(pHero->m_heroID);
                    heroes.insert(map<i32, string>::value_type(pHero->m_heroID, name));
                }
                info.setHeroes(heroes);
                info.setBHasRandomHero(slot.m_bRandomHero);
            }
        }
    } catch (const TRawIStream::TReadFailure&) {
        throw TMapFileIsInvalid();
    }
}

TCampaignScenarioMap::~TCampaignScenarioMap()
{
}

// A hero's custom name in the map, else the hero's own.
string TCampaignScenarioMap::getHeroName(i32 hero) const
{
    map<i32, string>::const_iterator it = m_heroNames.find(hero);
    if (it != m_heroNames.end())
        return it->second;
    return akHeroTraits[hero].m_name;
}
