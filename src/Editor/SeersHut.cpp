// A Seer's Hut: its quest and the reward it grants. Rewards are written,
// compared and cloned through their visitors, as Quest.cpp does for the
// quests. The map format writes a reward as its kind (0 for none, then
// 1..10) and its terms; maps before version 15 kept a single artifact in
// place of the quest, and edition 0 still writes one.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "mapformat.h"
#include "Editor/RawStream.h"
#include "Editor/SeersHut.h"

// The reserved bytes after a hut's reward.
const unsigned int kNumSeersHutReserved = 2;

namespace {
class TRewardWriter : private TSeersHut::TReward::TVisitor {
public:
    TRewardWriter(TRawOStream* pOStream, int version) : _m_pOStream(pOStream), _m_version(version) {}

    void write(const TSeersHut::TReward* pReward);

    virtual void visit(const TSeersHut::TRewardExperience& reward);
    virtual void visit(const TSeersHut::TRewardMana& reward);
    virtual void visit(const TSeersHut::TRewardMorale& reward);
    virtual void visit(const TSeersHut::TRewardLuck& reward);
    virtual void visit(const TSeersHut::TRewardResource& reward);
    virtual void visit(const TSeersHut::TRewardPrimarySkill& reward);
    virtual void visit(const TSeersHut::TRewardSecondarySkill& reward);
    virtual void visit(const TSeersHut::TRewardArtifact& reward);
    virtual void visit(const TSeersHut::TRewardSpell& reward);
    virtual void visit(const TSeersHut::TRewardCreature& reward);

private:
    void writeType(TSeerRewardType type) { *_m_pOStream << static_cast<signed char>(type); }

    TRawOStream* _m_pOStream;
    int _m_version;
};

class TRewardReader {
public:
    TRewardReader(TRawIStream* pIStream, int version) : _m_pIStream(pIStream), _m_version(version) {}

    std::auto_ptr<TSeersHut::TReward> read();

private:
    TSeersHut::TReward* readExperience();
    TSeersHut::TReward* readMana();
    TSeersHut::TReward* readMorale();
    TSeersHut::TReward* readLuck();
    TSeersHut::TReward* readResource();
    TSeersHut::TReward* readPrimarySkill();
    TSeersHut::TReward* readSecondarySkill();
    TSeersHut::TReward* readArtifact();
    TSeersHut::TReward* readSpell();
    TSeersHut::TReward* readCreature();

    static TSeersHut::TReward* (TRewardReader::* const _s_apfnRead[kNumRewardTypes])();

    TRawIStream* _m_pIStream;
    int _m_version;
};

TSeersHut::TReward* (TRewardReader::* const TRewardReader::_s_apfnRead[kNumRewardTypes])() = {
    NULL,
    &TRewardReader::readExperience,
    &TRewardReader::readMana,
    &TRewardReader::readMorale,
    &TRewardReader::readLuck,
    &TRewardReader::readResource,
    &TRewardReader::readPrimarySkill,
    &TRewardReader::readSecondarySkill,
    &TRewardReader::readArtifact,
    &TRewardReader::readSpell,
    &TRewardReader::readCreature
};

template<class T>
class TRewardRHSEquivalencyTester : private TSeersHut::TReward::TVisitor {
    friend class TRewardEquivalencyTester;

public:
    TRewardRHSEquivalencyTester(const T& lhs) : _m_lhs(lhs), _m_bEquivalent(false) {}

    bool getBEquivalent() const { return _m_bEquivalent; }

    virtual void visit(const T& rhs) { _m_bEquivalent = _m_lhs == rhs; }

private:
    const T& _m_lhs;
    bool _m_bEquivalent;
};

class TRewardEquivalencyTester : private TSeersHut::TReward::TVisitor {
    friend class TSeersHut::TReward;

public:
    TRewardEquivalencyTester(const TSeersHut::TReward& rhs) : _m_rhs(rhs), _m_bEquivalent(false) {}

    bool getBEquivalent() const { return _m_bEquivalent; }

private:
    template<class T>
    void _test(const T& lhs)
    {
        TRewardRHSEquivalencyTester<T> tester(lhs);
        _m_rhs.accept(&tester);
        _m_bEquivalent = tester.getBEquivalent();
    }

public:
    virtual void visit(const TSeersHut::TRewardExperience& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardMana& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardMorale& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardLuck& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardResource& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardPrimarySkill& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardSecondarySkill& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardArtifact& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardSpell& lhs) { _test(lhs); }
    virtual void visit(const TSeersHut::TRewardCreature& lhs) { _test(lhs); }

private:
    const TSeersHut::TReward& _m_rhs;
    bool _m_bEquivalent;
};

class TRewardCloner : private TSeersHut::TReward::TVisitor {
public:
    std::auto_ptr<TSeersHut::TReward> clone(const TSeersHut::TReward& reward)
    {
        reward.accept(this);
        return _m_pClone;
    }

private:
    template<class T>
    void _clone(const T& reward)
    {
        _m_pClone = std::auto_ptr<TSeersHut::TReward>(new T(reward));
    }

public:
    virtual void visit(const TSeersHut::TRewardExperience& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardMana& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardMorale& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardLuck& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardResource& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardPrimarySkill& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardSecondarySkill& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardArtifact& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardSpell& reward) { _clone(reward); }
    virtual void visit(const TSeersHut::TRewardCreature& reward) { _clone(reward); }

private:
    std::auto_ptr<TSeersHut::TReward> _m_pClone;
};
}  // namespace

