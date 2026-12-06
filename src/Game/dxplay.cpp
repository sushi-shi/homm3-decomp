// The CDPlay, CDPlayLobby and CAutoArray<CDPlayAddressElement> vtables read out
// of the image are the primary identity oracle: each slot is a direct
// address-take of a virtual, and the slot order matches dxplay.h's declaration
// order exactly.

#include <string>

#include "dxplay.h"

#include "dxplay_com.h"
#include "exceptions.h"

// File-scope DirectPlay enumeration trampolines (defined at the tail of this TU),
// forward-declared so the Enum* wrappers above them can take their addresses.
int __stdcall EnumAddressCallback(const GUID&, unsigned long, const void*, void*);
int __stdcall EnumSession(const DPSESSIONDESC2*, unsigned long*, unsigned long, void*);
int __stdcall EnumConnectionsCallback(const GUID*, void*, unsigned long, const DPNAME*, unsigned long, void*);
int __stdcall EnumGroupsCallback(unsigned long, unsigned long, const DPNAME*, unsigned long, void*);
int __stdcall EnumPlayersCallback(unsigned long, unsigned long, const DPNAME*, unsigned long, void*);

// One-shot COM apartment guard: the CDPlay base constructor CoInitializes the
// process the first time any DirectPlay object is built.
static bool bCoInitialized = false;

// The process is CoInitialized once, guarded by a file-scope flag.
CDPlay::CDPlay()
{
    m_lpDP = NULL;
    m_connected = 0;
    m_inSession = 0;
    m_isHost = false;
    m_hRes = 0;
    m_guid = GUID_NULL;
    m_pSessionArray = NULL;
    m_pConnectionArray = NULL;
    m_pGroupArray = NULL;
    m_pPlayerArray = NULL;
    memset(&m_caps, 0, sizeof(m_caps));
    if (!bCoInitialized) {
        CoInitialize(NULL);
        bCoInitialized = true;
    }
}

CDPlay::~CDPlay()
{
    if (m_lpDP)
        m_lpDP->Release();
}

