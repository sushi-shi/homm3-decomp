// DirectPlay sessions, messages and lobby connections.

#include <stdlib.h>
#include <string>
#include <limits>
#include <vector>
#include <objbase.h>
#pragma hdrstop

#include "dxplay.h"

#include "dxplay_com.h"
#include "messages.h"
#include <windowsx.h>
#include "Platform/Folder.h"

int __stdcall EnumAddressCallback(const GUID&, unsigned long, const void*, void*);
int __stdcall EnumSession(const DPSESSIONDESC2*, unsigned long*, unsigned long, void*);
int __stdcall EnumConnectionsCallback(const GUID*, void*, unsigned long,
    const DPNAME*, unsigned long, void*);
int __stdcall EnumGroupsCallback(unsigned long, unsigned long,
    const DPNAME*, unsigned long, void*);
int __stdcall EnumPlayersCallback(unsigned long, unsigned long,
    const DPNAME*, unsigned long, void*);

// Only the first CDPlay object calls CoInitialize.
static bool bCoInitialized = false;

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
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::InitConnection(CDPlayConnection* pConnection)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->InitializeConnection(pConnection->pConnection, 0);
    if (m_hRes < 0)
        return false;
    return true;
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
    if (password) {
        desc.lpszPasswordA = password;
        // Retail bug: the password is passed to Open, but this flag
        // change never reaches the descriptor.
        //
        // Never read. desc.dwFlags already holds the previous flags.
        dwFlags |= DPSESSION_PASSWORDREQUIRED;
    }
    if (m_guid != GUID_NULL)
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
    if (m_guid != GUID_NULL)
        desc.guidApplication = m_guid;
    m_hRes = m_lpDP->Open(&desc, DPOPEN_JOIN);
    if (m_hRes < 0)
        return false;
    m_isHost = false;
    GetCaps(&m_caps, true);
    return true;
}

// Query the required buffer size first. The session, name and
// password come back in the same allocation.
DPSESSIONDESC2* CDPlay::GetCurrSession()
{
    if (!m_lpDP)
        return NULL;
    unsigned long dwSize = 0;
    m_hRes = m_lpDP->GetSessionDesc(NULL, &dwSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL || dwSize == 0)
        return NULL;
    DPSESSIONDESC2* buf = reinterpret_cast<DPSESSIONDESC2*>(new char[dwSize]);
    m_hRes = m_lpDP->GetSessionDesc(buf, &dwSize);
    if (m_hRes < 0) {
        delete buf;
        buf = NULL;
    }
    return buf;
}

bool CDPlay::UpdateSessionDesc(DPSESSIONDESC2* lpSessionDesc)
{
    m_hRes = m_lpDP->SetSessionDesc(lpSessionDesc, 0);
    if (m_hRes < 0)
        return false;
    return true;
}

unsigned long CDPlay::CreatePlayer(char* sPlayerName, void* lpData, unsigned long dwSize, void* hEvent)
{
    if (!m_lpDP)
        return 0;
    DPNAME name;
    unsigned long dpID;
    unsigned long flags = 0;
    memset(&name, 0, sizeof(name));
    name.dwSize = sizeof(DPNAME);
    name.lpszShortNameA = sPlayerName;
    if (m_isHost)
        flags = DPPLAYER_SERVERPLAYER;
    m_hRes = m_lpDP->CreatePlayer(
        &dpID, &name, hEvent, lpData, dwSize, flags);
    if (m_hRes < 0)
        return 0;
    return dpID;
}

bool CDPlay::DestroyPlayer(unsigned long playerId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->DestroyPlayer(playerId);
    if (m_hRes < 0)
        return false;
    return true;
}

unsigned long CDPlay::CreateGroup(char* sGroupName, void* pGroupData, unsigned long dwGroupDataSize, bool stagingArea)
{
    if (!m_lpDP)
        return 0;
    DPNAME dpName;
    unsigned long dpId;
    unsigned long flags = 0;
    dpName.dwSize = sizeof(DPNAME);
    dpName.dwFlags = 0;
    dpName.lpszShortNameA = sGroupName;
    dpName.lpszLongNameA = sGroupName;
    if (stagingArea)
        flags = DPGROUP_STAGINGAREA;
    m_hRes = m_lpDP->CreateGroup(&dpId, &dpName, pGroupData, dwGroupDataSize, flags);
    if (m_hRes < 0)
        return 0;
    return dpId;
}

