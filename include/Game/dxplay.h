#ifndef HOMM3_DXPLAY_H
#define HOMM3_DXPLAY_H

#include "va.h"

#include <string.h>
#include "platform.h"

#include "array.h"

#include <dplay.h>
#include <dplobby.h>

SIZE(DPCAPS, 0x28);
SIZE(DPNAME, 0x10);
SIZE(DPSESSIONDESC2, 0x50);
SIZE(DPLCONNECTION, 0x28);
SIZE(DPMSG_CREATEPLAYERORGROUP, 0x30);
SIZE(DPAPPLICATIONDESC2, 0x38);

// Copy the session details while the enumeration callback owns the
// descriptor. The session name and password live in this record.
//
// Evidence: Dreamcast supplies the layout. HandleMPlayerLaunch reads guidInstance
// at +4 and the Windows session list tests the flags and player counts.
class CDPlaySession {
public:
    unsigned long dwFlags;  // +0x00
    GUID guidInstance;  // +0x04
    GUID guidApp;  // +0x14
    unsigned long maxPlayers;  // +0x24
    unsigned long playerCount;  // +0x28
    char sessionName[128];  // +0x2c
    char password[80];  // +0xac
    unsigned long dwUser1;  // +0xfc
    unsigned long dwUser2;  // +0x100
    unsigned long dwUser3;  // +0x104
    unsigned long dwUser4;  // +0x108

    DC_ADDRESS(0x08bca0, 0x8c)
    DC_LOC(57, 23)
    CDPlaySession(const DPSESSIONDESC2* lpSession)
    {
        if (lpSession) {
            dwFlags = lpSession->dwFlags;
            guidInstance = lpSession->guidInstance;
            guidApp = lpSession->guidApplication;
            maxPlayers = lpSession->dwMaxPlayers;
            playerCount = lpSession->dwCurrentPlayers;
            dwUser1 = lpSession->dwUser1;
            dwUser2 = lpSession->dwUser2;
            dwUser3 = lpSession->dwUser3;
            dwUser4 = lpSession->dwUser4;
            strcpy(sessionName, lpSession->lpszSessionNameA);
            if (lpSession->lpszPasswordA)
                strcpy(password, lpSession->lpszPasswordA);
            else
                password[0] = 0;
        }
    }

    VA(0x005112c0, 0x1C)
    DC_ADDRESS(0x101d58, 0x2a)
    DC_LOC(82, 9)
    bool IsJoinDisabled()
    {
        if (dwFlags & DPSESSION_JOINDISABLED)
            return true;
        if (dwFlags & DPSESSION_NEWPLAYERSDISABLED)
            return true;
        if (playerCount == maxPlayers)
            return true;
        return false;
    }

    DC_ADDRESS(0x101d84, 0x14)
    DC_LOC(96, 3)
    bool IsPasswordProtected()
    {
        if (dwFlags & DPSESSION_PASSWORDREQUIRED)
            return true;
        return false;
    }
};
SIZE(CDPlaySession, 0x10c);

// A connection owns a copy of the service provider's address.
//
// Dreamcast describes this record. Both Windows cleanup paths in
// remote::InitConnection delete the buffer at +0x10.
class CDPlayConnection {
public:
    GUID guidSP;  // +0x00
    unsigned char* pConnection;  // +0x10
    char sName[128];  // +0x14
    unsigned long size;  // +0x94

    DC_ADDRESS(0x08bd2c, 0x64)
    DC_LOC(113, 10)
    CDPlayConnection(const GUID* lpGuid, unsigned long connSize, void* lpConn,
        char* name)
    {
        guidSP = *lpGuid;
        size = connSize;
        pConnection = new unsigned char[size];
        memcpy(pConnection, lpConn, size);
        strcpy(sName, name);
    }

    DC_ADDRESS(0x08bd90, 0x18)
    DC_LOC(125, 3)
    ~CDPlayConnection()
    {
        delete [] pConnection;
    }
};
SIZE(CDPlayConnection, 0x98);

// Incoming data and the size passed to the next DirectPlay read.
class CDPlayMsg {
public:
    unsigned char* pData;
    unsigned long dataSize;

    DC_ADDRESS(0x08bda8, 0xa)
    DC_LOC(137, 6)
    CDPlayMsg()
    {
        pData = NULL;
        dataSize = 0;
    }