bool CDPlay::Init()
{
    if (m_lpDP) {
        m_lpDP->Release();
        m_lpDP = NULL;
    }
    m_hRes = CoCreateInstance(CLSID_DirectPlay, NULL, CLSCTX_INPROC_SERVER,
        IID_IDirectPlay4A, reinterpret_cast<void**>(&m_lpDP));
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::InitConnection(CDPlayConnection* pConnection)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->InitializeConnection(pConnection->pConnection, 0);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::HostSession(char* sessionName, unsigned long dwFlags,
                                  unsigned long maxPlayers, char* password)
{
    if (!m_lpDP)
        return false;
    DPSESSIONDESC2 desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = dwFlags;
    desc.dwMaxPlayers = maxPlayers;
    desc.lpszSessionNameA = sessionName;
    if (password)
        desc.lpszPasswordA = password;
    if (memcmp(&m_guid, &GUID_NULL, sizeof(GUID)) != 0)
        desc.guidApplication = m_guid;
    m_hRes = m_lpDP->Open(&desc, DPOPEN_CREATE);
    if (m_hRes < 0)
        return false;
    m_isHost = true;
    GetCaps(&m_caps, true);
    return true;
}

bool CDPlay::JoinSession(GUID* lpSessionGuid, char* pPassword)
{
    if (!m_lpDP)
        return false;
    DPSESSIONDESC2 desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.lpszPasswordA = pPassword;
    if (lpSessionGuid)
        desc.guidInstance = *lpSessionGuid;
    if (memcmp(&m_guid, &GUID_NULL, sizeof(GUID)) != 0)
        desc.guidApplication = m_guid;
    m_hRes = m_lpDP->Open(&desc, DPOPEN_JOIN);
    if (m_hRes < 0)
        return false;
    m_isHost = false;
    GetCaps(&m_caps, true);
    return true;
}

DPSESSIONDESC2* CDPlay::GetCurrSession()
{
    if (!m_lpDP)
        return NULL;
    unsigned long dwSize = 0;
    m_hRes = m_lpDP->GetSessionDesc(NULL, &dwSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL || dwSize == 0)
        return NULL;
    DPSESSIONDESC2* buf = static_cast<DPSESSIONDESC2*>(::operator new(dwSize));
    m_hRes = m_lpDP->GetSessionDesc(buf, &dwSize);
    if (m_hRes < 0) {
        ::operator delete(buf);
        buf = NULL;
    }
    return buf;
}

bool CDPlay::UpdateSessionDesc(DPSESSIONDESC2* lpSessionDesc)
{
    m_hRes = m_lpDP->SetSessionDesc(lpSessionDesc, 0);
    bool ok = m_hRes >= 0;
    return ok;
}

unsigned long CDPlay::CreatePlayer(char* sPlayerName, void* lpData, unsigned long dwSize, void* hEvent)
{
    if (!m_lpDP)
        return 0;
    unsigned long flags = 0;
    DPNAME name;
    memset(&name, 0, sizeof(name));
    unsigned long dpID;
    name.dwSize = sizeof(DPNAME);
    name.lpszShortNameA = sPlayerName;
    if (m_isHost)
        flags = DPPLAYER_SERVERPLAYER;
    m_hRes = m_lpDP->CreatePlayer(
        &dpID, &name, hEvent, lpData, dwSize, flags);
    return m_hRes >= 0 ? dpID : 0;
}

bool CDPlay::DestroyPlayer(unsigned long playerId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->DestroyPlayer(playerId);
    bool ok = m_hRes >= 0;
    return ok;
}

unsigned long CDPlay::CreateGroup(char* sGroupName, void* pGroupData, unsigned long dwGroupDataSize, bool stagingArea)
{
    if (!m_lpDP)
        return 0;
    unsigned long flags = 0;
    DPNAME dpName;
    dpName.dwSize = sizeof(DPNAME);
    dpName.dwFlags = 0;
    dpName.lpszShortNameA = sGroupName;
    dpName.lpszLongNameA = sGroupName;
    if (stagingArea)
        flags = DPGROUP_STAGINGAREA;
    unsigned long dpId;
    m_hRes = m_lpDP->CreateGroup(&dpId, &dpName, pGroupData, dwGroupDataSize, flags);
    return m_hRes >= 0 ? dpId : 0;
}

unsigned long CDPlay::CreateGroupInGroup(unsigned long dpidParent, char* sGroupName, void* pGroupData, unsigned long dataSize, bool stagingArea)
{
    unsigned long flags = 0;
    DPNAME dpName;
    dpName.dwSize = sizeof(DPNAME);
    dpName.dwFlags = 0;
    dpName.lpszShortNameA = sGroupName;
    dpName.lpszLongNameA = sGroupName;
    if (stagingArea)
        flags = DPGROUP_STAGINGAREA;
    unsigned long dpId;
    m_hRes = m_lpDP->CreateGroupInGroup(dpidParent, &dpId, &dpName, pGroupData, dataSize, flags);
    return m_hRes >= 0 ? dpId : 0;
}

bool CDPlay::DestroyGroup(unsigned long groupId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->DestroyGroup(groupId);
    return m_hRes >= 0;
}

bool CDPlay::DeleteGroupFromGroup(unsigned long dpidParent, unsigned long dpidGroup)
{
    m_hRes = m_lpDP->DeleteGroupFromGroup(dpidParent, dpidGroup);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::EnumConnections(CAutoArray<CDPlayConnection>* pConnectionArray)
{
    if (!m_lpDP)
        return false;
    m_pConnectionArray = pConnectionArray;
    pConnectionArray->Destroy(1);
    m_hRes = m_lpDP->EnumConnections(NULL, EnumConnectionsCallback, this,
                                     DPCONNECTION_DIRECTPLAY);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::StartSession(unsigned long groupId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->StartSession(0, groupId);
    return m_hRes >= 0;
}

bool CDPlay::CloseSession()
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->Close();
    return m_hRes >= 0;
}

bool CDPlay::EnumGroups(CAutoArray<CDPlayGroup>* pGroupArray, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pGroupArray = pGroupArray;
    pGroupArray->Destroy(1);
    m_hRes = m_lpDP->EnumGroups(lpGuidInstance, EnumGroupsCallback, this, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::EnumPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    pPlayerArray->Destroy(1);
    m_hRes = m_lpDP->EnumPlayers(lpGuidInstance, EnumPlayersCallback, this, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    pPlayerArray->Destroy(1);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, lpGuidInstance, EnumPlayersCallback, this, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::EnumSessions(CAutoArray<CDPlaySession>* pSessionArray, unsigned long timeOut, unsigned long dwFlags)
{
    if (!m_lpDP)
        return false;
    m_pSessionArray = pSessionArray;
    m_pSessionArray->Destroy(1);
    DPSESSIONDESC2 dpDesc;
    memset(&dpDesc, 0, sizeof(dpDesc));
    dpDesc.dwSize = sizeof(dpDesc);
    dpDesc.guidApplication = m_guid;
    m_hRes = m_lpDP->EnumSessions(&dpDesc, timeOut, EnumSession, this, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::SendChat(char* sMsg, unsigned long idFrom, unsigned long idTo)
{
    if (!m_lpDP)
        return false;
    DPCHAT dpChat;
    dpChat.dwSize = sizeof(DPCHAT);
    dpChat.dwFlags = 0;
    dpChat.lpszMessageA = sMsg;
    m_hRes = m_lpDP->SendChatMessage(idFrom, idTo, 0, &dpChat);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::Send(void* lpData, unsigned long dwSize, unsigned long idFrom, unsigned long idTo, bool guaranteed)
{
    if (!m_lpDP)
        return false;
    unsigned long flags = DPSEND_GUARANTEED;
    if (!guaranteed)
        flags = 0;
    m_hRes = m_lpDP->Send(idFrom, idTo, flags, lpData, dwSize);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::Receive(unsigned long* pFromID, unsigned long* pToID, CDPlayMsg* pMsg, unsigned long dwFlags)
{
    if (!m_lpDP)
        return false;
    unsigned long buffSize = pMsg->dataSize;
    m_hRes = m_lpDP->Receive(pFromID, pToID, dwFlags, pMsg->pData, &buffSize);
    for (;;) {
        if (m_hRes == DPERR_NOMESSAGES)
            return false;
        if (m_hRes != DPERR_BUFFERTOOSMALL)
            break;
        pMsg->AllocSize(buffSize);
        if (m_hRes != DPERR_BUFFERTOOSMALL)
            break;
        m_hRes = m_lpDP->Receive(pFromID, pToID, dwFlags, pMsg->pData, &buffSize);
    }
    if (m_hRes < 0)
        return false;
    if (!*pFromID)
        return ReceiveSystemMsg(*pToID, pMsg);
    return ReceiveMsg(*pFromID, *pToID, pMsg);
}

bool CDPlay::FlushReceiveQueue()
{
    CDPlayMsg msg;
    unsigned long from;
    unsigned long to;
    unsigned long buffSize;
    buffSize = 0;
    while (1) {
        m_hRes = m_lpDP->Receive(
            &from, &to, DPRECEIVE_ALL, msg.pData, &buffSize);
        if (m_hRes == DPERR_NOMESSAGES)
            return true;
        if (m_hRes == DPERR_BUFFERTOOSMALL)
            msg.AllocSize(buffSize);
        if (m_hRes != DPERR_BUFFERTOOSMALL && m_hRes != 0)
            break;
    }
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::AddSessionEnum(const DPSESSIONDESC2* lpDPSessionDesc, unsigned long dwFlags)
{
    if (dwFlags & DPESC_TIMEDOUT)
        return false;
    CDPlaySession* session = new CDPlaySession(lpDPSessionDesc);
    m_pSessionArray->Add(session);
    return true;
}

bool CDPlay::ReceiveSystemMsg(unsigned long toID, CDPlayMsg* pMsg)
{
    DPMSG_GENERIC* generic = static_cast<DPMSG_GENERIC*>(static_cast<void*>(pMsg->pData));
    unsigned long messageType = pMsg->GetId();
    switch (messageType) {
    case DPLAY_SYSMSG_ADDGROUPTOGROUP:
        return SysMsgAddGroupToGroup(static_cast<DPMSG_ADDGROUPTOGROUP*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_CHAT:
        return SysMsgChat(static_cast<DPMSG_CHAT*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_DELETEGROUPFROMGROUP:
        return SysMsgDeleteGroupFromGroup(static_cast<DPMSG_ADDGROUPTOGROUP*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_SECUREMESSAGE:
        return SysMsgSecureMessage(static_cast<DPMSG_SECUREMESSAGE*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_SETSESSIONDESC:
        return SysMsgSetSessionDesc(static_cast<DPMSG_SETSESSIONDESC*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_STARTSESSION:
        return SysMsgStartSession(static_cast<DPMSG_STARTSESSION*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_CREATEPLAYERORGROUP:
        return SysMsgCreatePlayerOrGroup(static_cast<DPMSG_CREATEPLAYERORGROUP*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_DESTROYPLAYERORGROUP:
        return SysMsgDestroyPlayerOrGroup(static_cast<DPMSG_DESTROYPLAYERORGROUP*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_ADDPLAYERTOGROUP:
        return SysMsgAddPlayerToGroup(static_cast<DPMSG_ADDPLAYERTOGROUP*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_DELETEPLAYERFROMGROUP:
        return SysMsgDeletePlayerFromGroup(static_cast<DPMSG_ADDPLAYERTOGROUP*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_SESSIONLOST:
        return SysMsgSessionLost(generic, toID);
    case DPLAY_SYSMSG_HOST:
        return SysMsgHost(generic, toID);
    case DPLAY_SYSMSG_SETPLAYERORGROUPDATA:
        return SysMsgSetPlayerOrGroupData(static_cast<DPMSG_SETPLAYERORGROUPDATA*>(static_cast<void*>(generic)), toID);
    case DPLAY_SYSMSG_SETPLAYERORGROUPNAME:
        return SysMsgSetPlayerOrGroupName(static_cast<DPMSG_SETPLAYERORGROUPNAME*>(static_cast<void*>(generic)), toID);
    }
    return true;
}

bool CDPlay::AddGroupEnum(unsigned long dpid, const DPNAME* lpName, unsigned long dwFlags)
{
    CDPlayGroup* group = new CDPlayGroup(lpName->lpszShortNameA, dpid);
    m_pGroupArray->Add(group);
    return true;
}

bool CDPlay::AddPlayerEnum(unsigned long dpid, const DPNAME* lpName, unsigned long dwFlags)
{
    CDPlayPlayer* player = new CDPlayPlayer(lpName->lpszShortNameA, dpid);
    m_pPlayerArray->Add(player);
    return true;
}

bool CDPlay::AddConnectionEnum(const GUID* lpguidSP, void* lpConnection, unsigned long dwConnectionSize, const DPNAME* lpName, unsigned long dwFlags)
{
    CDPlayConnection* conn = new CDPlayConnection(lpguidSP, dwConnectionSize,
        lpConnection, lpName->lpszShortNameA);
    m_pConnectionArray->Add(conn);
    return true;
}

void CDPlay::GetErrorDesc(long error, char* sDesc)
{
    const char* description =
        "Unknown error?";

    switch (error) {
    case DPERR_ALREADYINITIALIZED:
        description = "Already initialized";
        break;
    case DPERR_ACCESSDENIED:
        description = "Access Denied";
        break;
    case DPERR_ACTIVEPLAYERS:
        description = "Active Players";
        break;
    case DPERR_BUFFERTOOSMALL:
        description = "Buffer too small";
        break;
    case DPERR_CANTADDPLAYER:
        description = "Cant add player";
        break;
    case DPERR_CANTCREATEGROUP:
        description = "Cant create group";
        break;
    case DPERR_CANTCREATEPLAYER:
        description = "Cant create player";
        break;
    case DPERR_CANTCREATESESSION:
        description = "Cant create session";
        break;
    case DPERR_CAPSNOTAVAILABLEYET:
        description = "Caps not available yet";
        break;
    case DPERR_EXCEPTION:
        description = "Exception";
        break;
    case DPERR_GENERIC:
        description = "Generic";
        break;
    case DPERR_INVALIDFLAGS:
        description = "Invalid flags";
        break;
    case DPERR_INVALIDOBJECT:
        description = "Invalid object";
        break;
    case DPERR_INVALIDPARAM:
        description = "Invalid parameter(s)";
        break;
    case DPERR_INVALIDPLAYER:
        description = "Invalid player";
        break;
    case DPERR_INVALIDGROUP:
        description = "Invalid group";
        break;
    case DPERR_NOCAPS:
        description = "No caps";
        break;
    case DPERR_NOCONNECTION:
        description = "No connection";
        break;
    case DPERR_NOMEMORY:
        description = "Out of memory";
        break;
    case DPERR_NOMESSAGES:
        description = "No messages";
        break;
    case DPERR_NONAMESERVERFOUND:
        description = "No name server found";
        break;
    case DPERR_NOPLAYERS:
        description = "No players";
        break;
    case DPERR_NOSESSIONS:
        description = "No sessions";
        break;
    case DPERR_PENDING:
        description = "Pending";
        break;
    case DPERR_SENDTOOBIG:
        description = "Send to big";
        break;
    case DPERR_TIMEOUT:
        description = "Timeout";
        break;
    case DPERR_UNAVAILABLE:
        description = "Unavailable";
        break;
    case DPERR_UNSUPPORTED:
        description = "Unsupported";
        break;
    case DPERR_BUSY:
        description = "Busy";
        break;
    case DPERR_USERCANCEL:
        description = "User cancel";
        break;
    case DPERR_NOINTERFACE:
        description = "No interface";
        break;
    case DPERR_CANNOTCREATESERVER:
        description = "Cannot create server";
        break;
    case DPERR_PLAYERLOST:
        description = "Player lost";
        break;
    case DPERR_SESSIONLOST:
        description = "Session lost";
        break;
    case DPERR_UNINITIALIZED:
        description = "Uninitialized";
        break;
    case DPERR_NONEWPLAYERS:
        description = "No new players";
        break;
    case DPERR_INVALIDPASSWORD:
        description = "Invalid password";
        break;
    case DPERR_CONNECTING:
        description = "Connecting";
        break;
    case DPERR_BUFFERTOOLARGE:
        description = "Buffer too large";
        break;
    case DPERR_CANTCREATEPROCESS:
        description = "Cant create process";
        break;
    case DPERR_APPNOTSTARTED:
        description = "App not started";
        break;
    case DPERR_INVALIDINTERFACE:
        description = "Invalid interface";
        break;
    case DPERR_NOSERVICEPROVIDER:
        description = "No service provider";
        break;
    case DPERR_UNKNOWNAPPLICATION:
        description = "Unknown application";
        break;
    case DPERR_NOTLOBBIED:
        description = "Not lobbied";
        break;
    case DPERR_SERVICEPROVIDERLOADED:
        description = "Service provider loaded";
        break;
    case DPERR_ALREADYREGISTERED:
        description = "Already registered";
        break;
    case DPERR_NOTREGISTERED:
        description = "Not registered";
        break;
    case DPERR_AUTHENTICATIONFAILED:
        description = "Authentication failed";
        break;
    case DPERR_CANTLOADSSPI:
        description = "Cant load sspi";
        break;
    case DPERR_ENCRYPTIONFAILED:
        description = "Encryption failed";
        break;
    case DPERR_SIGNFAILED:
        description = "Sign failed";
        break;
    case DPERR_CANTLOADSECURITYPACKAGE:
        description = "Cant load security package";
        break;
    case DPERR_ENCRYPTIONNOTSUPPORTED:
        description = "Encryption not supported";
        break;
    case DPERR_CANTLOADCAPI:
        description = "Cant load capi";
        break;
    case DPERR_NOTLOGGEDIN:
        description = "Not logged in";
        break;
    case DPERR_LOGONDENIED:
        description = "Logon denied";
        break;
    }

    strcpy(sDesc, description);
}

bool CDPlay::SysMsgHost(DPMSG_GENERIC* pSysMsg, unsigned long toID)
{
    m_isHost = true;
    return true;
}

bool CDPlay::SysMsgCreatePlayerOrGroup(DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    return true;
}

// Shares the return-true CreatePlayerOrGroup body.
bool CDPlay::SysMsgDestroyPlayerOrGroup(
    DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    return true;
}

bool CDPlay::AddPlayerToGroup(unsigned long groupId, unsigned long playerId)
{
    m_hRes = m_lpDP->AddPlayerToGroup(groupId, playerId);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::DeletePlayerFromGroup(unsigned long groupId, unsigned long playerId)
{
    m_hRes = m_lpDP->DeletePlayerFromGroup(groupId, playerId);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::SetPlayerName(unsigned long playerId, char* sShort, char* sLong, unsigned long dwFlags)
{
    char* longValue = sLong;
    if (!longValue)
        longValue = sShort;
    DPNAME dpn;
    dpn.dwSize = sizeof(DPNAME);
    dpn.dwFlags = 0;
    dpn.lpszShortNameA = sShort;
    dpn.lpszLongNameA = longValue;
    m_hRes = m_lpDP->SetPlayerName(playerId, &dpn, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::GetPlayerName(unsigned long playerId, char* sShort, int maxShort, char* sLong, int maxLong)
{
    CDPlayMsg name;
    unsigned long size = 0;
    m_hRes = m_lpDP->GetPlayerName(playerId, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return false;
    name.AllocSize(size + 1);
    DPNAME* dpName = static_cast<DPNAME*>(static_cast<void*>(name.pData));
    m_hRes = m_lpDP->GetPlayerName(playerId, dpName, &size);
    if (m_hRes < 0)
        return false;
    if (sShort) {
        if (dpName->lpszShortNameA)
            strncpy(sShort, dpName->lpszShortNameA, maxShort);
        else
            sShort[0] = 0;
    }
    if (sLong) {
        if (dpName->lpszLongNameA)
            strncpy(sLong, dpName->lpszLongNameA, maxLong);
        else
            sLong[0] = 0;
    }
    return true;
}

bool CDPlay::SetGroupData(unsigned long groupId, void* pData, unsigned long dwDataSize, unsigned long dwFlags)
{
    m_hRes = m_lpDP->SetGroupData(groupId, pData, dwDataSize, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

void* CDPlay::GetGroupData(unsigned long groupId, unsigned long* pdwSize, unsigned long dwFlags)
{
    unsigned char* pData = NULL;
    unsigned long dwSize = 0;
    if (pdwSize)
        dwSize = *pdwSize;
    m_hRes = m_lpDP->GetGroupData(groupId, NULL, &dwSize, dwFlags);
    if (m_hRes < 0) {
        if (m_hRes != DPERR_BUFFERTOOSMALL)
            return NULL;
        m_hRes = 0;
        if (dwSize == 0)
            return NULL;
        pData = static_cast<unsigned char*>(::operator new(dwSize));
        m_hRes = m_lpDP->GetGroupData(groupId, pData, &dwSize, dwFlags);
        if (m_hRes < 0) {
            ::operator delete(pData);
            return NULL;
        }
    }
    if (pdwSize)
        *pdwSize = dwSize;
    return pData;
}

bool CDPlay::SetGroupName(unsigned long groupId, char* sShort, char* sLong, unsigned long dwFlags)
{
    char* longValue = sLong;
    if (!longValue)
        longValue = sShort;
    DPNAME dpn;
    dpn.dwSize = sizeof(DPNAME);
    dpn.dwFlags = 0;
    dpn.lpszShortNameA = sShort;
    dpn.lpszLongNameA = longValue;
    m_hRes = m_lpDP->SetGroupName(groupId, &dpn, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::GetGroupName(unsigned long groupId, char* sShort, int maxShort, char* sLong, int maxLong)
{
    CDPlayMsg name;
    unsigned long size = 0;
    m_hRes = m_lpDP->GetGroupName(groupId, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return false;
    name.AllocSize(size + 1);
    DPNAME* dpName = static_cast<DPNAME*>(static_cast<void*>(name.pData));
    m_hRes = m_lpDP->GetGroupName(groupId, dpName, &size);
    if (m_hRes < 0)
        return false;
    if (sShort) {
        if (dpName->lpszShortNameA)
            strncpy(sShort, dpName->lpszShortNameA, maxShort);
        else
            sShort[0] = 0;
    }
    if (sLong) {
        if (dpName->lpszLongNameA)
            strncpy(sLong, dpName->lpszLongNameA, maxLong);
        else
            sLong[0] = 0;
    }
    return true;
}

bool CDPlay::SetPlayerData(unsigned long playerId, void* pData, unsigned long dwDataSize, unsigned long dwFlags)
{
    m_hRes = m_lpDP->SetPlayerData(playerId, pData, dwDataSize, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

void* CDPlay::GetPlayerData(unsigned long playerId, unsigned long* pdwSize, unsigned long dwFlags)
{
    unsigned char* pData = NULL;
    unsigned long dwSize = 0;
    if (pdwSize)
        dwSize = *pdwSize;
    m_hRes = m_lpDP->GetPlayerData(playerId, NULL, &dwSize, dwFlags);
    if (m_hRes < 0) {
        if (m_hRes != DPERR_BUFFERTOOSMALL)
            return NULL;
        m_hRes = 0;
        if (dwSize == 0)
            return NULL;
        pData = static_cast<unsigned char*>(::operator new(dwSize));
        m_hRes = m_lpDP->GetPlayerData(playerId, pData, &dwSize, dwFlags);
        if (m_hRes < 0) {
            ::operator delete(pData);
            return NULL;
        }
    }
    if (pdwSize)
        *pdwSize = dwSize;
    return pData;
}

unsigned char* CDPlay::GetPlayerAddress(unsigned long dpid, unsigned long* pSize)
{
    unsigned long size = 0;
    if (!m_lpDP)
        return NULL;
    m_hRes = m_lpDP->GetPlayerAddress(dpid, NULL, &size);
    if (size == 0)
        return NULL;
    if (pSize)
        *pSize = size;
    unsigned char* buf = new unsigned char[size];
    m_hRes = m_lpDP->GetPlayerAddress(dpid, buf, &size);
    if (m_hRes < 0) {
        delete[] buf;
        return NULL;
    }
    return buf;
}

bool CDPlay::GetCaps(DPCAPS* dpCaps, bool guaranteed)
{
    memset(dpCaps, 0, sizeof(DPCAPS));
    dpCaps->dwSize = sizeof(DPCAPS);
    unsigned long flags = 0;
    if (guaranteed)
        flags = DPGETCAPS_GUARANTEED;
    m_hRes = m_lpDP->GetCaps(dpCaps, flags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::GetSendQueueSize(unsigned long from, unsigned long to, unsigned long& numMsgs, unsigned long& numBytes)
{
    m_hRes = m_lpDP->GetMessageQueue(from, to, DPMESSAGEQUEUE_SEND, &numMsgs, &numBytes);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlay::GetReceiveQueueSize(unsigned long from, unsigned long to, unsigned long& numMsgs, unsigned long& numBytes)
{
    m_hRes = m_lpDP->GetMessageQueue(from, to, DPMESSAGEQUEUE_RECEIVE, &numMsgs,
                                     &numBytes);
    bool ok = m_hRes >= 0;
    return ok;
}

CDPlayLobby::CDPlayLobby()
{
    m_lpLobby = NULL;
    m_pAddressArray = NULL;
}

CDPlayLobby::~CDPlayLobby()
{
    if (m_lpLobby)
        m_lpLobby->Release();
}

bool CDPlayLobby::RegisterApp(char* szAppName, char* fileName, char* commandLine, GUID appGuid, char* executableName)
{
    if (!m_lpLobby)
        return false;
    char curDir[0x105];
    DPAPPLICATIONDESC2 desc;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = 0;
    desc.lpszApplicationNameA = szAppName;
    desc.lpszDescriptionA = NULL;
    desc.lpszDescriptionW = NULL;
    if (!GetCurrentDirectoryA(0x105, curDir))
        return false;
    desc.lpszPathA = curDir;
    desc.lpszCurrentDirectoryA = curDir;
    desc.lpszFilenameA = fileName;
    desc.guidApplication = appGuid;
    desc.lpszCommandLineA = commandLine;
    desc.lpszAppLauncherNameA = executableName;
    m_hRes = m_lpLobby->RegisterApplication(0, &desc);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::Init()
{
    if (!CDPlay::Init())
        return false;
    if (m_lpLobby) {
        m_lpLobby->Release();
        m_lpLobby = NULL;
    }
    m_hRes = CoCreateInstance(CLSID_DirectPlayLobby, NULL, CLSCTX_INPROC_SERVER,
        IID_IDirectPlayLobby3A, reinterpret_cast<void**>(&m_lpLobby));
    bool ok = m_hRes >= 0;
    return ok;
}

DPLCONNECTION* CDPlayLobby::GetConnectionSettings(unsigned long dwAppId, unsigned long* pSize)
{
    unsigned long size = 0;
    if (!m_lpLobby)
        return NULL;
    m_hRes = m_lpLobby->GetConnectionSettings(dwAppId, NULL, &size);
    if (pSize)
        *pSize = size;
    if (size == 0)
        return NULL;
    DPLCONNECTION* buf = static_cast<DPLCONNECTION*>(::operator new(size));
    m_hRes = m_lpLobby->GetConnectionSettings(dwAppId, buf, &size);
    if (m_hRes < 0) {
        ::operator delete(buf);
        return NULL;
    }
    return buf;
}

// DirectX SDK lobby-launch sequence (the samples' ConnectUsingLobby). Each
// mode returns its own flag; the bool return keeps only "lobbied". The
// buffer is never freed.
bool CDPlayLobby::TestLobbied()
{
    unsigned long size;
    m_hRes = m_lpLobby->GetConnectionSettings(0, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return false;
    DPLCONNECTION* connection =
        static_cast<DPLCONNECTION*>(GlobalLock(GlobalAlloc(GHND, size)));
    if (!connection)
        return false;
    m_hRes = m_lpLobby->GetConnectionSettings(0, connection, &size);
    if (m_hRes < 0)
        return false;
    if (connection->dwFlags & DPLCONNECTION_CREATESESSION)
        return DPLCONNECTION_CREATESESSION;
    return DPLCONNECTION_JOINSESSION;
}

bool CDPlayLobby::SetConnectionSettings(unsigned long dwAppId, DPLCONNECTION* pConnection)
{
    if (!m_lpLobby)
        return false;
    m_hRes = m_lpLobby->SetConnectionSettings(0, dwAppId, pConnection);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::SetGroupConnectionSettings(unsigned long dpidGroup, DPLCONNECTION* pConnection)
{
    m_hRes = m_lpDP->SetGroupConnectionSettings(0, dpidGroup, pConnection);
    bool ok = m_hRes >= 0;
    return ok;
}

DPLCONNECTION* CDPlayLobby::GetGroupConnectionSettings(unsigned long dpidGroup)
{
    unsigned long size = 0;
    m_hRes = m_lpDP->GetGroupConnectionSettings(0, dpidGroup, NULL, &size);
    if (size == 0)
        return NULL;
    DPLCONNECTION* buf = static_cast<DPLCONNECTION*>(::operator new(size));
    m_hRes = m_lpDP->GetGroupConnectionSettings(0, dpidGroup, buf, &size);
    if (m_hRes < 0) {
        ::operator delete(buf);
        return NULL;
    }
    return buf;
}

bool CDPlayLobby::Connect()
{
    DPLCONNECTION* conn = GetConnectionSettings(0, NULL);
    if (conn->dwFlags & DPLCONNECTION_CREATESESSION)
        m_isHost = true;
    else
        m_isHost = false;
    ::operator delete(conn);
    if (m_lpDP) {
        m_lpDP->Release();
        m_lpDP = NULL;
    }
    m_hRes = m_lpLobby->ConnectEx(0, IID_IDirectPlay4A, reinterpret_cast<void**>(&m_lpDP), NULL);
    bool ok = m_hRes >= 0;
    return ok;
}

// The ordinary lobby-message APIs use the same interface and HRESULT state
// as Complete's connection-setting wrappers.
bool CDPlayLobby::SendStandardLobbyMsg(
    unsigned long dwAppId, void* pData, unsigned long dwSize)
{
    if (!m_lpLobby)
        return false;
    m_hRes = m_lpLobby->SendLobbyMessage(
        DPLMSG_STANDARD, dwAppId, pData, dwSize);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::SendLobbyMsg(
    unsigned long dwAppId, void* pData, unsigned long dwSize)
{
    if (!m_lpLobby)
        return false;
    m_hRes = m_lpLobby->SendLobbyMessage(
        0, dwAppId, pData, dwSize);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::ReceiveLobbyMsg(unsigned long dwAppId, CDPlayMsg* pMsg)
{
    unsigned long flags;
    if (!m_lpLobby)
        return false;
    do {
        m_hRes = m_lpLobby->ReceiveLobbyMessage(
            0, dwAppId, &flags, pMsg->pData, &pMsg->dataSize);
        if (m_hRes == DPERR_BUFFERTOOSMALL)
            pMsg->AllocSize(pMsg->dataSize);
        else if (m_hRes < 0)
            return false;
    } while (m_hRes == DPERR_BUFFERTOOSMALL);
    if (flags == DPLMSG_SYSTEM || flags == DPLMSG_STANDARD)
        return !HandleSystemLobbyMsg(dwAppId, pMsg);
    return true;
}

CDPlayConnection* CDPlayLobby::CreateTCPIPConnection(
    char* sIPAddress, char* sName, CDPlayConnection* pConnAppend)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long addressSize = 0;
    CAutoArray<CDPlayAddressElement> addresses;
    unsigned long count = 0;
    if (pConnAppend) {
        if (!EnumAddress(pConnAppend->pConnection, pConnAppend->size, &addresses))
            return NULL;
        while (count < addresses.GetCount()) {
            CDPlayAddressElement* element = addresses.Get(count);
            elements[count].guidDataType = element->m_guid;
            elements[count].dwDataSize = element->m_size;
            elements[count].lpData = element->m_pData;
            ++count;
        }
    }
    elements[count].guidDataType = DPAID_ServiceProvider;
    elements[count].dwDataSize = sizeof(GUID);
    elements[count].lpData = const_cast<GUID*>(&DPSPGUID_TCPIP);
    ++count;
    if (sIPAddress) {
        elements[count].guidDataType = DPAID_INet;
        elements[count].dwDataSize = strlen(sIPAddress) + 1;
        elements[count].lpData = sIPAddress;
        ++count;
    }
    m_hRes = m_lpLobby->CreateCompoundAddress(
        elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    unsigned char* address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(
        elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete[] address;
        return NULL;
    }
    CDPlayConnection* connection = new CDPlayConnection(
        &DPSPGUID_TCPIP, addressSize, address, sName);
    delete[] address;
    return connection;
}

CDPlayConnection* CDPlayLobby::CreateIPXConnection(char* sName, CDPlayConnection* pConnAppend)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long addressSize = 0;
    unsigned long count = 0;
    CAutoArray<CDPlayAddressElement> addresses;
    if (pConnAppend) {
        if (!EnumAddress(pConnAppend->pConnection, pConnAppend->size, &addresses))
            return NULL;
        while (count < addresses.GetCount()) {
            CDPlayAddressElement* elem = addresses.Get(count);
            elements[count].guidDataType = elem->m_guid;
            elements[count].dwDataSize = elem->m_size;
            elements[count].lpData = elem->m_pData;
            ++count;
        }
    }
    elements[count].guidDataType = DPAID_ServiceProvider;
    elements[count].dwDataSize = sizeof(GUID);
    elements[count].lpData = const_cast<GUID*>(&DPSPGUID_IPX);
    ++count;
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    unsigned char* address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete[] address;
        return NULL;
    }
    CDPlayConnection* conn = new CDPlayConnection(&DPSPGUID_IPX, addressSize, address, sName);
    delete[] address;
    return conn;
}

CDPlayConnection* CDPlayLobby::CreateModemConnection(char* sName, char* sPhoneNbr, char* sModemString)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long addressSize = 0;
    elements[0].guidDataType = DPAID_ServiceProvider;
    elements[0].dwDataSize = sizeof(GUID);
    elements[0].lpData = const_cast<GUID*>(&DPSPGUID_MODEM);
    unsigned long count = 1;
    if (sModemString) {
        elements[1].guidDataType = DPAID_Modem;
        elements[1].dwDataSize = strlen(sModemString) + 1;
        elements[1].lpData = sModemString;
        count = 2;
    }
    if (sPhoneNbr) {
        elements[count].guidDataType = DPAID_Phone;
        elements[count].dwDataSize = strlen(sPhoneNbr) + 1;
        elements[count].lpData = sPhoneNbr;
        ++count;
    }
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    unsigned char* address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete[] address;
        return NULL;
    }
    CDPlayConnection* conn = new CDPlayConnection(&DPSPGUID_MODEM, addressSize, address, sName);
    delete[] address;
    return conn;
}

CDPlayConnection* CDPlayLobby::CreateSerialConnection(char* sName, _DPCOMPORTADDRESS* comPortInfo)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long addressSize = 0;
    elements[0].guidDataType = DPAID_ServiceProvider;
    elements[0].dwDataSize = sizeof(GUID);
    elements[0].lpData = const_cast<GUID*>(&DPSPGUID_SERIAL);
    unsigned long count = 1;
    if (comPortInfo) {
        elements[1].guidDataType = DPAID_ComPort;
        elements[1].dwDataSize = sizeof(*comPortInfo);
        elements[1].lpData = comPortInfo;
        count = 2;
    }
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    unsigned char* address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete[] address;
        return NULL;
    }
    CDPlayConnection* conn = new CDPlayConnection(&DPSPGUID_SERIAL, addressSize, address, sName);
    delete[] address;
    return conn;
}

// Shares the return-true body.
bool CDPlayLobby::HandleSystemLobbyMsg(unsigned long dwAppId, CDPlayMsg* pMsg)
{
    return true;
}

bool CDPlayLobby::EnumLobbyConnections(CAutoArray<CDPlayConnection>* pConnectionArray)
{
    if (!m_lpDP)
        return false;
    m_pConnectionArray = pConnectionArray;
    pConnectionArray->Destroy(1);
    m_hRes = m_lpDP->EnumConnections(&m_guid, EnumConnectionsCallback, this,
                                     DPCONNECTION_DIRECTPLAYLOBBY);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::EnumGroupsInGroup(CAutoArray<CDPlayGroup>* pGroupArray, unsigned long dpidParent, unsigned long dwFlags)
{
    m_pGroupArray = pGroupArray;
    pGroupArray->Destroy(1);
    m_hRes = m_lpDP->EnumGroupsInGroup(dpidParent, NULL, EnumGroupsCallback, this, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    pPlayerArray->Destroy(1);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, NULL, EnumPlayersCallback, this, dwFlags);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::EnumGroupPlayersRemote(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    pPlayerArray->Destroy(1);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, lpGuidInstance, EnumPlayersCallback, this,
                                      dwFlags | DPENUMPLAYERS_SESSION);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::EnumAddress(void* pConn, unsigned long size, CAutoArray<CDPlayAddressElement>* pArray)
{
    m_pAddressArray = pArray;
    pArray->Destroy(1);
    m_hRes = m_lpLobby->EnumAddress(EnumAddressCallback, pConn, size, this);
    bool ok = m_hRes >= 0;
    return ok;
}

bool CDPlayLobby::AddAddressEnum(const GUID* guid, unsigned long dataSize, const void* pData)
{
    CDPlayAddressElement* element = new CDPlayAddressElement(guid, pData, dataSize);
    m_pAddressArray->Add(element);
    return true;
}

bool CDPlayLobby::GetIPAddress(unsigned long dpid, char* sIPAddress)
{
    sIPAddress[0] = 0;
    unsigned long size;
    unsigned char* buf = GetPlayerAddress(dpid, &size);
    if (!buf)
        return false;
    CAutoArray<CDPlayAddressElement> addressArray;
    EnumAddress(buf, size, &addressArray);
    for (unsigned long i = 0; i < addressArray.GetCount(); ++i) {
        CDPlayAddressElement* elem = addressArray.Get(i);
        if (memcmp(&elem->m_guid, &DPAID_INet, sizeof(GUID)) == 0) {
            strcpy(sIPAddress, elem->m_pData);
            break;
        }
    }
    delete[] buf;
    if (!sIPAddress[0])
        return false;
    return true;
}

int __stdcall EnumAddressCallback(const GUID& guidDataType, unsigned long dwDataSize, const void* lpData, void* lpContext)
{
    return static_cast<CDPlayLobby*>(lpContext)->AddAddressEnum(&guidDataType, dwDataSize, lpData);
}

int __stdcall EnumSession(const DPSESSIONDESC2* lpDPSessionDesc, unsigned long* lpdwTimeOut, unsigned long dwFlags, void* lpContext)
{
    return static_cast<CDPlay*>(lpContext)->AddSessionEnum(lpDPSessionDesc, dwFlags);
}

int __stdcall EnumConnectionsCallback(const GUID* lpguidSP, void* lpConnection, unsigned long dwConnectionSize, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    return static_cast<CDPlay*>(lpContext)->AddConnectionEnum(lpguidSP, lpConnection, dwConnectionSize, lpName, dwFlags);
}

int __stdcall EnumGroupsCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    return static_cast<CDPlay*>(lpContext)->AddGroupEnum(dpid, lpName, dwFlags);
}

int __stdcall EnumPlayersCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    return static_cast<CDPlay*>(lpContext)->AddPlayerEnum(dpid, lpName, dwFlags);
}

template
void CAutoArray<CDPlayAddressElement>::Destroy(unsigned char deleteData);

template
CDPlayAddressElement* CAutoArray<CDPlayAddressElement>::Get(unsigned long elementNbr);

template
bool CAutoArray<CDPlayAddressElement>::Put(unsigned long elementNbr, CDPlayAddressElement* element);

template
unsigned long CAutoArray<CDPlayAddressElement>::GetCount();
