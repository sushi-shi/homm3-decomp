// Messages exchanged by the lobby and the game.
#ifndef HOMM3_NETMSG_H
#define HOMM3_NETMSG_H

#include "va.h"

#include "hero.h"
#include "struct.h"
#include "victorylossconditions.h"

// The adventure handler routes the whole map change range, including
// RS_MAP_CHANGE_START and RS_MAP_CHANGE_END, to ProcessMapChangeNew.
//
// Evidence: Dreamcast enum 0x2ccd ends at RS_GAME_XFER_CONFIRM_END.
// The Windows setup window also handles the three random map messages.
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
    int m_from;
    unsigned long m_dpidFrom;
    eRS_Messages m_subType;
    unsigned long m_size;
    unsigned long m_UncompressedSize;

    VA(0x004f2930, 0x23)
    DC_ADDRESS(0x02018c, 0x2a)
    DC_LOC(167, 10)
    CNetMsg(eRS_Messages subType, unsigned long size)
    {
        this->m_subType = subType;
        m_from = -1;
        this->m_size = size;
        m_dpidFrom = 0;
        m_UncompressedSize = 0;
    }

    DC_ADDRESS(0x11f5f4, 0x16)
    DC_LOC(179, 3)
    bool IsCompressed()
    {
        if (m_UncompressedSize && m_UncompressedSize != m_size)
            return true;
        return false;
    }
};
SIZE(CNetMsg, 20);

class CReadyToPlayMsg : public CNetMsg {
public:

    DC_ADDRESS(0x11f60c, 0x20)
    DC_LOC(191, 2)
    CReadyToPlayMsg()
        : CNetMsg(RS_READY_TO_PLAY, sizeof(CReadyToPlayMsg)) {}
};
SIZE(CReadyToPlayMsg, 0x14);

class CAllReadyToPlayMsg : public CNetMsg {
public:

    DC_ADDRESS(0x11f62c, 0x20)
    DC_LOC(199, 2)
    CAllReadyToPlayMsg()
        : CNetMsg(RS_ALL_READY_TO_PLAY, sizeof(CAllReadyToPlayMsg)) {}
};
SIZE(CAllReadyToPlayMsg, 0x14);

// The receiver installs the pending action and restores the random
// seed so both players resolve it the same way.
class CCombatMainMsg : public CNetMsg {
public:
    int m_nextAction;
    int m_nextActionExtra;
    int m_nextActionGridIndex;
    int m_nextActionGridIndex2;
    int m_seed;

    DC_ADDRESS(0x070a58, 0x4c)
    DC_LOC(217, 8)
    CCombatMainMsg(int nextAction, int nextActionExtra,
                   int nextActionGridIndex, int nextActionGridIndex2,
                   int seed)
        : CNetMsg(RS_COMBAT_MAIN, sizeof(CCombatMainMsg))
    {
        // Evidence: Dreamcast assigns the size again after the base call.
        m_size = sizeof(CCombatMainMsg);
        m_nextAction = nextAction;
        m_nextActionExtra = nextActionExtra;
        m_nextActionGridIndex = nextActionGridIndex;
        m_nextActionGridIndex2 = nextActionGridIndex2;
        m_seed = seed;
    }
};
SIZE(CCombatMainMsg, 0x28);

class TAbstractFile;

// A complex message writes the ordinary header first and serializes
// each payload field through a stream. The vtable pointer stays local.
class t_complex_net_message {
public:
    // A receiving object starts with a placeholder subtype. The incoming
    // header replaces it before read() handles the payload.
    t_complex_net_message();
    t_complex_net_message(eRS_Messages subType);
    virtual bool read(TAbstractFile* infile) = 0;
    virtual bool write(TAbstractFile* outfile) = 0;
    bool receive(CNetMsg* netMsg);
    bool transmit(int toWho, bool compressMsg, bool guaranteed);
    // A player can request a particular map header again by DirectPlay ID.
    bool transmit(unsigned long dpid, bool compressMsg, bool guaranteed);

    // ReceiveHeroTownData uses the header to identify the sender.
    //
    // Evidence: Chinese SoD returns this + 4 at 0x52a0c0. The inferred
    // const accessor fits its incremental jump table entry.
    const CNetMsg& get_header() const
    {
        return m_netmsg;
    }

    CNetMsg m_netmsg;  // +0x04
};
SIZE(t_complex_net_message, 0x18);

