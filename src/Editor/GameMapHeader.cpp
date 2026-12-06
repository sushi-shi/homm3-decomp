// GameMapHeader.cpp - the map editor's map header reader and writer.
//
// The object runs no terrain.h masks.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <algorithm>
#include <map>
#include <vector>

#include "artifact.h"
#include "herotraits.h"
#include "Editor/BitsetIterator.h"
#include "const_bitset_iterator.h"
#include "Editor/GameMapHeader.h"
#include "Editor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"

// A location: three bytes, x 0xff for none.
TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc);

TRawIStream& operator>>(TRawIStream& stream, TMapLoc& loc)
{
    unsigned char value;
    stream >> value;
    loc.m_x = value;
    stream >> value;
    loc.m_y = value;
    stream >> value;
    loc.m_layer = value;
    if (loc.m_x == 0xff) {
        loc.m_x = -1;
        loc.m_y = -1;
        loc.m_layer = -1;
    }
    return stream;
}

void TGameMapHeader::_readVictoryCondition(TVictoryConditionData& data, TRawIStream& stream, int version)
{
    signed char value;
    stream >> value;
    data.m_type = value;
    if (data.m_type == eVCNone)
        return;
    stream >> value;
    data.m_bAllowNormalVictory = value != 0;
    stream >> value;
    data.m_bAppliesToComputer = value != 0;
    switch (data.m_type) {
    case eVCAquireArtifact:
        if (version >= 21) {
            short artifact;
            stream >> artifact;
            data.m_aquireArtifact.m_artifact = TArtifact(artifact);
        } else {
            signed char artifact;
            stream >> artifact;
            data.m_aquireArtifact.m_artifact = TArtifact(artifact);
        }
        break;
    case eVCAccumulateCreature:
        {
            if (version >= 20) {
                short creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
            } else {
                unsigned char creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
                if (static_cast<unsigned char>(data.m_accumulateCreature.m_creatureType) == 0xff)
                    data.m_accumulateCreature.m_creatureType = TCreatureType(-1);
            }
            data.m_accumulateCreature.m_quantity = readValue<long>(stream);
        }
        break;
    case eVCAccumulateResource:
        {
            data.m_accumulateResource.m_resourceType = TGameResourceType(readValue<signed char>(stream));
            data.m_accumulateResource.m_quantity = readValue<long>(stream);
        }
        break;
    case eVCUpgradeTown:
        {
            stream >> data.m_upgradeTown.m_townLoc;
            data.m_upgradeTown.m_hallLevel = readValue<signed char>(stream);
            data.m_upgradeTown.m_castleLevel = readValue<signed char>(stream);
        }
        break;
    case eVCBuildHolyGrailStruct:
        stream >> data.m_buildHolyGrailStruct.m_townLoc;
        break;
    case eVCDefeatHero:
        stream >> data.m_defeatHero.m_heroLoc;
        break;
    case eVCCaptureTown:
        stream >> data.m_captureTown.m_townLoc;
        break;
    case eVCDefeatMonster:
        stream >> data.m_defeatMonster.m_monsterLoc;
        break;
    case eVCTransportArtifact:
        {
            unsigned char artifact;
            stream >> artifact;
            data.m_transportArtifact.m_artifact = TArtifact(artifact);
            stream >> data.m_transportArtifact.m_townLoc;
        }
        break;
    }
}

// The returned type temporary ends before the switch.
void TGameMapHeader::_readLossCondition(TLossConditionData& data, TRawIStream& stream, int version)
{
    data.m_type = readValue<signed char>(stream);
    switch (data.m_type) {
    case eLCLoseTown:
        stream >> data.m_loseTown.m_townLoc;
        break;
    case eLCLoseHero:
        stream >> data.m_loseHero.m_heroLoc;
        break;
    case eLCTimeExpires:
        {
            short numDays;
            stream >> numDays;
            data.m_timeExpires.m_numDays = numDays;
        }
        break;
    }
}

