// A Seer's Hut or a Quest Guard: the quest, its deadline and its proposal,
// progress and completion messages. The map format writes a quest as its
// kind (0 for none, then the format's numbers 1..9) and its terms; three
// messages from map version 19, one before it.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <algorithm>

#include "va.h"
#include "mapformat.h"
#include "Editor/MapEditorText.h"
#include "Editor/QuestLocation.h"
#include "Editor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"

namespace {
class TQuestWriter : private TQuest::TVisitor {
public:
    TQuestWriter(TRawOStream* pOStream, int version) : _m_pOStream(pOStream), _m_version(version) {}

    void write(const TQuest* pQuest);

    virtual void visit(const TQuestAchieveExperienceLevel& quest);
    virtual void visit(const TQuestAchievePrimarySkillLevel& quest);
    virtual void visit(const TQuestDefeatHero& quest);
    virtual void visit(const TQuestDefeatMonster& quest);
    virtual void visit(const TQuestBringArtifacts& quest);
    virtual void visit(const TQuestBringCreatures& quest);
    virtual void visit(const TQuestBringResources& quest);
    virtual void visit(const TQuestBeASpecificHero& quest);
    virtual void visit(const TQuestBelongToASpecificPlayer& quest);

private:
    void writeType(type_quest_type type) { *_m_pOStream << static_cast<signed char>(type); }

    TRawOStream* _m_pOStream;
    int _m_version;
};

class TQuestReader {
public:
    TQuestReader(TRawIStream* pIStream, int version) : _m_pIStream(pIStream), _m_version(version) {}

    std::auto_ptr<TQuest> read();

private:
    TQuest* readAchieveExperienceLevel();
    TQuest* readAchievePrimarySkillLevel();
    TQuest* readDefeatHero();
    TQuest* readDefeatMonster();
    TQuest* readBringArtifacts();
    TQuest* readBringCreatures();
    TQuest* readBringResources();
    TQuest* readBeASpecificHero();
    TQuest* readBelongToASpecificPlayer();

    static TQuest* (TQuestReader::* const _s_apfnRead[kNumQuestTypes])();

    TRawIStream* _m_pIStream;
    int _m_version;
};

TQuest* (TQuestReader::* const TQuestReader::_s_apfnRead[kNumQuestTypes])() = {
    NULL,
    &TQuestReader::readAchieveExperienceLevel,
    &TQuestReader::readAchievePrimarySkillLevel,
    &TQuestReader::readDefeatHero,
    &TQuestReader::readDefeatMonster,
    &TQuestReader::readBringArtifacts,
    &TQuestReader::readBringCreatures,
    &TQuestReader::readBringResources,
    &TQuestReader::readBeASpecificHero,
    &TQuestReader::readBelongToASpecificPlayer
};
}  // namespace

void TQuestWriter::write(const TQuest* pQuest)
{
    if (pQuest != NULL)
        pQuest->accept(*this);
    else
        writeType(eQuestNone);
}

void TQuestWriter::visit(const TQuestAchieveExperienceLevel& quest)
{
    writeType(eQuestAchieveExperienceLevel);
    *_m_pOStream << static_cast<unsigned int>(quest.getLevel());
}

void TQuestWriter::visit(const TQuestAchievePrimarySkillLevel& quest)
{
    writeType(eQuestAchievePrimarySkillLevel);
    for (int primarySkill = 0; primarySkill < kNumPrimarySkills; ++primarySkill)
        *_m_pOStream << static_cast<signed char>(quest.getLevel(TPrimarySkill(primarySkill)));
}

void TQuestWriter::visit(const TQuestDefeatHero& quest)
{
    writeType(eQuestDefeatHero);
    *_m_pOStream << quest.getHeroLinkID();
}

void TQuestWriter::visit(const TQuestDefeatMonster& quest)
{
    writeType(eQuestDefeatMonster);
    *_m_pOStream << quest.getMonsterLinkID();
}

void TQuestWriter::visit(const TQuestBringArtifacts& quest)
{
    writeType(eQuestBringArtifacts);
    writeValue<unsigned char>(*_m_pOStream, quest.getArtifacts().size());
    for (std::multiset<TArtifact>::const_iterator pArtifact = quest.getArtifacts().begin();
         pArtifact != quest.getArtifacts().end(); ++pArtifact)
        if (_m_version >= GAME_VERSION_AB)
            writeValue<short>(*_m_pOStream, *pArtifact);
        else
            writeValue<unsigned char>(*_m_pOStream, *pArtifact);
}

