// The campaign model: the copy-on-write campaign and its scenarios, the
// starting options and bonuses a scenario offers, what crosses over from
// the previous scenario, and the export and import of the campaign's texts.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <string.h>

#include <algorithm>
#include <map>

#include "va.h"
#include "armygrp.h"
// Evidence: The artifact header is read ahead of the campaign's own, as
// the bonus and crossover pages read it. Its combination records
// instantiate bitset<kNumArtifacts> before the crossover's creature plane
// does, and the closing batch has the artifact plane's reference
// assignment and set ahead of the creature plane's (0x40f4e0 before
// 0x40f550, 0x40f940 before 0x40f9a0).
#include "artifact.h"
#include "CampaignEditor/BitsetIterator.h"
#include "campaignmap.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
// Evidence: The stream header is read behind the campaign's own. Its
// string reader names the bulk read and std::copy<char*>, and the closing
// batch has TRefCountingPtr's out-of-class members for TCampaign and
// TScenario (0x40d420..0x40d620) ahead of read and copy (0x40d6c0,
// 0x40d700), and those ahead of the cloners' setClone (0x40d720)
// (docs/vc6/emission-order.md).
#include "CampaignEditor/RawStream.h"
// Evidence: The map header is read behind the campaign's own. The run
// behind TCampaignScenarioMap's stream constructor (0x40a1f0) has
// TPlayerInfo's constructor and the TCreateFailure and map<int, string>
// destructors ahead of TGameMapHeader::TPlayerSlot's destructor
// (0x40a850), which TGameMapHeader's inline constructor writes where the
// class is read (docs/vc6/emission-order.md).
#include "CampaignEditor/GameMapHeader.h"
#include "mapformat.h"
// FLAGGED FOR CLEANUP (accepted for 100%): only the scenario map's
// getHeroName needs the hero traits. Reading them here also reproduces
// importText's load order. The original include position is uncertain.
#include "herotraits.h"

class TCampaign::_TImpl {
public:
    explicit _TImpl(int type);

    unsigned int getNumScenarios() const { return getNumRegions(akCampaignMapTraits[m_type]); }

    void setName(const string& newName);
    void setDescription(const string& newDescription);
    void setMusic(int newMusic);
    void setScenarioMap(int scenario, auto_ptr<TCampaignScenarioMap> pMap);
    void removeScenarioMap(int scenario);
    void setBPrerequisite(int scenario, int prerequisite, bool bPrerequisite);
    void setScenarioStartingOptions(int scenario, auto_ptr<TScenarioStartingOptions> pOptions);
    bool getBPrerequisite(int scenario, int prerequisite) const;
    bool getBDirectPrerequisite(int scenario, int prerequisite) const;
    void importText(istream& stream, int version);
    void exportText(ostream& stream, int version) const;

    int m_type;
    string m_name;
    string m_description;
    bool m_bDifficultyChoice;
    int m_music;
    vector<TScenario> m_scenarios;
};

// Two bonuses, or two option sets, are equal when they have the same type
// and the same fields. The left one's visit picks the type, and a tester of
// that type then visits the right one.
//
// Evidence: The RTTI marks every visitor's TVisitor base private
// (attributes 9). The testers befriend the class that hands them to
// accept, as the map editor's quest and condition testers do.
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
    //
    // Evidence: The map editor's quest and condition testers' _test does
    // the same (Loki). A member template instantiates the right-hand testers
    // only in the closing batch, where their visits follow the bit set
    // references' assignments and TRefCountingAutoPtr's wrapper constructor
    // (h3ccmped 0x40f7b0..0x40f8c0).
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
//
// Evidence: The members are defined in the class. The eight visits, clone
// and the implicit destructor (0x4053b0) come out in one run behind
// TScenarioStartingBonus::clone, their first user, in definition order with
// the compiler's own members last (docs/vc6/emission-order.md).
class TScenarioStartingBonusCloner : private TScenarioStartingBonus::TVisitor {
public:
    VA(0x00405300, 0xd)
    virtual void visit(const TScenarioBonusSpell& bonus) { setClone(bonus); }
    VA(0x00405310, 0xd)
    virtual void visit(const TScenarioBonusCreature& bonus) { setClone(bonus); }
    VA(0x00405320, 0xd)
    virtual void visit(const TScenarioBonusBuilding& bonus) { setClone(bonus); }
    VA(0x00405330, 0xd)
    virtual void visit(const TScenarioBonusArtifact& bonus) { setClone(bonus); }
    VA(0x00405340, 0xd)
    virtual void visit(const TScenarioBonusSpellScroll& bonus) { setClone(bonus); }
    VA(0x00405350, 0xd)
    virtual void visit(const TScenarioBonusPrimarySkill& bonus) { setClone(bonus); }
    VA(0x00405360, 0xd)
    virtual void visit(const TScenarioBonusSecondarySkill& bonus) { setClone(bonus); }
    VA(0x00405370, 0xd)
    virtual void visit(const TScenarioBonusResource& bonus) { setClone(bonus); }