// Each victory format fixes its own scalar widths, written through the
// editors' writeValue (include/Editor/RawStreamWriteValue.h, as
// QuestLocation.cpp writes its scalars).
void TGameMapHeader::_writeVictoryCondition(const TVictoryConditionData& data, TRawOStream& stream,
                                                   EGameVersion version)
{
    stream << static_cast<signed char>(data.m_type);
    if (data.m_type == eVCNone)
        return;
    stream << static_cast<signed char>(data.m_bAllowNormalVictory);
    stream << static_cast<signed char>(data.m_bAppliesToComputer);
    switch (data.m_type) {
    case eVCAquireArtifact:
        if (version >= GAME_VERSION_AB)
            writeValue<short>(stream, data.m_aquireArtifact.m_artifact);
        else
            writeValue<signed char>(stream, data.m_aquireArtifact.m_artifact);
        break;
    case eVCAccumulateCreature:
        if (version >= GAME_VERSION_AB)
            writeValue<short>(stream, data.m_accumulateCreature.m_creatureType);
        else
            writeValue<unsigned char>(stream, data.m_accumulateCreature.m_creatureType);
        writeValue<long>(stream, data.m_accumulateCreature.m_quantity);
        break;
    case eVCAccumulateResource:
        writeValue<signed char>(stream, data.m_accumulateResource.m_resourceType);
        writeValue<long>(stream, data.m_accumulateResource.m_quantity);
        break;
    case eVCUpgradeTown:
        stream << data.m_upgradeTown.m_townLoc;
        writeValue<signed char>(stream, data.m_upgradeTown.m_hallLevel);
        writeValue<signed char>(stream, data.m_upgradeTown.m_castleLevel);
        break;
    case eVCBuildHolyGrailStruct:
        stream << data.m_buildHolyGrailStruct.m_townLoc;
        break;
    case eVCDefeatHero:
        stream << data.m_defeatHero.m_heroLoc;
        break;
    case eVCCaptureTown:
        stream << data.m_captureTown.m_townLoc;
        break;
    case eVCDefeatMonster:
        stream << data.m_defeatMonster.m_monsterLoc;
        break;
    case eVCTransportArtifact:
        writeValue<unsigned char>(stream, data.m_transportArtifact.m_artifact);
        stream << data.m_transportArtifact.m_townLoc;
        break;
    }
}

TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc)
{
    stream << static_cast<unsigned char>(loc.m_x);
    stream << static_cast<unsigned char>(loc.m_y);
    stream << static_cast<unsigned char>(loc.m_layer);
    return stream;
}

void TGameMapHeader::_writeLossCondition(const TLossConditionData& data, TRawOStream& stream,
                                                EGameVersion version)
{
    stream << static_cast<signed char>(data.m_type);
    switch (data.m_type) {
    case eLCLoseTown:
        stream << data.m_loseTown.m_townLoc;
        break;
    case eLCLoseHero:
        stream << data.m_loseHero.m_heroLoc;
        break;
    case eLCTimeExpires:
        stream << static_cast<short>(data.m_timeExpires.m_numDays);
        break;
    }
}

