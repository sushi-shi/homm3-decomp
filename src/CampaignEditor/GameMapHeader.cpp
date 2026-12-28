// The campaign editor's reader of a map file's header, through which the
// scenario map's constructor reads each map. The map editor has its own
// copy (src/Editor/GameMapHeader.cpp); this one reads its bit sets through
// the campaign editor's RawStream.h.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <algorithm>

#include "mapformat.h"
#include "CampaignEditor/BitsetIterator.h"
#include "CampaignEditor/RawStream.h"
#include "conditiontype.h"
#include "CampaignEditor/GameMapHeader.h"

// A location: three bytes, x 0xff for none.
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

// The condition's kind, its two flags and the kind's own data. Files before
// format 21 store the artifact in one byte, and before format 20 the
// creature in one byte.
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
                data.m_accumulateCreature.m_creatureType = TCreatureType(readValue<u8>(stream));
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

// The header as the map file has it. Older formats lack fields, which take
// their defaults; the numbers are the format versions that added them
// (14 is Restoration of Erathia's, 21 Armageddon's Blade's, 28 The Shadow
// of Death's).
//
//     byte    playable                              10 on
//     long    dimension
//     byte    two layers
//     string  name, description
//     byte    difficulty
//     byte    maximum hero level                    20 on
//     then for each of the eight players:
//       byte  human playable, computer playable, behaviour
//       byte  custom town types                     26 on
//       bits  town types (one byte before 16)        8 on
//       byte  random town                            8 on
//       byte  has main town                          9 on
//         byte  generate hero, town type            17 on  } with a
//         loc   main town                                  } main town
//       byte  random hero, hero id                  13 on
//         byte  portrait, string name                      unless id 0xff
//       byte  placeholder count                     17 on
//       long  hero count, then id byte and name     18 on
//     byte    unused                                before 9
//     victory condition, loss condition
//     byte    team count, then a team byte per player when there are teams
//     bits    available heroes (RoE's before 16)     8 on
//     long    placeholder count, then hero id bytes 17 on
//     byte    custom hero count                     25 on
//       byte  id, byte portrait, string name, then
//       bits  who may hire it (all before 26)
TGameMapHeader::TGameMapHeader(TRawIStream& stream, i32 version)
{
    u32 player;
    u32 i;
    if (version >= MAP_FORMAT_PLAYABLE_FLAG)
        readChar(stream, m_bPlayable);
    else
        m_bPlayable = true;
    readLong(stream, m_dimension);
    readChar(stream, m_bTwoLayer);
    stream >> m_name >> m_desc;
    readChar(stream, m_difficulty);
    if (version >= MAP_FORMAT_HERO_LEVEL_LIMIT)
        readByte(stream, m_maxHeroLevel);
    else
        m_maxHeroLevel = 0;
    for (player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        readChar(stream, slot.m_bHumanPlayable);
        readChar(stream, slot.m_bComputerPlayable);
        slot.m_behaviorType = readValue<i8>(stream);
        if (version >= MAP_FORMAT_PLAYER_MASKS) {
            if (version >= MAP_FORMAT_CUSTOM_TOWN_TYPES)
                readChar(stream, slot.m_bCustomTownTypes);
            if (version >= MAP_FORMAT_EXPANDED_MASKS)
                readBitset(stream, &slot.m_townTypes);
            else {
                std::bitset<kNumRoETownTypes> townTypes;
                readBitset(stream, &townTypes);
                std::copy(bitset_iterator<kNumRoETownTypes>(townTypes),
                          bitset_iterator<kNumRoETownTypes>(townTypes, kNumRoETownTypes),
                          bitset_iterator<kNumTownTypes>(slot.m_townTypes));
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
                    slot.m_bGenerateHero = true;
                    slot.m_mainTownType = eTownNeutral;
                }
                stream >> slot.m_mainTownLoc;
            } else
                slot.m_bGenerateHero = false;
        }
        if (version >= MAP_FORMAT_STARTING_HERO) {
            readChar(stream, slot.m_bRandomHero);
            readByte(stream, slot.m_heroID);
            if (static_cast<u8>(slot.m_heroID) != HERO_ID_NONE_BYTE) {
                readByte(stream, slot.m_heroPortrait);
                stream >> slot.m_heroName;
            }
        }
        if (version >= MAP_FORMAT_HERO_PLACEHOLDERS)
            readChar(stream, slot.m_numPlaceholders);
        else
            slot.m_numPlaceholders = 0;
        if (version >= MAP_FORMAT_PLAYER_HERO_LISTS) {
            u32 numHeroes = readValue<u32>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (i = 0; i < numHeroes; i++) {
                readByte(stream, slot.m_heroes[i].m_heroID);
                stream >> slot.m_heroes[i].m_name;
            }
        }
    }
    if (version < MAP_FORMAT_MAIN_TOWN) {
        char legacyHeaderByte;
        stream.read(&legacyHeaderByte, sizeof(legacyHeaderByte));
    }
    _readVictoryCondition(m_vcData, stream, version);
    _readLossCondition(m_lcData, stream, version);
    readChar(stream, m_numTeams);
    if (m_numTeams > 0)
        for (player = 0; player < kNumPlayers; player++)
            readChar(stream, m_aTeam[player]);
    else
        std::fill_n(m_aTeam, static_cast<u32>(kNumPlayers), 0);
    if (version >= MAP_FORMAT_EXPANDED_MASKS)
        readBitset(stream, &m_availableHeroes);
    else if (version >= MAP_FORMAT_PLAYER_MASKS) {
        std::bitset<kNumRoEHeroes> availableHeroes;
        readBitset(stream, &availableHeroes);
        std::copy(bitset_iterator<kNumRoEHeroes>(availableHeroes), bitset_iterator<kNumRoEHeroes>(availableHeroes, kNumRoEHeroes),
                  bitset_iterator<kNumHeroes>(m_availableHeroes));
    }
    if (version >= MAP_FORMAT_HERO_PLACEHOLDERS) {
        u32 numPlaceholderHeroes = readValue<u32>(stream);
        m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
        for (; numPlaceholderHeroes > 0; numPlaceholderHeroes--) {
            THeroID heroID = THeroID(readValue<u8>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= MAP_FORMAT_CUSTOM_HEROES) {
        u32 numCustomHeroes = readValue<u8>(stream);
        for (; numCustomHeroes > 0; numCustomHeroes--) {
            std::string name;
            TPlayerMask availability;
            i32 heroID = readValue<u8>(stream);
            i32 portraitID = readValue<u8>(stream);
            if (portraitID == 0xff)
                portraitID = -1;
            stream >> name;
            if (version >= MAP_FORMAT_HERO_AVAILABILITY)
                readBitset(stream, &availability);
            else
                availability = ~TPlayerMask();
            m_customHeroes.insert(std::map<i32, TCustomHero>::value_type(
                heroID, TCustomHero(portraitID, name, availability)));
        }
    }
}