void TQuestWriter::visit(const TQuestBringCreatures& quest)
{
    writeType(eQuestBringCreatures);
    writeValue<unsigned char>(*_m_pOStream, quest.getCreatures().size());
    for (TQuestBringCreatures::TCreatures::const_iterator pCreature = quest.getCreatures().begin();
         pCreature != quest.getCreatures().end(); ++pCreature) {
        writeValue<unsigned short>(*_m_pOStream, pCreature->first);
        writeValue<unsigned short>(*_m_pOStream, pCreature->second);
    }
}

void TQuestWriter::visit(const TQuestBringResources& quest)
{
    writeType(eQuestBringResources);
    for (int type = 0; type < kNumGameResourceTypes; ++type)
        *_m_pOStream << quest.getQuantity(TGameResourceType(type));
}

void TQuestWriter::visit(const TQuestBeASpecificHero& quest)
{
    writeType(eQuestBeASpecificHero);
    *_m_pOStream << static_cast<unsigned char>(quest.getHeroID());
}

void TQuestWriter::visit(const TQuestBelongToASpecificPlayer& quest)
{
    writeType(eQuestBelongToASpecificPlayer);
    *_m_pOStream << static_cast<unsigned char>(quest.getPlayer());
}

std::auto_ptr<TQuest> TQuestReader::read()
{
    signed char type;
    *_m_pIStream >> type;
    type_quest_type questType = type_quest_type(type);
    if (questType == eQuestNone)
        return std::auto_ptr<TQuest>();
    std::auto_ptr<TQuest> pQuest((this->*_s_apfnRead[questType])());
    if (pQuest.get() == NULL)
        throw TAllocationFailure();
    return pQuest;
}

TQuest* TQuestReader::readAchieveExperienceLevel()
{
    unsigned int level;
    *_m_pIStream >> level;
    return new TQuestAchieveExperienceLevel(level);
}

TQuest* TQuestReader::readAchievePrimarySkillLevel()
{
    TArray<int, kNumPrimarySkills> aLevel;
    for (int primarySkill = 0; primarySkill < kNumPrimarySkills; ++primarySkill) {
        signed char level;
        *_m_pIStream >> level;
        aLevel[primarySkill] = level;
    }
    return new TQuestAchievePrimarySkillLevel(aLevel);
}

TQuest* TQuestReader::readDefeatHero()
{
    unsigned int heroLinkID;
    *_m_pIStream >> heroLinkID;
    return new TQuestDefeatHero(heroLinkID);
}

TQuest* TQuestReader::readDefeatMonster()
{
    unsigned int monsterLinkID;
    *_m_pIStream >> monsterLinkID;
    return new TQuestDefeatMonster(monsterLinkID);
}

TQuest* TQuestReader::readBringArtifacts()
{
    unsigned int numArtifacts = readValue<unsigned char>(*_m_pIStream);
    std::multiset<TArtifact> artifacts;
    for (; numArtifacts > 0; --numArtifacts) {
        int artifact;
        if (_m_version >= MAP_FORMAT_ARMAGEDDONS_BLADE)
            artifact = readValue<short>(*_m_pIStream);
        else
            artifact = readValue<unsigned char>(*_m_pIStream);
        artifacts.insert(TArtifact(artifact));
    }
    return new TQuestBringArtifacts(artifacts);
}

TQuest* TQuestReader::readBringCreatures()
{
    unsigned int numCreatures = readValue<unsigned char>(*_m_pIStream);
    TQuestBringCreatures::TCreatures creatures;
    for (unsigned int i = 0; i < numCreatures; ++i) {
        TCreatureType type = TCreatureType(readValue<unsigned short>(*_m_pIStream));
        int& quantity = creatures[type];
        quantity = readValue<unsigned short>(*_m_pIStream);
    }
    return new TQuestBringCreatures(creatures);
}

TQuest* TQuestReader::readBringResources()
{
    TArray<unsigned int, kNumGameResourceTypes> aQuantity;
    for (int type = 0; type < kNumGameResourceTypes; ++type) {
        unsigned int quantity;
        *_m_pIStream >> quantity;
        aQuantity[type] = quantity;
    }
    return new TQuestBringResources(aQuantity);
}