    // Evidence: The Mac destructor reads its pointer at +0x0c. Its correspondence
    // to the Windows two-word message remains uncertain.
    VA(0x00497790, 0x21)
    DC_ADDRESS(0x08bdb4, 0x18)
    DC_LOC(145, 3)
    ~CDPlayMsg()
    {
        Destroy();
    }

    // ReceiveLobbyMsg lets DirectPlay overwrite dataSize with the
    // requested size. Equality must still allocate a new buffer.
    DC_ADDRESS(0x08bdcc, 0x40)
    DC_LOC(150, 9)
    bool AllocSize(unsigned long dSize)
    {
        if (dSize < dataSize)
            return true;
        if (pData)
            delete[] pData;
        pData = new unsigned char[dSize];
        dataSize = dSize;
        return true;
    }

    DC_ADDRESS(0x08be0c, 0x2c)
    DC_LOC(164, 8)
    bool Destroy()
    {
        if (!pData)
            return false;
        delete[] pData;
        pData = NULL;
        dataSize = 0;
        return true;
    }

    // Every system packet begins with the message type.
    DC_ADDRESS(0x08be38, 0x10)
    DC_LOC(177, 8)
    unsigned long GetId()
    {
        if (!pData)
            return 0xFFFFFFFF;
        DPMSG_GENERIC* generic = reinterpret_cast<DPMSG_GENERIC*>(pData);
        return generic->dwType;
    }

    // Evidence: Dreamcast declares this method. No definition or call is known.
    bool SetMessage(void* data, unsigned long size);
};
SIZE(CDPlayMsg, 0x08);

// UpdateCurrentPlayers reads the ID just beyond the 256-byte name.
// Both offsets agree with the Dreamcast class.
class CDPlayPlayer {
public:
    DC_ADDRESS(0x08be48, 0x28)
    DC_LOC(203, 6)
    CDPlayPlayer(char* sName, unsigned long dpid)
    {
        strcpy(m_sName, sName);
        m_dpid = dpid;
    }

    DC_ADDRESS(0x14746c, 0xa)
    DC_LOC(210, 1)
    char* GetName() { return m_sName; }

    DC_ADDRESS(0x11f7ac, 0x8)
    DC_LOC(211, 1)
    unsigned long GetId() { return m_dpid; }

protected:
    char m_sName[0x100];  // +0x00
    unsigned long m_dpid;  // +0x100
};
SIZE(CDPlayPlayer, 0x104);

// Groups use the same name and ID fields as players.
//
// Dreamcast types 0x3d83 and 0x5447 show the public base with no
// further fields. AddGroupEnum expands the base constructor in Windows.
class CDPlayGroup : public CDPlayPlayer {
public:
    DC_ADDRESS(0x08be70, 0x1c)
    DC_LOC(231, 3)
    CDPlayGroup(char* sName, unsigned long dpid)
        : CDPlayPlayer(sName, dpid)
    {
    }
};
SIZE(CDPlayGroup, 0x104);

// One component of a compound address. The record owns a copy of
// the bytes passed to EnumAddressCallback.
class CDPlayAddressElement {
public:
    GUID m_guid;  // +0x00
    unsigned char* m_pData;  // +0x10
    unsigned long m_size;  // +0x14

    DC_ADDRESS(0x08be8c, 0x44)
    DC_LOC(244, 11)
    CDPlayAddressElement(const GUID* lpGuid, const void* pData,
        unsigned long dataSize)
    {
        m_guid = *lpGuid;
        m_size = dataSize;
        m_pData = new unsigned char[m_size];
        memcpy(m_pData, pData, m_size);
    }

    DC_ADDRESS(0x08bed0, 0x18)
    DC_LOC(257, 3)
    ~CDPlayAddressElement()
    {
        delete [] m_pData;
    }
};

// The Windows vtables preserve Dreamcast's virtual order. The main
// menu and oldmain both call IsHost through slot 36 (+0x90).
class CDPlay {
public:
    DPCAPS m_caps;  // +0x04