// The scalars come through readValue, as in the campaign editor's
// Complete-era copy of this reader, which also fills a missing availability
// with ~TPlayerMask() and reads the placeholder and custom-hero IDs into
// ints.
TGameMapHeader::TGameMapHeader(TRawIStream& stream, int version)
{
    if (version >= 10) {
        m_bPlayable = readValue<signed char>(stream) != 0;
    } else {
        m_bPlayable = true;
    }
    m_dimension = readValue<long>(stream);
    m_bTwoLayer = readValue<signed char>(stream) != 0;
    stream >> m_name >> m_desc;
    m_difficulty = readValue<signed char>(stream);
    if (version >= 20) {
        m_maxHeroLevel = readValue<unsigned char>(stream);
    } else {
        m_maxHeroLevel = 0;
    }
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        slot.m_bHumanPlayable = readValue<signed char>(stream) != 0;
        slot.m_bComputerPlayable = readValue<signed char>(stream) != 0;
        slot.m_behaviorType = TPlayerInfo::TBehaviorType(readValue<signed char>(stream));
        if (version >= 8) {
            if (version >= 26) {
                slot.m_bCustomTownTypes = readValue<signed char>(stream) != 0;
            }
            if (version >= 16) {
                readBitset(stream, slot.m_townTypes);
            } else {
                std::bitset<8> townTypes;
                readBitset(stream, townTypes);
                std::copy(TBitsetIterator<8>(townTypes, 0), TBitsetIterator<8>(townTypes, 8),
                          TBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0));
            }
            slot.m_bRandomTown = readValue<signed char>(stream) != 0;
        }
        if (version >= 9) {
            slot.m_bHasMainTown = readValue<signed char>(stream) != 0;
            if (slot.m_bHasMainTown) {
                if (version >= 17) {
                    slot.m_bGenerateHero = readValue<signed char>(stream) != 0;
                    slot.m_mainTownType = readValue<signed char>(stream);
                } else {
                    slot.m_mainTownType = -1;
                    slot.m_bGenerateHero = true;
                }
                stream >> slot.m_mainTownLoc;
            } else {
                slot.m_bGenerateHero = false;
            }
        }
        if (version >= 13) {
            slot.m_bRandomHero = readValue<signed char>(stream) != 0;
            slot.m_heroID = readValue<unsigned char>(stream);
            if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {
                slot.m_heroPortrait = readValue<unsigned char>(stream);
                stream >> slot.m_heroName;
            }
        }
        if (version >= 17) {
            slot.m_numPlaceholders = readValue<signed char>(stream);
        } else {
            slot.m_numPlaceholders = 0;
        }
        if (version >= 18) {
            unsigned int numHeroes = readValue<long>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (unsigned int i = 0; i < numHeroes; i++) {
                THeroIdentity* pHeroes = &slot.m_heroes[0];
                pHeroes[i].m_heroID = readValue<unsigned char>(stream);
                stream >> slot.m_heroes[i].m_name;
            }
        }
    }
    if (version < 9) {
        signed char legacyHeaderByte;
        stream >> legacyHeaderByte;
    }
    _readVictoryCondition(m_vcData, stream, version);
    _readLossCondition(m_lcData, stream, version);
    m_numTeams = readValue<signed char>(stream);
    if (m_numTeams > 0) {
        for (unsigned int player = 0; player < kNumPlayers; player++) {
            m_aTeam[player] = readValue<signed char>(stream);
        }
    } else {
        std::fill_n(m_aTeam, static_cast<unsigned int>(kNumPlayers), 0);
    }
    if (version >= 16) {
        readBitset(stream, m_availableHeroes);
    } else if (version >= 8) {
        std::bitset<kNumRoEHeroes> availableHeroes;
        readBitset(stream, availableHeroes);
        std::copy(TBitsetIterator<kNumRoEHeroes>(availableHeroes, 0), TBitsetIterator<kNumRoEHeroes>(availableHeroes, kNumRoEHeroes),
                  TBitsetIterator<kNumHeroes>(m_availableHeroes, 0));
    }
    if (version >= 17) {
        unsigned int numPlaceholderHeroes = readValue<long>(stream);
        m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
        for (unsigned int i = 0; i < numPlaceholderHeroes; i++) {
            THeroID heroID = THeroID(readValue<unsigned char>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= 25) {
        unsigned int numCustomHeroes = readValue<unsigned char>(stream);
        for (unsigned int i = 0; i < numCustomHeroes; i++) {
            std::string name;
            TPlayerMask availability;
            int heroID = readValue<unsigned char>(stream);
            int portraitID = readValue<unsigned char>(stream);
            if (portraitID == 0xff)
                portraitID = -1;
            stream >> name;
            if (version >= 26)
                readBitset(stream, availability);
            else
                availability = ~TPlayerMask();
            TCustomHero customHero(portraitID, name, availability);
            m_customHeroes.insert(std::map<int, TCustomHero>::value_type(heroID, customHero));
        }
    }
}

// Every scalar goes through the editors' writeValue
// (include/Editor/RawStreamWriteValue.h), as in _writeVictoryCondition, and the
// two vector counts are held in size_type locals first (RawStream.h
// writeContainer's form). Each writeValue site is free to the root where a vetoed
// operator<< charges 71. The older editions' narrowing copies end at begin + n
// (TConstBitsetIterator::operator+, include/Game/const_bitset_iterator.h).
void TGameMapHeader::write(TRawOStream& stream, EGameVersion version) const
{
    writeValue<signed char>(stream, m_bPlayable);
    writeValue<long>(stream, m_dimension);
    writeValue<signed char>(stream, m_bTwoLayer);
    stream << m_name << m_desc;
    writeValue<signed char>(stream, m_difficulty);
    if (version >= GAME_VERSION_AB)
        writeValue<unsigned char>(stream, m_maxHeroLevel);
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        const TPlayerSlot& slot = m_aPlayer[player];
        writeValue<signed char>(stream, slot.m_bHumanPlayable);
        writeValue<signed char>(stream, slot.m_bComputerPlayable);
        writeValue<signed char>(stream, slot.m_behaviorType);
        if (version >= GAME_VERSION_SOD)
            writeValue<signed char>(stream, slot.m_bCustomTownTypes);
        if (version >= GAME_VERSION_AB) {
            writeBitset(stream, slot.m_townTypes);
        } else {
            std::bitset<8> townTypes;
            std::copy(TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0),
                      TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0) + 8, TBitsetIterator<8>(townTypes, 0));
            writeBitset(stream, townTypes);
        }
        writeValue<signed char>(stream, slot.m_bRandomTown);
        if (version >= GAME_VERSION_AB) {
            writeValue<signed char>(stream, slot.m_bHasMainTown);
            if (slot.m_bHasMainTown) {
                writeValue<signed char>(stream, slot.m_bGenerateHero);
                writeValue<signed char>(stream, slot.m_mainTownType);
                stream << slot.m_mainTownLoc;
            }
        } else {
            writeValue<signed char>(stream, slot.m_bHasMainTown);
            if (slot.m_bHasMainTown)
                stream << slot.m_mainTownLoc;
        }
        writeValue<signed char>(stream, slot.m_bRandomHero);
        writeValue<unsigned char>(stream, slot.m_heroID);
        if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {
            writeValue<signed char>(stream, slot.m_heroPortrait);
            stream << slot.m_heroName;
        }
        if (version >= GAME_VERSION_AB) {
            writeValue<signed char>(stream, slot.m_numPlaceholders);
            std::vector<THeroIdentity>::size_type numHeroes = slot.m_heroes.size();
            writeValue<long>(stream, numHeroes);
            for (std::vector<THeroIdentity>::const_iterator pHero = slot.m_heroes.begin();
                 pHero != slot.m_heroes.end(); ++pHero) {
                writeValue<unsigned char>(stream, pHero->m_heroID);
                stream << pHero->m_name;
            }
        }
    }
    _writeVictoryCondition(m_vcData, stream, version);
    _writeLossCondition(m_lcData, stream, version);
    writeValue<signed char>(stream, m_numTeams);
    if (m_numTeams > 0) {
        for (unsigned int player = 0; player < kNumPlayers; player++)
            writeValue<signed char>(stream, m_aTeam[player]);
    }
    if (version >= GAME_VERSION_AB) {
        writeBitset(stream, m_availableHeroes);
    } else {
        std::bitset<kNumRoEHeroes> availableHeroes;
        std::copy(TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 0),
                  TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 0) + kNumRoEHeroes, TBitsetIterator<kNumRoEHeroes>(availableHeroes, 0));
        writeBitset(stream, availableHeroes);
    }
    if (version >= GAME_VERSION_AB) {
        std::vector<THeroID>::size_type numPlaceholderHeroes = m_placeholderHeroIDs.size();
        writeValue<long>(stream, numPlaceholderHeroes);
        for (std::vector<THeroID>::const_iterator pHeroID = m_placeholderHeroIDs.begin();
             pHeroID != m_placeholderHeroIDs.end(); ++pHeroID)
            writeValue<unsigned char>(stream, *pHeroID);
    }
    if (version >= GAME_VERSION_SOD) {
        writeValue<unsigned char>(stream, m_customHeroes.size());
        for (std::map<int, TCustomHero>::const_iterator pHero = m_customHeroes.begin(); pHero != m_customHeroes.end();
             ++pHero) {
            writeValue<unsigned char>(stream, pHero->first);
            writeValue<unsigned char>(stream, pHero->second.m_portrait);
            stream << pHero->second.m_name;
            writeBitset(stream, pHero->second.m_availability);
        }
    }
}
