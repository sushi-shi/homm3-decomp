// Campaign.cpp - the campaign model: scenarios, their starting options and
// the bonuses those options offer.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <string.h>

#include <algorithm>

#include "va.h"
#include "campaignmap.h"
#include "herotraits.h"
// The artifact header is read ahead of the campaign's own, as the bonus and
// crossover pages read it: its combination records instantiate
// bitset<kNumArtifacts> before the crossover's creature plane does, and
// retail's closing batch has the artifact plane's reference assignment and
// set ahead of the creature plane's (0x40f4e0 before 0x40f550, 0x40f940
// before 0x40f9a0). Read behind it, the creature plane's came first.
#include "artifact.h"
#include "CampaignEditor/Campaign.h"
// FLAGGED FOR CLEANUP (accepted for 100%, lane FY2, 2026-12-12): this
// include position is chosen by importText's handle state; it follows
// GameMapHeader.cpp's order, but no Campaign.cpp evidence fixes it.
// The bit set iterator is read behind the campaign's own header, in front of
// the stream header as GameMapHeader.cpp reads it: only the crossover planes'
// readers and writers below use it. Retail's importText (0x405fc0) decides
// the place. VC6 keys a function's address constants by their symbols'
// handles modulo 64 (docs/vc6/handle-period.md); read ahead of campaignmap.h,
// the header and the <bitset> it reads put akCampaignMapTraits 137 handles
// higher and every symbol of Campaign.h 28 (TCampaign::TImportTextFailure's
// vtable among importText's constants), and the scenario loop's latch then
// reloads this ahead of the scenario index (99.99%; retail reloads the index
// at 0x4069f7 and this at 0x4069fb). Read here, importText has retail's
// bytes and nothing else in the object changes: the same sections, function
// order and RTTI groups.
#include "bitset_iterator.h"
// The stream header is read behind the campaign's own header. Its string
// reader names the bulk read and std::copy<char*> when it is read, and the
// function template instances of the closing batch come in the order they
// were first named, behind the members that TRefCountingPtr defines outside
// its class for TCampaign and TScenario: retail has the two destructors and
// _split (0x40d420..0x40d620) ahead of read and copy (0x40d6c0, 0x40d700)
// and those ahead of the cloners' setClone (0x40d720). Read first, the
// stream header put read and copy ahead of the four
// (docs/vc6/emission-order.md).
#include "CampaignEditor/RawStream.h"
// The map header is read behind the campaign's own header: the run behind
// TCampaignScenarioMap's stream constructor (0x40a1f0) has TPlayerInfo's
// constructor, TCreateFailure's and map<int, string>'s destructor ahead of
// TGameMapHeader::TPlayerSlot's destructor (0x40a850), and VC6 emits such a
// run in the order it read the definitions (docs/vc6/emission-order.md).
// TGameMapHeader's inline constructor makes the compiler write TPlayerSlot's
// destructor where the class is read.
#include "CampaignEditor/GameMapHeader.h"
#include "CampaignEditor/CampaignEditorText.h"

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

// The RTTI marks every visitor's TVisitor base private (attributes 9); the
// testers befriend the class that hands them to accept, as the
// editor's quest and condition testers do.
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
    // Dispatches on the right-hand side for the left one's type, as the map
    // editor's quest and condition testers' _test does (Loki h3maped). A
    // member template instantiates the right-hand testers only in the closing
    // batch: retail emits their visits behind the bit set references'
    // assignments and TRefCountingAutoPtr's wrapper constructor (h3ccmped
    // 0x40f7b0..0x40f8c0); built in each visit they came in the first round.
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

// The members are defined in the class: retail emits the eight visits, clone
// and then the implicit destructor (0x4053b0) in one run behind
// TScenarioStartingBonus::clone, the first function that needs them, and VC6
// emits the inline bodies of such a run in definition order with the
// compiler's own members last (docs/vc6/emission-order.md). Defined behind
// the class, the destructor comes out directly behind the first user instead.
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

