// Messages exchanged by the lobby and the game.
#ifndef HOMM3_NETMSG_H
#define HOMM3_NETMSG_H

#include "fixed_ints.h"
#include "hero.h"
#include "struct.h"
#include "victorylossconditions.h"

// The adventure handler routes the whole map change range, including
// RS_MAP_CHANGE_START and RS_MAP_CHANGE_END, to ProcessMapChangeNew.
enum eRS_Messages {
    RS_GAME_TRANSMIT_INIT = 1000,
    RS_GAME_TRANSMIT_MAIN = 1001,
    RS_GAME_TRANSMIT_REQ = 1002,
    RS_GAME_TRANSMIT_END = 1003,
    RS_CHAT_MSG = 1004,

    RS_COMBAT_INIT = 1005,
    RS_COMBAT_MAIN = 1006,
    RS_COMBAT_CONTROL = 1007,
    RS_COMBAT_END_PLACEMENT = 1008,
    RS_COMBAT_TYPE = 1009,

    RS_MAP_CHANGE = 1010,
    RS_HERO_LEVEL_UPDATE = 1011,
    RS_READY_TO_PLAY = 1012,
    RS_ALL_READY_TO_PLAY = 1013,
    RS_PLAYER_DROPPED = 1014,
    RS_SET_AS_HOST = 1015,
    RS_TURN_UPDATE = 1016,
    RS_PLAYER_DROP_UPDATE = 1017,
    RS_PLAYER_DEAD = 1018,
    RS_PLAYER_WON = 1019,
    RS_PLAYER_LOST = 1020,
    RS_SET_VISIBILITY = 1021,
    RS_RESET_VISIBILITY = 1022,

    RS_GAME_HEADER_INFO = 1023,
    RS_GAME_HEADER_INFO_INIT = 1024,
    RS_GAME_HEADER_INFO_END = 1025,
    RS_NEW_SETUP_INFO = 1026,
    RS_SCROLL = 1027,
    RS_NEW_MAP_HEADER_INFO = 1028,
    RS_MAP_HEADER_REQUEST = 1029,
    RS_MAP_FILE_NAME = 1030,
    RS_SORT_MAPS = 1031,
    RS_SET_FILTER = 1032,
    RS_NEXT_SCREEN = 1033,
    RS_PREV_SCREEN = 1034,
    RS_REQUEST_HERO_FACE = 1035,
    RS_REQUEST_HERO_FACE_REPLY = 1036,
    RS_SETAGR = 1037,
    RS_NEW_HOST = 1038,
    RS_UPDATE_PLAYER_POS = 1039,
    RS_NEW_PLAYER = 1040,
    RS_REQ_HEADER_CONFIRM = 1041,
    RS_HEADER_CONFIRM = 1042,
    RS_CLICK = 1043,
    RS_TOWN_UPDATE = 1044,
    RS_LAUNCHING_GAME = 1045,
    RS_BAD_VERSION = 1046,
    RS_SETUP_PING = 1047,
    RS_SETUP_PING_RESPONSE = 1048,

    RS_MAP_CHANGE_START = 1049,
    RS_MOVE_HERO = 1050,
    RS_TELEPORT_HERO = 1051,
    RS_CLAIM_MINE = 1052,
    RS_CLAIM_TOWN = 1053,
    RS_CLAIM_GENERATOR = 1054,
    RS_CLAIM_GARRISON = 1055,
    RS_CLAIM_SHIPYARD = 1056,
    RS_BUILD_BOAT = 1057,
    RS_ERASE_OBJECT = 1058,
    RS_DEAD_HERO = 1059,
    RS_RECRUIT_HERO = 1060,
    RS_DEAD_PLAYER = 1061,
    RS_HIDE_HERO = 1062,
    RS_MAP_CHANGE_END = 1063,

    RS_TRADE_REQUEST = 1064,
    RS_TRADE_REQUEST_DONE = 1065,
    RS_HERO_UPDATE = 1066,
    RS_ARTIFACT_DROP = 1067,
    RS_BACKPACK_DROP = 1068,
    RS_MONSTER_DROP = 1069,
    RS_GIVE_ME_STUFF = 1070,

