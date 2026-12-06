#ifndef HOMM3_NETMSG_H
#define HOMM3_NETMSG_H

#include "hero.h"
#include "struct.h"
#include "victorylossconditions.h"

// The numbering transfers whole, so a subtype constant can be named from
// it.
enum eRS_Messages {
    RS_COMBAT_MAIN = 1006,
    RS_COMBAT_END_PLACEMENT = 1008,
    RS_COMBAT_TYPE = 0x3f1,
    RS_SET_VISIBILITY = 0x3fd,
    RS_RESET_VISIBILITY = 0x3fe,
    RS_MOVE_HERO = 0x41a,
    RS_TELEPORT_HERO = 0x41b,
    RS_CLAIM_MINE = 0x41c,
    RS_CLAIM_TOWN = 0x41d,
    RS_CLAIM_GENERATOR = 0x41e,
    RS_CLAIM_GARRISON = 0x41f,
    RS_CLAIM_SHIPYARD = 0x420,
    RS_BUILD_BOAT = 0x421,
    RS_ERASE_OBJECT = 0x422,
    RS_DEAD_HERO = 0x423,
    RS_RECRUIT_HERO = 0x424,
    RS_DEAD_PLAYER = 0x425,
    RS_HIDE_HERO = 0x426,
    RS_GAME_TRANSMIT_INIT = 1000,
    RS_GAME_TRANSMIT_MAIN = 1001,
    RS_GAME_TRANSMIT_REQ = 1002,
    RS_GAME_TRANSMIT_END = 1003,
    RS_DESTROY_PLAYER = 1079,
    RS_GAME_TRANSMIT_ACK = 1080,
    RS_GAME_XFER_CONFIRM_END = 1081,
    RS_CHAT_MSG = 1004,
    RS_COMBAT_INIT = 1005,
    RS_PLAYER_DROPPED = 1014,
    RS_TURN_UPDATE = 1016,
    RS_PLAYER_DROP_UPDATE = 1017,
    RS_PLAYER_DEAD = 1018,
    RS_PLAYER_WON = 1019,
    RS_PLAYER_LOST = 1020,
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
    RS_GAME_TRANSMIT_PENDING = 1082,
    RS_GAME_HEADER_INFO_INIT_EX = 1083,
    RS_HEADERS_REQUEST = 1084,
    RS_MAP_CHANGE_START = 1049,
    RS_MAP_CHANGE_END = 1063,
    RS_TRADE_REQUEST = 1064,
    RS_TRADE_REQUEST_DONE = 1065,
    RS_HERO_UPDATE = 1066,
    RS_GIVE_ME_STUFF = 1070,
    RS_PLAYER_ACTIVE = 1071,
    // SendChat's ping command constructs the next two rungs directly.
    RS_PING = 1072,
    // The answer CDPlayHeroes::HandleLowLevelMsg sends straight back at
    // the DirectPlay layer.
    RS_PING_RESPONSE = 1073,
    // Both transfer receiver and ready-player dispatcher consume this rung.
    RS_SET_AS_HOST = 1015,
    // The two consecutive ready-handshake records constructed by
    // CWaitForReadyPlayersDlg.
    RS_HERO_LEVEL_UPDATE = 1011,
    RS_READY_TO_PLAY = 1012,
    RS_ALL_READY_TO_PLAY = 1013,
    // The lobby keepalive pair; singleselectionwindow's OnPingMsg builds a
    // CPingResponseMsg, whose ctor takes this enum.
    RS_SETUP_PING = 1047,
    RS_SETUP_PING_RESPONSE = 1048,
    RS_GIFT = 1074,
    RS_GIFT_REQUEST = 1075,
    RS_SESSION_LOST = 1076,
    RS_NORMAL_WIN = 1078
};

// Network transfer wire limits shared by the sender and receiver.
enum EGameTransmitLimits {
    GAME_TRANSMIT_MESSAGE_SIZE = 1024,
    GAME_TRANSMIT_PAYLOAD_SIZE = 996,
    GAME_TRANSMIT_TIMEOUT = 30000
};

class CNetMsg {
public:
    int m_from;
    unsigned long m_dpidFrom;
    eRS_Messages m_subType;
    unsigned long m_size;
    unsigned long m_UncompressedSize;

    CNetMsg(eRS_Messages subType, unsigned long size)
    {
        this->m_subType = subType;
        m_from = -1;
        this->m_size = size;
        m_dpidFrom = 0;
        m_UncompressedSize = 0;
    }