TQuest* TQuestReader::readBeASpecificHero()
{
    unsigned char value;
    *_m_pIStream >> value;
    int heroID = value;
    return new TQuestBeASpecificHero(heroID);
}

TQuest* TQuestReader::readBelongToASpecificPlayer()
{
    unsigned char value;
    *_m_pIStream >> value;
    TPlayer player = TPlayer(value);
    return new TQuestBelongToASpecificPlayer(player);
}

TQuestLocation::TQuestLocation(const TObjectType& objType) : TGameObject(objType), _m_deadline(QUEST_NO_DEADLINE)
{
}

TQuestLocation::TQuestLocation(const TObjectType& objType, TRawIStream* pIStream, int version)
    : TGameObject(objType)
{
    read(pIStream, version);
}

TQuestLocation::TQuestLocation(const TQuestLocation& other)
    : TGameObject(other), _m_deadline(other._m_deadline), _m_aMessage(other._m_aMessage)
{
    if (other.getPQuest() != NULL) {
        _m_pQuest = other.getPQuest()->clone();
        if (_m_pQuest.get() == NULL)
            throw TAllocationFailure();
    }
}

void TQuestLocation::setQuest(std::auto_ptr<TQuest> pQuest)
{
    _m_pQuest = pQuest;
}

void TQuestLocation::clearQuest()
{
    _m_pQuest = std::auto_ptr<TQuest>();
    resetQuestTerms();
}

void TQuestLocation::setDeadline(int newDeadline)
{
    _m_deadline = newDeadline;
}

void TQuestLocation::setMessage(unsigned int i, const std::string& newMessage)
{
    _m_aMessage[i] = newMessage;
}

void TQuestLocation::read(TRawIStream* pIStream, int version)
{
    TQuestReader reader(pIStream, version);
    _m_pQuest = reader.read();
    if (_m_pQuest.get() != NULL) {
        long deadline;
        *pIStream >> deadline;
        _m_deadline = deadline;
        if (version >= MAP_FORMAT_QUEST_MESSAGES) {
            std::string message;
            for (unsigned int i = 0; i < s_kNumMessages; ++i) {
                *pIStream >> message;
                _m_aMessage[i] = message;
            }
        } else {
            std::string message;
            *pIStream >> message;
            _m_aMessage[0] = message;
        }
    } else {
        _m_deadline = QUEST_NO_DEADLINE;
        for (unsigned int i = 0; i < s_kNumMessages; ++i)
            _m_aMessage[i] = std::string();
    }
}

void TQuestLocation::importText(std::istream* pIStream, EGameVersion version)
{
    std::string line;
    getline(*pIStream, line);
    if (line != std::string(kMessageStr) + ':')
        throw TImportTextFailure();
    for (unsigned int i = 0; i < s_kNumMessages; ++i)
        if (!_m_aMessage[i].empty()) {
            getline(*pIStream, line);
            replace(line.begin(), line.end(), '\t', '\n');
            _m_aMessage[i] = line;
        }
}

const std::string& TQuestLocation::getMessage(unsigned int i) const
{
    return _m_aMessage[i];
}

void TQuestLocation::write(TRawOStream* pOStream, int version) const
{
    TQuestWriter writer(pOStream, version);
    writer.write(getPQuest());
    if (getPQuest() != NULL) {
        *pOStream << static_cast<long>(_m_deadline);
        for (unsigned int i = 0; i < s_kNumMessages; ++i)
            *pOStream << _m_aMessage[i];
    }
}

bool TQuestLocation::isCustomized() const
{
    return getPQuest() != NULL;
}

bool TQuestLocation::hasText() const
{
    if (getPQuest() != NULL)
        for (unsigned int i = 0; i < s_kNumMessages; ++i)
            if (!_m_aMessage[i].empty())
                return true;
    return false;
}

void TQuestLocation::exportText(std::ostream* pOStream, EGameVersion version) const
{
    *pOStream << kMessageStr << ':' << '\n';
    for (unsigned int i = 0; i < s_kNumMessages; ++i)
        if (!_m_aMessage[i].empty()) {
            std::string message = _m_aMessage[i];
            replace(message.begin(), message.end(), '\n', '\t');
            *pOStream << message.c_str();
            *pOStream << '\n';
        }
}

void TQuestLocation::resetQuestTerms()
{
    _m_deadline = QUEST_NO_DEADLINE;
    for (unsigned int i = 0; i < s_kNumMessages; ++i)
        _m_aMessage[i] = std::string();
}