    RS_PLAYER_ACTIVE = 1071,
    RS_PING = 1072,
    RS_PING_RESPONSE = 1073,
    RS_GIFT = 1074,
    RS_GIFT_REQUEST = 1075,
    RS_SESSION_LOST = 1076,
    RS_TEAM_WON = 1077,
    RS_NORMAL_WIN = 1078,

    RS_DESTROY_PLAYER = 1079,
    RS_GAME_TRANSMIT_ACK = 1080,
    RS_GAME_XFER_CONFIRM_END = 1081,

    RS_RANDOM_MAP_GENERATING = 1082,
    RS_RANDOM_MAP_HEADER_INFO_INIT = 1083,
    RS_RANDOM_MAP_HEADERS_REQUEST = 1084
};

// The sender reserves 1024 bytes per block, including the 28-byte
// header. The timeout is in milliseconds.
enum EGameTransmitLimits {
    GAME_TRANSMIT_PAYLOAD_SIZE = 996,
    GAME_TRANSMIT_TIMEOUT = 30000
};

// Every message begins with this 20-byte header. The sender writes
// both its game position and its DirectPlay ID before transmission.
//
//    byte  0        4        8         12       16          20
//          +--------+--------+---------+--------+-----------+
//          | player | DPID   | subtype | size   | full size | ... data
//          +--------+--------+---------+--------+-----------+
//
// Both sizes include the header. A zero or equal full size means that
// the payload can be read without decompressing it.
class CNetMsg {
public:
    i32 m_from;
    u32 m_dpidFrom;
    eRS_Messages m_subType;
    u32 m_size;
    u32 m_UncompressedSize;

    CNetMsg(eRS_Messages subType, u32 size)
    {
        this->m_subType = subType;
        m_from = -1;
        this->m_size = size;
        m_dpidFrom = 0;
        m_UncompressedSize = 0;
    }

    bool IsCompressed()
    {
        if (m_UncompressedSize && m_UncompressedSize != m_size)
            return true;
        return false;
    }
};

class CReadyToPlayMsg : public CNetMsg {
public:

    CReadyToPlayMsg()
        : CNetMsg(RS_READY_TO_PLAY, sizeof(CReadyToPlayMsg)) {}
};

class CAllReadyToPlayMsg : public CNetMsg {
public:

    CAllReadyToPlayMsg()
        : CNetMsg(RS_ALL_READY_TO_PLAY, sizeof(CAllReadyToPlayMsg)) {}
};

// The receiver installs the pending action and restores the random
// seed so both players resolve it the same way.
class CCombatMainMsg : public CNetMsg {
public:
    i32 m_nextAction;
    i32 m_nextActionExtra;
    i32 m_nextActionGridIndex;
    i32 m_nextActionGridIndex2;
    i32 m_seed;

    CCombatMainMsg(i32 nextAction, i32 nextActionExtra,
                   i32 nextActionGridIndex, i32 nextActionGridIndex2,
                   i32 seed)
        : CNetMsg(RS_COMBAT_MAIN, sizeof(CCombatMainMsg))
    {
        m_size = sizeof(CCombatMainMsg);
        m_nextAction = nextAction;
        m_nextActionExtra = nextActionExtra;
        m_nextActionGridIndex = nextActionGridIndex;
        m_nextActionGridIndex2 = nextActionGridIndex2;
        m_seed = seed;
    }
};

class TAbstractFile;

// A complex message writes the ordinary header first and serializes
// each payload field through a stream.
class t_complex_net_message {
public:
    // A receiving object starts with a placeholder subtype. The incoming
    // header replaces it before read() handles the payload.
    t_complex_net_message();
    t_complex_net_message(eRS_Messages subType);
    virtual bool read(TAbstractFile* infile) = 0;
    virtual bool write(TAbstractFile* outfile) = 0;
    bool receive(CNetMsg* netMsg);
    bool transmit(i32 toWho, bool compressMsg, bool guaranteed);
    // A player can request a particular map header again by DirectPlay ID.
    bool transmit(u32 dpid, bool compressMsg, bool guaranteed);