    bool IsCompressed()
    {
        return m_UncompressedSize && m_UncompressedSize != m_size;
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

class CCombatMainMsg : public CNetMsg {
public:
    int m_nextAction;
    int m_nextActionExtra;
    int m_nextActionGridIndex;
    int m_nextActionGridIndex2;
    int m_seed;

    CCombatMainMsg(int nextAction, int nextActionExtra,
                   int nextActionGridIndex, int nextActionGridIndex2,
                   int seed)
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

class t_complex_net_message {
public:
    // The no-subtype form; singleselectionwindow's received-row message
    // constructs through it.
    t_complex_net_message();
    t_complex_net_message(eRS_Messages subType);
    virtual bool read(TAbstractFile* infile) = 0;
    virtual bool write(TAbstractFile* outfile) const = 0;
    bool readMessage(CNetMsg* netMsg);
    unsigned char send(int toWho, bool compressMsg,
                                    bool guaranteed);
    bool sendToDPID(unsigned long dpid, bool compressMsg,
                                    bool guaranteed);
    CNetMsg m_netmsg;
};

class CCombatInitMsg : public t_complex_net_message {
public:

    CCombatInitMsg()
        : t_complex_net_message(RS_COMBAT_INIT)
    {
        m_point = type_point(0, 0, 0);
        m_leftHero = 0;
        m_rightTown = 0;
        m_rightHero = 0;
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
    virtual bool write(TAbstractFile* outfile) const;
    type_point m_point;
    unsigned char m_leftHero;
    unsigned char m_rightTown;
    unsigned char m_rightHero;
    int m_seed;
    int m_winner;
    bool m_retreatWin;
    bool m_combatSurrender;
    int m_leftOwner;
    int m_leftGold;
    int m_rightOwner;
    int m_rightGold;
    armyGroup m_leftArmyGroup;
    armyGroup m_rightArmyGroup;
    town m_town;
    hero m_leftHeroData;
    hero m_rightHeroData;
};

class CGameTransmitInitMsg : public CNetMsg {
public:
    unsigned long m_fileSize;
    unsigned long m_fullGameCRC;
    unsigned long m_thisPlayerDead;
    bool m_isDiff;
    bool m_makeOrig;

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

class CGameTransmitReqMsg : public CNetMsg {
public:
    int m_blockNbr;

    CGameTransmitReqMsg(int blockNbr)
        : CNetMsg(RS_GAME_TRANSMIT_REQ, sizeof(CGameTransmitReqMsg)),
          m_blockNbr(blockNbr)
    {
    }
};

class CGameTransmitMainMsg : public CNetMsg {
public:
    unsigned long m_blockNbr;
    unsigned long m_blockSize;

    static CGameTransmitMainMsg* CreateMsg(unsigned long maxSize)
    {
        // The byte buffer is zeroed before the message subtype is assigned.
        unsigned char* pTemp = static_cast<unsigned char*>(
            ::operator new(sizeof(CGameTransmitMainMsg) + maxSize));
        memset(pTemp, 0, sizeof(CGameTransmitMainMsg) + maxSize);
        CGameTransmitMainMsg* pMsg =
            static_cast<CGameTransmitMainMsg*>(static_cast<void*>(pTemp));
        pMsg->m_subType = RS_GAME_TRANSMIT_MAIN;
        return pMsg;
    }

    void Update(unsigned char* pData, unsigned long blockSize)
    {
        m_blockSize = blockSize;
        unsigned char* pTemp =
            static_cast<unsigned char*>(static_cast<void*>(this))
            + sizeof(CGameTransmitMainMsg);
        memcpy(pTemp, pData, blockSize);
        m_size = GetSize();
    }

    unsigned long GetSize() { return m_blockSize + sizeof(*this); }

    unsigned char* GetData()
    {
        return static_cast<unsigned char*>(static_cast<void*>(this))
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
    int m_iMonthType;
    int m_iMonthTypeExtra;
    int m_iWeekType;
    int m_iWeekTypeExtra;
    unsigned long m_diffSize;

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

class CChatMsg : public CNetMsg {
public:
    char m_sMsg[128];

    CChatMsg(const char* sMsg)
        : CNetMsg(RS_CHAT_MSG, 0)
    {
        strncpy(m_sMsg, sMsg, 127);
        m_size = GetSize();
    }

    // The wire extent; readers consume only the address of m_text.
    unsigned long GetSize()
    {
        return strlen(m_sMsg) + sizeof(CNetMsg) + 1;
    }
};

class CPlayerDropMsg : public CNetMsg {
public:
    unsigned long m_dpid;

    CPlayerDropMsg(unsigned long dpid)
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

class CPlayerDroppedMsg : public CNetMsg {
public:
    int m_gamePos;
};

class CTurnUpdateMsg : public CNetMsg {
public:
    int m_gamePos;

    CTurnUpdateMsg(int gamePos)
        : CNetMsg(RS_TURN_UPDATE, sizeof(CTurnUpdateMsg)),
          m_gamePos(gamePos) {}
};

class CPlayerDropUpdateMsg : public CNetMsg {
public:
    unsigned long m_dpidDropped;

    CPlayerDropUpdateMsg(unsigned long dpidDropped)
        : CNetMsg(RS_PLAYER_DROP_UPDATE, sizeof(CPlayerDropUpdateMsg)),
          m_dpidDropped(dpidDropped) {}
};

class CPlayerDeadMsg : public CNetMsg {
public:
    int m_deadGuy;

    CPlayerDeadMsg(int who)
        : CNetMsg(RS_PLAYER_DEAD, sizeof(CPlayerDeadMsg)),
          m_deadGuy(who) {}
};

class CHeroLevelUpdateMsg : public CNetMsg {
public:
    int m_hero;
    signed char m_ssLevel[kNumSecSkills];
    signed char m_stats[kNumPrimarySkills];
    int m_numSSs;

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

// The two remote win/loss messages have one sender/loser dword between the
// common 0x14-byte CNetMsg base and their respective condition records.
class CPlayerWonMsg : public CNetMsg {
public:
    int m_winner;
    VictoryConditionStruct m_victoryConditionStruct;

    CPlayerWonMsg(int gamePos,
                  VictoryConditionStruct& victoryConditionStruct)
      : CNetMsg(RS_PLAYER_WON, sizeof(CPlayerWonMsg))
    {
        this->m_winner = gamePos;
        m_victoryConditionStruct = victoryConditionStruct;
    }
};

class CPlayerLostMsg : public CNetMsg {
public:
    int m_loser;
    LossConditionStruct m_lossConditionStruct;

    // The member's own default constructor runs before the body's
    // assignment.
    CPlayerLostMsg(int loser, LossConditionStruct& lossConditionStruct)
      : CNetMsg(RS_PLAYER_LOST, sizeof(CPlayerLostMsg))
    {
        this->m_loser = loser;
        m_lossConditionStruct = lossConditionStruct;
    }
};

class CMapChange : public CNetMsg {
public:

    CMapChange(eRS_Messages id, unsigned long size)
        : CNetMsg(id, size) {}
};

#pragma pack(push, 1)
class CMCMoveHero : public CMapChange {
public:
    unsigned char m_heroId;
    signed char m_dir;
    signed char m_standEnd;
    type_point m_point;
    CMCMoveHero(signed char heroId, signed char direction,
                signed char standEnd, type_point point)
        : CMapChange(RS_MOVE_HERO, 0x1c),
          m_heroId(heroId), m_dir(direction), m_standEnd(standEnd),
          m_point(point) {}
};
#pragma pack(pop)

class CMCTeleportHero : public CMapChange {
public:
    int m_heroId;
    type_point m_point;

    CMCTeleportHero(int id, type_point location)
        : CMapChange(RS_TELEPORT_HERO, 0x1c)
    {
        m_heroId = id;
        m_point = location;
    }
};

class CMCClaimMine : public CMapChange {
public:
    signed char m_mineId;
    int m_playerPos;

    CMCClaimMine(signed char mineId, int playerPos)
        : CMapChange(RS_CLAIM_MINE, sizeof(CMCClaimMine))
    {
        m_mineId = mineId;
        m_playerPos = playerPos;
    }
};

class CMCClaimTown : public CMapChange {
public:
    signed char m_townId;
    int m_playerPos;

    CMCClaimTown(signed char townId, int playerPos)
        : CMapChange(RS_CLAIM_TOWN, sizeof(CMCClaimTown))
    {
        m_townId = townId;
        m_playerPos = playerPos;
    }
};

class CMCClaimGenerator : public CMapChange {
public:
    int m_generatorId;
    int m_playerPos;

    CMCClaimGenerator(int generatorId, int playerPos)
        : CMapChange(RS_CLAIM_GENERATOR, sizeof(CMCClaimGenerator)),
          m_generatorId(generatorId), m_playerPos(playerPos) {}
};

class CMCClaimGarrison : public CMapChange {
public:
    int m_garrisonId;
    int m_playerPos;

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

    CMCBuildBoat(type_point point, int playerPos)
        : CMapChange(RS_BUILD_BOAT, sizeof(CMCBuildBoat))
    {
        m_point = point;
        m_playerPos = playerPos;
    }
};

// advManager::EraseObj builds it on the stack and hands it straight to
// SendMapChange, which fixes the 0x18 extent and the 0x422 subtype - the
// value that sits between RS_BUILD_BOAT and RS_TELEPORT_HERO in the same
// ladder.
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
    int m_heroId;
    type_point m_point;

    CMCDeadHero(int id, type_point location)
        : CMapChange(RS_DEAD_HERO, sizeof(CMCDeadHero))
    {
        m_heroId = id;
        m_point = location;
    }
};

class CMCRecruitHero : public CMapChange {
public:
    int m_heroId;
    type_point m_point;
    int m_playerPos;

    CMCRecruitHero(int id, type_point location, int player)
        : CMapChange(RS_RECRUIT_HERO, sizeof(CMCRecruitHero))
    {
        m_heroId = id;
        m_point = location;
        m_playerPos = player;
    }
};

class CMCDeadPlayer : public CMapChange {
public:
    int m_playerPos;

    CMCDeadPlayer(int playerPos)
        : CMapChange(RS_DEAD_PLAYER, sizeof(CMCDeadPlayer)),
          m_playerPos(playerPos) {}
};

class CMCHideHero : public CMapChange {
public:
    int m_heroId;

    CMCHideHero(int heroId)
        : CMapChange(RS_HIDE_HERO, sizeof(CMCHideHero))
    {
        this->m_heroId = heroId;
    }
};

class CSetVisibilityMsg : public CNetMsg {
public:
    type_point m_point;
    int m_playerPos;
    int m_range;

    CSetVisibilityMsg(type_point point, int playerPos, int range)
        : CNetMsg(RS_SET_VISIBILITY, sizeof(CSetVisibilityMsg))
    {
        m_point = point;
        m_playerPos = playerPos;
        m_range = range;
    }
};

// CResetVisibilityMsg is CSetVisibilityMsg with the opposite subtype and
// nothing else changed.
class CResetVisibilityMsg : public CNetMsg {
public:
    type_point m_point;
    int m_playerPos;
    int m_range;

    CResetVisibilityMsg(type_point point, int playerPos, int range)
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
    int m_quick;

    CCombatTypeMsg(int quick)
        : CNetMsg(RS_COMBAT_TYPE, sizeof(CCombatTypeMsg))
    {
        m_quick = quick;
    }
};

class CTradeRequestMsg : public CNetMsg {
public:
    hero m_left;
    hero m_right;

    CTradeRequestMsg(hero* left, hero* right)
        : CNetMsg(RS_TRADE_REQUEST, sizeof(CTradeRequestMsg))
    {
        m_left = *left;
        m_right = *right;
    }
};

class CPlayerActiveMsg : public CNetMsg {
public:

    CPlayerActiveMsg() : CNetMsg(RS_PLAYER_ACTIVE, sizeof(CPlayerActiveMsg)) {}
};

class CPingMsg : public CNetMsg {
public:
    unsigned long m_pingTime;

    CPingMsg(unsigned long pingTime, eRS_Messages id)
        : CNetMsg(id, sizeof(CPingMsg)), m_pingTime(pingTime) {}
};

class CPingResponseMsg : public CNetMsg {
public:
    unsigned long m_pingTime;

    CPingResponseMsg(unsigned long pingTime, eRS_Messages id)
        : CNetMsg(id, sizeof(CPingResponseMsg)), m_pingTime(pingTime) {}
};

// The two gift messages extend the shared 20-byte network-message head.
class CGiftMsg : public CNetMsg {
public:
    int m_niceGuy;
    int m_resource;
    int m_qty;

    CGiftMsg(int niceGuy, int resource, int qty)
        : CNetMsg(RS_GIFT, sizeof(CGiftMsg)), m_niceGuy(niceGuy),
          m_resource(resource), m_qty(qty) {}
};

class CGiftRequestMsg : public CNetMsg {
public:
    int m_greedyGuy;
    int m_resource;

    CGiftRequestMsg(int greedyGuy, int resource)
        : CNetMsg(RS_GIFT_REQUEST, sizeof(CGiftRequestMsg)),
          m_greedyGuy(greedyGuy),
          m_resource(resource) {}
};

class CSessionLostMsg : public CNetMsg {
public:

    CSessionLostMsg() : CNetMsg(RS_SESSION_LOST, sizeof(CSessionLostMsg)) {}
};

// The normal-win notification carries only the winning network game slot.
class CNormalWinMsg : public CNetMsg {
public:
    int m_gamePos;

    CNormalWinMsg(int gamePos) : CNetMsg(RS_NORMAL_WIN, sizeof(CNormalWinMsg))
    {
        this->m_gamePos = gamePos;
    }
};

class CDestroyPlayerMsg : public CNetMsg {
public:
    unsigned long m_dpid;

    CDestroyPlayerMsg(unsigned long dpid)
        : CNetMsg(RS_DESTROY_PLAYER, sizeof(CDestroyPlayerMsg)),
          m_dpid(dpid)
    {
    }
};

class CGameXferAckMsg : public CNetMsg {
public:

    CGameXferAckMsg()
        : CNetMsg(RS_GAME_TRANSMIT_ACK, sizeof(CGameXferAckMsg))
    {
    }
};

#endif
