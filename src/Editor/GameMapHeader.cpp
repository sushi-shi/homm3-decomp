// GameMapHeader.cpp - the map editor's map header reader and writer
// (h3maped 0x43acf0..0x43c117, between GameMap.cpp and GameMapMask.cpp; the
// campaign editor has a reader of its own,
// src/CampaignEditor/GameMapHeader.cpp).
//
// A separate object: retail's GameMap.cpp ends with its guards (the four-block
// function at 0x4390f0) and its deferred template instances (..0x43acf0);
// these functions follow in source order, then their own template instances
// (0x43bab6..), and a std::ctype<wchar_t>::id guard of their own closes the
// object at 0x43c117. The object runs no terrain.h masks.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <algorithm>
#include <map>
#include <vector>

#include "va.h"
#include "artifact.h"
#include "herotraits.h"
#include "Editor/BitsetIterator.h"
#include "const_bitset_iterator.h"
#include "conditiontype.h"
#include "Editor/GameMapHeader.h"
#include "Editor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"

// The custom heroes' map's implicit destructor, a tail jump to its tree's
// destructor that only the reader's unwind funclets call.
VA_COMPGEN(0x0043b6c3, 0x5, IMPLICIT_DTOR, map)

// A location: three bytes, x 0xff for none (0x43acf0 reads, 0x43b070 writes).
// Keep this overload visible to the victory writer, before its definition.
TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc);

VA(0x0043acf0, 0x59)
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

VA(0x0043ad49, 0x17d)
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

// The returned type temporary ends before the switch, so the signed-short
// day count can reuse its argument-slot storage, as retail does.
VA(0x0043aec6, 0x4b)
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
// QuestLocation.cpp writes its scalars). Retail gives every scalar of the
// switch one home, the dead version parameter's ([ebp+0x10] at 0x43af75,
// 0x43afa0, 0x43afc2, 0x43afde): one home per expansion of a by-value
// parameter. Scalar locals scoped to each arm put the creature quantity in
// the data parameter's slot instead (99.97%); casts alone give 98.00%.
VA(0x0043af11, 0x15f)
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

VA(0x0043b070, 0x43)
TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc)
{
    stream << static_cast<unsigned char>(loc.m_x);
    stream << static_cast<unsigned char>(loc.m_y);
    stream << static_cast<unsigned char>(loc.m_layer);
    return stream;
}

VA(0x0043b0b3, 0x4c)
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

// A scalar the file keeps narrower than the header's field: read in the
// file's width through readValue, stored through a reference to the field,
// as in the campaign editor's copy of this reader (h3ccmped
// GameMapHeader.cpp). The reference is what the hero roster shows: retail
// loads the identity vector's base before each ID read and applies the
// index after it (mov [edx+ecx], eax at 0x43b42e), then indexes the vector
// again for the name. The field's address is the call's argument, so its
// base is evaluated first. Probes without the reference: an assignment
// from readValue, begin()[i] or *(begin() + i) 98.82 (the base is loaded
// after the read); one bound identity reference 99.27 (the whole address is
// formed first); an iterator or &*begin() local indexed after the read
// 99.96 (the store's base and index exchanged); the name read through the
// same pointer 80.99. Names inferred.
inline void readChar(TRawIStream& stream, bool& value)
{
    value = readValue<signed char>(stream) != 0;
}

inline void readChar(TRawIStream& stream, int& value)
{
    value = readValue<signed char>(stream);
}

inline void readChar(TRawIStream& stream, unsigned int& value)
{
    value = readValue<signed char>(stream);
}

inline void readByte(TRawIStream& stream, int& value)
{
    value = readValue<unsigned char>(stream);
}

inline void readByte(TRawIStream& stream, unsigned int& value)
{
    value = readValue<unsigned char>(stream);
}

inline void readLong(TRawIStream& stream, unsigned int& value)
{
    value = readValue<long>(stream);
}

