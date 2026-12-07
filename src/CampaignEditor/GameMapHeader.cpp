// GameMapHeader.cpp - the campaign editor's map header reader (h3ccmped
// 0x422640..0x424e30, between Error.cpp and GameResource.cpp; file name
// inferred). The scenario map's constructor reads each map's header through
// it. The map editor's reader is GameMap.cpp's; this copy reads its bit sets
// through the campaign editor's RawStream.h, reads the main town's location
// in each branch and fills a missing hero availability with ~TPlayerMask().
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <algorithm>

#include "va.h"
#include "bitset_iterator.h"
#include "CampaignEditor/RawStream.h"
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

// int/long count probes changed only folded _read call identities; the
// container counts retain their unsigned size domain. The first hero ID is
// compared as a byte and widened for its field (the field-compare form,
// `if (static_cast<unsigned char>(slot.m_heroID) != 0xff)`, is lower);
// container keys bind as int without unsigned-to-int reference temporaries.
// Bind each hero identity before extracting its ID and retain that receiver
// through the name read, as in the native record loop. The map editor
// twin's `signed char legacyHeaderByte; stream >> legacyHeaderByte;` scores 72.33% here.
// The legacy widening copies use the game's bitset_iterator, as this
// image's crossover reader does (Campaign.cpp, TScenarioCrossover::read):
// its friend operator!= (cb 40) is free to the copy's budget, so the hero
// copy keeps its source operator* call and expands the target's
// reference::operator=, which calls bitset<156>::set (0x424b50). The map
// editor's TBitsetIterator member operator!= (cb 44) left 4 there (74.96%).
// Single statements go unbraced, as in Loki's reader (GameMap.cpp), and
// the loop indices are declared once ahead of their loops. With
// bitset_iterator the root costs 1516 tuples braced with for-scope indices
// (77.08%), 1490 unbraced (84.90%) and 1475 now (91.03%).
// Inline replay (2026-12-06, homm3 vc6 predict-inline --tu GameMapHeader
// --root; retail decisions taken from the delinked target): at cost 1475
// every decision but the three earliest matches. Retail also calls
// string::end() in the name's erase, bitset<8>::operator[] in the legacy
// town-type readBitset (0x422fa3, a body folded with bitset<127>) and
// reference<9>::operator= in the town copy; those need the root at
// 1395..1398 tuples, or four free root sites after the custom-hero name's
// destructor at 1477..1480 (five at 1497..1501; one more site ~ +20.6).
// No insertion before that point fits. Five empty inline calls at the end
// of the body (a diagnostic only, not source) reproduce every call and all
// 112 blocks (96.86%); the rest is a one-step EAX/ECX/EDX rotation from the
// main-town else arm onward. No natural source of those trailing sites or
// of the 77 missing tuples is known: Loki's RoE reader (0x0813e38c) reads
// through locals and TPlayerInfo setters and has no header class. The map
// editor twin's spellings (heroes[i].m_name, a named TCustomHero, long
// counts, the town location after the if), a file-static player-slot
// reader and an inline THeroIdentity reader were measured against the
// 89-tuple reader and lowered it; reading scalars into locals costs more
// tuples than readValue (`long d; stream >> d; m_dimension = d;` +7).
// The first divergence is the name read (2026-12-07 trace): string::end()
// costs 41, one over the free limit, and gets (2836 - 149) / 61 = 44 at
// m_name's operator>>; retail's call needs (B - 149) / r < 41, i.e. a
// budget below 2650 there (root cost about 93 lower) or at least 66
// remaining root sites (five more after it), as the replay above finds.
// Measured 2026-12-07 (lane CC1, inline replay windows from the traced
// root): free sites before the town-type readBitset never move a decision;
// with no insertion the root must be 1395..1414, with k free sites after the
// last destructor 1418..1439 (k = 1), 1438..1460 (2), 1459..1480 (3). Every
// `readValue<signed char>(stream) != 0` through an inline readBool (each site
// byte-identical, 3 tuples cheaper) gives a root of 1448 (91.21%). With that,
// an int heroID, the twin's per-pass first-identity pointer and three empty
// inline calls at the end (diagnostic only) the body reaches 99.45%: every
// call, block and the 0x4cc frame agree; left are the main-town else arm's
// &m_mainTownLoc (EAX for retail's EDX), the version-13 reads one scratch
// step ahead, and `cmp eax, 0xff` for retail's `cmp al, -1`. Under that
// diagnostic the rotation does not move with the else arm's order, the
// location read first, hasMainTown/generateHero/randomHero locals, readBool
// at any single site, or the heroID spellings (field cast 98.03, byte local
// 98.28); compile-m gives one assembly over all declaration offsets.
// Ternary defaults (-14 tuples) and the location after the if (-13) contradict
// retail's per-branch stores and calls.
// Round 3 (same diagnostic): retail's hero-ID test (`and eax, 0xff;
// cmp al, -1; mov [edi+0x24], eax`) comes out exactly from an int heroID
// compared as static_cast<unsigned char>; the twin's field-cast form gives
// the same instructions one scratch register on (`and ecx, 0xff; mov al, cl`),
// so it is the rotation, not the spelling, that differs there. The rotation
// starts at the else arm's &m_mainTownLoc and does not move with -1 spelled
// eTownNeutral, braces, an else-if chain or the < 17 arm first; a bool local
// for m_bRandomTown or an int local for the >= 17 town type gives retail's
// EDX there but moves the slot pointer to EBX (94.0..94.3%).
// Loki's RoE reader (h3maped 0x0813e38c, inside TGameMap::_TImpl's stream
// constructor) reads each player byte into a reused signed char local and
// passes it to a TPlayerInfo setter (setBHumanPlayable, setBComputerPlayable,
// setBehaviorType, setBGenerateHero); it reads the random-hero and hero-ID
// bytes with one chained `>>` into two signed char locals, skips the record
// when the ID is <= -1 (`cmp byte, 0xff; jle`), and reads the location
// straight into the map's TMapLoc. Round 4 (register trace, same diagnostic):
// all 161 scratch requests rotate strictly; C2 takes them in two merged runs,
// IL temporaries in ascending handle order and its own temporaries in
// descending order, not in code order. Dropping either main-town location
// read removes one request before the else arm's (index 79, EAX); retail's
// EDX there needs one temporary fewer in that run. No spelling of the town
// copy, the >= 16 branch or the custom-town read removes one.
VA(0x00422b70, 0xd4a)
TGameMapHeader::TGameMapHeader(TRawIStream& stream, int version)
{
    unsigned int player;
    unsigned int i;
    if (version >= 10)
        m_bPlayable = readValue<signed char>(stream) != 0;
    else
        m_bPlayable = true;
    m_dimension = readValue<long>(stream);
    m_bTwoLayer = readValue<signed char>(stream) != 0;
    stream >> m_name >> m_desc;
    m_difficulty = readValue<signed char>(stream);
    if (version >= 20)
        m_maxHeroLevel = readValue<unsigned char>(stream);
    else
        m_maxHeroLevel = 0;
    for (player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        slot.m_bHumanPlayable = readValue<signed char>(stream) != 0;
        slot.m_bComputerPlayable = readValue<signed char>(stream) != 0;
        slot.m_behaviorType = TPlayerInfo::TBehaviorType(readValue<signed char>(stream));
        if (version >= 8) {
            if (version >= 26)
                slot.m_bCustomTownTypes = readValue<signed char>(stream) != 0;
            if (version >= 16)
                readBitset(stream, &slot.m_townTypes);
            else {
                std::bitset<8> townTypes;
                readBitset(stream, &townTypes);
                std::copy(bitset_iterator<8>(townTypes), bitset_iterator<8>(townTypes, 8),
                          bitset_iterator<kNumTownTypes>(slot.m_townTypes));
            }
            slot.m_bRandomTown = readValue<signed char>(stream) != 0;
        }
        if (version >= 9) {
            slot.m_bHasMainTown = readValue<signed char>(stream) != 0;
            if (slot.m_bHasMainTown) {
                if (version >= 17) {
                    slot.m_bGenerateHero = readValue<signed char>(stream) != 0;
                    slot.m_mainTownType = readValue<signed char>(stream);
                    stream >> slot.m_mainTownLoc;
                } else {
                    slot.m_bGenerateHero = true;
                    slot.m_mainTownType = -1;
                    stream >> slot.m_mainTownLoc;
                }
            } else
                slot.m_bGenerateHero = false;
        }
        if (version >= 13) {
            slot.m_bRandomHero = readValue<signed char>(stream) != 0;
            unsigned char heroID = readValue<unsigned char>(stream);
            slot.m_heroID = heroID;
            if (heroID != 0xff) {
                slot.m_heroPortrait = readValue<unsigned char>(stream);
                stream >> slot.m_heroName;
            }
        }
        if (version >= 17)
            slot.m_numPlaceholders = readValue<signed char>(stream);
        else
            slot.m_numPlaceholders = 0;
        if (version >= 18) {
            unsigned int numHeroes = readValue<unsigned int>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (i = 0; i < numHeroes; i++) {
                THeroIdentity& identity = slot.m_heroes[i];
                identity.m_heroID = readValue<unsigned char>(stream);
                stream >> identity.m_name;
            }
        }
    }
    if (version < 9) {
        char legacyHeaderByte;
        stream.read(&legacyHeaderByte, sizeof(legacyHeaderByte));
    }
    _readVictoryCondition(m_vcData, stream, version);
    _readLossCondition(m_lcData, stream, version);
    m_numTeams = readValue<signed char>(stream);
    if (m_numTeams > 0)
        for (player = 0; player < kNumPlayers; player++)
            m_aTeam[player] = readValue<signed char>(stream);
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
        for (i = 0; i < numPlaceholderHeroes; i++) {
            THeroID heroID = THeroID(readValue<unsigned char>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= 25) {
        unsigned int numCustomHeroes = readValue<unsigned char>(stream);
        for (i = 0; i < numCustomHeroes; i++) {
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