unsigned long CDPlay::CreateGroupInGroup(unsigned long dpidParent, char* sGroupName, void* pGroupData, unsigned long dataSize, bool stagingArea)
{
    DPNAME dpName;
    unsigned long dpId;
    unsigned long flags = 0;
    dpName.dwSize = sizeof(DPNAME);
    dpName.dwFlags = 0;
    dpName.lpszShortNameA = sGroupName;
    dpName.lpszLongNameA = sGroupName;
    if (stagingArea)
        flags = DPGROUP_STAGINGAREA;
    m_hRes = m_lpDP->CreateGroupInGroup(dpidParent, &dpId, &dpName, pGroupData, dataSize, flags);
    if (m_hRes < 0)
        return 0;
    return dpId;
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
    if (m_hRes < 0)
        return false;
    return true;
}

// Enumeration callbacks receive this as their context. Store and
// clear the caller's array before DirectPlay starts filling it.
bool CDPlay::EnumConnections(CAutoArray<CDPlayConnection>* pConnectionArray)
{
    if (!m_lpDP)
        return false;
    m_pConnectionArray = pConnectionArray;
    m_pConnectionArray->Destroy(true);
    m_hRes = m_lpDP->EnumConnections(NULL, EnumConnectionsCallback, this,
                                     DPCONNECTION_DIRECTPLAY);
    if (m_hRes < 0)
        return false;
    return true;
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

bool CDPlay::EnumGroups(CAutoArray<CDPlayGroup>* pGroupArray, GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pGroupArray = pGroupArray;
    m_pGroupArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroups(lpGuidInstance, EnumGroupsCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::EnumPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    m_hRes = m_lpDP->EnumPlayers(lpGuidInstance, EnumPlayersCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, lpGuidInstance, EnumPlayersCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::EnumSessions(CAutoArray<CDPlaySession>* pSessionArray, unsigned long timeOut, unsigned long dwFlags)
{
    if (!m_lpDP)
        return false;
    m_pSessionArray = pSessionArray;
    m_pSessionArray->Destroy(true);
    DPSESSIONDESC2 dpDesc;
    memset(&dpDesc, 0, sizeof(dpDesc));
    dpDesc.dwSize = sizeof(dpDesc);
    dpDesc.guidApplication = m_guid;
    m_hRes = m_lpDP->EnumSessions(&dpDesc, timeOut, EnumSession, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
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
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::Send(void* lpData, unsigned long dwSize, unsigned long idFrom, unsigned long idTo, bool guaranteed)
{
    if (!m_lpDP)
        return false;
    unsigned long flags = DPSEND_GUARANTEED;
    if (!guaranteed)
        flags = 0;
    m_hRes = m_lpDP->Send(idFrom, idTo, flags, lpData, dwSize);
    if (m_hRes < 0)
        return false;
    return true;
}

// The sender identifies system traffic. Only those packets start
// with a DirectPlay message type.
//
//    Receive --+-- from DPID_SYSMSG --> ReceiveSystemMsg --> SysMsg...
//              |
//              +-- from a player ----> ReceiveMsg
bool CDPlay::Receive(unsigned long* pFromID, unsigned long* pToID, CDPlayMsg* pMsg, unsigned long dwFlags)
{
    if (!m_lpDP)
        return false;
    unsigned long buffSize = pMsg->dataSize;
    do {
        m_hRes = m_lpDP->Receive(pFromID, pToID, dwFlags, pMsg->pData, &buffSize);
        if (m_hRes == DPERR_NOMESSAGES)
            return false;
        if (m_hRes == DPERR_BUFFERTOOSMALL)
            pMsg->AllocSize(buffSize);
        else
            break;
    } while (m_hRes == DPERR_BUFFERTOOSMALL);
    if (m_hRes < 0)
        return false;
    if (*pFromID == DPID_SYSMSG)
        return ReceiveSystemMsg(*pToID, pMsg);
    return ReceiveMsg(*pFromID, *pToID, pMsg);
}

bool CDPlay::FlushReceiveQueue()
{
    CDPlayMsg msg;
    unsigned long buffSize;
    unsigned long from;
    unsigned long to;
    unsigned long flags = DPRECEIVE_ALL;
    buffSize = 0;
    while (1) {
        m_hRes = m_lpDP->Receive(
            &from, &to, flags, msg.pData, &buffSize);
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
    switch (pMsg->GetId()) {
    case DPSYS_ADDGROUPTOGROUP:
        return SysMsgAddGroupToGroup(reinterpret_cast<DPMSG_ADDGROUPTOGROUP*>(pMsg->pData), toID);
    case DPSYS_ADDPLAYERTOGROUP:
        return SysMsgAddPlayerToGroup(reinterpret_cast<DPMSG_ADDPLAYERTOGROUP*>(pMsg->pData), toID);
    case DPSYS_CHAT:
        return SysMsgChat(reinterpret_cast<DPMSG_CHAT*>(pMsg->pData), toID);
    case DPSYS_CREATEPLAYERORGROUP:
        return SysMsgCreatePlayerOrGroup(reinterpret_cast<DPMSG_CREATEPLAYERORGROUP*>(pMsg->pData), toID);
    case DPSYS_DELETEGROUPFROMGROUP:
        return SysMsgDeleteGroupFromGroup(reinterpret_cast<DPMSG_DELETEGROUPFROMGROUP*>(pMsg->pData), toID);
    case DPSYS_DELETEPLAYERFROMGROUP:
        return SysMsgDeletePlayerFromGroup(reinterpret_cast<DPMSG_DELETEPLAYERFROMGROUP*>(pMsg->pData), toID);
    case DPSYS_DESTROYPLAYERORGROUP:
        return SysMsgDestroyPlayerOrGroup(reinterpret_cast<DPMSG_DESTROYPLAYERORGROUP*>(pMsg->pData), toID);
    case DPSYS_HOST:
        return SysMsgHost(reinterpret_cast<DPMSG_HOST*>(pMsg->pData), toID);
    case DPSYS_SECUREMESSAGE:
        return SysMsgSecureMessage(reinterpret_cast<DPMSG_SECUREMESSAGE*>(pMsg->pData), toID);
    case DPSYS_SESSIONLOST:
        return SysMsgSessionLost(reinterpret_cast<DPMSG_SESSIONLOST*>(pMsg->pData), toID);
    case DPSYS_SETPLAYERORGROUPDATA:
        return SysMsgSetPlayerOrGroupData(reinterpret_cast<DPMSG_SETPLAYERORGROUPDATA*>(pMsg->pData), toID);
    case DPSYS_SETPLAYERORGROUPNAME:
        return SysMsgSetPlayerOrGroupName(reinterpret_cast<DPMSG_SETPLAYERORGROUPNAME*>(pMsg->pData), toID);
    case DPSYS_SETSESSIONDESC:
        return SysMsgSetSessionDesc(reinterpret_cast<DPMSG_SETSESSIONDESC*>(pMsg->pData), toID);
    case DPSYS_STARTSESSION:
        return SysMsgStartSession(reinterpret_cast<DPMSG_STARTSESSION*>(pMsg->pData), toID);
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
        language::Tr("network.error.unknown_error");

    switch (error) {
    case DPERR_ALREADYINITIALIZED:
        description = language::Tr("network.error.already_initialized");
        break;
    case DPERR_ACCESSDENIED:
        description = language::Tr("network.error.access_denied");
        break;
    case DPERR_ACTIVEPLAYERS:
        description = language::Tr("network.error.active_players");
        break;
    case DPERR_BUFFERTOOSMALL:
        description = language::Tr("network.error.buffer_too_small");
        break;
    case DPERR_CANTADDPLAYER:
        description = language::Tr("network.error.cant_add_player");
        break;
    case DPERR_CANTCREATEGROUP:
        description = language::Tr("network.error.cant_create_group");
        break;
    case DPERR_CANTCREATEPLAYER:
        description = language::Tr("network.error.cant_create_player");
        break;
    case DPERR_CANTCREATESESSION:
        description = language::Tr("network.error.cant_create_session");
        break;
    case DPERR_CAPSNOTAVAILABLEYET:
        description = language::Tr("network.error.caps_not_available_yet");
        break;
    case DPERR_EXCEPTION:
        description = language::Tr("network.error.exception");
        break;
    case DPERR_GENERIC:
        description = language::Tr("network.error.generic");
        break;
    case DPERR_INVALIDFLAGS:
        description = language::Tr("network.error.invalid_flags");
        break;
    case DPERR_INVALIDOBJECT:
        description = language::Tr("network.error.invalid_object");
        break;
    case DPERR_INVALIDPARAM:
        description = language::Tr("network.error.invalid_parameter_s");
        break;
    case DPERR_INVALIDPLAYER:
        description = language::Tr("network.error.invalid_player");
        break;
    case DPERR_INVALIDGROUP:
        description = language::Tr("network.error.invalid_group");
        break;
    case DPERR_NOCAPS:
        description = language::Tr("network.error.no_caps");
        break;
    case DPERR_NOCONNECTION:
        description = language::Tr("network.error.no_connection");
        break;
    case DPERR_NOMEMORY:
        description = language::Tr("network.error.out_of_memory");
        break;
    case DPERR_NOMESSAGES:
        description = language::Tr("network.error.no_messages");
        break;
    case DPERR_NONAMESERVERFOUND:
        description = language::Tr("network.error.no_name_server_found");
        break;
    case DPERR_NOPLAYERS:
        description = language::Tr("network.error.no_players");
        break;
    case DPERR_NOSESSIONS:
        description = language::Tr("network.error.no_sessions");
        break;
    case DPERR_PENDING:
        description = language::Tr("network.error.pending");
        break;
    case DPERR_SENDTOOBIG:
        description = language::Tr("network.error.send_to_big");
        break;
    case DPERR_TIMEOUT:
        description = language::Tr("network.error.timeout");
        break;
    case DPERR_UNAVAILABLE:
        description = language::Tr("network.error.unavailable");
        break;
    case DPERR_UNSUPPORTED:
        description = language::Tr("network.error.unsupported");
        break;
    case DPERR_BUSY:
        description = language::Tr("network.error.busy");
        break;
    case DPERR_USERCANCEL:
        description = language::Tr("network.error.user_cancel");
        break;
    case DPERR_NOINTERFACE:
        description = language::Tr("network.error.no_interface");
        break;
    case DPERR_CANNOTCREATESERVER:
        description = language::Tr("network.error.cannot_create_server");
        break;
    case DPERR_PLAYERLOST:
        description = language::Tr("network.error.player_lost");
        break;
    case DPERR_SESSIONLOST:
        description = language::Tr("network.error.session_lost");
        break;
    case DPERR_UNINITIALIZED:
        description = language::Tr("network.error.uninitialized");
        break;
    case DPERR_NONEWPLAYERS:
        description = language::Tr("network.error.no_new_players");
        break;
    case DPERR_INVALIDPASSWORD:
        description = language::Tr("network.error.invalid_password");
        break;
    case DPERR_CONNECTING:
        description = language::Tr("network.error.connecting");
        break;
    case DPERR_BUFFERTOOLARGE:
        description = language::Tr("network.error.buffer_too_large");
        break;
    case DPERR_CANTCREATEPROCESS:
        description = language::Tr("network.error.cant_create_process");
        break;
    case DPERR_APPNOTSTARTED:
        description = language::Tr("network.error.app_not_started");
        break;
    case DPERR_INVALIDINTERFACE:
        description = language::Tr("network.error.invalid_interface");
        break;
    case DPERR_NOSERVICEPROVIDER:
        description = language::Tr("network.error.no_service_provider");
        break;
    case DPERR_UNKNOWNAPPLICATION:
        description = language::Tr("network.error.unknown_application");
        break;
    case DPERR_NOTLOBBIED:
        description = language::Tr("network.error.not_lobbied");
        break;
    case DPERR_SERVICEPROVIDERLOADED:
        description = language::Tr("network.error.service_provider_loaded");
        break;
    case DPERR_ALREADYREGISTERED:
        description = language::Tr("network.error.already_registered");
        break;
    case DPERR_NOTREGISTERED:
        description = language::Tr("network.error.not_registered");
        break;
    case DPERR_AUTHENTICATIONFAILED:
        description = language::Tr("network.error.authentication_failed");
        break;
    case DPERR_CANTLOADSSPI:
        description = language::Tr("network.error.cant_load_sspi");
        break;
    case DPERR_ENCRYPTIONFAILED:
        description = language::Tr("network.error.encryption_failed");
        break;
    case DPERR_SIGNFAILED:
        description = language::Tr("network.error.sign_failed");
        break;
    case DPERR_CANTLOADSECURITYPACKAGE:
        description = language::Tr("network.error.cant_load_security_package");
        break;
    case DPERR_ENCRYPTIONNOTSUPPORTED:
        description = language::Tr("network.error.encryption_not_supported");
        break;
    case DPERR_CANTLOADCAPI:
        description = language::Tr("network.error.cant_load_capi");
        break;
    case DPERR_NOTLOGGEDIN:
        description = language::Tr("network.error.not_logged_in");
        break;
    case DPERR_LOGONDENIED:
        description = language::Tr("network.error.logon_denied");
        break;
    }

    strcpy(sDesc, description);
}

bool CDPlay::SysMsgHost(DPMSG_HOST* pSysMsg, unsigned long toID)
{
    m_isHost = true;
    return true;
}

bool CDPlay::SysMsgCreatePlayerOrGroup(DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    return true;
}

bool CDPlay::SysMsgDestroyPlayerOrGroup(
    DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    return true;
}

bool CDPlay::AddPlayerToGroup(unsigned long groupId, unsigned long playerId)
{
    m_hRes = m_lpDP->AddPlayerToGroup(groupId, playerId);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::DeletePlayerFromGroup(unsigned long groupId, unsigned long playerId)
{
    m_hRes = m_lpDP->DeletePlayerFromGroup(groupId, playerId);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::SetPlayerName(unsigned long playerId, char* sShort, char* sLong, unsigned long dwFlags)
{
    if (!sLong)
        sLong = sShort;
    DPNAME dpn;
    dpn.dwSize = sizeof(DPNAME);
    dpn.dwFlags = 0;
    dpn.lpszShortNameA = sShort;
    dpn.lpszLongNameA = sLong;
    m_hRes = m_lpDP->SetPlayerName(playerId, &dpn, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::GetPlayerName(unsigned long playerId, char* sShort, int maxShort, char* sLong, int maxLong)
{
    CDPlayMsg name;
    unsigned long size = 0;
    m_hRes = m_lpDP->GetPlayerName(playerId, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return false;
    name.AllocSize(size + 1);
    m_hRes = m_lpDP->GetPlayerName(playerId, name.pData, &size);
    if (m_hRes < 0)
        return false;
    DPNAME* dpName = reinterpret_cast<DPNAME*>(name.pData);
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
    if (m_hRes < 0)
        return false;
    return true;
}

void* CDPlay::GetGroupData(unsigned long groupId, unsigned long* pdwSize, unsigned long dwFlags)
{
    unsigned char* pData = NULL;
    unsigned long dwSize = 0;
    if (pdwSize)
        dwSize = *pdwSize;
    m_hRes = m_lpDP->GetGroupData(groupId, pData, &dwSize, dwFlags);
    if (m_hRes < 0) {
        if (m_hRes != DPERR_BUFFERTOOSMALL)
            return NULL;
        m_hRes = 0;
        if (dwSize == 0)
            return NULL;
        pData = new unsigned char[dwSize];
        m_hRes = m_lpDP->GetGroupData(groupId, pData, &dwSize, dwFlags);
        if (m_hRes < 0) {
            delete pData;
            return NULL;
        }
    }
    if (pdwSize)
        *pdwSize = dwSize;
    return pData;
}

bool CDPlay::SetGroupName(unsigned long groupId, char* sShort, char* sLong, unsigned long dwFlags)
{
    if (!sLong)
        sLong = sShort;
    DPNAME dpn;
    dpn.dwSize = sizeof(DPNAME);
    dpn.dwFlags = 0;
    dpn.lpszShortNameA = sShort;
    dpn.lpszLongNameA = sLong;
    m_hRes = m_lpDP->SetGroupName(groupId, &dpn, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::GetGroupName(unsigned long groupId, char* sShort, int maxShort, char* sLong, int maxLong)
{
    CDPlayMsg name;
    unsigned long size = 0;
    m_hRes = m_lpDP->GetGroupName(groupId, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return false;
    name.AllocSize(size + 1);
    m_hRes = m_lpDP->GetGroupName(groupId, name.pData, &size);
    if (m_hRes < 0)
        return false;
    DPNAME* dpName = reinterpret_cast<DPNAME*>(name.pData);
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
    if (m_hRes < 0)
        return false;
    return true;
}

void* CDPlay::GetPlayerData(unsigned long playerId, unsigned long* pdwSize, unsigned long dwFlags)
{
    unsigned char* pData = NULL;
    unsigned long dwSize = 0;
    if (pdwSize)
        dwSize = *pdwSize;
    m_hRes = m_lpDP->GetPlayerData(playerId, pData, &dwSize, dwFlags);
    if (m_hRes < 0) {
        if (m_hRes != DPERR_BUFFERTOOSMALL)
            return NULL;
        m_hRes = 0;
        if (dwSize == 0)
            return NULL;
        pData = new unsigned char[dwSize];
        m_hRes = m_lpDP->GetPlayerData(playerId, pData, &dwSize, dwFlags);
        if (m_hRes < 0) {
            delete pData;
            return NULL;
        }
    }
    if (pdwSize)
        *pdwSize = dwSize;
    return pData;
}

// Never read.
// Buf is set to NULL before allocation.
unsigned char* CDPlay::GetPlayerAddress(unsigned long dpid, unsigned long* pSize)
{
    unsigned long size = 0;
    unsigned char* buf = NULL;
    if (!m_lpDP)
        return NULL;
    m_hRes = m_lpDP->GetPlayerAddress(dpid, NULL, &size);
    if (size == 0)
        return NULL;
    if (pSize)
        *pSize = size;
    buf = new unsigned char[size];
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
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::GetSendQueueSize(unsigned long from, unsigned long to, unsigned long& numMsgs, unsigned long& numBytes)
{
    m_hRes = m_lpDP->GetMessageQueue(from, to, DPMESSAGEQUEUE_SEND, &numMsgs, &numBytes);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlay::GetReceiveQueueSize(unsigned long from, unsigned long to, unsigned long& numMsgs, unsigned long& numBytes)
{
    m_hRes = m_lpDP->GetMessageQueue(from, to, DPMESSAGEQUEUE_RECEIVE, &numMsgs,
                                     &numBytes);
    if (m_hRes < 0)
        return false;
    return true;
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

// Register the game in the current directory and name its launcher.
bool CDPlayLobby::RegisterApp(char* szAppName, char* szFile, char* szCmd,
                              GUID appGuid, char* executableName)
{
    DPAPPLICATIONDESC2 desc;
    char curDir[_MAX_PATH + 1];
    if (!m_lpLobby)
        return false;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = 0;
    desc.lpszApplicationNameA = szAppName;
    desc.lpszDescriptionA = NULL;
    desc.lpszDescriptionW = NULL;
    platform::currentFolder(curDir, sizeof(curDir));
    desc.lpszPathA = curDir;
    desc.lpszCurrentDirectoryA = curDir;
    desc.lpszFilenameA = szFile;
    desc.guidApplication = appGuid;
    desc.lpszCommandLineA = szCmd;
    desc.lpszAppLauncherNameA = executableName;
    m_hRes = m_lpLobby->RegisterApplication(0, &desc);
    if (m_hRes < 0)
        return false;
    return true;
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
    if (m_hRes < 0)
        return false;
    return true;
}

DPLCONNECTION* CDPlayLobby::GetConnectionSettings(unsigned long dwAppId, unsigned long* pSize)
{
    DPLCONNECTION* buf;
    unsigned long size = 0;
    if (!m_lpLobby)
        return NULL;
    m_hRes = m_lpLobby->GetConnectionSettings(dwAppId, NULL, &size);
    if (pSize)
        *pSize = size;
    if (size == 0)
        return NULL;
    buf = reinterpret_cast<DPLCONNECTION*>(new char[size]);
    m_hRes = m_lpLobby->GetConnectionSettings(dwAppId, buf, &size);
    if (m_hRes < 0) {
        delete buf;
        return NULL;
    }
    return buf;
}

// A successful second query means the lobby launched this process.
// Connect checks the settings separately to decide whether to host.
//
// Retail bug: The locked settings buffer is never released.
bool CDPlayLobby::TestLobbied()
{
    unsigned long size;
    m_hRes = m_lpLobby->GetConnectionSettings(0, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return false;
    DPLCONNECTION* connection =
        static_cast<DPLCONNECTION*>(GlobalAllocPtr(GHND, size));
    if (!connection)
        return false;
    m_hRes = m_lpLobby->GetConnectionSettings(0, connection, &size);
    if (m_hRes < 0) {
        if (m_hRes == DPERR_NOTLOBBIED)
            return false;
        return false;
    }
    return true;
}

bool CDPlayLobby::SetConnectionSettings(unsigned long dwAppId, DPLCONNECTION* pConnection)
{
    if (!m_lpLobby)
        return false;
    m_hRes = m_lpLobby->SetConnectionSettings(0, dwAppId, pConnection);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::SetGroupConnectionSettings(unsigned long dpidGroup, DPLCONNECTION* pConnection)
{
    m_hRes = m_lpDP->SetGroupConnectionSettings(0, dpidGroup, pConnection);
    if (m_hRes < 0)
        return false;
    return true;
}

DPLCONNECTION* CDPlayLobby::GetGroupConnectionSettings(unsigned long dpidGroup)
{
    DPLCONNECTION* buf;
    unsigned long size = 0;
    m_hRes = m_lpDP->GetGroupConnectionSettings(0, dpidGroup, NULL, &size);
    if (size == 0)
        return NULL;
    buf = reinterpret_cast<DPLCONNECTION*>(new char[size]);
    m_hRes = m_lpDP->GetGroupConnectionSettings(0, dpidGroup, buf, &size);
    if (m_hRes < 0) {
        delete buf;
        return NULL;
    }
    return buf;
}

// Retail bug: The settings pointer is used without checking whether
// GetConnectionSettings succeeded.
bool CDPlayLobby::Connect()
{
    DPLCONNECTION* conn = GetConnectionSettings(0, NULL);
    if (conn->dwFlags & DPLCONNECTION_CREATESESSION)
        m_isHost = true;
    else
        m_isHost = false;
    delete conn;
    if (m_lpDP) {
        m_lpDP->Release();
        m_lpDP = NULL;
    }
    m_hRes = m_lpLobby->ConnectEx(0, IID_IDirectPlay4A, reinterpret_cast<void**>(&m_lpDP), NULL);
    if (m_hRes < 0)
        return false;
    return true;
}

// Never called.
// Send a standard lobby message.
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

// Never called.
// Send application data without the standard lobby flag.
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

// Never called.
// Retry after growing the buffer. A system or standard message
// handled by the lobby is withheld from the application.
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

// DirectPlay first reports the address size. CDPlayConnection copies
// the finished address, so the buffer only lives through construction.
CDPlayConnection* CDPlayLobby::CreateProviderConnection(const GUID& provider,
    const char* name, DPCOMPOUNDADDRESSELEMENT* elements, unsigned long count)
{
    unsigned long size = 0;
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &size);
    if (m_hRes != DPERR_BUFFERTOOSMALL || size == 0)
        return NULL;

    std::vector<unsigned char> address(size);
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, &address[0], &size);
    if (m_hRes < 0)
        return NULL;
    return new CDPlayConnection(&provider, size, &address[0], name);
}

// Each builder reserves ten elements for CreateCompoundAddress.
// Brackets mark optional components. Strings include the final NUL.
//
//    TCP/IP   [previous elements] + TCP/IP + [IP address]
//    IPX      [previous elements] + IPX
//    Modem                          MODEM  + [modem name] + [phone]
//    Serial                         SERIAL + [port settings]
//
// Retail bug: TCP/IP and IPX never check how many slots remain after
// copying the previous elements.
CDPlayConnection* CDPlayLobby::CreateTCPIPConnection(
    char* sIPAddress, const char* sName, CDPlayConnection* pConnAppend)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long count;
    CAutoArray<CDPlayAddressElement> addresses;
    unsigned long i;

    count = 0;
    if (pConnAppend) {
        if (!EnumAddress(pConnAppend->pConnection, pConnAppend->size, &addresses))
            return NULL;
        for (i = 0; i < addresses.GetCount(); i++) {
            CDPlayAddressElement* element = addresses.Get(i);
            elements[count].guidDataType = element->m_guid;
            elements[count].dwDataSize = element->m_size;
            elements[count].lpData = element->m_pData;
            count++;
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
    return CreateProviderConnection(DPSPGUID_TCPIP, sName, elements, count);
}

CDPlayConnection* CDPlayLobby::CreateIPXConnection(const char* sName, CDPlayConnection* pConnAppend)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long count = 0;
    CAutoArray<CDPlayAddressElement> addresses;
    if (pConnAppend) {
        if (!EnumAddress(pConnAppend->pConnection, pConnAppend->size, &addresses))
            return NULL;
        for (unsigned long i = 0; i < addresses.GetCount(); i++) {
            CDPlayAddressElement* elem = addresses.Get(i);
            elements[count].guidDataType = elem->m_guid;
            elements[count].dwDataSize = elem->m_size;
            elements[count].lpData = elem->m_pData;
            count++;
        }
    }
    elements[count].guidDataType = DPAID_ServiceProvider;
    elements[count].dwDataSize = sizeof(GUID);
    elements[count].lpData = const_cast<GUID*>(&DPSPGUID_IPX);
    ++count;
    return CreateProviderConnection(DPSPGUID_IPX, sName, elements, count);
}

CDPlayConnection* CDPlayLobby::CreateModemConnection(const char* sName, char* sPhoneNbr, char* sModemString)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long count = 0;
    elements[count].guidDataType = DPAID_ServiceProvider;
    elements[count].dwDataSize = sizeof(GUID);
    elements[count].lpData = const_cast<GUID*>(&DPSPGUID_MODEM);
    count++;
    if (sModemString) {
        elements[count].guidDataType = DPAID_Modem;
        elements[count].dwDataSize = strlen(sModemString) + 1;
        elements[count].lpData = sModemString;
        count++;
    }
    if (sPhoneNbr) {
        elements[count].guidDataType = DPAID_Phone;
        elements[count].dwDataSize = strlen(sPhoneNbr) + 1;
        elements[count].lpData = sPhoneNbr;
        count++;
    }
    return CreateProviderConnection(DPSPGUID_MODEM, sName, elements, count);
}

CDPlayConnection* CDPlayLobby::CreateSerialConnection(const char* sName, _DPCOMPORTADDRESS* comPortInfo)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    unsigned long count = 0;
    elements[count].guidDataType = DPAID_ServiceProvider;
    elements[count].dwDataSize = sizeof(GUID);
    elements[count].lpData = const_cast<GUID*>(&DPSPGUID_SERIAL);
    count++;
    if (comPortInfo) {
        elements[count].guidDataType = DPAID_ComPort;
        elements[count].dwDataSize = sizeof(*comPortInfo);
        elements[count].lpData = comPortInfo;
        count++;
    }
    return CreateProviderConnection(DPSPGUID_SERIAL, sName, elements, count);
}

bool CDPlayLobby::HandleSystemLobbyMsg(unsigned long dwAppId, CDPlayMsg* pMsg)
{
    return true;
}

bool CDPlayLobby::EnumLobbyConnections(CAutoArray<CDPlayConnection>* pConnectionArray)
{
    if (!m_lpDP)
        return false;
    m_pConnectionArray = pConnectionArray;
    m_pConnectionArray->Destroy(true);
    m_hRes = m_lpDP->EnumConnections(&m_guid, EnumConnectionsCallback, this,
                                     DPCONNECTION_DIRECTPLAYLOBBY);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::EnumGroupsInGroup(CAutoArray<CDPlayGroup>* pGroupArray, unsigned long dpidParent, unsigned long dwFlags)
{
    m_pGroupArray = pGroupArray;
    m_pGroupArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroupsInGroup(dpidParent, NULL, EnumGroupsCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, NULL, EnumPlayersCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::EnumGroupPlayersRemote(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    dwFlags |= DPENUMPLAYERS_SESSION;
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, lpGuidInstance, EnumPlayersCallback, this,
                                      dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::EnumAddress(void* pConn, unsigned long size, CAutoArray<CDPlayAddressElement>* pArray)
{
    m_pAddressArray = pArray;
    m_pAddressArray->Destroy(true);
    m_hRes = m_lpLobby->EnumAddress(EnumAddressCallback, pConn, size, this);
    if (m_hRes < 0)
        return false;
    return true;
}

bool CDPlayLobby::AddAddressEnum(const GUID* guid, unsigned long dataSize, const void* pData)
{
    m_pAddressArray->Add(new CDPlayAddressElement(guid, pData, dataSize));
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
    CDPlayAddressElement* elem;
    for (unsigned long i = 0; i < addressArray.GetCount(); ++i) {
        elem = addressArray.Get(i);
        if (elem->m_guid == DPAID_INet) {
            strcpy(sIPAddress, reinterpret_cast<char*>(elem->m_pData));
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
    CDPlayLobby* lobby = static_cast<CDPlayLobby*>(lpContext);
    return lobby->AddAddressEnum(&guidDataType, dwDataSize, lpData);
}

int __stdcall EnumSession(const DPSESSIONDESC2* lpDPSessionDesc, unsigned long* lpdwTimeOut, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddSessionEnum(lpDPSessionDesc, dwFlags);
}

int __stdcall EnumConnectionsCallback(const GUID* lpguidSP, void* lpConnection, unsigned long dwConnectionSize, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddConnectionEnum(lpguidSP, lpConnection, dwConnectionSize, lpName, dwFlags);
}

int __stdcall EnumGroupsCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddGroupEnum(dpid, lpName, dwFlags);
}

int __stdcall EnumPlayersCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddPlayerEnum(dpid, lpName, dwFlags);
}

template
void CAutoArray<CDPlayAddressElement>::Destroy(bool deleteData);

template
CDPlayAddressElement* CAutoArray<CDPlayAddressElement>::Get(unsigned long elementNbr);

template
bool CAutoArray<CDPlayAddressElement>::Put(unsigned long elementNbr, CDPlayAddressElement* element);

template
unsigned long CAutoArray<CDPlayAddressElement>::GetCount();
