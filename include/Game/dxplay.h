#ifndef HOMM3_DXPLAY_H
#define HOMM3_DXPLAY_H

#include <string.h>
#include "platform.h"

#include "array.h"

#include <dplay.h>
#include <dplobby.h>

// Copy the session details while the enumeration callback owns the
// descriptor. The session name and password live in this record.
class CDPlaySession {
public:
    DWORD dwFlags;
    GUID guidInstance;
    GUID guidApp;
    DWORD maxPlayers;
    DWORD playerCount;
    char sessionName[128];
    char password[80];
    DWORD dwUser1;
    DWORD dwUser2;
    DWORD dwUser3;
    DWORD dwUser4;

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
    unsigned char* pConnection;
    char sName[128];
    DWORD size;

    CDPlayConnection(const GUID* lpGuid, DWORD connSize, const void* lpConn,
        const char* name)
    {
        guidSP = *lpGuid;
        size = connSize;
        pConnection = new unsigned char[size];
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
    unsigned char* pData;
    DWORD dataSize;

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
    bool AllocSize(DWORD dSize)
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

    // Every system packet begins with the message type.
    DWORD GetId()
    {
        if (!pData)
            return 0xFFFFFFFF;
        DPMSG_GENERIC* generic = reinterpret_cast<DPMSG_GENERIC*>(pData);
        return generic->dwType;
    }

    bool SetMessage(void* data, DWORD size);
};

// UpdateCurrentPlayers reads the ID just beyond the 256-byte name.
class CDPlayPlayer {
public:
    CDPlayPlayer(char* sName, DWORD dpid)
    {
        strcpy(m_sName, sName);
        m_dpid = dpid;
    }

    char* GetName() { return m_sName; }

    DWORD GetId() { return m_dpid; }

protected:
    char m_sName[0x100];
    DWORD m_dpid;
};

// Groups use the same name and ID fields as players.
class CDPlayGroup : public CDPlayPlayer {
public:
    CDPlayGroup(char* sName, DWORD dpid)
        : CDPlayPlayer(sName, dpid)
    {
    }
};

// One component of a compound address. The record owns a copy of
// the bytes passed to EnumAddressCallback.
class CDPlayAddressElement {
public:
    GUID m_guid;
    unsigned char* m_pData;
    DWORD m_size;

