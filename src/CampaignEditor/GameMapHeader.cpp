// GameMapHeader.cpp - the campaign editor's map header reader (h3ccmped
// 0x422640..0x424e30, between Error.cpp and GameResource.cpp; file name
// inferred). The scenario map's constructor reads each map's header through
// it. The map editor has its own copy (src/Editor/GameMapHeader.cpp); this
// one reads its bit sets through the campaign editor's RawStream.h and its
// legacy header byte through TRawIStream::read.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <algorithm>

#include "va.h"
#include "bitset_iterator.h"
#include "CampaignEditor/RawStream.h"
#include "conditiontype.h"
#include "Editor/GameMapHeader.h"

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

// Retail reuses each branch's scalar-read slot for its quantity or next town
// level; value reads preserve those short lifetimes through the common helper.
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
                data.m_accumulateCreature.m_creatureType = TCreatureType(readValue<unsigned char>(stream));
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

// The type read's temporary ends before the switch; retail reuses its slot
// for the signed-short day count.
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
// file's width through readValue, stored through a reference to the field.
// The reference is what retail's hero roster shows: the identity vector's
// base is loaded before the ID read and indexed after it (0x423267,
// 0x42327f), then loaded again for the name (0x423282). The field's address
// is the call's argument, so its base is evaluated first; an assignment
// from readValue loads the base after the read, and one bound identity
// reference serves the name without a second load. The map editor's reader
// has the same sequence (h3maped 0x43b42e). Names inferred.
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