// Both armies, the town and both heroes are always serialized. The
// three flags tell the receiver which participants to use.
//
// Evidence: the Windows object occupies 0xb40 bytes, including the
// eight-byte alignment required by town. The network record has its
// own field widths in CCombatInitMsg::read and write.
class CCombatInitMsg : public t_complex_net_message {
public:

    DC_ADDRESS(0x09caa0, 0xd8)
    DC_LOC(264, 17)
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
    type_point m_point;  // +0x018
    bool m_leftHero;  // +0x01c
    bool m_rightTown;  // +0x01d
    bool m_rightHero;  // +0x01e
    int m_seed;  // +0x020
    int m_winner;  // +0x024
    bool m_retreatWin;  // +0x028
    bool m_combatSurrender;  // +0x029
    int m_leftOwner;  // +0x02c
    int m_leftGold;  // +0x030
    int m_rightOwner;  // +0x034
    int m_rightGold;  // +0x038
    armyGroup m_leftArmyGroup;  // +0x03c
    armyGroup m_rightArmyGroup;  // +0x074
    town m_town;  // +0x0b0
    hero m_leftHeroData;  // +0x218
    hero m_rightHeroData;  // +0x6aa
};
SIZE(CCombatInitMsg, 0xb40);

// The sender computes the CRC over the file it splits into blocks.
// For a difference transfer that file is the compressed diff.dat.
class CGameTransmitInitMsg : public CNetMsg {
public:
    unsigned long m_fileSize;
    unsigned long m_fullGameCRC;
    unsigned long m_thisPlayerDead;
    bool m_isDiff;
    bool m_makeOrig;