    CDPlayAddressElement(const GUID* lpGuid, const void* pData,
        DWORD dataSize)
    {
        m_guid = *lpGuid;
        m_size = dataSize;
        m_pData = new unsigned char[m_size];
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
        DWORD dwFlags, DWORD maxPlayers, char* password);
    virtual bool JoinSession(GUID* lpSessionGuid, char* pPassword);
    virtual bool StartSession(DWORD groupId);
    virtual bool CloseSession();
    virtual DWORD CreatePlayer(char* sPlayerName, void* lpData,
        DWORD dwSize, void* hEvent);
    virtual bool DestroyPlayer(DWORD playerId);
    virtual DWORD CreateGroup(char* sGroupName, void* pGroupData,
        DWORD dwGroupDataSize, bool stagingArea);
    virtual bool DestroyGroup(DWORD groupId);
    virtual bool DeleteGroupFromGroup(DWORD dpidParent,
        DWORD dpidGroup);
    virtual bool SetGroupName(DWORD groupId, char* sShort,
        char* sLong, DWORD dwFlags);
    virtual bool SetGroupData(DWORD groupId, void* pData,
        DWORD dwDataSize, DWORD dwFlags);
    virtual bool SetPlayerName(DWORD playerId,
        char* sShort, char* sLong, DWORD dwFlags);
    virtual bool SetPlayerData(DWORD playerId, void* pData,
        DWORD dwDataSize, DWORD dwFlags);
    virtual void* GetGroupData(DWORD groupId, DWORD* pdwSize,
        DWORD dwFlags);
    virtual bool GetGroupName(DWORD groupId, char* sShort,
        int maxShort, char* sLong, int maxLong);
    virtual void* GetPlayerData(DWORD playerId, DWORD* pdwSize,
        DWORD dwFlags);
    virtual bool GetPlayerName(DWORD playerId,
        char* sShort, int maxShort, char* sLong, int maxLong);
    virtual DWORD CreateGroupInGroup(DWORD dpidParent,
        char* sGroupName, void* pGroupData, DWORD dataSize,
        bool stagingArea);
    virtual bool AddPlayerToGroup(DWORD groupId,
        DWORD playerId);
    virtual bool DeletePlayerFromGroup(DWORD groupId,
        DWORD playerId);
    virtual bool UpdateSessionDesc(DPSESSIONDESC2* lpSessionDesc);
    virtual DPSESSIONDESC2* GetCurrSession();
    virtual bool EnumConnections(
        CAutoArray<CDPlayConnection>* pConnectionArray);
    virtual bool EnumSessions(CAutoArray<CDPlaySession>* pSessionArray,
        DWORD timeOut, DWORD dwFlags);
    virtual bool EnumGroups(CAutoArray<CDPlayGroup>* pGroupArray,
        GUID* lpGuidInstance, DWORD dwFlags);
    virtual bool EnumPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray,
        GUID* lpGuidInstance, DWORD dwFlags);
    virtual bool EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray,
        DWORD dpidGroup, GUID* lpGuidInstance, DWORD dwFlags);

    virtual void SetGuid(GUID guid)
    {
        m_guid = guid;
    }

    virtual GUID* GetGuid()
    {
        return &m_guid;
    }

    HRESULT GetLastError() { return m_hRes; }
    virtual bool Send(void* lpData, DWORD dwSize,
        DWORD idFrom, DWORD idTo, bool guaranteed);
    virtual bool SendChat(char* sMsg, DWORD idFrom,
        DWORD idTo);
    virtual bool Receive(DWORD* pFromID, DWORD* pToID,
        CDPlayMsg* pMsg, DWORD dwFlags);
    virtual void GetErrorDesc(HRESULT error, char* sDesc);

    virtual bool IsHost()
    {
        return m_isHost;
    }
    virtual bool FlushReceiveQueue();
    virtual unsigned char* GetPlayerAddress(
        DWORD dpid, DWORD* pSize);
    virtual bool GetCaps(DPCAPS* dpCaps, bool guaranteed);
    virtual bool GetSendQueueSize(
        DWORD from, DWORD to,
        DWORD& numMsgs, DWORD& numBytes);
    virtual bool GetReceiveQueueSize(
        DWORD from, DWORD to,
        DWORD& numMsgs, DWORD& numBytes);