    // ReceiveHeroTownData uses the header to identify the sender.
    const CNetMsg& get_header() const
    {
        return m_netmsg;
    }

    CNetMsg m_netmsg;
};

// Both armies, the town and both heroes are always serialized. The
// three flags tell the receiver which participants to use.
class CCombatInitMsg : public t_complex_net_message {
public:

    CCombatInitMsg()
        : t_complex_net_message(RS_COMBAT_INIT)
    {
        m_point = type_point(0, 0, 0);
        m_leftHero = false;
        m_rightTown = false;
        m_rightHero = false;
        m_seed = 0;
        m_winner = 0;
        m_retreatWin = false;
        m_combatSurrender = false;
        m_leftOwner = 0;
        m_leftGold = 0;
        m_rightOwner = 0;
        m_rightGold = 0;
    }
    virtual bool read(TAbstractFile* infile);
    virtual bool write(TAbstractFile* outfile);
    type_point m_point;
    bool m_leftHero;
    bool m_rightTown;
    bool m_rightHero;
    i32 m_seed;
    i32 m_winner;
    bool m_retreatWin;
    bool m_combatSurrender;
    i32 m_leftOwner;
    i32 m_leftGold;
    i32 m_rightOwner;
    i32 m_rightGold;
    armyGroup m_leftArmyGroup;
    armyGroup m_rightArmyGroup;
    town m_town;
    hero m_leftHeroData;
    hero m_rightHeroData;
};

// The sender computes the CRC over the file it splits into blocks.
// For a difference transfer that file is the compressed diff.dat.
class CGameTransmitInitMsg : public CNetMsg {
public:
    u32 m_fileSize;
    u32 m_fullGameCRC;
    u32 m_thisPlayerDead;
    bool m_isDiff;
    bool m_makeOrig;

    CGameTransmitInitMsg(u32 fileSize,
                         u32 fullGameCRC,
                         u32 thisPlayerDead,
                         bool isDiff,
                         bool makeOrig)
        : CNetMsg(RS_GAME_TRANSMIT_INIT, sizeof(CGameTransmitInitMsg)),
          m_fileSize(fileSize),
          m_fullGameCRC(fullGameCRC),
          m_thisPlayerDead(thisPlayerDead),
          m_isDiff(isDiff),
          m_makeOrig(makeOrig)
    {
    }
};

// The receiver requests a missing block by its zero-based number.
class CGameTransmitReqMsg : public CNetMsg {
public:
    i32 m_blockNbr;

    CGameTransmitReqMsg(i32 blockNbr)
        : CNetMsg(RS_GAME_TRANSMIT_REQ, sizeof(CGameTransmitReqMsg)),
          m_blockNbr(blockNbr)
    {
    }
};

// A block has a fixed header followed by only the bytes in this block.
// For a full block the sender uses the whole allocation.
//
//    byte  0          20          24         28                 1024
//          +----------+-----------+----------+----------------------+
//          | CNetMsg  | block no. | byte len | up to 996 data bytes |
//          +----------+-----------+----------+----------------------+
class CGameTransmitMainMsg : public CNetMsg {
public:
    u32 m_blockNbr;
    u32 m_blockSize;

    static CGameTransmitMainMsg* CreateMsg(u32 maxSize)
    {
        u8* pTemp =
            new u8[sizeof(CGameTransmitMainMsg) + maxSize];
        memset(pTemp, 0, sizeof(CGameTransmitMainMsg) + maxSize);
        CGameTransmitMainMsg* pMsg =
            static_cast<CGameTransmitMainMsg*>(static_cast<void*>(pTemp));
        pMsg->m_subType = RS_GAME_TRANSMIT_MAIN;
        return pMsg;
    }

    void Update(u8* pData, u32 blockSize)
    {
        m_blockSize = blockSize;
        u8* pTemp =
            static_cast<u8*>(static_cast<void*>(this));
        pTemp += sizeof(CGameTransmitMainMsg);
        memcpy(pTemp, pData, blockSize);
        m_size = GetSize();
    }

