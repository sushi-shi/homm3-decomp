#ifndef HOMM3_DXPLAY_H
#define HOMM3_DXPLAY_H

#include <string.h>
#include "platform.h"

#include "array.h"

#include <dplay.h>
#include <dplobby.h>

class CDPlayConnection;
class CDPlayAddressElement;
class CDPlayGroup;
class CDPlayMsg;

class CDPlaySession;
template<class T> class CAutoArray;
// Game-facing player-kind domain, using the SDK discriminants.
enum EDPlayerType {
    DPLAY_PLAYER_TYPE_GROUP = DPPLAYERTYPE_GROUP,
    DPLAY_PLAYER_TYPE_PLAYER = DPPLAYERTYPE_PLAYER
};

class CDPlaySession {
public:
    unsigned long dwFlags;
    GUID guidInstance;
    GUID guidApp;
    unsigned long maxPlayers;
    unsigned long playerCount;
    char sessionName[128];
    char password[80];
    unsigned long dwUser1;
    unsigned long dwUser2;
    unsigned long dwUser3;
    unsigned long dwUser4;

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
        if (dwFlags & 0x20)
            return true;
        if (dwFlags & 1)
            return true;
        if (playerCount == maxPlayers)
            return true;
        return false;
    }

    bool IsPasswordProtected()
    {
        if (dwFlags & 0x400)
            return true;
        return false;
    }
};

class CDPlayConnection {
public:
    GUID guidSP;
    unsigned char* pConnection;
    char sName[128];
    unsigned long size;

    CDPlayConnection(const GUID* lpGuid, unsigned long connSize, void* lpConn,
        char* name)
    {
        guidSP = *lpGuid;
        size = connSize;
        pConnection = new unsigned char[connSize];
        memcpy(pConnection, lpConn, size);
        strcpy(sName, name);
    }

    ~CDPlayConnection()
    {
        delete [] pConnection;
    }
};

class CDPlayMsg {
public:
    unsigned char* pData;
    unsigned long dataSize;

    CDPlayMsg()
    {
        pData = NULL;
        dataSize = 0;
    }

    ~CDPlayMsg()
    {
        Destroy();
    }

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

    bool Destroy()
    {
        if (!pData)
            return false;
        delete[] pData;
        pData = NULL;
        dataSize = 0;
        return true;
    }

    // The null-data sentinel and the payload's first dword. The bytes are a
    // DirectPlay message.
    unsigned long GetId()
    {
        if (!pData)
            return 0xFFFFFFFF;
        return *static_cast<const unsigned long*>(static_cast<const void*>(pData));
    }

    bool SetMessage(void* data, unsigned long size);
};

// A 0x100-byte name (members.csv puts m_dpid at 256) followed by the
// DPID. The constructor is in-class.
class CDPlayPlayer {
public:
    CDPlayPlayer(char* sName, unsigned long dpid)
    {
        strcpy(m_sName, sName);
        m_dpid = dpid;
    }

    char* GetName() { return m_sName; }

    unsigned long GetId() { return m_dpid; }

protected:

    char m_sName[0x100];
    unsigned long m_dpid;
};

class CDPlayGroup : public CDPlayPlayer {
public:
    CDPlayGroup(char* sName, unsigned long dpid)
        : CDPlayPlayer(sName, dpid)
    {
    }
};

// The address-element records one DirectPlay SP address chunk EnumAddress splits
// out. AddAddressEnum news one per enumerated chunk.
class CDPlayAddressElement {
public:
    GUID m_guid;
    char* m_pData;
    unsigned long m_size;

    CDPlayAddressElement(const GUID* lpGuid, const void* pData,
        unsigned long dataSize)
    {
        m_guid = *lpGuid;
        m_size = dataSize;
        m_pData = new char[dataSize];
        memcpy(m_pData, pData, m_size);
    }

    ~CDPlayAddressElement()
    {
        delete [] m_pData;
    }
};

class CDPlay {
public:
    DPCAPS m_caps;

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
    virtual bool EnumGroups(CAutoArray<CDPlayGroup>* groups,
        GUID* instance, unsigned long dwFlags);
    virtual bool EnumPlayers(CAutoArray<CDPlayPlayer>* players,
        GUID* instance, unsigned long dwFlags);
    virtual bool EnumGroupPlayers(CAutoArray<CDPlayPlayer>* players,
        unsigned long groupId, GUID* instance, unsigned long dwFlags);

    virtual void SetGuid(GUID guid)
    {
        m_guid = guid;
    }

    virtual GUID* GetGuid()
    {
        return &m_guid;
    }