protected:
    IDirectPlay4A* m_lpDP;
    GUID m_guid;
    HRESULT m_hRes;
    CAutoArray<CDPlaySession>* m_pSessionArray;
    CAutoArray<CDPlayConnection>* m_pConnectionArray;
    CAutoArray<CDPlayGroup>* m_pGroupArray;
    CAutoArray<CDPlayPlayer>* m_pPlayerArray;
    // Only the constructor clears these two bytes. IsHost supplies the
    // third byte's type.
    unsigned char m_connected;
    unsigned char m_inSession;
    bool m_isHost;

    virtual bool ReceiveMsg(DWORD from, DWORD to, CDPlayMsg* pMsg)
    {
        return true;
    }
    virtual bool ReceiveSystemMsg(
        DWORD toID, CDPlayMsg* pMsg);

    virtual bool SysMsgAddGroupToGroup(DPMSG_ADDGROUPTOGROUP* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgAddPlayerToGroup(
        DPMSG_ADDPLAYERTOGROUP* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgChat(
        DPMSG_CHAT* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgDeleteGroupFromGroup(
        DPMSG_DELETEGROUPFROMGROUP* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgDeletePlayerFromGroup(
        DPMSG_DELETEPLAYERFROMGROUP* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgSecureMessage(
        DPMSG_SECUREMESSAGE* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgSessionLost(
        DPMSG_SESSIONLOST* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgSetPlayerOrGroupData(
        DPMSG_SETPLAYERORGROUPDATA* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgSetPlayerOrGroupName(
        DPMSG_SETPLAYERORGROUPNAME* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgSetSessionDesc(
        DPMSG_SETSESSIONDESC* pSysMsg, DWORD toID)
    {
        return true;
    }

    virtual bool SysMsgStartSession(
        DPMSG_STARTSESSION* pSysMsg, DWORD toID)
    {
        return true;
    }
    virtual bool SysMsgHost(
        DPMSG_HOST* pSysMsg, DWORD toID);
    virtual bool SysMsgCreatePlayerOrGroup(
        DPMSG_CREATEPLAYERORGROUP* pSysMsg, DWORD toID);
    virtual bool SysMsgDestroyPlayerOrGroup(
        DPMSG_DESTROYPLAYERORGROUP* pSysMsg, DWORD toID);

public:
    // DirectPlay passes this object back as lpContext. The callbacks
    // forward each result to the corresponding protected virtual.
    friend int __stdcall EnumSession(const DPSESSIONDESC2* lpDPSessionDesc,
        DWORD* lpdwTimeOut, DWORD dwFlags, void* lpContext);
    friend int __stdcall EnumConnectionsCallback(const GUID* lpguidSP,
        void* lpConnection, DWORD dwConnectionSize,
        const DPNAME* lpName, DWORD dwFlags, void* lpContext);
    friend int __stdcall EnumGroupsCallback(DWORD dpid,
        DWORD dwPlayerType, const DPNAME* lpName,
        DWORD dwFlags, void* lpContext);
    friend int __stdcall EnumPlayersCallback(DWORD dpid,
        DWORD dwPlayerType, const DPNAME* lpName,
        DWORD dwFlags, void* lpContext);

protected:
    virtual bool AddGroupEnum(
        DWORD dpid, const DPNAME* lpName, DWORD dwFlags);
    virtual bool AddPlayerEnum(
        DWORD dpid, const DPNAME* lpName, DWORD dwFlags);
    virtual bool AddSessionEnum(
        const DPSESSIONDESC2* lpDPSessionDesc, DWORD dwFlags);
    virtual bool AddConnectionEnum(
        const GUID* lpguidSP, void* lpConnection,
        DWORD dwConnectionSize, const DPNAME* lpName,
        DWORD dwFlags);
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
        DWORD dwAppId, DWORD* pSize);
    bool SetConnectionSettings(
        DWORD dwAppId, DPLCONNECTION* pConnection);
    bool Connect();
    bool SendStandardLobbyMsg(DWORD dwAppId, void* pData,
        DWORD dwSize);
    bool SendLobbyMsg(DWORD dwAppId, void* pData, DWORD dwSize);
    bool ReceiveLobbyMsg(DWORD dwAppId, CDPlayMsg* pMsg);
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
        DWORD dpidGroup, DPLCONNECTION* pConnection);
    virtual DPLCONNECTION* GetGroupConnectionSettings(
        DWORD dpidGroup);
    virtual bool EnumGroupsInGroup(
        CAutoArray<CDPlayGroup>* pGroupArray,
        DWORD dpidParent, DWORD dwFlags);
    using CDPlay::EnumGroupPlayers;
    virtual bool EnumGroupPlayers(
        CAutoArray<CDPlayPlayer>* pPlayerArray,
        DWORD dpidGroup, DWORD dwFlags);
    virtual bool EnumGroupPlayersRemote(
        CAutoArray<CDPlayPlayer>* pPlayerArray, DWORD dpidGroup,
        GUID* lpGuidInstance, DWORD dwFlags);
    virtual bool EnumAddress(
        void* pConn, DWORD size,
        CAutoArray<CDPlayAddressElement>* pArray);
    virtual bool GetIPAddress(
        DWORD dpid, char* sIPAddress);

    friend int __stdcall EnumAddressCallback(const GUID& guidDataType,
        DWORD dwDataSize, const void* lpData, void* lpContext);

protected:
    // Windows requests Lobby3A for RegisterApplication and ConnectEx.
    IDirectPlayLobby3A* m_lpLobby;
    CAutoArray<CDPlayAddressElement>* m_pAddressArray;
    virtual bool HandleSystemLobbyMsg(
        DWORD dwAppId, CDPlayMsg* pMsg);
    virtual bool AddAddressEnum(
        const GUID* guid, DWORD dataSize, const void* pData);

private:
    CDPlayConnection* CreateProviderConnection(const GUID& provider, const char* name,
        DPCOMPOUNDADDRESSELEMENT* elements, DWORD count);
};

#endif
