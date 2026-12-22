// The campaign editor's reader of a map file's header, through which the
// scenario map's constructor reads each map. The map editor has its own
// copy (src/Editor/GameMapHeader.cpp); this one reads its bit sets through
// the campaign editor's RawStream.h.
//
// Evidence: h3ccmped 0x422640..0x424e30, between Error.cpp and
// GameResource.cpp; the file name is inferred. The legacy header byte is
// read through TRawIStream::read.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <algorithm>

#include "va.h"
#include "mapformat.h"
#include "CampaignEditor/BitsetIterator.h"
#include "CampaignEditor/RawStream.h"
#include "conditiontype.h"
#include "CampaignEditor/GameMapHeader.h"

// A location: three bytes, x 0xff for none.
VA(0x00422670, 0xd3)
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

// The condition's kind, its two flags and the kind's own data. Files before
// format 21 store the artifact in one byte, and before format 20 the
// creature in one byte.
//
// Evidence: Each branch's scalar-read slot is reused for its quantity or
// next town level; value reads through the common helper keep those short
// lifetimes.
VA(0x00422750, 0x378)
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
        if (version >= MAP_FORMAT_ARMAGEDDONS_BLADE) {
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
            if (version >= MAP_FORMAT_WIDE_CREATURE_IDS) {
                short creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
            } else {
                data.m_accumulateCreature.m_creatureType = TCreatureType(readValue<unsigned char>(stream));
                if (static_cast<unsigned char>(data.m_accumulateCreature.m_creatureType) == CREATURE_ID_NONE_BYTE)
                    data.m_accumulateCreature.m_creatureType = eCreatureNone;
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

// Evidence: The type read's temporary ends before the switch, and its slot
// is reused for the signed-short day count.
VA(0x00422ad0, 0x98)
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

// A scalar the file keeps narrower than the header's field: read in the
// file's width and stored into the field.
//
// Evidence: The names are inferred. The hero roster shows the reference:
// the identity vector's base is loaded before the ID read and indexed after
// it (0x423267, 0x42327f), then loaded again for the name (0x423282). An
// assignment from readValue loads the base after the read, and one bound
// identity reference serves the name without a second load. The map
// editor's reader has the same sequence (h3maped 0x43b42e).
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
//
// Evidence: Every scalar read is called out of line and the strings, bit
// sets and containers are expanded; which of their members is expanded is
// the inline budget's, and 1397..1419 tuples make every decision as the
// editor does (this body costs 1419). The name's and the description's
// reads call string::end() (0x422ca2, 0x422d46) where the three later
// strings expand it, the older editions' town-type readBitset calls the
// bit set's subscript (0x422fa3), and the custom heroes' availability
// (0x423786) still expands it. The main town's location is read once,
// after the version branch; C2 copies that call into both arms (0x422f58,
// 0x42304e). The first hero's ID is stored, then compared as a byte through
// its field (0x423089), as the map editor's reader does. Every field read
// goes through the by-reference readers above, the two counted loops whose
// index is unused count down (0x42351a, 0x423890), single statements go
// unbraced and the two indices are declared ahead of their loops, as
// readBitset's is; braces and for-scope indices cost 41 tuples more.
// Ternary defaults merge two stores, and the map editor's
// `stream >> legacyHeaderByte` is a call where read() expands (0x423359).
//
// FLAGGED FOR CLEANUP (accepted for 100%): the player and index counters
// are declared at the top and the team branch leaves its loop and fill
// unbraced only for that budget; the map editor's copy of this reader
// braces both arms and declares its indices in the for statements.
VA(0x00422b70, 0xd4a)
TGameMapHeader::TGameMapHeader(TRawIStream& stream, int version)
{
    unsigned int player;
    unsigned int i;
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
        slot.m_behaviorType = readValue<signed char>(stream);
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
            if (static_cast<unsigned char>(slot.m_heroID) != HERO_ID_NONE_BYTE) {
                readByte(stream, slot.m_heroPortrait);
                stream >> slot.m_heroName;
            }
        }
        if (version >= MAP_FORMAT_HERO_PLACEHOLDERS)
            readChar(stream, slot.m_numPlaceholders);
        else
            slot.m_numPlaceholders = 0;
        if (version >= MAP_FORMAT_PLAYER_HERO_LISTS) {
            unsigned int numHeroes = readValue<unsigned int>(stream);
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
        std::fill_n(m_aTeam, static_cast<unsigned int>(kNumPlayers), 0);
    if (version >= MAP_FORMAT_EXPANDED_MASKS)
        readBitset(stream, &m_availableHeroes);
    else if (version >= MAP_FORMAT_PLAYER_MASKS) {
        std::bitset<kNumRoEHeroes> availableHeroes;
        readBitset(stream, &availableHeroes);
        std::copy(bitset_iterator<kNumRoEHeroes>(availableHeroes), bitset_iterator<kNumRoEHeroes>(availableHeroes, kNumRoEHeroes),
                  bitset_iterator<kNumHeroes>(m_availableHeroes));
    }
    if (version >= MAP_FORMAT_HERO_PLACEHOLDERS) {
        unsigned int numPlaceholderHeroes = readValue<unsigned int>(stream);
        m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
        for (; numPlaceholderHeroes > 0; numPlaceholderHeroes--) {
            THeroID heroID = THeroID(readValue<unsigned char>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= MAP_FORMAT_CUSTOM_HEROES) {
        unsigned int numCustomHeroes = readValue<unsigned char>(stream);
        for (; numCustomHeroes > 0; numCustomHeroes--) {
            std::string name;
            TPlayerMask availability;
            int heroID = readValue<unsigned char>(stream);
            int portraitID = readValue<unsigned char>(stream);
            if (portraitID == 0xff)
                portraitID = -1;
            stream >> name;
            if (version >= MAP_FORMAT_HERO_AVAILABILITY)
                readBitset(stream, &availability);
            else
                availability = ~TPlayerMask();
            m_customHeroes.insert(std::map<int, TCustomHero>::value_type(
                heroID, TCustomHero(portraitID, name, availability)));
        }
    }
}

// Evidence: reserve checks this four-byte-element capacity. All 19 bytes
// agree, with no relocation operands; the rest of the COMDAT is padding.
VA_COMPGEN(0x00423e40, 0x13, VECTOR_CAPACITY, THeroID)

// Evidence: The placeholder-hero push_back keeps the single-element insert,
// which returns its THeroID iterator, takes two arguments and calls
// _Construct<THeroID>.
VA_COMPGEN(0x00423e60, 0x19c, VECTOR_INSERT_SINGLE, THeroID)

// Evidence: Its fill branch calls this THeroID construction loop, with a
// four-byte stride, a placement-new null guard and three stack arguments.
VA_COMPGEN(0x00424580, 0x25, VECTOR_UFILL, THeroID)
