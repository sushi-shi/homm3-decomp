// GameMapHeader.cpp - the map editor's map header reader and writer
// (h3maped 0x43acf0..0x43c117, between GameMap.cpp and GameMapMask.cpp; the
// campaign editor has a reader of its own,
// src/campaign_editor/GameMapHeader.cpp).
//
// A separate object: retail's GameMap.cpp ends with its guards (the four-block
// function at 0x4390f0) and its deferred template instances (..0x43acf0);
// these functions follow in source order, then their own template instances
// (0x43bab6..), and a std::ctype<wchar_t>::id guard of their own closes the
// object at 0x43c117. The object runs no terrain.h masks.
#include "editor/stdafx.h"
#include "editor/common.h"

#include <algorithm>
#include <map>
#include <vector>

#include "va.h"
#include "artifact.h"
#include "herotraits.h"
#include "editor/BitsetIterator.h"
#include "const_bitset_iterator.h"
#include "editor/GameMapHeader.h"
#include "editor/RawStream.h"
#include "editor/RawStreamWriteValue.h"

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

// Retail reuses the version argument slot for both quantity temporaries.
// Named/cast scalar forms and a shared quantity put the creature quantity in
// the data slot (99.97%); writing the creature quantity and both resource
// values through writeValue gives retail's slot (no smaller subset does),
// and the other writes and the case braces are byte-inert either way.
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-03): writeValue<T> has no
// native evidence in h3maped (it was recovered from h3ccmped's writers; the
// map editor's QuestLocation.cpp also uses it). Every scalar write here goes
// through it for consistency; the alternative is the cast/named-local
// spelling (99.97%), whose only residue is that one slot.
VA(0x0043af11, 0x15f)
void TGameMapHeader::_writeVictoryCondition(const TVictoryConditionData& data, TRawOStream& stream,
                                                   EGameVersion version)
{
    writeValue<signed char>(stream, data.m_type);
    if (data.m_type == eVCNone)
        return;
    writeValue<signed char>(stream, data.m_bAllowNormalVictory);
    writeValue<signed char>(stream, data.m_bAppliesToComputer);
    switch (data.m_type) {
    case eVCAquireArtifact:
        if (version >= GAME_VERSION_AB) {
            writeValue<short>(stream, data.m_aquireArtifact.m_artifact);
        } else {
            writeValue<signed char>(stream, data.m_aquireArtifact.m_artifact);
        }
        break;
    case eVCAccumulateCreature:
        if (version >= GAME_VERSION_AB) {
            writeValue<short>(stream, data.m_accumulateCreature.m_creatureType);
        } else {
            writeValue<unsigned char>(stream, data.m_accumulateCreature.m_creatureType);
        }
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

// The scalars come through readValue, as in the campaign editor's
// Complete-era copy of this reader (h3ccmped GameMapHeader.cpp), which also
// fills a missing availability with ~TPlayerMask() and reads the placeholder
// and custom-hero IDs into ints; Loki's reads into byte locals (Loki
// GameMap.cpp 1077-1121) are RoE-era. Retail shares the extraction slots
// across the reads as the value-returning reads do. Both container counts
// are read as long before their unsigned size domain (readValue<unsigned
// int> as in the twin scores lower). The first hero ID is stored, then
// compared as a byte through its field, as the writer tests it (the twin's
// byte local compares its stack slot). Keep the identity reference before
// its ID read: dropping it, or reading the name through it as the twin does,
// scores lower. Complete each custom-hero record before its map insertion
// (the twin's inline temporary scores lower). Residual: retail keeps the
// identity loop's vector base across extraction and applies the index
// afterward (h3ccmped's retail loop does the same with registers to spare).
// Reference, pointer, iterator and field-reference spellings, int or long
// counts and resize's default argument all compile alike; without the
// reference the base is loaded after the read.
VA(0x0043b0ff, 0x5c4)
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
                THeroIdentity& identity = slot.m_heroes[i];
                identity.m_heroID = readValue<unsigned char>(stream);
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

// Loki writes the header's scalars as casts straight into the stream
// (Loki GameMap.cpp 2373-2378) and its counts as cast size() calls (Loki
// RawStream.h writeContainer). Residual: the narrowing-copy iterator homes,
// and retail expands the custom-hero map's begin()/end() where the direct
// writes leave them out of line; value-taking scalar writers recover that
// expansion but have no native evidence. Probe (2026-12-03, not adopted: a
// partial gain through a lever): every scalar write as
// writeValue<T>(stream, x) (include/editor/RawStreamWriteValue.h) gives
// 96.88%; with the two counts also named size_type locals passed to
// writeValue<long>, 98.42% (the October form). Each writeValue site is free
// to the root where each vetoed operator<< charges 71, which leaves the
// budget for the map's begin()/end(). Return to it if native evidence for a
// value-taking write helper turns up. At 98.42% the residue is retail's
// store of the copy's target iterator position to the frame (frame 0x28 vs
// 0x2c); TBitsetIterator const-constructor sources give 98.40%.
VA(0x0043b6c8, 0x3ee)
void TGameMapHeader::write(TRawOStream& stream, EGameVersion version) const
{
    stream << static_cast<signed char>(m_bPlayable);
    stream << static_cast<long>(m_dimension);
    stream << static_cast<signed char>(m_bTwoLayer);
    stream << m_name << m_desc;
    stream << static_cast<signed char>(m_difficulty);
    if (version >= GAME_VERSION_AB)
        stream << static_cast<unsigned char>(m_maxHeroLevel);
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        const TPlayerSlot& slot = m_aPlayer[player];
        stream << static_cast<signed char>(slot.m_bHumanPlayable);
        stream << static_cast<signed char>(slot.m_bComputerPlayable);
        stream << static_cast<signed char>(slot.m_behaviorType);
        if (version >= GAME_VERSION_SOD)
            stream << static_cast<signed char>(slot.m_bCustomTownTypes);
        if (version >= GAME_VERSION_AB) {
            writeBitset(stream, slot.m_townTypes);
        } else {
            std::bitset<8> townTypes;
            std::copy(TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0),
                      TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 8), TBitsetIterator<8>(townTypes, 0));
            writeBitset(stream, townTypes);
        }
        stream << static_cast<signed char>(slot.m_bRandomTown);
        if (version >= GAME_VERSION_AB) {
            stream << static_cast<signed char>(slot.m_bHasMainTown);
            if (slot.m_bHasMainTown) {
                stream << static_cast<signed char>(slot.m_bGenerateHero);
                stream << static_cast<signed char>(slot.m_mainTownType);
                stream << slot.m_mainTownLoc;
            }
        } else {
            stream << static_cast<signed char>(slot.m_bHasMainTown);
            if (slot.m_bHasMainTown)
                stream << slot.m_mainTownLoc;
        }
        stream << static_cast<signed char>(slot.m_bRandomHero);
        stream << static_cast<unsigned char>(slot.m_heroID);
        if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {
            stream << static_cast<signed char>(slot.m_heroPortrait);
            stream << slot.m_heroName;
        }
        if (version >= GAME_VERSION_AB) {
            stream << static_cast<signed char>(slot.m_numPlaceholders);
            stream << static_cast<long>(slot.m_heroes.size());
            for (std::vector<THeroIdentity>::const_iterator pHero = slot.m_heroes.begin();
                 pHero != slot.m_heroes.end(); ++pHero) {
                stream << static_cast<unsigned char>(pHero->m_heroID);
                stream << pHero->m_name;
            }
        }
    }
    _writeVictoryCondition(m_vcData, stream, version);
    _writeLossCondition(m_lcData, stream, version);
    stream << static_cast<signed char>(m_numTeams);
    if (m_numTeams > 0) {
        for (unsigned int player = 0; player < kNumPlayers; player++)
            stream << static_cast<signed char>(m_aTeam[player]);
    }
    if (version >= GAME_VERSION_AB) {
        writeBitset(stream, m_availableHeroes);
    } else {
        std::bitset<kNumRoEHeroes> availableHeroes;
        std::copy(TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 0),
                  TConstBitsetIterator<kNumHeroes>(m_availableHeroes, kNumRoEHeroes), TBitsetIterator<kNumRoEHeroes>(availableHeroes, 0));
        writeBitset(stream, availableHeroes);
    }
    if (version >= GAME_VERSION_AB) {
        stream << static_cast<long>(m_placeholderHeroIDs.size());
        for (std::vector<THeroID>::const_iterator pHeroID = m_placeholderHeroIDs.begin();
             pHeroID != m_placeholderHeroIDs.end(); ++pHeroID)
            stream << static_cast<unsigned char>(*pHeroID);
    }
    if (version >= GAME_VERSION_SOD) {
        stream << static_cast<unsigned char>(m_customHeroes.size());
        for (std::map<int, TCustomHero>::const_iterator pHero = m_customHeroes.begin(); pHero != m_customHeroes.end();
             ++pHero) {
            stream << static_cast<unsigned char>(pHero->first);
            stream << static_cast<unsigned char>(pHero->second.m_portrait);
            stream << pHero->second.m_name;
            writeBitset(stream, pHero->second.m_availability);
        }
    }
}
