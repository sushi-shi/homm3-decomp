#ifndef HOMM3_DXPLAY_H
#define HOMM3_DXPLAY_H

#include <string.h>
#include "fixed_ints.h"
#include "platform.h"

#include "array.h"

#include <dplay.h>
#include <dplobby.h>

// Copy the session details while the enumeration callback owns the
// descriptor. The session name and password live in this record.
class CDPlaySession {
public:
    u32 dwFlags;
    GUID guidInstance;
    GUID guidApp;
    u32 maxPlayers;
    u32 playerCount;
    char sessionName[128];
    char password[80];
    u32 dwUser1;
    u32 dwUser2;
    u32 dwUser3;
    u32 dwUser4;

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

    bool IsPasswordProtected()
    {
        if (dwFlags & DPSESSION_PASSWORDREQUIRED)
            return true;
        return false;
    }
};

// A connection owns a copy of the service provider's address.
class CDPlayConnection {
public:
    GUID guidSP;
    u8* pConnection;
    char sName[128];
    u32 size;

    CDPlayConnection(const GUID* lpGuid, u32 connSize, const void* lpConn,
        const char* name)
    {
        guidSP = *lpGuid;
        size = connSize;
        pConnection = new u8[size];
        memcpy(pConnection, lpConn, size);
        strcpy(sName, name);
    }

    ~CDPlayConnection()
    {
        delete [] pConnection;
    }
};

// Incoming data and the size passed to the next DirectPlay read.
class CDPlayMsg {
public:
    u8* pData;
    u32 dataSize;

    CDPlayMsg()
    {
        pData = NULL;
        dataSize = 0;
    }

    ~CDPlayMsg()
    {
        Destroy();
    }

    // ReceiveLobbyMsg lets DirectPlay overwrite dataSize with the
    // requested size. Equality must still allocate a new buffer.
    bool AllocSize(u32 dSize)
    {
        if (dSize < dataSize)
            return true;
        if (pData)
            delete[] pData;
        pData = new u8[dSize];
        dataSize = dSize;
        return true;
    }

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
    u32 GetId()
    {
        if (!pData)
            return 0xFFFFFFFF;
        DPMSG_GENERIC* generic = reinterpret_cast<DPMSG_GENERIC*>(pData);
        return generic->dwType;
    }

    bool SetMessage(void* data, u32 size);
};

// UpdateCurrentPlayers reads the ID just beyond the 256-byte name.
class CDPlayPlayer {
public:
    CDPlayPlayer(char* sName, u32 dpid)
    {
        strcpy(m_sName, sName);
        m_dpid = dpid;
    }

    char* GetName() { return m_sName; }

    u32 GetId() { return m_dpid; }

protected:
    char m_sName[0x100];
    u32 m_dpid;
};

// Groups use the same name and ID fields as players.
class CDPlayGroup : public CDPlayPlayer {
public:
    CDPlayGroup(char* sName, u32 dpid)
        : CDPlayPlayer(sName, dpid)
    {
    }
};

// One component of a compound address. The record owns a copy of
// the bytes passed to EnumAddressCallback.
class CDPlayAddressElement {
public:
    GUID m_guid;
    u8* m_pData;
    u32 m_size;

    CDPlayAddressElement(const GUID* lpGuid, const void* pData,
        u32 dataSize)
    {
        m_guid = *lpGuid;
        m_size = dataSize;
        m_pData = new u8[m_size];
        memcpy(m_pData, pData, m_size);
    }

    ~CDPlayAddressElement()
    {
        delete [] m_pData;
    }
};

// The main menu and oldmain both call IsHost through slot 36.
class CDPlay {
public:
    DPCAPS m_caps;