void TRewardWriter::write(const TSeersHut::TReward* pReward)
{
    if (pReward != NULL)
        pReward->accept(this);
    else
        writeType(eRewardNone);
}

void TRewardWriter::visit(const TSeersHut::TRewardExperience& reward)
{
    writeType(eRewardExperience);
    *_m_pOStream << static_cast<long>(reward.getBonus());
}

void TRewardWriter::visit(const TSeersHut::TRewardMana& reward)
{
    writeType(eRewardMana);
    *_m_pOStream << static_cast<long>(reward.getBonus());
}

void TRewardWriter::visit(const TSeersHut::TRewardMorale& reward)
{
    writeType(eRewardMorale);
    *_m_pOStream << static_cast<signed char>(reward.getBonus());
}

void TRewardWriter::visit(const TSeersHut::TRewardLuck& reward)
{
    writeType(eRewardLuck);
    *_m_pOStream << static_cast<signed char>(reward.getBonus());
}

void TRewardWriter::visit(const TSeersHut::TRewardResource& reward)
{
    writeType(eRewardResource);
    *_m_pOStream << static_cast<signed char>(reward.getType()) << static_cast<long>(reward.getQuantity());
}

void TRewardWriter::visit(const TSeersHut::TRewardPrimarySkill& reward)
{
    writeType(eRewardPrimarySkill);
    *_m_pOStream << static_cast<signed char>(reward.getSkill()) << static_cast<signed char>(reward.getBonus());
}

void TRewardWriter::visit(const TSeersHut::TRewardSecondarySkill& reward)
{
    writeType(eRewardSecondarySkill);
    *_m_pOStream << static_cast<signed char>(reward.getSkill()) << static_cast<signed char>(reward.getMastery());
}

void TRewardWriter::visit(const TSeersHut::TRewardArtifact& reward)
{
    writeType(eRewardArtifact);
    if (_m_version >= GAME_VERSION_AB)
        *_m_pOStream << static_cast<short>(reward.getArtifact());
    else
        *_m_pOStream << static_cast<signed char>(reward.getArtifact());
}

void TRewardWriter::visit(const TSeersHut::TRewardSpell& reward)
{
    writeType(eRewardSpell);
    *_m_pOStream << static_cast<signed char>(reward.getSpell());
}

void TRewardWriter::visit(const TSeersHut::TRewardCreature& reward)
{
    writeType(eRewardCreature);
    reward.getCreatureStack().write(_m_pOStream, _m_version);
}

std::auto_ptr<TSeersHut::TReward> TRewardReader::read()
{
    signed char type;
    *_m_pIStream >> type;
    if (type == eRewardNone)
        return std::auto_ptr<TSeersHut::TReward>();
    std::auto_ptr<TSeersHut::TReward> pReward((this->*_s_apfnRead[type])());
    if (pReward.get() == NULL)
        throw TAllocationFailure();
    return pReward;
}

TSeersHut::TReward* TRewardReader::readExperience()
{
    long bonus;
    *_m_pIStream >> bonus;
    return new TSeersHut::TRewardExperience(bonus);
}

TSeersHut::TReward* TRewardReader::readMana()
{
    long bonus;
    *_m_pIStream >> bonus;
    return new TSeersHut::TRewardMana(bonus);
}

TSeersHut::TReward* TRewardReader::readMorale()
{
    signed char bonus;
    *_m_pIStream >> bonus;
    return new TSeersHut::TRewardMorale(bonus);
}

TSeersHut::TReward* TRewardReader::readLuck()
{
    signed char bonus;
    *_m_pIStream >> bonus;
    return new TSeersHut::TRewardLuck(bonus);
}

TSeersHut::TReward* TRewardReader::readResource()
{
    signed char type;
    long quantity;
    *_m_pIStream >> type >> quantity;
    return new TSeersHut::TRewardResource(TGameResourceType(type), quantity);
}

TSeersHut::TReward* TRewardReader::readPrimarySkill()
{
    signed char skill;
    signed char bonus;
    *_m_pIStream >> skill >> bonus;
    return new TSeersHut::TRewardPrimarySkill(TPrimarySkill(skill), bonus);
}

