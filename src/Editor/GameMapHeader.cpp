// The map editor's reader and writer of the map file's header; the campaign
// editor has a reader of its own (src/CampaignEditor/GameMapHeader.cpp,
// whose comment has the field layout by format version).
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <algorithm>
#include <map>
#include <vector>

#include "mapformat.h"
#include "artifact.h"
#include "herotraits.h"
#include "Editor/BitsetIterator.h"
#include "conditiontype.h"
#include "Editor/GameMapHeader.h"
#include "Editor/RawStream.h"
#include "Editor/RawStreamWriteValue.h"

// A location: three bytes, x 0xff for none. The victory writer needs this
// overload before its definition.
TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc);

TRawIStream& operator>>(TRawIStream& stream, TMapLoc& loc)
{
    u8 value;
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

void TGameMapHeader::_readVictoryCondition(TVictoryConditionData& data, TRawIStream& stream, i32 version)
{
    i8 value;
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
        if (version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
            i16 artifact;
            stream >> artifact;
            data.m_aquireArtifact.m_artifact = TArtifact(artifact);
        } else {
            i8 artifact;
            stream >> artifact;
            data.m_aquireArtifact.m_artifact = TArtifact(artifact);
        }
        break;
    case eVCAccumulateCreature:
        {
            if (version >= MAP_FORMAT_WIDE_CREATURE_IDS) {
                i16 creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
            } else {
                u8 creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
                if (static_cast<u8>(data.m_accumulateCreature.m_creatureType) == CREATURE_ID_NONE_BYTE)
                    data.m_accumulateCreature.m_creatureType = eCreatureNone;
            }
            data.m_accumulateCreature.m_quantity = readValue<i32>(stream);
        }
        break;
    case eVCAccumulateResource:
        {
            data.m_accumulateResource.m_resourceType = TGameResourceType(readValue<i8>(stream));
            data.m_accumulateResource.m_quantity = readValue<i32>(stream);
        }
        break;
    case eVCUpgradeTown:
        {
            stream >> data.m_upgradeTown.m_townLoc;
            data.m_upgradeTown.m_hallLevel = readValue<i8>(stream);
            data.m_upgradeTown.m_castleLevel = readValue<i8>(stream);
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
            u8 artifact;
            stream >> artifact;
            data.m_transportArtifact.m_artifact = TArtifact(artifact);
            stream >> data.m_transportArtifact.m_townLoc;
        }
        break;
    }
}

void TGameMapHeader::_readLossCondition(TLossConditionData& data, TRawIStream& stream, i32 version)
{
    data.m_type = readValue<i8>(stream);
    switch (data.m_type) {
    case eLCLoseTown:
        stream >> data.m_loseTown.m_townLoc;
        break;
    case eLCLoseHero:
        stream >> data.m_loseHero.m_heroLoc;
        break;
    case eLCTimeExpires:
        {
            i16 numDays;
            stream >> numDays;
            data.m_timeExpires.m_numDays = numDays;
        }
        break;
    }
}

// Each victory kind writes its data in its own widths.
void TGameMapHeader::_writeVictoryCondition(const TVictoryConditionData& data, TRawOStream& stream,
                                                   EGameVersion version)
{
    stream << static_cast<i8>(data.m_type);
    if (data.m_type == eVCNone)
        return;
    stream << static_cast<i8>(data.m_bAllowNormalVictory);
    stream << static_cast<i8>(data.m_bAppliesToComputer);
    switch (data.m_type) {
    case eVCAquireArtifact:
        if (version >= GAME_VERSION_AB)
            writeValue<i16>(stream, data.m_aquireArtifact.m_artifact);
        else
            writeValue<i8>(stream, data.m_aquireArtifact.m_artifact);
        break;
    case eVCAccumulateCreature:
        if (version >= GAME_VERSION_AB)
            writeValue<i16>(stream, data.m_accumulateCreature.m_creatureType);
        else
            writeValue<u8>(stream, data.m_accumulateCreature.m_creatureType);
        writeValue<i32>(stream, data.m_accumulateCreature.m_quantity);
        break;
    case eVCAccumulateResource:
        writeValue<i8>(stream, data.m_accumulateResource.m_resourceType);
        writeValue<i32>(stream, data.m_accumulateResource.m_quantity);
        break;
    case eVCUpgradeTown:
        stream << data.m_upgradeTown.m_townLoc;
        writeValue<i8>(stream, data.m_upgradeTown.m_hallLevel);
        writeValue<i8>(stream, data.m_upgradeTown.m_castleLevel);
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
        writeValue<u8>(stream, data.m_transportArtifact.m_artifact);
        stream << data.m_transportArtifact.m_townLoc;
        break;
    }
}

TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc)
{
    stream << static_cast<u8>(loc.m_x);
    stream << static_cast<u8>(loc.m_y);
    stream << static_cast<u8>(loc.m_layer);
    return stream;
}

void TGameMapHeader::_writeLossCondition(const TLossConditionData& data, TRawOStream& stream,
                                                EGameVersion version)
{
    stream << static_cast<i8>(data.m_type);
    switch (data.m_type) {
    case eLCLoseTown:
        stream << data.m_loseTown.m_townLoc;
        break;
    case eLCLoseHero:
        stream << data.m_loseHero.m_heroLoc;
        break;
    case eLCTimeExpires:
        stream << static_cast<i16>(data.m_timeExpires.m_numDays);
        break;
    }
}

// A scalar the file keeps narrower than the header's field: read in the
// file's width and stored into the field.
inline void readChar(TRawIStream& stream, bool& value)
{
    value = readValue<i8>(stream) != 0;
}

inline void readChar(TRawIStream& stream, i32& value)
{
    value = readValue<i8>(stream);
}

inline void readChar(TRawIStream& stream, u32& value)
{
    value = readValue<i8>(stream);
}

inline void readByte(TRawIStream& stream, i32& value)
{
    value = readValue<u8>(stream);
}

inline void readByte(TRawIStream& stream, u32& value)
{
    value = readValue<u8>(stream);
}

inline void readLong(TRawIStream& stream, u32& value)
{
    value = readValue<i32>(stream);
}