    DC_ADDRESS(0x0bd0b4, 0x58)
    DC_LOC(295, 7)
    CGameTransmitInitMsg(unsigned long fileSize,
                         unsigned long fullGameCRC,
                         unsigned long thisPlayerDead,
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
SIZE(CGameTransmitInitMsg, 0x24);

// The receiver requests a missing block by its zero-based number.
class CGameTransmitReqMsg : public CNetMsg {
public:
    int m_blockNbr;

    DC_ADDRESS(0x0bd10c, 0x30)
    DC_LOC(312, 3)
    CGameTransmitReqMsg(int blockNbr)
        : CNetMsg(RS_GAME_TRANSMIT_REQ, sizeof(CGameTransmitReqMsg)),
          m_blockNbr(blockNbr)
    {
    }
};
SIZE(CGameTransmitReqMsg, 0x18);

// A block has a fixed header followed by only the bytes in this block.
// For a full block the sender uses the whole allocation.
//
//    byte  0          20          24         28                 1024
//          +----------+-----------+----------+----------------------+
//          | CNetMsg  | block no. | byte len | up to 996 data bytes |
//          +----------+-----------+----------+----------------------+
class CGameTransmitMainMsg : public CNetMsg {
public:
    unsigned long m_blockNbr;
    unsigned long m_blockSize;

    DC_ADDRESS(0x0bd13c, 0x48)
    DC_LOC(324, 11)
    static CGameTransmitMainMsg* CreateMsg(unsigned long maxSize)
    {
        unsigned char* pTemp =
            new unsigned char[sizeof(CGameTransmitMainMsg) + maxSize];
        memset(pTemp, 0, sizeof(CGameTransmitMainMsg) + maxSize);
        CGameTransmitMainMsg* pMsg =
            static_cast<CGameTransmitMainMsg*>(static_cast<void*>(pTemp));
        pMsg->m_subType = RS_GAME_TRANSMIT_MAIN;
        return pMsg;
    }

    DC_ADDRESS(0x0bd184, 0x44)
    DC_LOC(337, 12)
    void Update(unsigned char* pData, unsigned long blockSize)
    {
        m_blockSize = blockSize;
        // Evidence: Dreamcast retains the local buffer pointer here.
        unsigned char* pTemp =
            static_cast<unsigned char*>(static_cast<void*>(this));
        pTemp += sizeof(CGameTransmitMainMsg);
        memcpy(pTemp, pData, blockSize);
        m_size = GetSize();
    }

    DC_ADDRESS(0x0bd1c8, 0xe)
    DC_LOC(351, 4)
    unsigned long GetSize() { return m_blockSize + sizeof(*this); }

    DC_ADDRESS(0x0bd1d8, 0xc)
    DC_LOC(357, 3)
    unsigned char* GetData()
    {
        return static_cast<unsigned char*>(static_cast<void*>(this))
            + sizeof(*this);
    }

protected:
    CGameTransmitMainMsg();
};
SIZE(CGameTransmitMainMsg, 0x1c);

class CGameTransmitConfirmEndMsg : public CNetMsg {
public:

    DC_ADDRESS(0x0bd1e4, 0x28)
    DC_LOC(374, 2)
    CGameTransmitConfirmEndMsg()
        : CNetMsg(RS_GAME_XFER_CONFIRM_END,
                  sizeof(CGameTransmitConfirmEndMsg))
    {
    }
};
SIZE(CGameTransmitConfirmEndMsg, 0x14);

class CGameTransmitEndMsg : public CNetMsg {
public:
    int m_iMonthType;
    int m_iMonthTypeExtra;
    int m_iWeekType;
    int m_iWeekTypeExtra;
    unsigned long m_diffSize;

    DC_ADDRESS(0x0bd20c, 0x4c)
    DC_LOC(389, 7)
    CGameTransmitEndMsg(int iMonthType, int iMonthTypeExtra,
                        int iWeekType, int iWeekTypeExtra,
                        unsigned long diffSize)
        : CNetMsg(RS_GAME_TRANSMIT_END, sizeof(CGameTransmitEndMsg)),
          m_iMonthType(iMonthType),
          m_iMonthTypeExtra(iMonthTypeExtra),
          m_iWeekType(iWeekType),
          m_iWeekTypeExtra(iWeekTypeExtra),
          m_diffSize(diffSize)
    {
    }
};
SIZE(CGameTransmitEndMsg, 0x28);

// The chat entry widgets, messages and history use the same byte limit.
const int CHAT_LINE_LIMIT = 127;

class CChatMsg : public CNetMsg {
public:
    char m_sMsg[CHAT_LINE_LIMIT + 1];

    DC_ADDRESS(0x11f64c, 0x44)
    DC_LOC(405, 4)
    CChatMsg(const char* sMsg)
        : CNetMsg(RS_CHAT_MSG, 0)
    {
        // Retail bug: for 127 or more input bytes, strncpy leaves
        // no guaranteed terminator for GetSize.
        strncpy(m_sMsg, sMsg, CHAT_LINE_LIMIT);
        m_size = GetSize();
    }

    // Only the text and its terminator follow the header.
    DC_ADDRESS(0x11f690, 0x18)
    DC_LOC(411, 2)
    unsigned long GetSize()
    {
        return strlen(m_sMsg) + sizeof(CNetMsg) + 1;
    }
};

// The drop notice identifies the disconnected player in both the
// header and the payload.
class CPlayerDropMsg : public CNetMsg {
public:
    unsigned long m_dpid;

    DC_ADDRESS(0x11f6a8, 0x2c)
    DC_LOC(423, 4)
    CPlayerDropMsg(unsigned long dpid)
        : CNetMsg(RS_PLAYER_DROPPED, sizeof(CPlayerDropMsg)),
          m_dpid(dpid)
    {
        m_dpidFrom = dpid;
    }
};
SIZE(CPlayerDropMsg, 0x18);

class CSetAsHostMsg : public CNetMsg {
public:

    DC_ADDRESS(0x11f6d4, 0x20)
    DC_LOC(433, 2)
    CSetAsHostMsg() : CNetMsg(RS_SET_AS_HOST, sizeof(CSetAsHostMsg)) {}
};
SIZE(CSetAsHostMsg, 0x14);

// A turn update names the player by game position.
class CTurnUpdateMsg : public CNetMsg {
public:
    int m_gamePos;

    DC_ADDRESS(0x0201b8, 0x30)
    DC_LOC(444, 3)
    CTurnUpdateMsg(int gamePos)
        : CNetMsg(RS_TURN_UPDATE, sizeof(CTurnUpdateMsg)),
          m_gamePos(gamePos) {}
};
SIZE(CTurnUpdateMsg, 24);

class CPlayerDropUpdateMsg : public CNetMsg {
public:
    unsigned long m_dpidDropped;

    DC_ADDRESS(0x11f6f4, 0x28)
    DC_LOC(461, 3)
    CPlayerDropUpdateMsg(unsigned long dpidDropped)
        : CNetMsg(RS_PLAYER_DROP_UPDATE, sizeof(CPlayerDropUpdateMsg)),
          m_dpidDropped(dpidDropped) {}
};
SIZE(CPlayerDropUpdateMsg, 0x18);

class CPlayerDeadMsg : public CNetMsg {
public:
    int m_deadGuy;

    DC_ADDRESS(0x0e6f34, 0x28)
    DC_LOC(472, 3)
    CPlayerDeadMsg(int who)
        : CNetMsg(RS_PLAYER_DEAD, sizeof(CPlayerDeadMsg)),
          m_deadGuy(who) {}
};
SIZE(CPlayerDeadMsg, 0x18);

// Both skill arrays are sent in full, even when only one skill changes.
class CHeroLevelUpdateMsg : public CNetMsg {
public:
    int m_hero;  // +0x14
    signed char m_ssLevel[kNumSecSkills];  // +0x18
    signed char m_stats[kNumPrimarySkills];  // +0x34
    int m_numSSs;  // +0x38

    // Evidence: Dreamcast and Mac DoCombat both write the skill count
    // before copying the two arrays.
    DC_ADDRESS(0x09cb78, 0x58)
    DC_LOC(488, 7)
    CHeroLevelUpdateMsg(int hero, int numSSs,
                        signed char* ssLevel,
                        signed char* stats)
        : CNetMsg(RS_HERO_LEVEL_UPDATE, sizeof(CHeroLevelUpdateMsg))
    {
        m_hero = hero;
        m_numSSs = numSSs;
        memcpy(m_ssLevel, ssLevel, sizeof(m_ssLevel));
        memcpy(m_stats, stats, sizeof(m_stats));
    }
};
SIZE(CHeroLevelUpdateMsg, 0x3c);

// Send the map condition along with the player who won or lost.
class CPlayerWonMsg : public CNetMsg {
public:
    int m_winner;
    VictoryConditionStruct m_victoryConditionStruct;

    DC_ADDRESS(0x0e6f5c, 0x60)
    DC_LOC(505, 4)
    CPlayerWonMsg(int gamePos,
                  VictoryConditionStruct& victoryConditionStruct)
      : CNetMsg(RS_PLAYER_WON, sizeof(CPlayerWonMsg))
    {
        this->m_winner = gamePos;
        m_victoryConditionStruct = victoryConditionStruct;
    }
};
SIZE(CPlayerWonMsg, 0x64);

class CPlayerLostMsg : public CNetMsg {
public:
    int m_loser;
    LossConditionStruct m_lossConditionStruct;

    // Evidence: the loss condition is default-constructed before the
    // assignment in the constructor body.
    DC_ADDRESS(0x0e6fbc, 0x68)
    DC_LOC(519, 4)
    CPlayerLostMsg(int loser, LossConditionStruct& lossConditionStruct)
      : CNetMsg(RS_PLAYER_LOST, sizeof(CPlayerLostMsg))
    {
        this->m_loser = loser;
        m_lossConditionStruct = lossConditionStruct;
    }
};
SIZE(CPlayerLostMsg, 0x3c);

class CMapChange : public CNetMsg {
public:

    DC_ADDRESS(0x023154, 0x1c)
    DC_LOC(532, 2)
    CMapChange(eRS_Messages id, unsigned long size)
        : CNetMsg(id, size) {}
};

// The four-byte point follows three bytes of movement data. The
// message inherits four-byte alignment from CNetMsg.
//
//   byte  0             20    21    22    23         27   28
//         +-------------+-----+-----+-----+----------+----+
//         |   CNetMsg   |hero | dir |stop |  point   |pad |
//         +-------------+-----+-----+-----+----------+----+
//
// Evidence: Dreamcast also gives the message 28 bytes but places
// the padding before the point. Windows OnMoveHero reads the point
// at +0x17, and treats the hero ID as unsigned.
class CMCMoveHero : public CMapChange {
public:
    unsigned char m_heroId;
    signed char m_dir;
    signed char m_standEnd;
    type_point m_point;
    // @dc-inline-origin: 0x2d2e 0x7b526
    // SoD 3.1 /Od 0x4e8990 default-constructs the point and stores the four
    // fields in the body.
    CMCMoveHero(signed char heroId, signed char dir,
                signed char standEnd, type_point point)
        : CMapChange(RS_MOVE_HERO, sizeof(CMCMoveHero))
    {
        m_heroId = heroId;
        m_dir = dir;
        m_standEnd = standEnd;
        m_point = point;
    }
};
SIZE(CMCMoveHero, 0x1c);

// Teleport, removal and recruitment messages carry a full hero ID.
//
// Evidence: the three constructor names with THeroID fit the Chinese
// jump table. Dreamcast used signed char here.
class CMCTeleportHero : public CMapChange {
public:
    THeroID m_heroId;
    type_point m_point;

    DC_ADDRESS(0x023170, 0x54)
    DC_LOC(563, 4)
    CMCTeleportHero(THeroID heroId, type_point point)
        : CMapChange(RS_TELEPORT_HERO, sizeof(CMCTeleportHero))
    {
        m_heroId = heroId;
        m_point = point;
    }
};
SIZE(CMCTeleportHero, 0x1c);

// Mine and town IDs each use one byte. Their owner is a game position.
//
// Retail bug: the byte is signed, and a map can have more than 128 mines.
// When one of the later mines changes hands in a network game, the other
// computers get a negative number. They write the owner in front of the
// mine list, and the mine keeps its old owner there.
//
// Evidence: 0x482080 loads the number with MOVSX. game::ClaimMine at
// 0x4c66e0 uses it as an index without a test.
class CMCClaimMine : public CMapChange {
public:
    signed char m_mineId;
    int m_playerPos;

    DC_ADDRESS(0x08f2c8, 0x34)
    DC_LOC(577, 4)
    CMCClaimMine(signed char mineId, int playerPos)
        : CMapChange(RS_CLAIM_MINE, sizeof(CMCClaimMine))
    {
        m_mineId = mineId;
        m_playerPos = playerPos;
    }
};
SIZE(CMCClaimMine, 0x1c);

class CMCClaimTown : public CMapChange {
public:
    signed char m_townId;
    int m_playerPos;

    DC_ADDRESS(0x08f2fc, 0x34)
    DC_LOC(591, 4)
    CMCClaimTown(signed char townId, int playerPos)
        : CMapChange(RS_CLAIM_TOWN, sizeof(CMCClaimTown))
    {
        m_townId = townId;
        m_playerPos = playerPos;
    }
};
SIZE(CMCClaimTown, 0x1c);

class CMCClaimGenerator : public CMapChange {
public:
    int m_generatorId;
    int m_playerPos;

    DC_ADDRESS(0x0bd258, 0x38)
    DC_LOC(605, 4)
    CMCClaimGenerator(int generatorId, int playerPos)
        : CMapChange(RS_CLAIM_GENERATOR, sizeof(CMCClaimGenerator)),
          m_generatorId(generatorId), m_playerPos(playerPos) {}
};

class CMCClaimGarrison : public CMapChange {
public:
    int m_garrisonId;
    int m_playerPos;

    VA(0x004c23e0, 0x31)
    DC_ADDRESS(0x0bd290, 0x38)
    DC_LOC(619, 4)
    CMCClaimGarrison(int garrisonId, int playerPos)
        : CMapChange(RS_CLAIM_GARRISON, sizeof(CMCClaimGarrison)),
          m_garrisonId(garrisonId), m_playerPos(playerPos)
    {
    }
};

class CMCClaimShipYard : public CMapChange {
public:
    type_point m_point;
    int m_playerPos;

    DC_ADDRESS(0x0bd2c8, 0x6c)
    DC_LOC(633, 4)
    CMCClaimShipYard(type_point point, int playerPos)
        : CMapChange(RS_CLAIM_SHIPYARD, sizeof(CMCClaimShipYard))
    {
        m_point = point;
        m_playerPos = playerPos;
    }
};

class CMCBuildBoat : public CMapChange {
public:
    type_point m_point;
    int m_playerPos;

    DC_ADDRESS(0x0bd334, 0x6c)
    DC_LOC(649, 4)
    CMCBuildBoat(type_point point, int playerPos)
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

    DC_ADDRESS(0x09cbd0, 0x4c)
    DC_LOC(662, 3)
    CMCEraseObject(type_point point)
        : CMapChange(RS_ERASE_OBJECT, sizeof(CMCEraseObject))
    {
        m_point = point;
    }
};
SIZE(CMCEraseObject, 0x18);

class CMCDeadHero : public CMapChange {
public:
    THeroID m_heroId;
    type_point m_point;

    DC_ADDRESS(0x0d5964, 0x54)
    DC_LOC(675, 4)
    CMCDeadHero(THeroID heroId, type_point point)
        : CMapChange(RS_DEAD_HERO, sizeof(CMCDeadHero))
    {
        m_heroId = heroId;
        m_point = point;
    }
};
SIZE(CMCDeadHero, 0x1c);

class CMCRecruitHero : public CMapChange {
public:
    THeroID m_heroId;
    type_point m_point;
    int m_playerPos;

    DC_ADDRESS(0x09cc1c, 0x5c)
    DC_LOC(690, 5)
    CMCRecruitHero(THeroID heroId, type_point point, int playerPos)
        : CMapChange(RS_RECRUIT_HERO, sizeof(CMCRecruitHero))
    {
        m_heroId = heroId;
        m_point = point;
        m_playerPos = playerPos;
    }
};
SIZE(CMCRecruitHero, 0x20);

// The map change identifies the player by game position.
class CMCDeadPlayer : public CMapChange {
public:
    int m_playerPos;

    DC_ADDRESS(0x0e7024, 0x28)
    DC_LOC(705, 3)
    CMCDeadPlayer(int playerPos)
        : CMapChange(RS_DEAD_PLAYER, sizeof(CMCDeadPlayer)),
          m_playerPos(playerPos) {}
};
SIZE(CMCDeadPlayer, 0x18);

// A hero entering a garrison disappears from the adventure map.
class CMCHideHero : public CMapChange {
public:
    int m_heroId;

    DC_ADDRESS(0x0bd3a0, 0x30)
    DC_LOC(717, 3)
    CMCHideHero(int heroId)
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
    int m_playerPos;
    int m_range;

    DC_ADDRESS(0x09cc78, 0x5c)
    DC_LOC(731, 5)
    CSetVisibilityMsg(type_point point, int playerPos, int range)
        : CNetMsg(RS_SET_VISIBILITY, sizeof(CSetVisibilityMsg))
    {
        m_point = point;
        m_playerPos = playerPos;
        m_range = range;
    }
};
SIZE(CSetVisibilityMsg, 0x20);

class CResetVisibilityMsg : public CNetMsg {
public:
    type_point m_point;
    int m_playerPos;
    int m_range;

    DC_ADDRESS(0x09ccd4, 0x5c)
    DC_LOC(747, 5)
    CResetVisibilityMsg(type_point point, int playerPos, int range)
        : CNetMsg(RS_RESET_VISIBILITY, sizeof(CResetVisibilityMsg))
    {
        m_point = point;
        m_playerPos = playerPos;
        m_range = range;
    }
};
SIZE(CResetVisibilityMsg, 0x20);

class CEndPlacementPhaseMsg : public CNetMsg {
public:

    DC_ADDRESS(0x070aa4, 0x20)
    DC_LOC(758, 2)
    CEndPlacementPhaseMsg()
        : CNetMsg(RS_COMBAT_END_PLACEMENT,
                  sizeof(CEndPlacementPhaseMsg)) {}
};
SIZE(CEndPlacementPhaseMsg, 0x14);

class CCombatTypeMsg : public CNetMsg {
public:
    int m_quick;

    DC_ADDRESS(0x0e704c, 0x28)
    DC_LOC(770, 3)
    CCombatTypeMsg(int quick)
        : CNetMsg(RS_COMBAT_TYPE, sizeof(CCombatTypeMsg))
    {
        m_quick = quick;
    }
};
SIZE(CCombatTypeMsg, 0x18);

// A trade request sends a copy of both heroes. The two records
// follow the header in left-to-right order.
// Retail bug: a hero holds its custom biography as a std::string. For a hero
// that has one, the message carries an address in the sender's memory. The
// receiver keeps that address as its own text (HandleTradeRequestMsg) and
// can crash.
//
// Evidence: the string copy at 0x406868 only compares the use count in front
// of the text, then stores the pointer at 0x4068b5 and raises the count at
// 0x4068c7.
class CTradeRequestMsg : public CNetMsg {
public:
    hero m_left;
    hero m_right;

    DC_ADDRESS(0x09cd30, 0x90)
    DC_LOC(782, 4)
    CTradeRequestMsg(hero* left, hero* right)
        : CNetMsg(RS_TRADE_REQUEST, sizeof(CTradeRequestMsg))
    {
        m_left = *left;
        m_right = *right;
    }
};
SIZE(CTradeRequestMsg, 0x938);

class CPlayerActiveMsg : public CNetMsg {
public:

    DC_ADDRESS(0x11f71c, 0x20)
    DC_LOC(793, 2)
    CPlayerActiveMsg() : CNetMsg(RS_PLAYER_ACTIVE, sizeof(CPlayerActiveMsg)) {}
};
SIZE(CPlayerActiveMsg, 0x14);

// The lobby and the running game use different IDs for the same ping data.
class CPingMsg : public CNetMsg {
public:
    unsigned long m_pingTime;

    DC_ADDRESS(0x11f73c, 0x28)
    DC_LOC(804, 3)
    CPingMsg(unsigned long pingTime, eRS_Messages id)
        : CNetMsg(id, sizeof(CPingMsg)), m_pingTime(pingTime) {}
};
SIZE(CPingMsg, 0x18);

// Echo the sender's time so it can calculate the round trip.
class CPingResponseMsg : public CNetMsg {
public:
    unsigned long m_pingTime;

    DC_ADDRESS(0x11f764, 0x28)
    DC_LOC(815, 3)
    CPingResponseMsg(unsigned long pingTime, eRS_Messages id)
        : CNetMsg(id, sizeof(CPingResponseMsg)), m_pingTime(pingTime) {}
};
SIZE(CPingResponseMsg, 0x18);

// Only the gift includes an amount. The request names the resource.
class CGiftMsg : public CNetMsg {
public:
    int m_niceGuy;
    int m_resource;
    int m_qty;

    DC_ADDRESS(0x038070, 0x38)
    DC_LOC(828, 5)
    CGiftMsg(int niceGuy, int resource, int qty)
        : CNetMsg(RS_GIFT, sizeof(CGiftMsg)), m_niceGuy(niceGuy),
          m_resource(resource), m_qty(qty) {}
};
SIZE(CGiftMsg, 32);

class CGiftRequestMsg : public CNetMsg {
public:
    int m_greedyGuy;
    int m_resource;

    DC_ADDRESS(0x0380a8, 0x30)
    DC_LOC(842, 4)
    CGiftRequestMsg(int greedyGuy, int resource)
        : CNetMsg(RS_GIFT_REQUEST, sizeof(CGiftRequestMsg)),
          m_greedyGuy(greedyGuy),
          m_resource(resource) {}
};

SIZE(CGiftRequestMsg, 28);

class CSessionLostMsg : public CNetMsg {
public:

    DC_ADDRESS(0x11f78c, 0x20)
    DC_LOC(852, 2)
    CSessionLostMsg() : CNetMsg(RS_SESSION_LOST, sizeof(CSessionLostMsg)) {}
};
SIZE(CSessionLostMsg, 0x14);

// A normal win only needs the winning game position.
class CNormalWinMsg : public CNetMsg {
public:
    int m_gamePos;

    DC_ADDRESS(0x0e7074, 0x28)
    DC_LOC(862, 3)
    CNormalWinMsg(int gamePos) : CNetMsg(RS_NORMAL_WIN, sizeof(CNormalWinMsg))
    {
        this->m_gamePos = gamePos;
    }
};
SIZE(CNormalWinMsg, 0x18);

class CDestroyPlayerMsg : public CNetMsg {
public:
    unsigned long m_dpid;

    DC_ADDRESS(0x0bd3d0, 0x30)
    DC_LOC(873, 3)
    CDestroyPlayerMsg(unsigned long dpid)
        : CNetMsg(RS_DESTROY_PLAYER, sizeof(CDestroyPlayerMsg)),
          m_dpid(dpid)
    {
    }
};
SIZE(CDestroyPlayerMsg, 0x18);

// On the first pass, acknowledge blocks 0, 30, 60 and so on.
class CGameXferAckMsg : public CNetMsg {
public:

    DC_ADDRESS(0x0bd400, 0x28)
    DC_LOC(882, 2)
    CGameXferAckMsg()
        : CNetMsg(RS_GAME_TRANSMIT_ACK, sizeof(CGameXferAckMsg))
    {
    }
};
SIZE(CGameXferAckMsg, 0x14);

#endif  // HOMM3_NETMSG_H