    u32 GetSize() { return m_blockSize + sizeof(*this); }

    u8* GetData()
    {
        return static_cast<u8*>(static_cast<void*>(this))
            + sizeof(*this);
    }

protected:
    CGameTransmitMainMsg();
};

class CGameTransmitConfirmEndMsg : public CNetMsg {
public:

    CGameTransmitConfirmEndMsg()
        : CNetMsg(RS_GAME_XFER_CONFIRM_END,
                  sizeof(CGameTransmitConfirmEndMsg))
    {
    }
};

class CGameTransmitEndMsg : public CNetMsg {
public:
    i32 m_iMonthType;
    i32 m_iMonthTypeExtra;
    i32 m_iWeekType;
    i32 m_iWeekTypeExtra;
    u32 m_diffSize;

    CGameTransmitEndMsg(i32 iMonthType, i32 iMonthTypeExtra,
                        i32 iWeekType, i32 iWeekTypeExtra,
                        u32 diffSize)
        : CNetMsg(RS_GAME_TRANSMIT_END, sizeof(CGameTransmitEndMsg)),
          m_iMonthType(iMonthType),
          m_iMonthTypeExtra(iMonthTypeExtra),
          m_iWeekType(iWeekType),
          m_iWeekTypeExtra(iWeekTypeExtra),
          m_diffSize(diffSize)
    {
    }
};

// The chat entry widgets, messages and history use the same byte limit.
const i32 CHAT_LINE_LIMIT = 127;

class CChatMsg : public CNetMsg {
public:
    char m_sMsg[CHAT_LINE_LIMIT + 1];

    CChatMsg(const char* sMsg)
        : CNetMsg(RS_CHAT_MSG, 0)
    {
        // Retail bug: for 127 or more input bytes, strncpy leaves
        // no guaranteed terminator for GetSize.
        strncpy(m_sMsg, sMsg, CHAT_LINE_LIMIT);
        m_size = GetSize();
    }

    // Only the text and its terminator follow the header.
    u32 GetSize()
    {
        return strlen(m_sMsg) + sizeof(CNetMsg) + 1;
    }
};

// The drop notice identifies the disconnected player in both the
// header and the payload.
class CPlayerDropMsg : public CNetMsg {
public:
    u32 m_dpid;

    CPlayerDropMsg(u32 dpid)
        : CNetMsg(RS_PLAYER_DROPPED, sizeof(CPlayerDropMsg)),
          m_dpid(dpid)
    {
        m_dpidFrom = dpid;
    }
};

class CSetAsHostMsg : public CNetMsg {
public:

    CSetAsHostMsg() : CNetMsg(RS_SET_AS_HOST, sizeof(CSetAsHostMsg)) {}
};

// A turn update names the player by game position.
class CTurnUpdateMsg : public CNetMsg {
public:
    i32 m_gamePos;

    CTurnUpdateMsg(i32 gamePos)
        : CNetMsg(RS_TURN_UPDATE, sizeof(CTurnUpdateMsg)),
          m_gamePos(gamePos) {}
};

class CPlayerDropUpdateMsg : public CNetMsg {
public:
    u32 m_dpidDropped;

    CPlayerDropUpdateMsg(u32 dpidDropped)
        : CNetMsg(RS_PLAYER_DROP_UPDATE, sizeof(CPlayerDropUpdateMsg)),
          m_dpidDropped(dpidDropped) {}
};

class CPlayerDeadMsg : public CNetMsg {
public:
    i32 m_deadGuy;

    CPlayerDeadMsg(i32 who)
        : CNetMsg(RS_PLAYER_DEAD, sizeof(CPlayerDeadMsg)),
          m_deadGuy(who) {}
};

// Both skill arrays are sent in full, even when only one skill changes.
class CHeroLevelUpdateMsg : public CNetMsg {
public:
    THeroID m_hero;
    i8 m_ssLevel[kNumSecSkills];
    i8 m_stats[kNumPrimarySkills];
    i32 m_numSSs;