// The header as a map file of the format version has it; older formats
// lack fields, which take their defaults.
TGameMapHeader::TGameMapHeader(TRawIStream& stream, i32 version)
{
    if (version >= MAP_FORMAT_PLAYABLE_FLAG) {
        readChar(stream, m_bPlayable);
    } else {
        m_bPlayable = true;
    }
    readLong(stream, m_dimension);
    readChar(stream, m_bTwoLayer);
    stream >> m_name >> m_desc;
    readChar(stream, m_difficulty);
    if (version >= MAP_FORMAT_HERO_LEVEL_LIMIT) {
        readByte(stream, m_maxHeroLevel);
    } else {
        m_maxHeroLevel = MAP_NO_HERO_LEVEL_LIMIT;
    }
    for (u32 player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        readChar(stream, slot.m_bHumanPlayable);
        readChar(stream, slot.m_bComputerPlayable);
        slot.m_behaviorType = TPlayerInfo::TBehaviorType(readValue<i8>(stream));
        if (version >= MAP_FORMAT_PLAYER_MASKS) {
            if (version >= MAP_FORMAT_CUSTOM_TOWN_TYPES) {
                readChar(stream, slot.m_bCustomTownTypes);
            }
            if (version >= MAP_FORMAT_EXPANDED_MASKS) {
                readBitset(&stream, slot.m_townTypes);
            } else {
                std::bitset<kNumRoETownTypes> townTypes;
                readBitset(&stream, townTypes);
                std::copy(TBitsetIterator<kNumRoETownTypes>(townTypes, 0),
                          TBitsetIterator<kNumRoETownTypes>(townTypes, kNumRoETownTypes),
                          TBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0));
            }
            readChar(stream, slot.m_bRandomTown);
        }
        if (version >= MAP_FORMAT_MAIN_TOWN) {
            readChar(stream, slot.m_bHasMainTown);
            if (slot.m_bHasMainTown) {
                if (version >= MAP_FORMAT_MAIN_TOWN_HERO) {
                    readChar(stream, slot.m_bGenerateHero);
                    readChar(stream, slot.m_mainTownType);
                } else {
                    slot.m_mainTownType = eTownNeutral;
                    slot.m_bGenerateHero = true;
                }
                stream >> slot.m_mainTownLoc;
            } else {
                slot.m_bGenerateHero = false;
            }
        }
        if (version >= MAP_FORMAT_STARTING_HERO) {
            readChar(stream, slot.m_bRandomHero);
            readByte(stream, slot.m_heroID);
            if (static_cast<u8>(slot.m_heroID) != HERO_ID_NONE_BYTE) {
                readByte(stream, slot.m_heroPortrait);
                stream >> slot.m_heroName;
            }
        }
        if (version >= MAP_FORMAT_HERO_PLACEHOLDERS) {
            readChar(stream, slot.m_numPlaceholders);
        } else {
            slot.m_numPlaceholders = 0;
        }
        if (version >= MAP_FORMAT_PLAYER_HERO_LISTS) {
            u32 numHeroes = readValue<i32>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (u32 i = 0; i < numHeroes; i++) {
                readByte(stream, slot.m_heroes[i].m_heroID);
                stream >> slot.m_heroes[i].m_name;
            }
        }
    }
    if (version < MAP_FORMAT_MAIN_TOWN) {
        i8 legacyHeaderByte;
        stream >> legacyHeaderByte;
    }
    _readVictoryCondition(m_vcData, stream, version);
    _readLossCondition(m_lcData, stream, version);
    readChar(stream, m_numTeams);
    if (m_numTeams > 0) {
        for (u32 player = 0; player < kNumPlayers; player++) {
            readChar(stream, m_aTeam[player]);
        }
    } else {
        std::fill_n(m_aTeam, static_cast<u32>(kNumPlayers), 0);
    }
    if (version >= MAP_FORMAT_EXPANDED_MASKS) {
        readBitset(&stream, m_availableHeroes);
    } else if (version >= MAP_FORMAT_PLAYER_MASKS) {
        std::bitset<kNumRoEHeroes> availableHeroes;
        readBitset(&stream, availableHeroes);
        std::copy(TBitsetIterator<kNumRoEHeroes>(availableHeroes, 0), TBitsetIterator<kNumRoEHeroes>(availableHeroes, kNumRoEHeroes),
                  TBitsetIterator<kNumHeroes>(m_availableHeroes, 0));
    }
    if (version >= MAP_FORMAT_HERO_PLACEHOLDERS) {
        u32 numPlaceholderHeroes = readValue<i32>(stream);
        m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
        for (u32 i = 0; i < numPlaceholderHeroes; i++) {
            THeroID heroID = THeroID(readValue<u8>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= MAP_FORMAT_CUSTOM_HEROES) {
        u32 numCustomHeroes = readValue<u8>(stream);
        for (u32 i = 0; i < numCustomHeroes; i++) {
            std::string name;
            TPlayerMask availability;
            i32 heroID = readValue<u8>(stream);
            i32 portraitID = readValue<u8>(stream);
            if (portraitID == 0xff)
                portraitID = -1;
            stream >> name;
            if (version >= MAP_FORMAT_HERO_AVAILABILITY)
                readBitset(&stream, availability);
            else
                availability = ~TPlayerMask();
            TCustomHero customHero(portraitID, name, availability);
            m_customHeroes.insert(std::map<i32, TCustomHero>::value_type(heroID, customHero));
        }
    }
}

// The header in the edition's format.
void TGameMapHeader::write(TRawOStream& stream, EGameVersion version) const
{
    writeValue<i8>(stream, m_bPlayable);
    writeValue<i32>(stream, m_dimension);
    writeValue<i8>(stream, m_bTwoLayer);
    stream << m_name << m_desc;
    writeValue<i8>(stream, m_difficulty);
    if (version >= GAME_VERSION_AB)
        writeValue<u8>(stream, m_maxHeroLevel);
    for (u32 player = 0; player < kNumPlayers; player++) {
        const TPlayerSlot& slot = m_aPlayer[player];
        writeValue<i8>(stream, slot.m_bHumanPlayable);
        writeValue<i8>(stream, slot.m_bComputerPlayable);
        writeValue<i8>(stream, slot.m_behaviorType);
        if (version >= GAME_VERSION_SOD)
            writeValue<i8>(stream, slot.m_bCustomTownTypes);
        if (version >= GAME_VERSION_AB) {
            writeBitset(&stream, slot.m_townTypes);
        } else {
            std::bitset<kNumRoETownTypes> townTypes;
            std::copy(TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0),
                      TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0) + kNumRoETownTypes,
                      TBitsetIterator<kNumRoETownTypes>(townTypes, 0));
            writeBitset(&stream, townTypes);
        }
        writeValue<i8>(stream, slot.m_bRandomTown);
        if (version >= GAME_VERSION_AB) {
            writeValue<i8>(stream, slot.m_bHasMainTown);
            if (slot.m_bHasMainTown) {
                writeValue<i8>(stream, slot.m_bGenerateHero);
                writeValue<i8>(stream, slot.m_mainTownType);
                stream << slot.m_mainTownLoc;
            }
        } else {
            writeValue<i8>(stream, slot.m_bHasMainTown);
            if (slot.m_bHasMainTown)
                stream << slot.m_mainTownLoc;
        }
        writeValue<i8>(stream, slot.m_bRandomHero);
        writeValue<u8>(stream, slot.m_heroID);
        if (static_cast<u8>(slot.m_heroID) != HERO_ID_NONE_BYTE) {
            writeValue<i8>(stream, slot.m_heroPortrait);
            stream << slot.m_heroName;
        }
        if (version >= GAME_VERSION_AB) {
            writeValue<i8>(stream, slot.m_numPlaceholders);
            std::vector<THeroIdentity>::size_type numHeroes = slot.m_heroes.size();
            writeValue<i32>(stream, numHeroes);
            for (std::vector<THeroIdentity>::const_iterator pHero = slot.m_heroes.begin();
                 pHero != slot.m_heroes.end(); ++pHero) {
                writeValue<u8>(stream, pHero->m_heroID);
                stream << pHero->m_name;
            }
        }
    }
    _writeVictoryCondition(m_vcData, stream, version);
    _writeLossCondition(m_lcData, stream, version);
    writeValue<i8>(stream, m_numTeams);
    if (m_numTeams > 0) {
        for (u32 player = 0; player < kNumPlayers; player++)
            writeValue<i8>(stream, m_aTeam[player]);
    }
    if (version >= GAME_VERSION_AB) {
        writeBitset(&stream, m_availableHeroes);
    } else {
        std::bitset<kNumRoEHeroes> availableHeroes;
        std::copy(TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 0),
                  TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 0) + kNumRoEHeroes, TBitsetIterator<kNumRoEHeroes>(availableHeroes, 0));
        writeBitset(&stream, availableHeroes);
    }
    if (version >= GAME_VERSION_AB) {
        std::vector<THeroID>::size_type numPlaceholderHeroes = m_placeholderHeroIDs.size();
        writeValue<i32>(stream, numPlaceholderHeroes);
        for (std::vector<THeroID>::const_iterator pHeroID = m_placeholderHeroIDs.begin();
             pHeroID != m_placeholderHeroIDs.end(); ++pHeroID)
            writeValue<u8>(stream, *pHeroID);
    }
    if (version >= GAME_VERSION_SOD) {
        writeValue<u8>(stream, m_customHeroes.size());
        for (std::map<i32, TCustomHero>::const_iterator pHero = m_customHeroes.begin(); pHero != m_customHeroes.end();
             ++pHero) {
            writeValue<u8>(stream, pHero->first);
            writeValue<u8>(stream, pHero->second.m_portrait);
            stream << pHero->second.m_name;
            writeBitset(&stream, pHero->second.m_availability);
        }
    }
}