    CDPlay();
    virtual ~CDPlay();
    virtual bool Init();
    virtual bool InitConnection(CDPlayConnection* pConnection);
    virtual bool HostSession(char* sessionName,
        unsigned long dwFlags, unsigned long maxPlayers, char* password);
    virtual bool JoinSession(GUID* lpSessionGuid, char* pPassword);
    virtual bool StartSession(unsigned long groupId);
    virtual bool CloseSession();
    virtual unsigned long CreatePlayer(char* sPlayerName, void* lpData,
        unsigned long dwSize, void* hEvent);
    virtual bool DestroyPlayer(unsigned long playerId);
    virtual unsigned long CreateGroup(char* sGroupName, void* pGroupData,
        unsigned long dwGroupDataSize, bool stagingArea);
    virtual bool DestroyGroup(unsigned long groupId);
    virtual bool DeleteGroupFromGroup(unsigned long dpidParent,
        unsigned long dpidGroup);
    virtual bool SetGroupName(unsigned long groupId, char* sShort,
        char* sLong, unsigned long dwFlags);
    virtual bool SetGroupData(unsigned long groupId, void* pData,
        unsigned long dwDataSize, unsigned long dwFlags);
    virtual bool SetPlayerName(unsigned long playerId,
        char* sShort, char* sLong, unsigned long dwFlags);
    virtual bool SetPlayerData(unsigned long playerId, void* pData,
        unsigned long dwDataSize, unsigned long dwFlags);
    virtual void* GetGroupData(unsigned long groupId, unsigned long* pdwSize,
        unsigned long dwFlags);
    virtual bool GetGroupName(unsigned long groupId, char* sShort,
        int maxShort, char* sLong, int maxLong);
    virtual void* GetPlayerData(unsigned long playerId, unsigned long* pdwSize,
        unsigned long dwFlags);
    virtual bool GetPlayerName(unsigned long playerId,
        char* sShort, int maxShort, char* sLong, int maxLong);
    virtual unsigned long CreateGroupInGroup(unsigned long dpidParent,
        char* sGroupName, void* pGroupData, unsigned long dataSize,
        bool stagingArea);
    virtual bool AddPlayerToGroup(unsigned long groupId,
        unsigned long playerId);
    virtual bool DeletePlayerFromGroup(unsigned long groupId,
        unsigned long playerId);
    virtual bool UpdateSessionDesc(DPSESSIONDESC2* lpSessionDesc);
    virtual DPSESSIONDESC2* GetCurrSession();
    virtual bool EnumConnections(
        CAutoArray<CDPlayConnection>* pConnectionArray);
    virtual bool EnumSessions(CAutoArray<CDPlaySession>* pSessionArray,
        unsigned long timeOut, unsigned long dwFlags);
    virtual bool EnumGroups(CAutoArray<CDPlayGroup>* pGroupArray,
        GUID* lpGuidInstance, unsigned long dwFlags);
    virtual bool EnumPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray,
        GUID* lpGuidInstance, unsigned long dwFlags);
    virtual bool EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray,
        unsigned long dpidGroup, GUID* lpGuidInstance, unsigned long dwFlags);

    VA(0x00496c70, 0x21)
    DC_ADDRESS(0x08bee8, 0x1c)
    DC_LOC(371, 1)
    virtual void SetGuid(GUID guid)
    {
        m_guid = guid;
    }

    VA(0x00496ca0, 0x4)
    DC_ADDRESS(0x08bf04, 0x6)
    DC_LOC(372, 1)
    virtual GUID* GetGuid()
    {
        return &m_guid;
    }

    DC_ADDRESS(0x101d98, 0x6)
    DC_LOC(375, 1)
    long GetLastError() { return m_hRes; }
    virtual bool Send(void* lpData, unsigned long dwSize,
        unsigned long idFrom, unsigned long idTo, bool guaranteed);
    virtual bool SendChat(char* sMsg, unsigned long idFrom,
        unsigned long idTo);
    virtual bool Receive(unsigned long* pFromID, unsigned long* pToID,
        CDPlayMsg* pMsg, unsigned long dwFlags);
    virtual void GetErrorDesc(long error, char* sDesc);

    VA(0x00496cb0, 0x4)
    DC_ADDRESS(0x08bf0c, 0x8)
    DC_LOC(403, 1)
    virtual bool IsHost()
    {
        return m_isHost;
    }
    virtual bool FlushReceiveQueue();
    virtual unsigned char* GetPlayerAddress(
        unsigned long dpid, unsigned long* pSize);
    virtual bool GetCaps(DPCAPS* dpCaps, bool guaranteed);
    virtual bool GetSendQueueSize(
        unsigned long from, unsigned long to,
        unsigned long& numMsgs, unsigned long& numBytes);
    virtual bool GetReceiveQueueSize(
        unsigned long from, unsigned long to,
        unsigned long& numMsgs, unsigned long& numBytes);