// The fields are read through the by-reference readers above and the
// locals through readValue; the campaign editor's copy also fills a missing
// availability with ~TPlayerMask() and reads the placeholder and
// custom-hero IDs into ints. Loki's reads into byte locals (Loki
// GameMap.cpp 1077-1121) are RoE-era. Retail shares the extraction slots
// across the reads as the value-returning reads do. Both container counts
// are read as long before their unsigned size domain (readValue<unsigned
// int> as in the twin scores lower). The first hero ID is stored, then
// compared as a byte through its field, as the writer tests it (a byte
// local compares its stack slot). Complete each custom-hero record before
// its map insertion (the twin's inline temporary scores lower).
VA(0x0043b0ff, 0x5c4)
TGameMapHeader::TGameMapHeader(TRawIStream& stream, int version)
{
    if (version >= 10) {
        readChar(stream, m_bPlayable);
    } else {
        m_bPlayable = true;
    }
    readLong(stream, m_dimension);
    readChar(stream, m_bTwoLayer);
    stream >> m_name >> m_desc;
    readChar(stream, m_difficulty);
    if (version >= 20) {
        readByte(stream, m_maxHeroLevel);
    } else {
        m_maxHeroLevel = 0;
    }
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        readChar(stream, slot.m_bHumanPlayable);
        readChar(stream, slot.m_bComputerPlayable);
        slot.m_behaviorType = TPlayerInfo::TBehaviorType(readValue<signed char>(stream));
        if (version >= 8) {
            if (version >= 26) {
                readChar(stream, slot.m_bCustomTownTypes);
            }
            if (version >= 16) {
                readBitset(stream, slot.m_townTypes);
            } else {
                std::bitset<8> townTypes;
                readBitset(stream, townTypes);
                std::copy(TBitsetIterator<8>(townTypes, 0), TBitsetIterator<8>(townTypes, 8),
                          TBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0));
            }
            readChar(stream, slot.m_bRandomTown);
        }
        if (version >= 9) {
            readChar(stream, slot.m_bHasMainTown);
            if (slot.m_bHasMainTown) {
                if (version >= 17) {
                    readChar(stream, slot.m_bGenerateHero);
                    readChar(stream, slot.m_mainTownType);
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
            readChar(stream, slot.m_bRandomHero);
            readByte(stream, slot.m_heroID);
            if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {
                readByte(stream, slot.m_heroPortrait);
                stream >> slot.m_heroName;
            }
        }
        if (version >= 17) {
            readChar(stream, slot.m_numPlaceholders);
        } else {
            slot.m_numPlaceholders = 0;
        }
        if (version >= 18) {
            unsigned int numHeroes = readValue<long>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (unsigned int i = 0; i < numHeroes; i++) {
                readByte(stream, slot.m_heroes[i].m_heroID);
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
    readChar(stream, m_numTeams);
    if (m_numTeams > 0) {
        for (unsigned int player = 0; player < kNumPlayers; player++) {
            readChar(stream, m_aTeam[player]);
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
// (include/Editor/RawStreamWriteValue.h), as in _writeVictoryCondition, and
// the two vector counts are held in size_type locals first (RawStream.h
// writeContainer's form): retail computes each size() whole and stores it
// once (0x43b8cb, 0x43b9fd). Each writeValue site is free to the root where
// a vetoed operator<< charges 71, which leaves the budget that expands the
// custom-hero map's begin() and end() (0x43ba49). Loki's RoE writer casts
// straight into the stream (Loki GameMap.cpp 2373-2378): that form measures
// 91.05%, and 90.71% with the advanced ends below.
// The older editions' narrowing copies end at begin + n
// (TConstBitsetIterator::operator+, include/Game/const_bitset_iterator.h): retail
// stores the copied iterator's position 0 to the frame beside a pointer word
// it never writes (0x43b7c7, 0x43b9c9; frame 0x28). Ends constructed at
// their position give 98.42% (frame 0x2c, no store); naming the first, last
// or target iterator, capturing the copy's result, a position taken by
// const reference and an operator+ that returns a constructed iterator all
// stay at or below that; a named first with first + n gives 97.73%.
VA(0x0043b6c8, 0x3ee)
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