// The header as the map file has it. Retail calls every scalar read out of
// line and expands the strings, bit sets and containers; which of their
// members it expands is the inline budget's, and the budget is the body's
// own cost: 1397..1419 tuples make retail's every decision (inline replay
// over the traced sites; this body costs 1419). Three decisions bound it.
// The name's and the description's reads call string::end() (0x422ca2,
// 0x422d46) where the three later strings expand it; the older editions'
// town-type readBitset calls the bit set's subscript (0x422fa3) where the
// four other bit sets expand it; the last of them, the custom heroes'
// availability (0x423786), still has to. Measured (2026-12-07, lane FG):
// - The main town's location is read once, after the version branch. C2
//   copies that call into both arms (0x422f58, 0x42304e) and gives both
//   copies' argument one scratch register (EDX); a read written in each arm
//   is two requests, and from the second arm on every scratch register is
//   one rotation step off.
// - The first hero's ID is stored, then compared as a byte through its
//   field (and eax, 0xff; cmp al, -1; mov [edi+0x24], eax at 0x423089), as
//   the map editor's reader does. A byte local compared directly keeps the
//   value in a second register.
// - Every field read goes through the by-reference readers above. Besides
//   the roster's load order, a call costs 12 or 13 tuples where the
//   assignment from readValue costs 13 (a number) or 15 (a flag, with its
//   != 0): the body costs 1429 with the readers and indexed loops.
// - The two counted loops whose index is not used count their count down
//   (5 tuples less each than an index compared with it; retail counts down
//   either way, 0x42351a and 0x423890). `while (count-- > 0)` keeps a copy
//   of the count (lea edi, [ebx]; mov ecx, eax; dec eax; inc eax).
// - Single statements go unbraced and the two indices are declared once
//   ahead of their loops, as readBitset's is (RawStream.h): braces and
//   for-scope indices cost 41 tuples more with no instruction changed.
// Refuted: ternary defaults (one merged store where retail stores in each
// arm, 0x422c60 and 0x422c64); the roster's ID and name in one chained
// expression through a hero-ID operator>> (other roster code); a
// two-parameter readValue<T>(stream, field) template (VC6 gives the
// instances that differ only in T one name and one body); the map editor's
// `stream >> legacyHeaderByte` (a call: operator>> is free but its _read
// is not, where read() is charged at the root and expands, 0x423359).
VA(0x00422b70, 0xd4a)
TGameMapHeader::TGameMapHeader(TRawIStream& stream, int version)
{
    unsigned int player;
    unsigned int i;
    if (version >= 10)
        readChar(stream, m_bPlayable);
    else
        m_bPlayable = true;
    readLong(stream, m_dimension);
    readChar(stream, m_bTwoLayer);
    stream >> m_name >> m_desc;
    readChar(stream, m_difficulty);
    if (version >= 20)
        readByte(stream, m_maxHeroLevel);
    else
        m_maxHeroLevel = 0;
    for (player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        readChar(stream, slot.m_bHumanPlayable);
        readChar(stream, slot.m_bComputerPlayable);
        slot.m_behaviorType = TPlayerInfo::TBehaviorType(readValue<signed char>(stream));
        if (version >= 8) {
            if (version >= 26)
                readChar(stream, slot.m_bCustomTownTypes);
            if (version >= 16)
                readBitset(stream, &slot.m_townTypes);
            else {
                std::bitset<8> townTypes;
                readBitset(stream, &townTypes);
                std::copy(bitset_iterator<8>(townTypes), bitset_iterator<8>(townTypes, 8),
                          bitset_iterator<kNumTownTypes>(slot.m_townTypes));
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
                    slot.m_bGenerateHero = true;
                    slot.m_mainTownType = -1;
                }
                stream >> slot.m_mainTownLoc;
            } else
                slot.m_bGenerateHero = false;
        }
        if (version >= 13) {
            readChar(stream, slot.m_bRandomHero);
            readByte(stream, slot.m_heroID);
            if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {
                readByte(stream, slot.m_heroPortrait);
                stream >> slot.m_heroName;
            }
        }
        if (version >= 17)
            readChar(stream, slot.m_numPlaceholders);
        else
            slot.m_numPlaceholders = 0;
        if (version >= 18) {
            unsigned int numHeroes = readValue<unsigned int>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (i = 0; i < numHeroes; i++) {
                readByte(stream, slot.m_heroes[i].m_heroID);
                stream >> slot.m_heroes[i].m_name;
            }
        }
    }
    if (version < 9) {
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
    if (version >= 16)
        readBitset(stream, &m_availableHeroes);
    else if (version >= 8) {
        std::bitset<kNumRoEHeroes> availableHeroes;
        readBitset(stream, &availableHeroes);
        std::copy(bitset_iterator<kNumRoEHeroes>(availableHeroes), bitset_iterator<kNumRoEHeroes>(availableHeroes, kNumRoEHeroes),
                  bitset_iterator<kNumHeroes>(m_availableHeroes));
    }
    if (version >= 17) {
        unsigned int numPlaceholderHeroes = readValue<unsigned int>(stream);
        m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
        for (; numPlaceholderHeroes > 0; numPlaceholderHeroes--) {
            THeroID heroID = THeroID(readValue<unsigned char>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= 25) {
        unsigned int numCustomHeroes = readValue<unsigned char>(stream);
        for (; numCustomHeroes > 0; numCustomHeroes--) {
            std::string name;
            TPlayerMask availability;
            int heroID = readValue<unsigned char>(stream);
            int portraitID = readValue<unsigned char>(stream);
            if (portraitID == 0xff)
                portraitID = -1;
            stream >> name;
            if (version >= 26)
                readBitset(stream, &availability);
            else
                availability = ~TPlayerMask();
            m_customHeroes.insert(std::map<int, TCustomHero>::value_type(
                heroID, TCustomHero(portraitID, name, availability)));
        }
    }
}

// reserve checks this four-byte-element capacity: all 19 retail bytes agree,
// with no relocation operands. The rest of the emitted COMDAT is NOP padding.
VA_COMPGEN(0x00423e40, 0x13, VECTOR_CAPACITY, THeroID)

// The placeholder-hero push_back retains the single-element insert. Retail
// returns its THeroID iterator, takes two arguments and calls
// _Construct<THeroID>.
VA_COMPGEN(0x00423e60, 0x19c, VECTOR_INSERT_SINGLE, THeroID)

// Its fill branch calls this THeroID construction loop: four-byte stride,
// a placement-new null guard and three stack arguments (ret 12).
VA_COMPGEN(0x00424580, 0x25, VECTOR_UFILL, THeroID)