// Defined in the class like TScenarioStartingBonusCloner's members.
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

    // The iterator offset bits on: a copy, advanced. TScenarioCrossover::write
    // (0x408250) ends its old-artifact copy at begin + kNumOldArtifacts: retail
    // keeps the copy in the frame (pointer and position 0 stored at 0x40836d,
    // the pointer read back at 0x40837b, the end position folded to 0x81).
    // The game's bitset_iterator has the same operator from Mac
    // (include/Game/bitset_iterator.h). Its cost is pinned by that function's
    // budget: 41..44 tuples (this form is 41); the by-value form is 33 and a
    // member 45 or more.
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

VA(0x00405ce0, 0x195)
TCampaign::_TImpl::_TImpl(int type)
    : m_type(type), m_bDifficultyChoice(false), m_music(0x22)
{
    // Retail indexes the traits with the parameter, still in EAX from the
    // m_type store (0x405d54: shl eax, 4). getNumScenarios() reloads m_type
    // from the object after the string members' stores (98.63%).
    unsigned int numScenarios = getNumRegions(akCampaignMapTraits[type]);
    m_scenarios.resize(numScenarios, TScenario(numScenarios));
}

// The campaign's texts as CampaignDoc's export writes them: each field's
// label line, the text with its line breaks as tabs, an empty line; every
// scenario with a map under its map and region name. A file that does not
// follow it fails; texts longer than the editor's limits are cut.
// Retail compares a signed scenario index with the unsigned scenario count;
// an unsigned index, as exportText has, measures 99.99%.
// Handle state (2026-12-12, `vc6 states --knob handles`): the object's only
// function that varies with the unit's handle numbers. Its address constants
// are basic_string::npos, TAllocationFailure's message and vtable,
// akCampaignMapTraits, TImportTextFailure's vtable and the five label
// strings; exact for -4..+7 handles at any point ahead of the strings (also
// +14..+15; +51..+53 at the top of the unit). Measured include orders:
// exact with bitset_iterator.h right behind Campaign.h (applied), behind the
// map header or last; 99.99 (the latch's two loads swapped) with it ahead of
// Campaign.h wherever the text, hero traits and artifact headers stand, and
// with CampaignEditorText.h ahead of Campaign.h. Campaign.h ahead of
// campaignmap.h and herotraits.h is exact too but turns the map's RTTI group
// away from retail's place behind its failures (0x494360). Without stdafx.h
// (the iterator header first) the function needs +16..+18 or +27..+49
// handles and two RTTI groups turn.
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

// The crossover-choice removal loop is repeated in setBPrerequisite; a
// file-static helper for the two drops them 100 -> 59.74 and 62.80.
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

// Retail expands the experience, secondary-skill and spell bits and calls
// bitset<5>::set for the primary skills only (0x407ecd). The inline budget
// decides each site in turn (docs/vc6/inliner.md): after the three bitset
// constructors 784 of the 1000 remain, and four identical setter sites give
// expand, call, expand, expand only for a setter of 41..45 tuples; at 784
// only 43 fits. setBRetained(retained, bool) is 46 (expand, call, expand,
// call: 84.07%); the same subscript assignment of a constant true is 43.
// Written at the four sites, m_retained.set(e), set(e, true) and
// m_retained[e] = true expand every bit (53.21%); the m_retained(0x0f)
// initializer calls the unsigned long constructor (0%).
VA(0x00407e90, 0x4c)
TScenarioCrossover::TScenarioCrossover()
{
    setBRetained(eRetainExperience);
    setBRetained(eRetainPrimarySkills);
    setBRetained(eRetainSecondarySkills);
    setBRetained(eRetainSpells);
}