    long GetLastError() { return m_hRes; }
    virtual bool Send(void* lpData, unsigned long dwSize,
        unsigned long idFrom, unsigned long idTo, bool guaranteed);
    virtual bool SendChat(char* sMsg, unsigned long idFrom,
        unsigned long idTo);
    virtual bool Receive(unsigned long* pFromID, unsigned long* pToID,
        CDPlayMsg* pMsg, unsigned long dwFlags);
    virtual void GetErrorDesc(long error, char* sDesc);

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
    IDirectPlay4A* m_lpDP;
    GUID m_guid;
    long m_hRes;
    CAutoArray<CDPlaySession>* m_pSessionArray;
    CAutoArray<CDPlayConnection>* m_pConnectionArray;
    CAutoArray<CDPlayGroup>* m_pGroupArray;
    CAutoArray<CDPlayPlayer>* m_pPlayerArray;
    unsigned char m_connected;
    unsigned char m_inSession;
    bool m_isHost;

    virtual bool ReceiveMsg(unsigned long from, unsigned long to, CDPlayMsg* pMsg)
    {
        return true;
    }
    virtual bool ReceiveSystemMsg(
        unsigned long toID, CDPlayMsg* pMsg);

    virtual bool SysMsgAddGroupToGroup(DPMSG_ADDGROUPTOGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgAddPlayerToGroup(
        DPMSG_ADDPLAYERTOGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgChat(
        DPMSG_CHAT* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgDeleteGroupFromGroup(
        DPMSG_ADDGROUPTOGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgDeletePlayerFromGroup(
        DPMSG_ADDPLAYERTOGROUP* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgSecureMessage(
        DPMSG_SECUREMESSAGE* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgSessionLost(
        DPMSG_GENERIC* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgSetPlayerOrGroupData(
        DPMSG_SETPLAYERORGROUPDATA* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgSetPlayerOrGroupName(
        DPMSG_SETPLAYERORGROUPNAME* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgSetSessionDesc(
        DPMSG_SETSESSIONDESC* pSysMsg, unsigned long toID)
    {
        return true;
    }

    virtual bool SysMsgStartSession(
        DPMSG_STARTSESSION* pSysMsg, unsigned long toID)
    {
        return true;
    }
    virtual bool SysMsgHost(
        DPMSG_GENERIC* pSysMsg, unsigned long toID);
    virtual bool SysMsgCreatePlayerOrGroup(
        DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID);
    virtual bool SysMsgDestroyPlayerOrGroup(
        DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID);

public:
    // The DirectPlay enum trampolines are file-scope callbacks that forward to
    // these virtuals through the lpContext object.
    friend int __stdcall EnumSession(const DPSESSIONDESC2* lpDPSessionDesc, unsigned long* lpdwTimeOut, unsigned long dwFlags, void* lpContext);
    friend int __stdcall EnumConnectionsCallback(const GUID* lpguidSP, void* lpConnection, unsigned long dwConnectionSize, const DPNAME* lpName, unsigned long dwFlags, void* lpContext);
    friend int __stdcall EnumGroupsCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext);
    friend int __stdcall EnumPlayersCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext);

protected:
    // The DirectPlay enum trampolines are file-scope callbacks that forward to
    // these virtuals through the lpContext object.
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

class CDPlayLobby : public CDPlay {
public:
    CDPlayLobby();
    virtual ~CDPlayLobby();
    virtual bool Init();
    virtual bool RegisterApp(
        char* szAppName, char* fileName, char* commandLine,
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
        char* sName, struct _DPCOMPORTADDRESS* comportInfo);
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
        CAutoArray<CDPlayPlayer>* players, unsigned long groupId,
        GUID* instance, unsigned long dwFlags);
    virtual bool EnumAddress(
        void* pConn, unsigned long size,
        CAutoArray<CDPlayAddressElement>* pArray);
    virtual bool GetIPAddress(
        unsigned long dpid, char* sIPAddress);

    // Reachable by the EnumAddress file-scope callback.
    friend int __stdcall EnumAddressCallback(const GUID& guidDataType, unsigned long dwDataSize, const void* lpData, void* lpContext);

protected:
    IDirectPlayLobby3A* m_lpLobby;
    CAutoArray<CDPlayAddressElement>* m_pAddressArray;
    virtual bool HandleSystemLobbyMsg(
        unsigned long dwAppId, CDPlayMsg* pMsg);
    // Reachable by the EnumAddress file-scope callback.
    virtual bool AddAddressEnum(
        const GUID* guid, unsigned long dataSize, const void* pData);
};

#endif