protected:
    // Dreamcast field list 0x2a35 places these members before the
    // protected virtuals. Dreamcast uses IDirectPlay3. Windows requests
    // IDirectPlay4A in Init.
    IDirectPlay4A* m_lpDP;  // +0x2c
    GUID m_guid;  // +0x30
    long m_hRes;  // +0x40
    CAutoArray<CDPlaySession>* m_pSessionArray;  // +0x44
    CAutoArray<CDPlayConnection>* m_pConnectionArray;  // +0x48
    CAutoArray<CDPlayGroup>* m_pGroupArray;  // +0x4c
    CAutoArray<CDPlayPlayer>* m_pPlayerArray;  // +0x50
    // Only the constructor clears these two bytes. Dreamcast's type
    // records also admit bool. IsHost supplies the third byte's type.
    unsigned char m_connected;  // +0x54
    unsigned char m_inSession;  // +0x55
    bool m_isHost;  // +0x56

    VA(0x00496cc0, 0x5)
    DC_ADDRESS(0x08bf14, 0x4)
    DC_LOC(434, 1)  // DC stub
    virtual bool ReceiveMsg(unsigned long from, unsigned long to, CDPlayMsg* pMsg)
    {
        return true;
    }
    virtual bool ReceiveSystemMsg(
        unsigned long toID, CDPlayMsg* pMsg);

    VA(0x00496cd0, 0x5)
    DC_ADDRESS(0x08bf18, 0x4)
    DC_LOC(440, 1)  // DC stub
    virtual bool SysMsgAddGroupToGroup(DPMSG_ADDGROUPTOGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    // Complete folds the return-true handlers together. Dreamcast and
    // the Chinese SoD vtable retain a separate entry for each message.
    DC_ADDRESS(0x08bf1c, 0x4)
    DC_LOC(441, 1)  // DC stub
    virtual bool SysMsgAddPlayerToGroup(
        DPMSG_ADDPLAYERTOGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf20, 0x4)
    DC_LOC(442, 1)  // DC stub
    virtual bool SysMsgChat(
        DPMSG_CHAT* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf24, 0x4)
    DC_LOC(443, 1)  // DC stub
    virtual bool SysMsgDeleteGroupFromGroup(
        DPMSG_DELETEGROUPFROMGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf28, 0x4)
    DC_LOC(444, 1)  // DC stub
    virtual bool SysMsgDeletePlayerFromGroup(
        DPMSG_DELETEPLAYERFROMGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf2c, 0x4)
    DC_LOC(445, 1)  // DC stub
    virtual bool SysMsgSecureMessage(
        DPMSG_SECUREMESSAGE* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf30, 0x4)
    DC_LOC(446, 1)  // DC stub
    virtual bool SysMsgSessionLost(
        DPMSG_SESSIONLOST* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf34, 0x4)
    DC_LOC(447, 1)  // DC stub
    virtual bool SysMsgSetPlayerOrGroupData(
        DPMSG_SETPLAYERORGROUPDATA* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf38, 0x4)
    DC_LOC(448, 1)  // DC stub
    virtual bool SysMsgSetPlayerOrGroupName(
        DPMSG_SETPLAYERORGROUPNAME* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf3c, 0x4)
    DC_LOC(449, 1)  // DC stub
    virtual bool SysMsgSetSessionDesc(
        DPMSG_SETSESSIONDESC* pSysMsg, unsigned long toID)
    {
        return true;
    }

    DC_ADDRESS(0x08bf40, 0x4)
    DC_LOC(450, 1)  // DC stub
    virtual bool SysMsgStartSession(
        DPMSG_STARTSESSION* pSysMsg, unsigned long toID)
    {
        return true;
    }
    virtual bool SysMsgHost(
        DPMSG_HOST* pSysMsg, unsigned long toID);
    virtual bool SysMsgCreatePlayerOrGroup(
        DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID);
    virtual bool SysMsgDestroyPlayerOrGroup(
        DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID);

public:
    // DirectPlay passes this object back as lpContext. The callbacks
    // forward each result to the corresponding protected virtual.
    //
    // Dreamcast 0x8bbc4..0x8bc28 and Windows 0x499e50..0x499ed0 agree
    // on the four targets at slots 58..61.
    friend int __stdcall EnumSession(const DPSESSIONDESC2* lpDPSessionDesc,
        unsigned long* lpdwTimeOut, unsigned long dwFlags, void* lpContext);
    friend int __stdcall EnumConnectionsCallback(const GUID* lpguidSP,
        void* lpConnection, unsigned long dwConnectionSize,
        const DPNAME* lpName, unsigned long dwFlags, void* lpContext);
    friend int __stdcall EnumGroupsCallback(unsigned long dpid,
        unsigned long dwPlayerType, const DPNAME* lpName,
        unsigned long dwFlags, void* lpContext);
    friend int __stdcall EnumPlayersCallback(unsigned long dpid,
        unsigned long dwPlayerType, const DPNAME* lpName,
        unsigned long dwFlags, void* lpContext);

protected:
    virtual bool AddGroupEnum(
        unsigned long dpid, const DPNAME* lpName, unsigned long dwFlags);
    virtual bool AddPlayerEnum(
        unsigned long dpid, const DPNAME* lpName, unsigned long dwFlags);
    virtual bool AddSessionEnum(
        const DPSESSIONDESC2* lpDPSessionDesc, unsigned long dwFlags);
    virtual bool AddConnectionEnum(
        const GUID* lpguidSP, void* lpConnection,
        unsigned long dwConnectionSize, const DPNAME* lpName,
        unsigned long dwFlags);
};
SIZE(CDPlay, 0x58);