// readBitset's mask test is retail's (each expansion tests the byte against
// 1 << (i % 8) and setne's the proxy's bool). The three legacy copies decide
// differently although their source is the same: the 138-to-145 and
// 129-to-144 copies expand reference::operator= and call set (0x40817e is
// set<144>), the 127-to-144 copy expands the source operator* and calls the
// target's operator* and operator=. That follows from the budget left at
// each copy with readBitset at 86 tuples (RawStream.h); at 89 the second
// copy has 41 where operator= needs 43 (91.29%). The shift/AND reader (87)
// fits the budget but contradicts retail's expansions, and the map editor's
// reference-and-set() reader is contradicted too: retail calls
// bitset<5>::reference::operator= in the first expansion (73.31%).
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

// Whole-buffer fill with const-subscript packing recovers retail's checked
// bit reads and expanded final array write. Proxy-returning source iterators
// add calls absent from retail; preserve the checked boolean read.
// The old-artifact copy ends at begin + kNumOldArtifacts
// (const_bitset_iterator's operator+): retail keeps the advanced copy in the
// frame (0x40836d..0x408371, frame 0x60; 0x58 with an end constructed at its
// position). Inline replay: retail expands test<144>, the target's
// operator* and operator[] in the copy and calls reference::operator=
// (0x4083bc), so the copy's children share 188 or 189 and the root has
// 458..461 left before the copy. The three writeBitset expansions charge
// 142 each (99 + fill_n 43) and the old mask's _Tidy 72, which leaves 502:
// the end iterator's operator+ is the charged site between, 41..44 tuples.
// Measured: no operator+ (constructed end) 95.39%; by-value friend (33,
// free) 97.69%; member with a local copy (45) 90.60%; the const-reference
// friend with a local copy (41) 100%.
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

// writeBitset retains these checked reads, with bounds 5 and 145.
// Their _Xran calls reach the already paired 0x40bc20 and 0x40fc10 bodies.
VA_COMPGEN(0x0040b2c0, 0x31, BITSET_TEST, bitset5)
VA_COMPGEN(0x0040fa00, 0x34, BITSET_TEST, bitset145)

// The 129-to-144 copy in read() expands proxy assignment and calls
// set(index, bool). Its 144 bound and _Xran edge at 0x403170 identify this
// specialization.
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

// Keeping the erase iterator calls together recovers the native string clear.
// The two bytes are read through readValue and widened at once: each int
// arrives as an inline's value, so retail pushes the music from EAX before
// it loads the movie into EAX (98.78 -> 100). Byte locals read with >> give
// plain rotation (music EDX, movie EAX, both loads hoisted) whether they
// are char or signed char, grouped, chained or cast; readValue into byte
// locals, or for one of the two only, is the same 98.78; the string
// declared after the reads 88.18.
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

// The scenario's implementation is defined with its members, behind the
// campaign's: its inline bodies first name TRefCountingAutoPtr's constructor
// and destructor, which retail emits behind operator<<(ostream&, char)
// (h3ccmped 0x40e990, 0x40ea60), the last function template instance that
// TCampaign::_TImpl::exportText names. Defined beside TCampaign::_TImpl they
// came ahead of the cloners' setClone (docs/vc6/emission-order.md).
class TScenario::_TImpl {
public:
    explicit _TImpl(int numScenarios);
    _TImpl(const _TImpl& other);