    CDPlay();
    virtual ~CDPlay();
    virtual bool Init();
    virtual bool InitConnection(CDPlayConnection* pConnection);
    virtual bool HostSession(char* sessionName,
        u32 dwFlags, u32 maxPlayers, char* password);
    virtual bool JoinSession(GUID* lpSessionGuid, char* pPassword);
    virtual bool StartSession(u32 groupId);
    virtual bool CloseSession();
    virtual u32 CreatePlayer(char* sPlayerName, void* lpData,
        u32 dwSize, void* hEvent);
    virtual bool DestroyPlayer(u32 playerId);
    virtual u32 CreateGroup(char* sGroupName, void* pGroupData,
        u32 dwGroupDataSize, bool stagingArea);
    virtual bool DestroyGroup(u32 groupId);
    virtual bool DeleteGroupFromGroup(u32 dpidParent,
        u32 dpidGroup);
    virtual bool SetGroupName(u32 groupId, char* sShort,
        char* sLong, u32 dwFlags);
    virtual bool SetGroupData(u32 groupId, void* pData,
        u32 dwDataSize, u32 dwFlags);
    virtual bool SetPlayerName(u32 playerId,
        char* sShort, char* sLong, u32 dwFlags);
    virtual bool SetPlayerData(u32 playerId, void* pData,
        u32 dwDataSize, u32 dwFlags);
    virtual void* GetGroupData(u32 groupId, u32* pdwSize,
        u32 dwFlags);
    virtual bool GetGroupName(u32 groupId, char* sShort,
        i32 maxShort, char* sLong, i32 maxLong);
    virtual void* GetPlayerData(u32 playerId, u32* pdwSize,
        u32 dwFlags);
    virtual bool GetPlayerName(u32 playerId,
        char* sShort, i32 maxShort, char* sLong, i32 maxLong);
    virtual u32 CreateGroupInGroup(u32 dpidParent,
        char* sGroupName, void* pGroupData, u32 dataSize,
        bool stagingArea);
    virtual bool AddPlayerToGroup(u32 groupId,
        u32 playerId);
    virtual bool DeletePlayerFromGroup(u32 groupId,
        u32 playerId);
    virtual bool UpdateSessionDesc(DPSESSIONDESC2* lpSessionDesc);
    virtual DPSESSIONDESC2* GetCurrSession();
    virtual bool EnumConnections(
        CAutoArray<CDPlayConnection>* pConnectionArray);
    virtual bool EnumSessions(CAutoArray<CDPlaySession>* pSessionArray,
        u32 timeOut, u32 dwFlags);
    virtual bool EnumGroups(CAutoArray<CDPlayGroup>* pGroupArray,
        GUID* lpGuidInstance, u32 dwFlags);
    virtual bool EnumPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray,
        GUID* lpGuidInstance, u32 dwFlags);
    virtual bool EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray,
        u32 dpidGroup, GUID* lpGuidInstance, u32 dwFlags);

    virtual void SetGuid(GUID guid)
    {
        m_guid = guid;
    }

    virtual GUID* GetGuid()
    {
        return &m_guid;
    }

    i32 GetLastError() { return m_hRes; }
    virtual bool Send(void* lpData, u32 dwSize,
        u32 idFrom, u32 idTo, bool guaranteed);
    virtual bool SendChat(char* sMsg, u32 idFrom,
        u32 idTo);
    virtual bool Receive(u32* pFromID, u32* pToID,
        CDPlayMsg* pMsg, u32 dwFlags);
    virtual void GetErrorDesc(i32 error, char* sDesc);

    virtual bool IsHost()
    {
        return m_isHost;
    }
    virtual bool FlushReceiveQueue();
    virtual u8* GetPlayerAddress(
        u32 dpid, u32* pSize);
    virtual bool GetCaps(DPCAPS* dpCaps, bool guaranteed);
    virtual bool GetSendQueueSize(
        u32 from, u32 to,
        u32& numMsgs, u32& numBytes);
    virtual bool GetReceiveQueueSize(
        u32 from, u32 to,
        u32& numMsgs, u32& numBytes);