    VA(0x00405380, 0x2e)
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
//
// Evidence: Defined in the class like TScenarioStartingBonusCloner's
// members.
class TScenarioStartingOptionsCloner : private TScenarioStartingOptions::TVisitor {
public:
    VA(0x00405680, 0xd)
    virtual void visit(const TScenarioOptionsBonus& options) { setClone(options); }
    VA(0x00405690, 0xd)
    virtual void visit(const TScenarioOptionsCrossoverScenario& options) { setClone(options); }
    VA(0x004056a0, 0xd)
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

// Reads a run of a constant bitset as a range (the counterpart of
// bitset_iterator, whose elements are references).
template<size_t N>
class const_bitset_iterator {
public:
    const_bitset_iterator(const bitset<N>& bits, size_t position = 0)
        : m_bits(&bits), m_position(position) {}

    bool operator*() const { return (*m_bits)[m_position]; }

    const_bitset_iterator& operator++()
    {
        ++m_position;
        return *this;
    }

    // A copy of the iterator, advanced by offset bits.
    //
    // Evidence: TScenarioCrossover::write (0x408250) ends its old-artifact
    // copy at begin + kNumOldArtifacts and keeps the copy in the frame
    // (0x40836d, 0x40837b). The game's bitset_iterator_type has the same
    // operator (Mac, include/Game/bitset_iterator.h). The write's inline
    // budget allows 41..44 tuples here: this form is 41, the by-value form
    // 33 and a member 45 or more.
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

VA(0x00405020, 0x23)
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

VA(0x00405050, 0x2c)
bool operator==(const TScenarioStartingBonus& lhs, const TScenarioStartingBonus& rhs)
{
    TScenarioStartingBonusEquivalencyTester tester;
    return tester.test(lhs, rhs);
}

VA(0x00405080, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusSpell& lhs)
{
    setEquivalent(lhs);
}

VA(0x004050c0, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusCreature& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405100, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusBuilding& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405140, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusArtifact& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405180, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusSpellScroll& lhs)
{
    setEquivalent(lhs);
}

VA(0x004051c0, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusPrimarySkill& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405200, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusSecondarySkill& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405240, 0x36)
void TScenarioStartingBonusEquivalencyTester::visit(const TScenarioBonusResource& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405280, 0x7e)
auto_ptr<TScenarioStartingBonus> TScenarioStartingBonus::clone() const
{
    TScenarioStartingBonusCloner cloner;
    return cloner.clone(*this);
}

VA(0x004053d0, 0x4e)
TScenarioBonusPrimarySkill::TScenarioBonusPrimarySkill(int hero,
                                                       const TArray<unsigned int, kNumPrimarySkills>& skills)
    : TScenarioHeroBonus(hero), m_skills(skills)
{
}

VA(0x00405480, 0x20)
TScenarioBonusSecondarySkill::TScenarioBonusSecondarySkill(int hero, int skill, int level)
    : TScenarioHeroBonus(hero), m_skill(skill), m_level(level)
{
}

VA(0x004054b0, 0x19)
TScenarioBonusResource::TScenarioBonusResource(int resource, int amount)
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

VA(0x00405510, 0x2c)
bool operator==(const TScenarioStartingOptions& lhs, const TScenarioStartingOptions& rhs)
{
    TScenarioStartingOptionsEquivalencyTester tester;
    return tester.test(lhs, rhs);
}

VA(0x00405540, 0x36)
void TScenarioStartingOptionsEquivalencyTester::visit(const TScenarioOptionsBonus& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405580, 0x36)
void TScenarioStartingOptionsEquivalencyTester::visit(const TScenarioOptionsCrossoverScenario& lhs)
{
    setEquivalent(lhs);
}

VA(0x004055c0, 0x36)
void TScenarioStartingOptionsEquivalencyTester::visit(const TScenarioOptionsStartingHero& lhs)
{
    setEquivalent(lhs);
}

VA(0x00405600, 0x7e)
auto_ptr<TScenarioStartingOptions> TScenarioStartingOptions::clone() const
{
    TScenarioStartingOptionsCloner cloner;
    return cloner.clone(*this);
}

VA(0x004056b0, 0x1a0)
TScenarioOptionsBonus::TScenarioOptionsBonus(const TScenarioOptionsBonus& other)
    : m_player(other.m_player)
{
    m_bonuses.reserve(other.m_bonuses.size());
    for (vector<auto_ptr<TScenarioStartingBonus> >::const_iterator it = other.m_bonuses.begin();
         it != other.m_bonuses.end(); ++it) {
        auto_ptr<TScenarioStartingBonus> pBonus = (*it)->clone();
        if (pBonus.get() == NULL)
            throw TAllocationFailure();
        m_bonuses.push_back(pBonus);
    }
}

VA(0x00405920, 0xb4)
TScenarioOptionsBonus::TScenarioOptionsBonus(int player,
                                             const vector<auto_ptr<TScenarioStartingBonus> >& bonuses)
    : m_player(player), m_bonuses(bonuses)
{
}

VA(0x004059e0, 0x8d)
void TScenarioOptionsBonus::removeBonus(int index)
{
    m_bonuses.erase(m_bonuses.begin() + index);
}

VA(0x00405a70, 0x7f)
bool operator==(const TScenarioOptionsBonus& lhs, const TScenarioOptionsBonus& rhs)
{
    if (lhs.getPlayer() != rhs.getPlayer() || lhs.getBonuses().size() != rhs.getBonuses().size())
        return false;
    for (unsigned int i = 0; i < lhs.getBonuses().size(); i++) {
        if (!(*lhs.getBonuses()[i] == *rhs.getBonuses()[i]))
            return false;
    }
    return true;
}

VA(0x00405af0, 0xa6)
TScenarioOptionsCrossoverScenario::TScenarioOptionsCrossoverScenario(const vector<TChoice>& choices)
    : m_choices(choices)
{
}

VA(0x00405bc0, 0x3f)
void TScenarioOptionsCrossoverScenario::removeChoice(int index)
{
    m_choices.erase(m_choices.begin() + index);
}

VA(0x00405c00, 0xa6)
TScenarioOptionsStartingHero::TScenarioOptionsStartingHero(const vector<TChoice>& choices)
    : m_choices(choices)
{
}

void TScenarioOptionsStartingHero::removeChoice(int index)
{
    m_choices.erase(m_choices.begin() + index);
}

// A new campaign plays GoodTheme, cue 0x22 of the game's music table.
//
// Evidence: The model does not read the music table's header
// (campaignmusic.h, whose CAMPAIGN_MUSIC_DEFAULT_CUE is this value). Read
// ahead of Campaign.h, it puts 16 more handles ahead of TImportTextFailure's
// vtable and the label strings: importText then reloads this ahead of the
// scenario index (99.99%; retail 0x4069f7, 0x4069fb), and
// TCampaignScenarioMap's RTTI group comes ahead of TMapFileIsInvalid's,
// where retail has it behind (0x94318, 0x94348).
VA(0x00405ce0, 0x195)
TCampaign::_TImpl::_TImpl(int type)
    : m_type(type), m_bDifficultyChoice(false), m_music(0x22)
{
    // Evidence: The traits are indexed with the parameter, still in EAX
    // from the m_type store (0x405d54). getNumScenarios() reloads m_type
    // after the string members' stores (98.63%).
    unsigned int numScenarios = getNumRegions(akCampaignMapTraits[type]);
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
//
// Evidence: The signed scenario index is compared with the unsigned count;
// an unsigned index, as exportText has, gives 99.99%. The loop reloads the
// scenario index at 0x4069f7 and this at 0x4069fb. After restoring
// EGameResource, reading herotraits.h with campaignmap.h swaps those two
// loads. GameMapHeader.cpp reads the bit set iterator before its stream
// header and the crossover page reads CampaignEditorText.h immediately
// after Campaign.h; with both, leaving the hero traits to the map reader
// and the music table's header unread gives the original order
// (docs/vc6/handle-period.md).
VA(0x00405fc0, 0xc10)
void TCampaign::_TImpl::importText(istream& stream, int version)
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
    for (int scenario = 0; scenario < getNumScenarios(); scenario++) {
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
VA(0x00406c40, 0x540)
void TCampaign::_TImpl::exportText(ostream& stream, int version) const
{
    stream << kNameStr << ':' << '\n' << m_name << '\n' << '\n';
    {
        string description = m_description;
        replace(description.begin(), description.end(), '\n', '\t');
        stream << kDescriptionStr << ':' << '\n' << description << '\n' << '\n';
    }
    for (unsigned int scenario = 0; scenario < getNumScenarios(); scenario++) {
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

VA(0x00407180, 0x131)
void TCampaign::_TImpl::setName(const string& newName)
{
    m_name = newName;
}

VA(0x004072c0, 0x131)
void TCampaign::_TImpl::setDescription(const string& newDescription)
{
    m_description = newDescription;
}

VA(0x00407400, 0xa)
void TCampaign::_TImpl::setMusic(int newMusic)
{
    m_music = newMusic;
}

VA(0x00407410, 0x63)
void TCampaign::_TImpl::setScenarioMap(int scenario, auto_ptr<TCampaignScenarioMap> pMap)
{
    m_scenarios[scenario].setMap(pMap);
}

// Removing a scenario's map also removes the scenario from every
// prerequisite relation and drops the crossover choices that bring heroes
// from it.
//
// Evidence: The crossover-choice removal loop is repeated in
// setBPrerequisite; a file-static helper for both drops them to 59.74% and
// 62.80%.
VA(0x00407480, 0xe4)
void TCampaign::_TImpl::removeScenarioMap(int scenario)
{
    TScenario& rScenario = m_scenarios[scenario];
    rScenario.removeMap();
    for (unsigned int other = 0; other < getNumScenarios(); other++) {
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
        for (unsigned int choice = pCrossover->getChoices().size(); choice > 0;) {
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
VA(0x00407570, 0x147)
void TCampaign::_TImpl::setBPrerequisite(int scenario, int prerequisite, bool bPrerequisite)
{
    TScenario& rScenario = m_scenarios[scenario];
    if (bPrerequisite == rScenario.getBPrerequisite(prerequisite))
        return;
    if (bPrerequisite) {
        unsigned int other;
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
            for (unsigned int choice = pCrossover->getChoices().size(); choice > 0;) {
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

VA(0x004076c0, 0x63)
void TCampaign::_TImpl::setScenarioStartingOptions(int scenario, auto_ptr<TScenarioStartingOptions> pOptions)
{
    m_scenarios[scenario].setStartingOptions(pOptions);
}

VA(0x00407730, 0x17)
bool TCampaign::_TImpl::getBPrerequisite(int scenario, int prerequisite) const
{
    return m_scenarios[scenario].getBPrerequisite(prerequisite);
}

// A prerequisite that no other prerequisite of the scenario already
// requires. The campaign file stores only these.
VA(0x00407750, 0x73)
bool TCampaign::_TImpl::getBDirectPrerequisite(int scenario, int prerequisite) const
{
    if (!getBPrerequisite(scenario, prerequisite))
        return false;
    for (unsigned int other = 0; other < getNumScenarios(); other++) {
        if (other != scenario && other != prerequisite && getBPrerequisite(scenario, other)
            && getBPrerequisite(other, prerequisite))
            return false;
    }
    return true;
}

VA(0x004077d0, 0xf)
TCampaign::TCampaign(const TCampaign& other)
    : _m_pImpl(other._m_pImpl)
{
}

VA(0x004077e0, 0x18e)
TCampaign::TCampaign(int type)
    : _m_pImpl(_TImpl(type))
{
}

VA(0x00407a50, 0xf2)
TCampaign::~TCampaign()
{
}

VA(0x00407b50, 0x3e)
TCampaign& TCampaign::operator=(const TCampaign& other)
{
    _m_pImpl = other._m_pImpl;
    return *this;
}

VA(0x00407b90, 0x29)
void TCampaign::importText(istream& stream, int version)
{
    _m_pImpl->importText(stream, version);
}

VA(0x00407bc0, 0x24)
void TCampaign::setName(const string& newName)
{
    _m_pImpl->setName(newName);
}

VA(0x00407bf0, 0x24)
void TCampaign::setDescription(const string& newDescription)
{
    _m_pImpl->setDescription(newDescription);
}

VA(0x00407c20, 0x2b)
void TCampaign::setBDifficultyChoice(bool bDifficultyChoice)
{
    _m_pImpl->m_bDifficultyChoice = bDifficultyChoice;
}

VA(0x00407c50, 0x24)
void TCampaign::setMusic(int newMusic)
{
    _m_pImpl->setMusic(newMusic);
}

VA(0x00407c80, 0x60)
void TCampaign::setScenarioMap(int scenario, auto_ptr<TCampaignScenarioMap> pMap)
{
    _m_pImpl->setScenarioMap(scenario, pMap);
}

VA(0x00407ce0, 0x24)
void TCampaign::removeScenarioMap(int scenario)
{
    _m_pImpl->removeScenarioMap(scenario);
}

VA(0x00407d10, 0x2e)
void TCampaign::setBPrerequisite(int scenario, int prerequisite, bool bPrerequisite)
{
    _m_pImpl->setBPrerequisite(scenario, prerequisite, bPrerequisite);
}

VA(0x00407d40, 0x60)
void TCampaign::setScenarioStartingOptions(int scenario, auto_ptr<TScenarioStartingOptions> pOptions)
{
    _m_pImpl->setScenarioStartingOptions(scenario, pOptions);
}

VA(0x00407da0, 0x21)
TScenario& TCampaign::modifyScenario(int scenario)
{
    return _m_pImpl->m_scenarios[scenario];
}

VA(0x00407dd0, 0x17)
void TCampaign::exportText(ostream& stream, int version) const
{
    _m_pImpl->exportText(stream, version);
}

VA(0x00407df0, 0x6)
int TCampaign::getType() const
{
    return _m_pImpl->m_type;
}

VA(0x00407e00, 0x6)
const string& TCampaign::getName() const
{
    return _m_pImpl->m_name;
}

VA(0x00407e10, 0x6)
const string& TCampaign::getDescription() const
{
    return _m_pImpl->m_description;
}

VA(0x00407e20, 0x6)
bool TCampaign::getBDifficultyChoice() const
{
    return _m_pImpl->m_bDifficultyChoice;
}

VA(0x00407e30, 0x6)
int TCampaign::getMusic() const
{
    return _m_pImpl->m_music;
}

VA(0x00407e40, 0xf)
const TScenario& TCampaign::getScenario(int scenario) const
{
    return _m_pImpl->m_scenarios[scenario];
}

VA(0x00407e50, 0x17)
bool TCampaign::getBPrerequisite(int scenario, int prerequisite) const
{
    return _m_pImpl->getBPrerequisite(scenario, prerequisite);
}

VA(0x00407e70, 0x17)
bool TCampaign::getBDirectPrerequisite(int scenario, int prerequisite) const
{
    return _m_pImpl->getBDirectPrerequisite(scenario, prerequisite);
}

// By default the heroes keep their experience, primary and secondary
// skills and spells, but not their artifacts.
//
// Evidence: The experience, secondary-skill and spell bits are expanded and
// bitset<5>::set is called for the primary skills only (0x407ecd). The
// inline budget decides each site in turn (docs/vc6/inliner.md): after the
// three bitset constructors 784 of 1000 remain, and only a 43-tuple setter
// gives expand, call, expand, expand. setBRetained(retained, bool) is 46
// (84.07%); m_retained.set(e), set(e, true) and m_retained[e] = true at the
// four sites expand every bit (53.21%); an m_retained(0x0f) initializer
// calls the unsigned long constructor (0%).
VA(0x00407e90, 0x4c)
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
//
// Evidence: Each readBitset expansion tests the byte against 1 << (i % 8)
// and setne's the proxy's bool. The three legacy copies are expanded
// differently although their source is the same: the 138-to-145 and
// 129-to-144 copies expand reference::operator= and call set (0x40817e is
// set<144>), the 127-to-144 copy expands the source operator* and calls the
// target's operator* and operator=. That follows from the budget left at
// each copy with readBitset at 86 tuples (RawStream.h); at 89 the second
// copy has 41 where operator= needs 43 (91.29%). The shift/AND reader (87)
// fits the budget but not the expansions, and the map editor's
// reference-and-set() reader calls bitset<5>::reference::operator= in the
// first expansion (73.31%).
VA(0x00407ee0, 0x36b)
void TScenarioCrossover::read(TRawIStream& stream, int version)
{
    readBitset(stream, &m_retained);
    if (version >= 4) {
        readBitset(stream, &m_creatures);
    } else {
        bitset<kNumOldCreatures> oldCreatures;
        readBitset(stream, &oldCreatures);
        copy(bitset_iterator<kNumOldCreatures>(oldCreatures),
             bitset_iterator<kNumOldCreatures>(oldCreatures, kNumOldCreatures),
             bitset_iterator<kNumCreatures>(m_creatures));
    }
    if (version >= 6) {
        readBitset(stream, &m_artifacts);
    } else if (version >= 3) {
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
//
// Evidence: Clearing the whole buffer and packing through the const
// subscript gives the checked bit reads and the expanded final store;
// source iterators returning proxies add calls. The old-artifact copy ends
// at begin + kNumOldArtifacts (const_bitset_iterator's operator+), and the
// advanced copy stays in the frame (0x40836d..0x408371, frame 0x60).
// test<144>, the target's operator* and operator[] are expanded in the copy
// and reference::operator= is called (0x4083bc), which leaves 458..461
// tuples before the copy. The three writeBitset expansions charge 142 each
// and the old mask's _Tidy 72, so the end iterator's operator+ must cost
// 41..44: a constructed end gives 95.39%, a by-value friend (33) 97.69%, a
// member with a local copy (45) 90.60% and the const-reference friend with
// a local copy (41) 100%.
VA(0x00408250, 0x1f0)
void TScenarioCrossover::write(TRawOStream& stream, int version) const
{
    writeBitset(stream, m_retained);
    writeBitset(stream, m_creatures);
    if (version >= 2) {
        writeBitset(stream, m_artifacts);
    } else {
        bitset<kNumOldArtifacts> oldArtifacts;
        copy(const_bitset_iterator<kNumArtifacts>(m_artifacts),
             const_bitset_iterator<kNumArtifacts>(m_artifacts) + kNumOldArtifacts,
             bitset_iterator<kNumOldArtifacts>(oldArtifacts));
        writeBitset(stream, oldArtifacts);
    }
}

// Evidence: writeBitset retains these checked reads, with bounds 5 and
// 145. Their _Xran calls reach the paired 0x40bc20 and 0x40fc10 bodies.
VA_COMPGEN(0x0040b2c0, 0x31, BITSET_TEST, bitset5)
VA_COMPGEN(0x0040fa00, 0x34, BITSET_TEST, bitset145)

// Evidence: The 129-to-144 copy in read() expands proxy assignment and
// calls set(index, bool). Its 144 bound and _Xran edge at 0x403170
// identify this specialization.
VA_COMPGEN(0x0040f940, 0x60, BITSET_SET, bitset144)

VA(0x00408440, 0x1c)
TScenarioPrologue::TScenarioPrologue()
    : m_movie(0), m_music(0)
{
}

VA(0x00408460, 0x139)
TScenarioPrologue::TScenarioPrologue(int movie, int music, const string& text)
    : m_movie(movie), m_music(music), m_text(text)
{
}

// A prologue record: the movie byte, the music byte, then the text.
//
// Evidence: Keeping the erase iterator calls together gives the string
// clear. The two bytes are read through readValue and widened at once, so
// the music is pushed from EAX before the movie is loaded into EAX. Byte
// locals read with >>, whatever their type or grouping, give 98.78%; the
// string declared after the reads 88.18%.
VA(0x004085a0, 0x219)
TRawIStream& operator>>(TRawIStream& stream, TScenarioPrologue& prologue)
{
    string text;
    int movie = readValue<signed char>(stream);
    int music = readValue<signed char>(stream);
    stream >> text;
    prologue = TScenarioPrologue(movie, music, text);
    return stream;
}

VA(0x004088d0, 0xe4)
TRawOStream& operator<<(TRawOStream& stream, const TScenarioPrologue& prologue)
{
    stream << static_cast<ubyte>(prologue.getMovie());
    stream << static_cast<ubyte>(prologue.getMusic());
    stream << prologue.getText();
    return stream;
}

// Evidence: The scenario's implementation is defined with its members,
// behind the campaign's. Its inline bodies first name TRefCountingAutoPtr's
// constructor and destructor, which come out behind
// operator<<(ostream&, char) (h3ccmped 0x40e990, 0x40ea60), the last
// function template instance TCampaign::_TImpl::exportText names. Defined
// beside TCampaign::_TImpl they came ahead of the cloners' setClone
// (docs/vc6/emission-order.md).
class TScenario::_TImpl {
public:
    explicit _TImpl(int numScenarios);
    _TImpl(const _TImpl& other);

    void setMap(auto_ptr<TCampaignScenarioMap> pMap);
    // Without a map the scenario keeps only its region color; the campaign
    // clears its prerequisites.
    //
    // Evidence: The prologue and epilogue resets stay written out; through
    // removePrologue() and removeEpilogue() this body falls to 78.72%.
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
    void removeStartingOptionsChoice(int index);
    void setPrologue(auto_ptr<TScenarioPrologue> pPrologue) { m_pPrologue = pPrologue; }
    void removePrologue() { m_pPrologue = auto_ptr<TScenarioPrologue>(); }
    void setEpilogue(auto_ptr<TScenarioPrologue> pEpilogue) { m_pEpilogue = pEpilogue; }
    void removeEpilogue() { m_pEpilogue = auto_ptr<TScenarioPrologue>(); }

    TRefCountingAutoPtr<TCampaignScenarioMap> m_pMap;
    vector<bool> m_prerequisites;
    int m_regionColor;
    int m_difficulty;
    string m_regionDesc;
    auto_ptr<TScenarioPrologue> m_pPrologue;
    auto_ptr<TScenarioPrologue> m_pEpilogue;
    TScenarioCrossover m_crossover;
    auto_ptr<TScenarioStartingOptions> m_pStartingOptions;
};

VA(0x004089c0, 0x336)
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

VA(0x00408d00, 0xc4)
TScenario::_TImpl::_TImpl(int numScenarios)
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
// Evidence: Each option type is tested before the stored pointer is
// reloaded. The player search uses an unsigned bound, then a signed result
// check; the choice repair stores both fields of TChoice; the nonconst
// bitset subscript keeps _Xran. Only the building loop's size() stays out
// of line, through getNumBonuses(). Without the re-read below, C2 ties
// pBonusOptions with the hero loop's index (priority 87 each,
// docs/vc6/regalloc.md section 3b) and colors the index first (96.73%).
// Every campaign editor build from AB 2.0 to Buka 2003 and the Chinese SoD
// 3.1 one has this body unchanged, so no less optimized copy shows more
// source. About 3,000 compiled variants of loop forms, index types, named
// bindings, accessor shapes, helpers and unit flags did not break the tie
// otherwise; git history keeps the rounds.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the setPlayer arm re-reads
// m_pStartingOptions into pBonusOptions, a redundant assignment that only
// gives the options pointer a second definition for C2's coloring order
// (2026-12-07).
VA(0x00408dd0, 0x573)
void TScenario::_TImpl::setMap(auto_ptr<TCampaignScenarioMap> pMap)
{
    TRefCountingAutoPtr<TCampaignScenarioMap> pOldMap(m_pMap);
    m_pMap = pMap;
    int firstPlayer = 0;
    while (!m_pMap.get()->getPlayer(firstPlayer).isHumanPlayable())
        firstPlayer++;
    if (m_pStartingOptions.get() != NULL) {
        if (dynamic_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get()) != NULL) {
            TScenarioOptionsBonus* pBonusOptions = static_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get());
            int oldTownType = pOldMap.get()->getPlayer(pBonusOptions->getPlayer()).getMainTownType();
            const TCampaignScenarioMap::TPlayerInfo* pPlayer = &m_pMap.get()->getPlayer(pBonusOptions->getPlayer());
            if (!pPlayer->isHumanPlayable()) {
                pBonusOptions = static_cast<TScenarioOptionsBonus*>(m_pStartingOptions.get());
                pBonusOptions->setPlayer(firstPlayer);
                pPlayer = &m_pMap.get()->getPlayer(firstPlayer);
            }
            int newTownType = pPlayer->getMainTownType();
            if (oldTownType != -1 && newTownType != oldTownType) {
                unsigned int i = pBonusOptions->getNumBonuses();
                while (i > 0) {
                    i--;
                    if (dynamic_cast<TScenarioBonusBuilding*>(pBonusOptions->getBonuses()[i].get()) != NULL)
                        pBonusOptions->removeBonus(i);
                }
            }
            unsigned int i = pBonusOptions->getBonuses().size();
            while (i > 0) {
                i--;
                TScenarioHeroBonus* pHeroBonus = dynamic_cast<TScenarioHeroBonus*>(pBonusOptions->getBonuses()[i].get());
                if (pHeroBonus != NULL && pHeroBonus->getHero() != kMostPowerfulHero) {
                    int hero = pHeroBonus->getHero();
                    if (hero == kGeneratedHero && !pPlayer->getBGenerateHeroAtMainTown()) {
                        pBonusOptions->removeBonus(i);
                    } else {
                        const map<int, string>& heroes = pPlayer->getHeroes();
                        if (heroes.find(hero) == heroes.end())
                            pBonusOptions->removeBonus(i);
                    }
                }
            }
        } else {
            if (dynamic_cast<TScenarioOptionsCrossoverScenario*>(m_pStartingOptions.get()) != NULL) {
                TScenarioOptionsCrossoverScenario* pCrossoverOptions
                    = static_cast<TScenarioOptionsCrossoverScenario*>(m_pStartingOptions.get());
                for (unsigned int i = 0; i < pCrossoverOptions->getChoices().size(); i++) {
                    TScenarioOptionsCrossoverScenario::TChoice& choice = pCrossoverOptions->m_choices[i];
                    if (!m_pMap.get()->getPlayer(pCrossoverOptions->getChoices()[i].getPlayer()).isHumanPlayable())
                        choice.m_player = firstPlayer;
                }
            } else {
                unsigned int playerIndex;
                for (playerIndex = 0; playerIndex < TCampaignScenarioMap::kNumPlayers; playerIndex++) {
                    const TCampaignScenarioMap::TPlayerInfo& player = m_pMap.get()->getPlayer(playerIndex);
                    if (player.isHumanPlayable() && (player.getBGenerateHeroAtMainTown() || player.getBHasRandomHero()))
                        break;
                }
                int heroPlayer = playerIndex;
                if (heroPlayer < TCampaignScenarioMap::kNumPlayers) {
                    TScenarioOptionsStartingHero* pHeroOptions
                        = static_cast<TScenarioOptionsStartingHero*>(m_pStartingOptions.get());
                    unsigned int i = pHeroOptions->getChoices().size();
                    while (i > 0) {
                        i--;
                        TScenarioOptionsStartingHero::TChoice& choice = pHeroOptions->m_choices[i];
                        int hero = choice.getHero();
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
            new TScenarioOptionsBonus(firstPlayer, vector<auto_ptr<TScenarioStartingBonus> >()));
        if (m_pStartingOptions.get() == NULL)
            throw TAllocationFailure();
    }
}

VA(0x00409350, 0x92)
void TScenario::_TImpl::setStartingOptions(auto_ptr<TScenarioStartingOptions> pOptions)
{
    m_pStartingOptions = pOptions;
}

// Removing the last crossover choice leaves the scenario an empty bonus list
// for its first playable player.
//
// Evidence: The search for that player is written here. A
// TCampaignScenarioMap::getFirstHumanPlayer() shared with setMap and the two
// option dialogs' getOptions takes the map pointer once, and this body
// falls to 97.97% (the dialogs stay exact either way).
VA(0x004093f0, 0x189)
void TScenario::_TImpl::removeStartingOptionsChoice(int index)
{
    TScenarioOptionsCrossoverScenario* pOptions
        = static_cast<TScenarioOptionsCrossoverScenario*>(m_pStartingOptions.get());
    pOptions->removeChoice(index);
    if (pOptions->getChoices().size() != 0)
        return;
    int player = 0;
    while (!m_pMap.get()->getPlayer(player).isHumanPlayable())
        player++;
    m_pStartingOptions = auto_ptr<TScenarioStartingOptions>(
        new TScenarioOptionsBonus(player, vector<auto_ptr<TScenarioStartingBonus> >()));
    if (m_pStartingOptions.get() == NULL)
        throw TAllocationFailure();
}

VA(0x00409580, 0x1af)
TScenario::TScenario(int numScenarios)
    : _m_pImpl(_TImpl(numScenarios))
{
}

VA(0x00409850, 0x2b)
void TScenario::setRegionColor(int newRegionColor)
{
    _m_pImpl->m_regionColor = newRegionColor;
}

VA(0x00409880, 0x2b)
void TScenario::setDifficulty(int newDifficulty)
{
    _m_pImpl->m_difficulty = newDifficulty;
}

VA(0x004098b0, 0x143)
void TScenario::setRegionDesc(const string& newRegionDesc)
{
    _m_pImpl->m_regionDesc = newRegionDesc;
}

VA(0x00409a00, 0x5b)
void TScenario::setPrologue(auto_ptr<TScenarioPrologue> pPrologue)
{
    _m_pImpl->setPrologue(pPrologue);
}

VA(0x00409b30, 0x1d)
void TScenario::removePrologue()
{
    _m_pImpl->removePrologue();
}

VA(0x00409bc0, 0x5b)
void TScenario::setEpilogue(auto_ptr<TScenarioPrologue> pEpilogue)
{
    _m_pImpl->setEpilogue(pEpilogue);
}

VA(0x00409cf0, 0x1d)
void TScenario::removeEpilogue()
{
    _m_pImpl->removeEpilogue();
}

VA(0x00409d80, 0x27)
void TScenario::setCrossover(const TScenarioCrossover& newCrossover)
{
    _m_pImpl->m_crossover = newCrossover;
}

VA(0x00409db0, 0x9)
const TCampaignScenarioMap* TScenario::getMap() const
{
    return _m_pImpl->m_pMap.get();
}

VA(0x00409dc0, 0x6)
int TScenario::getRegionColor() const
{
    return _m_pImpl->m_regionColor;
}

VA(0x00409dd0, 0x6)
int TScenario::getDifficulty() const
{
    return _m_pImpl->m_difficulty;
}

VA(0x00409de0, 0x6)
const string& TScenario::getRegionDesc() const
{
    return _m_pImpl->m_regionDesc;
}

VA(0x00409df0, 0x6)
const TScenarioPrologue* TScenario::getPrologue() const
{
    return _m_pImpl->m_pPrologue.get();
}

VA(0x00409e00, 0x6)
const TScenarioPrologue* TScenario::getEpilogue() const
{
    return _m_pImpl->m_pEpilogue.get();
}

VA(0x00409e10, 0x6)
const TScenarioCrossover& TScenario::getCrossover() const
{
    return _m_pImpl->m_crossover;
}

VA(0x00409e20, 0x6)
const TScenarioStartingOptions* TScenario::getStartingOptions() const
{
    return _m_pImpl->m_pStartingOptions.get();
}

VA(0x00409e30, 0x5b)
void TScenario::setMap(auto_ptr<TCampaignScenarioMap> pMap)
{
    _m_pImpl->setMap(pMap);
}

VA(0x00409e90, 0x1d)
void TScenario::removeMap()
{
    _m_pImpl->removeMap();
}

VA(0x0040a0a0, 0x25)
void TScenario::setBPrerequisite(int scenario, bool bPrerequisite)
{
    _m_pImpl->m_prerequisites[scenario] = bPrerequisite;
}

VA(0x0040a0d0, 0x5b)
void TScenario::setStartingOptions(auto_ptr<TScenarioStartingOptions> pOptions)
{
    _m_pImpl->setStartingOptions(pOptions);
}

VA(0x0040a130, 0x24)
void TScenario::removeStartingOptionsChoice(int index)
{
    _m_pImpl->removeStartingOptionsChoice(index);
}

VA(0x0040a160, 0xf)
bool TScenario::getBPrerequisite(int scenario) const
{
    return _m_pImpl->m_prerequisites[scenario];
}

// A player that is not in the map is no human's and has no main town.
VA(0x0040a170, 0x2e)
void TCampaignScenarioMap::TPlayerInfo::setBPresent(bool bPresent)
{
    if (!bPresent) {
        m_bHumanPlayable = false;
        m_bHasMainTown = false;
        m_numPlaceholders = 0;
        m_mainTownType = -1;
    }
    m_bPresent = bPresent;
}

VA(0x0040a1a0, 0x10)
void TCampaignScenarioMap::TPlayerInfo::setMainTown(int townType)
{
    m_bHasMainTown = true;
    m_mainTownType = townType;
}

VA(0x0040a1b0, 0x33)
void TCampaignScenarioMap::TPlayerInfo::setHeroes(const map<int, string>& newHeroes)
{
    m_heroes = newHeroes;
}

// bAnyVersion admits intermediate formats. The map must still be old
// enough for the edition the campaign targets.
//
// Evidence: The custom-hero map receiver is const, and the version is read
// before the header is constructed. The unwind maps agree on all 16 states
// and the const TReadFailure catch. The player info is filled through its
// setters, the three out-of-line ones (setBPresent, setMainTown, setHeroes)
// and the inline rest; with direct stores VC6 reverses the incorrect-version
// TCreateFailure, the custom-hero name copy and the heroes-map begin. The
// stream wrapper is constructed before try state 4 (states 4..14).
VA(0x0040a1f0, 0x4f0)
TCampaignScenarioMap::TCampaignScenarioMap(const string& fileName, streambuf* pStreamBuf, int campaignVersion,
                                           bool bAnyVersion)
    : m_fileName(fileName)
{
    int maxVersion = campaignVersion == eCampaignVersionShadowOfDeath
        ? MAP_FORMAT_SHADOW_OF_DEATH
        : campaignVersion == eCampaignVersionArmageddonsBlade
            ? MAP_FORMAT_ARMAGEDDONS_BLADE
            : MAP_FORMAT_RESTORATION_OF_ERATHIA;
    TRawIStream stream(pStreamBuf);
    try {
        long version = readValue<long>(stream);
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
        const map<int, TGameMapHeader::TCustomHero>& customHeroes = header.m_customHeroes;
        for (map<int, TGameMapHeader::TCustomHero>::const_iterator pHero = customHeroes.begin();
             pHero != customHeroes.end(); ++pHero) {
            if (!pHero->second.m_name.empty())
                m_heroNames.insert(map<int, string>::value_type(pHero->first, pHero->second.m_name));
        }
        for (unsigned int player = 0; player < kNumPlayers; player++) {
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
                map<int, string> heroes;
                for (vector<TGameMapHeader::THeroIdentity>::const_iterator pHero = slot.m_heroes.begin();
                     pHero != slot.m_heroes.end(); ++pHero) {
                    string name = pHero->m_name;
                    if (name.empty())
                        name = getHeroName(pHero->m_heroID);
                    heroes.insert(map<int, string>::value_type(pHero->m_heroID, name));
                }
                info.setHeroes(heroes);
                info.setBHasRandomHero(slot.m_bRandomHero);
            }
        }
    } catch (const TRawIStream::TReadFailure&) {
        throw TMapFileIsInvalid();
    }
}

VA_COMPGEN(0x0040a7c0, 0x12, CLASS_CTOR, TCreateFailure)
VA_COMPGEN(0x0040ab80, 0x19, IMPLICIT_COPY_CTOR, TCreateFailure)
VA_COMPGEN(0x0040aba0, 0x19, IMPLICIT_COPY_CTOR, TMapIsUnplayable)
VA_COMPGEN(0x0040abc0, 0x19, IMPLICIT_COPY_CTOR, TMapFileIsInvalid)

VA(0x0040abe0, 0x116)
TCampaignScenarioMap::~TCampaignScenarioMap()
{
}

// A hero's custom name in the map, else the hero's own.
VA(0x0040ad00, 0x100)
string TCampaignScenarioMap::getHeroName(int hero) const
{
    map<int, string>::const_iterator it = m_heroNames.find(hero);
    if (it != m_heroNames.end())
        return it->second;
    return akHeroTraits[hero].m_name;
}

// Evidence: The header's custom-hero map teardown, the only _Tree
// destructor this object emits. All 108 fixed bytes agree, and erase,
// _Lockit, operator delete, _Nil (0x4c6f1c) and _Nilrefs (0x4c6f20) pair to
// the same targets.
VA_COMPGEN(0x0040b100, 0x6c, IMPLICIT_DTOR, _Tree)