    void setMap(auto_ptr<TCampaignScenarioMap> pMap);
    // The prologue and epilogue resets stay written out: through
    // removePrologue() and removeEpilogue() this body falls 100 -> 78.72.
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
// Retail tests each option type before reloading the stored pointer. Its player
// search uses an unsigned bound, then a signed result check; the choice repair
// stores both fields of TChoice. Nonconst bitset subscript retains _Xran here.
// Retail keeps only the building loop's size() out of line: the inline trace
// gives that loop's count a d1 share of 35 against size()'s cb 42 when it is
// nested in a count accessor, while the hero loop's direct getBonuses().size()
// stays at d1 and expands (95.37 -> 96.90, every call now agrees). A helper
// holding the whole building loop also retains the call, but lowers the root
// cb so far that the hero test's map end() stays a call too (89.42).
// Remaining: retail keeps a zero in ESI from the prologue and its frame slots
// sit 4 bytes higher. Reverse-loop spellings, named old-player views, and
// calls to the existing setStartingOptions body did not improve the match.
// Retail homes the `this` copy below the assignment's TRefCountingAutoPtr
// temporary; a for-loop first-player search, an unsigned first player or a
// new-map pointer do not swap them (first player declared first: 95.12%).
// compile-m (2026-12-03): M=2, the current state is the best (96.90%), so
// the residue is source, not TU state.
// Retail evaluates the hero test's map once (`add ecx, 0xc`, then end()
// from [ecx+4]); a TPlayerInfo::hasHero(hero) inline does that but its
// find/end become depth-2 sites and end() goes out of line (88.54%); a
// named heroes reference hoists above the generated-hero test (95.72%).
// Re-reading the player as getPlayer(pBonusOptions->getPlayer()) after
// setPlayer is byte-identical to getPlayer(firstPlayer).
// The register residue starts at that re-read: our getPlayer result lands
// in EAX and is copied to EDX for the join, where retail computes it in
// EDX; from there to the hero test we are one scratch step ahead (retail
// loads pPlayer for getBGenerateHeroAtMainTown into EAX, then the find
// receiver into ECX). One hero local declared before the -3 test (96.47),
// getHero() in place of the local (96.45) and a local copy of pPlayer
// (identical) do not move it.
// Measured 2026-12-07 (lane CC1): a `TChoice& choice` reference in the
// crossover loop gives retail's `lea ecx,[eax+8*esi]` / `mov [ecx+4],ebp`
// store but moves firstPlayer to the stack (96.30); assigning it a new
// TChoice there 96.41; the heroes test split into if/else with the
// reference in the else 96.47 (end() still folds to [pPlayer+0x10]);
// `end() == find()` 92.25; a crossover TChoice::setPlayer with
// TPlayerInfo::canHaveStartingHero() for the starting-hero arm's player
// test, with or without hasHero, 86.52..87.36; an in-class
// getFirstHumanPlayer() with the setter 95.09; copy-initialized pOldMap,
// a for-loop first-player search and a named old-map pointer identical.
// The ESI/EDI swap and the this/temporary slot swap follow the player
// pointer's definitions, not the hero test: testing
// getPlayer(getPlayer()).isHumanPlayable() first and taking pPlayer once
// after the setPlayer (96.05) gives retail's prologue, registers and slots,
// but recomputes the pointer after the join where retail computes it in
// each arm; an old-player reference in place of oldTownType also clears
// the swap (95.17) but reads the old town type late. An int copy of the
// bonus player, setting the player after the re-read (96.39) and an
// explicit TRefCountingAutoPtr temporary for the assignment (93.82) do not,
// nor does an if/else defining pPlayer in both arms (93.44).
// A static inline getBonusPlayer(map, options, firstPlayer) returning the
// player info from both paths (88.00): one more root site sends the hero
// test's map end() out of line and the two returns merge two branches.
// Lane CC2 (2026-12-07): in the setPlayer arm both sides form the record's
// address with the same lea; retail writes it over the dying index (EDX,
// the join register), ours over the dying base (EAX) and copies it to EDX.
// Re-pointing through m_aPlayer[firstPlayer] instead of getPlayer and
// declaring pPlayer ahead of pOldMap are byte-identical; testing the
// getPlayer(getPlayer()) expression with pPlayer defined from it first
// 94.81; one map pointer taken for both reads 96.39. The map editor's first-player searches (MapValidation.cpp) and
// the bonus dialog's town-type test (OnSelChangePlayerCombo, new type read
// after the -1 check) do not fit retail's order here.
// `homm3 vc6 color-trace` (2026-12-07, docs/vc6/regalloc.md section 3b):
// C2 colors pOldMap's wrapper with the building-bonus index (priority 83,
// ESI) and the hero-bonus index (81, ESI) before the zero/pBonusOptions
// group (81, EDI). Retail gives that group ESI first: forcing the other two
// to EDI gives 0.9808 strict similarity. It needs a priority above 83 with
// the same instructions; `while (i-- > 0)` (81, other loop code) and the
// forwarded getPlayer() re-read (unchanged) do not supply it.
// Round 5 (color-trace over variants): copies, dead NULL/-1 inits, a named
// options pointer, a bonus-options reference, a tested cast bool and a
// copy-initialized pOldMap are optimized away before coloring (priorities
// unchanged). Only computing pPlayer before the old town type reorders the
// groups as retail does (zero/pBonusOptions 92, ESI; pOldMap's wrapper 83,
// EDI; the re-read lands in EDX), but it emits the new player's address
// ahead of the old town test: 95.93 (an old-player reference bound first,
// pPlayer, then the old town type 95.70). Retail tests the old town first.
// Lane FS (2026-12-07), every form judged by a C2 replay with the
// pBonusOptions group's priority raised (HOMM3_VC6_PRIO_ADD, state-oracle.md):
// - the hero test as if/else with the player's heroes bound in the else arm
//   gives retail's `add ecx, 0xc` / `mov ebp, [ecx + 4]` (the map's address
//   is one value because its base, pPlayer, lives in the frame); C2 merges
//   the two removeBonus calls. The `||` form with two getHeroes() calls,
//   an else-if with two calls, and a contains(map, key) or hasHero() inline
//   (end() out of line at depth 3) do not.
// - the crossover choice bound before the test and written through, the
//   player still read through getChoices()[i]: retail's `lea ecx, [eax +
//   8*esi]` / `mov [ecx + 4], ebp`. Reading through the reference, an int
//   player local, a named player reference or a choice pointer load m_pMap
//   first and move firstPlayer to the frame (98.22 forced); setPlayer()
//   on m_choices[i], with either read, keeps `lea [.. + 4]`. A more natural
//   spelling with the same order (read, then m_pMap) is not found yet.
// With both, the forced replay is byte-identical to retail (100.00); the
// plain build is 96.73 because the coloring order is still a tie: the
// pBonusOptions group and the hero loop's index both have priority 87 and
// the index wins it (larger tie key; the building loop's index has 83).
// Any single value more in a block that references pBonusOptions before
// the hero loop (bonus-branch entry +4, setPlayer arm, the size() call
// block or the hero size test +2), or one fewer in a block it is carried
// through (+1), closes it. A block's weight counts every symbol it
// references, constants included (bit masks, -1, the casts' RTTI
// addresses hoisted to the loops' common dominator or preheader).
// Not moving the tie (same priorities, same bytes): for-loop and guarded
// do-while spellings, --i, continue forms, nested ifs or De Morgan for the
// town test, named old-player/old-map/bonus-vector/bonus-pointer/count/
// bool locals, getMainTownType as if/return, unsigned or int accessor and
// town-type types, the hero count through getNumBonuses() (inlines there
// from a root cost of about 1420; the trace has 1343). Moving it the wrong
// way or changing code: a named building cast result (pBonusOptions 91,
// building index 91, tie again), an int player local or direct m_aPlayer[]
// indexing (player*28 shared, 97.0..97.3 forced), the new town type read in
// the condition (97.8), the test-first player (natural priority 95 and
// retail's registers, but the pointer is recomputed after the join, 95.35).
// Round 2: forcing only the hero loop's index to EDI is also 100.00, so the
// state is that one decision. TRefCountingAutoPtr::operator-> (as Loki's
// TRefCountingPtr and TResourcePtr have; through get() or direct) with
// every m_pMap.get()-> written m_pMap-> gives the same bytes and the same
// 87/87. Constants: a literal shared between the town test and the hero
// loop moves its reference from the hero preheader to the town test's
// block and both tied groups rise together (88/88); only a constant
// shared with one of the old town type's two arms would land in the
// bonus-branch entry, and the loops use none of those. Discarded
// expressions (HOMM3_RELEASE_VERIFY of the repaired player, of the
// pointer) are gone before the priority pass; one index variable for both
// bonus loops is split into the same two groups; implicit-bool cast tests,
// unsigned char bit-fields and a 0xFFFFFFFF literal change nothing. A
// set-player arm written twice (not present / not playable) is merged
// back by C2 and gives pBonusOptions 97, but moves the new town type to
// EDX and the starting-hero zero (98.91): the raise has to come without
// other blocks changing.
// Round 3: C2's cost routine (0x245c3, docs/vc6/regalloc.md section 3b)
// makes ESI dearer for the index only through a neighbour that is a copy
// partner of a group already in ESI (here only the starting-hero loop's
// index) or has ESI alone; nothing in the bonus branch can be. Only the
// order is left. Counted for-loops over `i - 1` split the index (so
// pBonusOptions is colored first, 79) but keep i and i - 1 in two
// registers (94.47 both loops, 96.72 building only, 94.71 hero only); an
// `index = --i` copy is coalesced (identical).
// Lane OS (2026-12-07): the tie key is a block ordinal (regalloc.md 3b),
// so only a pBonusOptions definition after the hero loop's decrement
// could win the tie; none exists. Whole-branch factorings: the hero loop
// as an inline helper taking the options and the player 86.18 (its
// find/end and size() move to depth 2), the hero test as a switch on the
// hero (most powerful / generated / default) 95.87 (default arm laid out
// first). Same bytes and 87/87: const dynamic_cast targets as the bonus
// dialog writes them, getNumBonuses() through getBonuses() or returning
// int, removeBonus(unsigned int). From the priority terms, an extra value
// in the building loop body ties pBonusOptions with that loop's index
// (+4 against +8), but one in its removeBonus block (+4/+4), its size()
// block (+2/+4) or the hero size test (+2) is enough, as is one fewer in the
// hero latch (index -4, pBonusOptions +2) or the building preheader
// (+1; it holds one loop-invariant constant).
// Lane OM (2026-12-07): every campaign editor build (AB 2.0 h3camped, SoD
// 3.0, German and Russian SoD 2000, Polish 2002, Buka 2003) carries this
// body unchanged (Polish 2002 and Buka 2003 only move m_pMap off offset 0),
// so no less optimized copy shows more source. The handle and phase knobs
// of `vc6 states` leave it at 96.73: the tie is in this function's own IL.
// A constant counts in a block's factor only as a CSE symbol (used in two
// or more blocks): `-1` is listed in the bonus-branch entry as the
// dominator of its three uses (an old town default of -7 moves it to the
// new player's town test, pBonusOptions 83), a single-use literal nowhere.
// Same 87/87 and bytes: the element or either count through m_bonuses,
// setPlayer as a field store, `&*` for get(), unsigned firstPlayer, town
// types or hero, a `register` pBonusOptions, __assume(pBonusOptions),
// for(;;)/break loops, a TPlayerInfo reference for the hero tests (bound
// before the hero loop or before the new town type), and the town test's
// -1 as 0xFFFFFFFF, -1L, (signed char)-1 or an enum. A named building cast
// result is 91/91 with the building index, which then wins the tie; `i >= 1`
// in the hero loop raises its index to 103 (cmp 1); setPlayer after the
// player pointer 85; an empty() guard on the hero loop 94 for its index.
// The setPlayer arm written twice by field (m_bPresent, m_bHumanPlayable;
// merged after allocation) colors pBonusOptions first (97) but sends the
// new town type to EDX and swaps the starting-hero zero: 98.91.
// Round 2 (lane OM): our source compiled with the VC6 RTM back end gives the
// Buka SoD 2000 editor's one difference from Complete (jl for jb at the
// starting-hero player test) and the same pBonusOptions/index tie, so the
// missing construct is in the front end's IL. `vc6 il-mutate` (duplicate,
// delete, swap or unscope each statement of lines from the bonus test to
// the hero loop) finds no single IL edit that gives retail: duplicated
// idempotent statements and scope changes are folded before allocation.
// Round 3: with new IL locals and labels, binding the building cast to a
// pointer gives the source's 91/91 tie, a second removeBonus arm behind a
// repeated test of that pointer folds before allocation, and the hero count
// copied onto the building path drops pBonusOptions to 81 (96.38). The
// duplicated setPlayer arm (98.91) needs two more coloring decisions, the
// starting-hero branch's among them (`states --knob color`: 99.48).
// Round 4: accessor shapes. Same 87/87: getPlayer through pointer
// arithmetic, getBGenerateHeroAtMainTown as `!= 0`, setPlayer by const int&,
// getMainTownType as `-1 : type` negated, if/return, if/else into a local or
// a local initialized from the ternary. Code changes: isHumanPlayable as
// if/return 90.56 or a ternary 94.45, getHero or getPlayer returning const
// int& (85/85, 86/87). Only a getMainTownType that sets -1 first and
// overwrites it (`int townType = -1; if (m_bHasMainTown) townType = ...;`)
// colors pBonusOptions first (93: the old town type is defined in the
// bonus-branch entry and its -1 arm block goes away), but then C2 sets -1
// ahead of the has-town test (`or edx, -1`) where retail branches to it:
// 97.49, and 98.14 with the new town type written as a ternary; reading the
// type first and writing -1 over it is the same (94, 97.67). Constants:
// the branch's shared ones are -1 (entry, both -1 arms, the town test),
// the has-town mask (entry, new town test), the playable masks (function
// wide), the shared source RTTI (town test), the building RTTI (its
// preheader) and the hero loop's RTTI, -3 and -2 (its preheader); none
// is missing from a block retail's code would show it in.
// Round 5: C2 emits a definition where the IL puts it, so the old town
// type defined in the entry block always costs an instruction there: -1
// first (97.49), the type read first under a ternary or overwritten with -1
// (90..94, 97.67). With both arms assigning, the entry definition is dead
// and dropped (87/87); a bool copy of the has-town flag changes code
// (94.47); a named old-player reference or one player pointer reused for
// the old and the new player is split back into the same values (87/87).
// Round 6: the Simplified Chinese SoD 3.1 h3ccmped (2000-07-08, VC6 RTM) is
// optimized and its setMap is byte-identical to Buka SoD 2000's. Unit flags
// (17 variants of /O2 /Op /MT /GX /GR: /Op dropped, /Gy, /Gs, /G5 change
// nothing; /Ob, /Oy-, /Ox, /Gr, /G6, /Oa, /Ow, /Os, /Og-, /Oi- or /GX off
// break other Campaign functions) leave setMap at 96.73. The duplicated
// setPlayer arm stays at 98.91 with pBonusOptions lowered back to 91 or 88
// (HOMM3_VC6_PRIO_ADD), so its residue is not the overshoot.
// Round 7: a generator over 66 transforms (loop forms, index types, named
// bindings, accessor shapes, test forms and order, helper extraction,
// repair before the town types) compiled 2,469 singles, pairs and triples.
// The named building cast result is the only one that moves the priorities
// without changing code. Best: that cast with the else arm's find written
// as `pPlayer->getHeroes().find(hero) == pPlayer->getHeroes().end()`
// (pBonusOptions 93, building index 91, hero index 89: retail's order) at
// 99.39; without a bound map the heroes address folds into
// `lea ecx, [eax + 0xc]` where retail adds 0xc to the reloaded player.
// That form reached MAX 99.39 (80f065f4d): `vc6 states` finds no single
// coloring, priority or rotation state that completes it, so the rest is
// the heroes map's address, an IL value the bound reference keeps.
// Round 8: with the map bound again (a reference in the else arm, at the
// hero test, before the loop, as a pointer, through a TPlayerInfo
// reference, as the field, with a named iterator, a contains helper, a
// switch on the hero, continue forms, a remove flag, the generated test on
// the field) pBonusOptions and the building index tie at 91 or the code
// changes; 189 compiled variants (singles, pairs, triples) never pass 99.39.
// Round 9: with the map bound, 40 building-loop and pre-loop forms (count
// direction and type, continue, cast name placement, getBonuses().size(), a
// building helper, removeBonus(int(i)), the bonus-entry and setPlayer-arm
// forms) and their pairs (306 variants) either keep the 91/91 tie with the
// building index or change code; best the duplicated setPlayer arm, 98.91.
// Round 10: in both forms the player pointer is reloaded from the frame for
// the find (no spill to undo). With the map bound, `states --with prio`
// gives 100.00 for pBonusOptions +1 or the building index -1; unbound, no
// coloring, priority or rotation state passes 99.48.
// Round 11: retail's bytes pin the type test (___RTDynamicCast from the
// TScenarioStartingOptions to the TScenarioOptionsBonus descriptor, then a
// reload of m_pStartingOptions); the options classes have no type getter
// and the other dispatch sites use their visitor. With the map bound, the
// options pointer through `&*`, a C cast, `this->`, a const pointer, a
// named options pointer held across the cast, a const or implicit test are
// all the same bytes and 91/91; a pointer declared in the test changes code.
// Round 12: re-reading the options pointer into pBonusOptions inside the
// setPlayer arm gives pBonusOptions a second definition on that path only;
// C2 folds the load into the entry block's (no instruction), but the arm
// now defines the group and pBonusOptions is colored before both loop
// indices: exactly retail (100.00), with the bound map and the unnamed
// building cast or the named one. A pointer of its own for the arm, the
// re-read without the assignment, or the assignment after setPlayer (99.78)
// do not.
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
// for its first playable player. The search for that player is written here:
// a TCampaignScenarioMap::getFirstHumanPlayer() shared with setMap and the
// two option dialogs' getOptions takes the map pointer once and this body
// falls 100 -> 97.97 (the dialogs stay exact either way).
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

// The map's header as a scenario offers it. A map of a later format than
// the campaign's game, or of no released one unless any version is allowed,
// fails, and so does one the stream cannot read.
// The retained custom-hero map receiver is const; version is a scalar value
// read before constructing the header. Native/candidate unwind maps agree on
// all 16 states and the const TReadFailure catch.
// The player info is filled through its setters, the three retained
// out-of-line ones (setBPresent, setMainTown, setHeroes) and the inline
// rest; with direct stores VC6 reverses retail's retained incorrect-version
// TCreateFailure, custom-hero name copy and heroes-map begin.
// Construct the borrowed stream wrapper before the protected reads: retail
// initializes its frame slot before entering try state 4 (states 4..14).
VA(0x0040a1f0, 0x4f0)
TCampaignScenarioMap::TCampaignScenarioMap(const string& fileName, streambuf* pStreamBuf, int campaignVersion,
                                           bool bAnyVersion)
    : m_fileName(fileName)
{
    int maxVersion = campaignVersion == eCampaignVersionShadowOfDeath ? 28
                     : campaignVersion == eCampaignVersionArmageddonsBlade ? 21 : 14;
    TRawIStream stream(pStreamBuf);
    try {
        long version = readValue<long>(stream);
        if (version > maxVersion || (!bAnyVersion && version != 28 && version != 21 && version != 14))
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

// The header's custom-hero map teardown. This TU emits only this _Tree
// destructor: all 108 fixed bytes agree, and erase, _Lockit, operator delete,
// _Nil (0x4c6f1c) and _Nilrefs (0x4c6f20) pair to the same native targets.
VA_COMPGEN(0x0040b100, 0x6c, IMPLICIT_DTOR, _Tree)