TSeersHut::TReward* TRewardReader::readSecondarySkill()
{
    signed char skill;
    signed char mastery;
    *_m_pIStream >> skill >> mastery;
    return new TSeersHut::TRewardSecondarySkill(TSecondarySkill(skill), TSkillMastery(mastery));
}

TSeersHut::TReward* TRewardReader::readArtifact()
{
    int artifact;
    if (_m_version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
        short value;
        *_m_pIStream >> value;
        artifact = value;
    } else {
        signed char value;
        *_m_pIStream >> value;
        artifact = value;
    }
    return new TSeersHut::TRewardArtifact(TArtifact(artifact));
}

TSeersHut::TReward* TRewardReader::readSpell()
{
    signed char spell;
    *_m_pIStream >> spell;
    return new TSeersHut::TRewardSpell(SpellID(spell));
}

TSeersHut::TReward* TRewardReader::readCreature()
{
    return new TSeersHut::TRewardCreature(TCreatureStack(_m_pIStream, _m_version));
}

bool TSeersHut::TReward::equivalent(const TReward& lhs, const TReward& rhs)
{
    TRewardEquivalencyTester tester(rhs);
    lhs.accept(&tester);
    return tester.getBEquivalent();
}

std::auto_ptr<TSeersHut::TReward> TSeersHut::TReward::clone() const
{
    TRewardCloner cloner;
    return cloner.clone(*this);
}

TSeersHut::TRewardResource::TRewardResource(TGameResourceType type, unsigned int quantity)
    : _m_type(type), _m_quantity(quantity)
{
}

TSeersHut::TRewardPrimarySkill::TRewardPrimarySkill(TPrimarySkill skill, int bonus)
    : TSimpleBonusReward<s_kMaxBonus>(bonus), _m_skill(skill)
{
}

TSeersHut::TRewardSecondarySkill::TRewardSecondarySkill(TSecondarySkill skill, TSkillMastery mastery)
    : _m_skill(skill), _m_mastery(mastery)
{
}

TSeersHut::TRewardArtifact::TRewardArtifact(TArtifact artifact) : _m_artifact(artifact)
{
}

TSeersHut::TRewardSpell::TRewardSpell(SpellID spell) : _m_spell(spell)
{
}

TSeersHut::TSeersHut(const TSeersHut& other) : TGameObject(other), TQuestLocation(other)
{
    if (other.getPQuestReward() != NULL) {
        _m_pReward = other.getPQuestReward()->clone();
        if (_m_pReward.get() == NULL)
            throw TAllocationFailure();
    }
}

TSeersHut::TSeersHut(const TObjectType& objType) : TGameObject(objType), TQuestLocation(objType)
{
}

TSeersHut::TSeersHut(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType), TQuestLocation(objType)
{
    if (version < MAP_FORMAT_SEER_QUEST_TYPES) {
        signed char artifact;
        *pIStream >> artifact;
        if (artifact != eArtifactNone) {
            std::multiset<TArtifact> artifacts;
            artifacts.insert(TArtifact(artifact));
            std::auto_ptr<TQuest> pQuest(new TQuestBringArtifacts(artifacts));
            if (pQuest.get() == NULL)
                throw TAllocationFailure();
            setQuest(pQuest);
        }
    } else {
        read(pIStream, version);
    }
    TRewardReader reader(pIStream, version);
    _m_pReward = reader.read();
    signed char aReserved[kNumSeersHutReserved];
    *pIStream >> aReserved;
}

TSeersHut::~TSeersHut()
{
}

void TSeersHut::setReward(std::auto_ptr<TReward> pReward)
{
    _m_pReward = pReward;
}

void TSeersHut::clearReward()
{
    _m_pReward = std::auto_ptr<TReward>();
}

bool TSeersHut::isCustomized() const
{
    return TQuestLocation::isCustomized() || getPQuestReward() != NULL;
}

void TSeersHut::write(TRawOStream* pOStream, int version) const
{
    assert(pOStream != NULL);
    if (version < GAME_VERSION_AB) {
        const TQuestBringArtifacts* pQuest = static_cast<const TQuestBringArtifacts*>(getPQuest());
        if (pQuest != NULL)
            *pOStream << static_cast<signed char>(*pQuest->getArtifacts().begin());
        else
            *pOStream << static_cast<signed char>(eArtifactNone);
    } else {
        TQuestLocation::write(pOStream, version);
    }
    TRewardWriter writer(pOStream, version);
    writer.write(getPQuestReward());
    signed char aReserved[kNumSeersHutReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    *pOStream << aReserved;
}

void TSeersHut::resetQuestTerms()
{
    if (getPQuestReward() != NULL)
        clearReward();
    TQuestLocation::resetQuestTerms();
}