// Windows keeps the two lobby pointers at the Dreamcast offsets
// immediately after the CDPlay base.
class CDPlayLobby : public CDPlay {
public:
    CDPlayLobby();
    virtual ~CDPlayLobby();
    virtual bool Init();
    virtual bool RegisterApp(
        char* szAppName, char* szFile, char* szCmd,
        GUID appGuid, char* executableName);
    DPLCONNECTION* GetConnectionSettings(
        unsigned long dwAppId, unsigned long* pSize);
    bool SetConnectionSettings(
        unsigned long dwAppId, DPLCONNECTION* pConnection);
    bool Connect();
    bool SendStandardLobbyMsg(unsigned long dwAppId, void* pData,
        unsigned long dwSize);
    bool SendLobbyMsg(unsigned long dwAppId, void* pData, unsigned long dwSize);
    bool ReceiveLobbyMsg(unsigned long dwAppId, CDPlayMsg* pMsg);
    bool TestLobbied();
    CDPlayConnection* CreateTCPIPConnection(
        char* sIPAddress, char* sName, CDPlayConnection* pConnAppend);
    CDPlayConnection* CreateIPXConnection(
        char* sName, CDPlayConnection* pConnAppend);
    CDPlayConnection* CreateModemConnection(
        char* sName, char* sPhoneNbr, char* sModemString);
    CDPlayConnection* CreateSerialConnection(
        char* sName, struct _DPCOMPORTADDRESS* comPortInfo);
    virtual bool EnumLobbyConnections(
        CAutoArray<CDPlayConnection>* pConnectionArray);
    virtual bool SetGroupConnectionSettings(
        unsigned long dpidGroup, DPLCONNECTION* pConnection);
    virtual DPLCONNECTION* GetGroupConnectionSettings(
        unsigned long dpidGroup);
    virtual bool EnumGroupsInGroup(
        CAutoArray<CDPlayGroup>* pGroupArray,
        unsigned long dpidParent, unsigned long dwFlags);
    virtual bool EnumGroupPlayers(
        CAutoArray<CDPlayPlayer>* pPlayerArray,
        unsigned long dpidGroup, unsigned long dwFlags);
    virtual bool EnumGroupPlayersRemote(
        CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup,
        GUID* lpGuidInstance, unsigned long dwFlags);
    virtual bool EnumAddress(
        void* pConn, unsigned long size,
        CAutoArray<CDPlayAddressElement>* pArray);
    virtual bool GetIPAddress(
        unsigned long dpid, char* sIPAddress);

    // Dreamcast 0x8bba4 and Windows 0x499e20 forward to AddAddressEnum.
    friend int __stdcall EnumAddressCallback(const GUID& guidDataType,
        unsigned long dwDataSize, const void* lpData, void* lpContext);

protected:
    // Dreamcast uses IDirectPlayLobby2. Windows requests Lobby3A for
    // RegisterApplication and ConnectEx.
    IDirectPlayLobby3A* m_lpLobby;  // +0x58
    CAutoArray<CDPlayAddressElement>* m_pAddressArray;  // +0x5c
    virtual bool HandleSystemLobbyMsg(
        unsigned long dwAppId, CDPlayMsg* pMsg);
    virtual bool AddAddressEnum(
        const GUID* guid, unsigned long dataSize, const void* pData);
};
SIZE(CDPlayLobby, 0x60);

#endif  /* HOMM3_DXPLAY_H */
