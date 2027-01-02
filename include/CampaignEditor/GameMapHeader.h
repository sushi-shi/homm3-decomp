// The campaign editor's copy of the map editor's map header
// (Editor/GameMapHeader.h): the header a scenario's map file opens with.
// It reads what the header's records name (the condition kinds of
// VictoryCondition.h, the players, the resources) and not the map editor's
// map, hero and town objects. The player's behaviour is kept as the number
// the file stores, which the campaign editor never interprets.
#ifndef HOMM3_CAMPAIGN_EDITOR_GAMEMAPHEADER_H
#define HOMM3_CAMPAIGN_EDITOR_GAMEMAPHEADER_H

#include <bitset>
#include <map>
#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "armygrp.h"
#include "artifact.h"
#include "gameversion.h"
#include "heroid.h"
#include "town_type.h"
#include "Editor/GameResource.h"
#include "Editor/Player.h"
#include "Editor/VictoryCondition.h"
#include "CampaignEditor/RawStream.h"

// An object's location as the map's condition records keep it: -1s for
// no object.
struct TMapLoc {
    i32 m_x;
    i32 m_y;
    i32 m_layer;
};

// A victory condition as the map keeps it: the kind, whether the normal
// victory still counts and whether computer players can win by it, then
// the kind's own data.
struct TVictoryConditionData {
    i32 m_type;
    bool m_bAllowNormalVictory;
    bool m_bAppliesToComputer;
    union {
        struct {
            TArtifact m_artifact;
        } m_aquireArtifact;
        struct {
            TCreatureType m_creatureType;
            u32 m_quantity;
        } m_accumulateCreature;
        struct {
            TGameResourceType m_resourceType;
            u32 m_quantity;
        } m_accumulateResource;
        struct {
            TMapLoc m_townLoc;
            i32 m_hallLevel;
            i32 m_castleLevel;
        } m_upgradeTown;
        struct {
            TMapLoc m_townLoc;
        } m_buildHolyGrailStruct;
        struct {
            TMapLoc m_heroLoc;
        } m_defeatHero;
        struct {
            TMapLoc m_townLoc;
        } m_captureTown;
        struct {
            TMapLoc m_monsterLoc;
        } m_defeatMonster;
        struct {
            TArtifact m_artifact;
            TMapLoc m_townLoc;
        } m_transportArtifact;
    };
};

// A loss condition as the map keeps it.
struct TLossConditionData {
    i32 m_type;
    union {
        struct {
            TMapLoc m_townLoc;
        } m_loseTown;
        struct {
            TMapLoc m_heroLoc;
        } m_loseHero;
        struct {
            u32 m_numDays;
        } m_timeExpires;
    };
};

// The header proper.
class TGameMapHeader {
public:
    // A hero a player starts with, by id and name.
    struct THeroIdentity {
        i32 m_heroID;
        utf8::Text m_name;
    };

    // One player's slot (0x54 bytes).
    struct TPlayerSlot {
        bool m_bHumanPlayable;
        bool m_bComputerPlayable;
        i32 m_behaviorType;
        bool m_bCustomTownTypes;
        std::bitset<kNumTownTypes> m_townTypes;
        bool m_bRandomTown;
        bool m_bHasMainTown;
        bool m_bGenerateHero;
        i32 m_mainTownType;
        TMapLoc m_mainTownLoc;
        bool m_bRandomHero;
        i32 m_heroID;
        i32 m_heroPortrait;
        utf8::Text m_heroName;
        i32 m_numPlaceholders;
        std::vector<THeroIdentity> m_heroes;
    };

    // A hero the map customizes beyond its prototype: its portrait (none:
    // -1), its name and who may hire it.
    struct TCustomHero {
        TCustomHero() : m_portrait(-1) {}
        TCustomHero(i32 portrait, const utf8::Text& name, const TPlayerMask& availability)
            : m_portrait(portrait), m_name(name), m_availability(availability) {}

        i32 m_portrait;
        utf8::Text m_name;
        TPlayerMask m_availability;
    };

    TGameMapHeader() {}
    // The header as a map file of the format version has it: older formats
    // lack fields, which take their defaults.
    TGameMapHeader(TRawIStream& stream, i32 version);

    // The header in the edition's format.
    void write(TRawOStream& stream, EGameVersion version) const;

    bool m_bPlayable;
    u32 m_dimension;
    bool m_bTwoLayer;
    utf8::Text m_name;
    utf8::Text m_desc;
    i32 m_difficulty;
    u32 m_maxHeroLevel;
    TPlayerSlot m_aPlayer[kNumPlayers];
    TVictoryConditionData m_vcData;
    TLossConditionData m_lcData;
    u32 m_numTeams;
    i32 m_aTeam[kNumPlayers];
    std::bitset<kNumHeroes> m_availableHeroes;
    std::vector<THeroID> m_placeholderHeroIDs;
    std::map<i32, TCustomHero> m_customHeroes;

private:
    // The condition records.
    static void _readVictoryCondition(TVictoryConditionData& data, TRawIStream& stream, i32 version);
    static void _readLossCondition(TLossConditionData& data, TRawIStream& stream, i32 version);
    static void _writeVictoryCondition(const TVictoryConditionData& data, TRawOStream& stream,
                                       EGameVersion version);
    static void _writeLossCondition(const TLossConditionData& data, TRawOStream& stream, EGameVersion version);
};

#endif