    CHeroLevelUpdateMsg(THeroID hero, i32 numSSs,
                        i8* ssLevel,
                        i8* stats)
        : CNetMsg(RS_HERO_LEVEL_UPDATE, sizeof(CHeroLevelUpdateMsg))
    {
        m_hero = hero;
        m_numSSs = numSSs;
        memcpy(m_ssLevel, ssLevel, sizeof(m_ssLevel));
        memcpy(m_stats, stats, sizeof(m_stats));
    }
};

// Send the map condition along with the player who won or lost.
class CPlayerWonMsg : public CNetMsg {
public:
    i32 m_winner;
    VictoryConditionStruct m_victoryConditionStruct;

    CPlayerWonMsg(i32 gamePos,
                  VictoryConditionStruct& victoryConditionStruct)
      : CNetMsg(RS_PLAYER_WON, sizeof(CPlayerWonMsg))
    {
        this->m_winner = gamePos;
        m_victoryConditionStruct = victoryConditionStruct;
    }
};

class CPlayerLostMsg : public CNetMsg {
public:
    i32 m_loser;
    LossConditionStruct m_lossConditionStruct;

    CPlayerLostMsg(i32 loser, LossConditionStruct& lossConditionStruct)
      : CNetMsg(RS_PLAYER_LOST, sizeof(CPlayerLostMsg))
    {
        this->m_loser = loser;
        m_lossConditionStruct = lossConditionStruct;
    }
};

class CMapChange : public CNetMsg {
public:

    CMapChange(eRS_Messages id, u32 size)
        : CNetMsg(id, size) {}
};

// The four-byte point follows three bytes of movement data. The
// message inherits four-byte alignment from CNetMsg.
//
//   byte  0             20    21    22    23         27   28
//         +-------------+-----+-----+-----+----------+----+
//         |   CNetMsg   |hero | dir |stop |  point   |pad |
//         +-------------+-----+-----+-----+----------+----+
class CMCMoveHero : public CMapChange {
public:
    u8 m_heroId;
    i8 m_dir;
    i8 m_standEnd;
    type_point m_point;
    CMCMoveHero(THeroID heroId, EMapDirection dir,
                i8 standEnd, type_point point)
        : CMapChange(RS_MOVE_HERO, sizeof(CMCMoveHero))
    {
        m_heroId = static_cast<u8>(heroId);
        m_dir = static_cast<i8>(dir);
        m_standEnd = standEnd;
        m_point = point;
    }
};

// Teleport, removal and recruitment messages carry a full hero ID.
class CMCTeleportHero : public CMapChange {
public:
    THeroID m_heroId;
    type_point m_point;

    CMCTeleportHero(THeroID heroId, type_point point)
        : CMapChange(RS_TELEPORT_HERO, sizeof(CMCTeleportHero))
    {
        m_heroId = heroId;
        m_point = point;
    }
};

// Mine and town IDs each use one byte. Their owner is a game position.
//
// Retail bug: the byte is signed, and a map can have more than 128 mines.
// When one of the later mines changes hands in a network game, the other
// computers get a negative number. They write the owner in front of the
// mine list, and the mine keeps its old owner there.
class CMCClaimMine : public CMapChange {
public:
    i8 m_mineId;
    i32 m_playerPos;

    CMCClaimMine(i8 mineId, i32 playerPos)
        : CMapChange(RS_CLAIM_MINE, sizeof(CMCClaimMine))
    {
        m_mineId = mineId;
        m_playerPos = playerPos;
    }
};

class CMCClaimTown : public CMapChange {
public:
    i8 m_townId;
    i32 m_playerPos;

    CMCClaimTown(i8 townId, i32 playerPos)
        : CMapChange(RS_CLAIM_TOWN, sizeof(CMCClaimTown))
    {
        m_townId = townId;
        m_playerPos = playerPos;
    }
};

class CMCClaimGenerator : public CMapChange {
public:
    i32 m_generatorId;
    i32 m_playerPos;