protected:
    IDirectPlay4A* m_lpDP;
    GUID m_guid;
    i32 m_hRes;
    CAutoArray<CDPlaySession>* m_pSessionArray;
    CAutoArray<CDPlayConnection>* m_pConnectionArray;
    CAutoArray<CDPlayGroup>* m_pGroupArray;
    CAutoArray<CDPlayPlayer>* m_pPlayerArray;
    // Only the constructor clears these two bytes. IsHost supplies the
    // third byte's type.
    u8 m_connected;
    u8 m_inSession;
    bool m_isHost;

    virtual bool ReceiveMsg(u32 from, u32 to, CDPlayMsg* pMsg)
    {
        return true;
    }
    virtual bool ReceiveSystemMsg(
        u32 toID, CDPlayMsg* pMsg);

    virtual bool SysMsgAddGroupToGroup(DPMSG_ADDGROUPTOGROUP* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgAddPlayerToGroup(
        DPMSG_ADDPLAYERTOGROUP* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgChat(
        DPMSG_CHAT* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgDeleteGroupFromGroup(
        DPMSG_DELETEGROUPFROMGROUP* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgDeletePlayerFromGroup(
        DPMSG_DELETEPLAYERFROMGROUP* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgSecureMessage(
        DPMSG_SECUREMESSAGE* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgSessionLost(
        DPMSG_SESSIONLOST* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgSetPlayerOrGroupData(
        DPMSG_SETPLAYERORGROUPDATA* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgSetPlayerOrGroupName(
        DPMSG_SETPLAYERORGROUPNAME* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgSetSessionDesc(
        DPMSG_SETSESSIONDESC* pSysMsg, u32 toID)
    {
        return true;
    }

    virtual bool SysMsgStartSession(
        DPMSG_STARTSESSION* pSysMsg, u32 toID)
    {
        return true;
    }
    virtual bool SysMsgHost(
        DPMSG_HOST* pSysMsg, u32 toID);
    virtual bool SysMsgCreatePlayerOrGroup(
        DPMSG_CREATEPLAYERORGROUP* pSysMsg, u32 toID);
    virtual bool SysMsgDestroyPlayerOrGroup(
        DPMSG_DESTROYPLAYERORGROUP* pSysMsg, u32 toID);

public:
    // DirectPlay passes this object back as lpContext. The callbacks
    // forward each result to the corresponding protected virtual.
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
        u32 dpid, const DPNAME* lpName, u32 dwFlags);
    virtual bool AddPlayerEnum(
        u32 dpid, const DPNAME* lpName, u32 dwFlags);
    virtual bool AddSessionEnum(
        const DPSESSIONDESC2* lpDPSessionDesc, u32 dwFlags);
    virtual bool AddConnectionEnum(
        const GUID* lpguidSP, void* lpConnection,
        u32 dwConnectionSize, const DPNAME* lpName,
        u32 dwFlags);
};

class CDPlayLobby : public CDPlay {
public:
    CDPlayLobby();
    virtual ~CDPlayLobby();
    virtual bool Init();
    virtual bool RegisterApp(
        char* szAppName, char* szFile, char* szCmd,
        GUID appGuid, char* executableName);
    DPLCONNECTION* GetConnectionSettings(
        u32 dwAppId, u32* pSize);
    bool SetConnectionSettings(
        u32 dwAppId, DPLCONNECTION* pConnection);
    bool Connect();
    bool SendStandardLobbyMsg(u32 dwAppId, void* pData,
        u32 dwSize);
    bool SendLobbyMsg(u32 dwAppId, void* pData, u32 dwSize);
    bool ReceiveLobbyMsg(u32 dwAppId, CDPlayMsg* pMsg);
    bool TestLobbied();
    CDPlayConnection* CreateTCPIPConnection(
        char* sIPAddress, const char* sName, CDPlayConnection* pConnAppend);
    CDPlayConnection* CreateIPXConnection(
        const char* sName, CDPlayConnection* pConnAppend);
    CDPlayConnection* CreateModemConnection(
        const char* sName, char* sPhoneNbr, char* sModemString);
    CDPlayConnection* CreateSerialConnection(
        const char* sName, struct _DPCOMPORTADDRESS* comPortInfo);
    virtual bool EnumLobbyConnections(
        CAutoArray<CDPlayConnection>* pConnectionArray);
    virtual bool SetGroupConnectionSettings(
        u32 dpidGroup, DPLCONNECTION* pConnection);
    virtual DPLCONNECTION* GetGroupConnectionSettings(
        u32 dpidGroup);
    virtual bool EnumGroupsInGroup(
        CAutoArray<CDPlayGroup>* pGroupArray,
        u32 dpidParent, u32 dwFlags);
    using CDPlay::EnumGroupPlayers;
    virtual bool EnumGroupPlayers(
        CAutoArray<CDPlayPlayer>* pPlayerArray,
        u32 dpidGroup, u32 dwFlags);
    virtual bool EnumGroupPlayersRemote(
        CAutoArray<CDPlayPlayer>* pPlayerArray, u32 dpidGroup,
        GUID* lpGuidInstance, u32 dwFlags);
    virtual bool EnumAddress(
        void* pConn, u32 size,
        CAutoArray<CDPlayAddressElement>* pArray);
    virtual bool GetIPAddress(
        u32 dpid, char* sIPAddress);

    friend int __stdcall EnumAddressCallback(const GUID& guidDataType,
        unsigned long dwDataSize, const void* lpData, void* lpContext);

protected:
    // Windows requests Lobby3A for RegisterApplication and ConnectEx.
    IDirectPlayLobby3A* m_lpLobby;
    CAutoArray<CDPlayAddressElement>* m_pAddressArray;
    virtual bool HandleSystemLobbyMsg(
        u32 dwAppId, CDPlayMsg* pMsg);
    virtual bool AddAddressEnum(
        const GUID* guid, u32 dataSize, const void* pData);

private:
    CDPlayConnection* CreateProviderConnection(const GUID& provider, const char* name,
        DPCOMPOUNDADDRESSELEMENT* elements, u32 count);
};

#endif