    CMCClaimGenerator(i32 generatorId, i32 playerPos)
        : CMapChange(RS_CLAIM_GENERATOR, sizeof(CMCClaimGenerator)),
          m_generatorId(generatorId), m_playerPos(playerPos) {}
};

class CMCClaimGarrison : public CMapChange {
public:
    i32 m_garrisonId;
    i32 m_playerPos;

    CMCClaimGarrison(i32 garrisonId, i32 playerPos)
        : CMapChange(RS_CLAIM_GARRISON, sizeof(CMCClaimGarrison)),
          m_garrisonId(garrisonId), m_playerPos(playerPos)
    {
    }
};

class CMCClaimShipYard : public CMapChange {
public:
    type_point m_point;
    i32 m_playerPos;

    CMCClaimShipYard(type_point point, i32 playerPos)
        : CMapChange(RS_CLAIM_SHIPYARD, sizeof(CMCClaimShipYard))
    {
        m_point = point;
        m_playerPos = playerPos;
    }
};

class CMCBuildBoat : public CMapChange {
public:
    type_point m_point;
    i32 m_playerPos;

    CMCBuildBoat(type_point point, i32 playerPos)
        : CMapChange(RS_BUILD_BOAT, sizeof(CMCBuildBoat))
    {
        m_point = point;
        m_playerPos = playerPos;
    }
};

// Erasing an object needs only its location.
class CMCEraseObject : public CMapChange {
public:
    type_point m_point;

    CMCEraseObject(type_point point)
        : CMapChange(RS_ERASE_OBJECT, sizeof(CMCEraseObject))
    {
        m_point = point;
    }
};

class CMCDeadHero : public CMapChange {
public:
    THeroID m_heroId;
    type_point m_point;

    CMCDeadHero(THeroID heroId, type_point point)
        : CMapChange(RS_DEAD_HERO, sizeof(CMCDeadHero))
    {
        m_heroId = heroId;
        m_point = point;
    }
};

class CMCRecruitHero : public CMapChange {
public:
    THeroID m_heroId;
    type_point m_point;
    i32 m_playerPos;

    CMCRecruitHero(THeroID heroId, type_point point, i32 playerPos)
        : CMapChange(RS_RECRUIT_HERO, sizeof(CMCRecruitHero))
    {
        m_heroId = heroId;
        m_point = point;
        m_playerPos = playerPos;
    }
};

// The map change identifies the player by game position.
class CMCDeadPlayer : public CMapChange {
public:
    i32 m_playerPos;

    CMCDeadPlayer(i32 playerPos)
        : CMapChange(RS_DEAD_PLAYER, sizeof(CMCDeadPlayer)),
          m_playerPos(playerPos) {}
};

// A hero entering a garrison disappears from the adventure map.
class CMCHideHero : public CMapChange {
public:
    THeroID m_heroId;

    CMCHideHero(THeroID heroId)
        : CMapChange(RS_HIDE_HERO, sizeof(CMCHideHero))
    {
        this->m_heroId = heroId;
    }
};

// Visibility changes travel directly to the network handler. A monolith
// reveals the area around the destination. Cover of Darkness hides it.
class CSetVisibilityMsg : public CNetMsg {
public:
    type_point m_point;
    i32 m_playerPos;
    i32 m_range;

    CSetVisibilityMsg(type_point point, i32 playerPos, i32 range)
        : CNetMsg(RS_SET_VISIBILITY, sizeof(CSetVisibilityMsg))
    {
        m_point = point;
        m_playerPos = playerPos;
        m_range = range;
    }
};

class CResetVisibilityMsg : public CNetMsg {
public:
    type_point m_point;
    i32 m_playerPos;
    i32 m_range;

    CResetVisibilityMsg(type_point point, i32 playerPos, i32 range)
        : CNetMsg(RS_RESET_VISIBILITY, sizeof(CResetVisibilityMsg))
    {
        m_point = point;
        m_playerPos = playerPos;
        m_range = range;
    }
};

class CEndPlacementPhaseMsg : public CNetMsg {
public:

    CEndPlacementPhaseMsg()
        : CNetMsg(RS_COMBAT_END_PLACEMENT,
                  sizeof(CEndPlacementPhaseMsg)) {}
};

class CCombatTypeMsg : public CNetMsg {
public:
    i32 m_quick;

    CCombatTypeMsg(i32 quick)
        : CNetMsg(RS_COMBAT_TYPE, sizeof(CCombatTypeMsg))
    {
        m_quick = quick;
    }
};

// A trade request sends a copy of both heroes. The two records
// follow the header in left-to-right order.
// Retail bug: a hero holds its custom biography as a std::string. For a hero
// that has one, the message carries an address in the sender's memory. The
// receiver keeps that address as its own text (HandleTradeRequestMsg) and
// can crash.
class CTradeRequestMsg : public CNetMsg {
public:
    THeroRecord m_left;
    THeroRecord m_right;

    CTradeRequestMsg(hero* left, hero* right)
        : CNetMsg(RS_TRADE_REQUEST, sizeof(CTradeRequestMsg))
    {
        m_left = *left;
        m_right = *right;
#if HOMM3_FIX_BUGS && !defined(HOMM3_HERO_RECORD)
        m_left.drop_biography();
        m_right.drop_biography();
#endif
    }
};

class CPlayerActiveMsg : public CNetMsg {
public:

    CPlayerActiveMsg() : CNetMsg(RS_PLAYER_ACTIVE, sizeof(CPlayerActiveMsg)) {}
};

// The lobby and the running game use different IDs for the same ping data.
class CPingMsg : public CNetMsg {
public:
    u32 m_pingTime;

    CPingMsg(u32 pingTime, eRS_Messages id)
        : CNetMsg(id, sizeof(CPingMsg)), m_pingTime(pingTime) {}
};

// Echo the sender's time so it can calculate the round trip.
class CPingResponseMsg : public CNetMsg {
public:
    u32 m_pingTime;

    CPingResponseMsg(u32 pingTime, eRS_Messages id)
        : CNetMsg(id, sizeof(CPingResponseMsg)), m_pingTime(pingTime) {}
};

// Only the gift includes an amount. The request names the resource.
class CGiftMsg : public CNetMsg {
public:
    i32 m_niceGuy;
    i32 m_resource;
    i32 m_qty;

    CGiftMsg(i32 niceGuy, i32 resource, i32 qty)
        : CNetMsg(RS_GIFT, sizeof(CGiftMsg)), m_niceGuy(niceGuy),
          m_resource(resource), m_qty(qty) {}
};

class CGiftRequestMsg : public CNetMsg {
public:
    i32 m_greedyGuy;
    i32 m_resource;

    CGiftRequestMsg(i32 greedyGuy, i32 resource)
        : CNetMsg(RS_GIFT_REQUEST, sizeof(CGiftRequestMsg)),
          m_greedyGuy(greedyGuy),
          m_resource(resource) {}
};

class CSessionLostMsg : public CNetMsg {
public:

    CSessionLostMsg() : CNetMsg(RS_SESSION_LOST, sizeof(CSessionLostMsg)) {}
};

// A normal win only needs the winning game position.
class CNormalWinMsg : public CNetMsg {
public:
    i32 m_gamePos;

    CNormalWinMsg(i32 gamePos) : CNetMsg(RS_NORMAL_WIN, sizeof(CNormalWinMsg))
    {
        this->m_gamePos = gamePos;
    }
};

class CDestroyPlayerMsg : public CNetMsg {
public:
    u32 m_dpid;

    CDestroyPlayerMsg(u32 dpid)
        : CNetMsg(RS_DESTROY_PLAYER, sizeof(CDestroyPlayerMsg)),
          m_dpid(dpid)
    {
    }
};

// On the first pass, acknowledge blocks 0, 30, 60 and so on.
class CGameXferAckMsg : public CNetMsg {
public:

    CGameXferAckMsg()
        : CNetMsg(RS_GAME_TRANSMIT_ACK, sizeof(CGameXferAckMsg))
    {
    }
};

#endif
