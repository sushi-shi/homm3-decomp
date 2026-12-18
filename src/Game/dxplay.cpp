// Retail emits this TU in the drawing->event_record gap (0x96c50..0x9a1e0,
// retail address bracket); ds_engine, the other alphabetical
// candidate for that gap, is NOT resident here - GetErrorDesc's DPERR switch,
// the CDPlay/CDPlayLobby/CAutoArray vtables and the cinit tail all place the
// whole gap in dxplay. Header-inline virtuals retain their canonical bodies
// and VA annotations in dxplay.h; ordinary definitions here follow retail RVA.

// The CDPlay (0x63dc28, 62 slots), CDPlayLobby (0x63dd20, 73 slots) and
// CAutoArray<CDPlayAddressElement> (0x63de44, 7 slots) vtables read out of the
// image are the primary identity oracle: each slot is a direct address-take of
// a virtual, and the slot order matches dxplay.h's declaration order exactly
// (SetGuid slot30 +0x78, IsHost slot36 +0x90, both already proven by the three
// compiled bodies).  Non-virtual Create*Connection are dispatched from one
// remote-side caller (0x1556e0) in source order; the two CDPlayLobby ctor/dtor
// rows are proven by their dual base+derived vtable stores.
// dxplay.cpp is the DirectPlay TU: it sees the complete DP6 value structures and
// the lobby non-virtual member set, exactly as retail did.
#include "va.h"

// The standard header prefix is inferred from the GUID operators'
// position after the address element destructor in Chinese SoD.
#include <string>
#include <limits>
#include <vector>
#include <objbase.h>
// SoD 0x50f700 and 0x50f730 place the GUID comparisons in the
// precompiled part. CDPlay's inline members follow their first callers.
#pragma hdrstop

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
// process the first time any DirectPlay object is built. Retail's inlined copy
// in the CDPlayLobby constructor tests and sets this byte around CoInitialize
// (0x4988ca/0x4988d9).
DATA(0x006969d8) static bool bCoInitialized = false;

// inlined into the CDPlayLobby (and CDPlayHeroes)
// constructors. The process is CoInitialized once, guarded by a file-scope
// flag.
DC_ADDRESS(0x08a074, 0x70)
DC_LOC(66, 24)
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

VA_COMPGEN(0x00496ce0, 0x2F, SCALAR_DELETING_DTOR, CDPlay)

VA(0x00496d10, 0x14)
DC_ADDRESS(0x08a0e4, 0x36)
OD_ADDRESS(0x509e90, 0x37)
DC_LOC(92, 6)
CDPlay::~CDPlay()
{
    if (m_lpDP)
        m_lpDP->Release();
}

VA(0x00496d30, 0x3A)
DC_ADDRESS(0x08a11c, 0x4)
OD_ADDRESS(0x509ee0, 0x68)
DC_LOC(100, 16)  // DC stub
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

VA(0x00496d70, 0x33)
DC_ADDRESS(0x08a120, 0x34)
OD_ADDRESS(0x509f70, 0x55)
DC_LOC(121, 8)
bool CDPlay::InitConnection(CDPlayConnection* pConnection)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->InitializeConnection(pConnection->pConnection, 0);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00496db0, 0xB0)
DC_ADDRESS(0x08a154, 0x4)
OD_ADDRESS(0x509fe0, 0xe6)
DC_LOC(134, 37)  // DC stub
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
        // Dead in retail (never read; SoD 3.1 /Od 0x509fe0, unconfirmed in
        // Complete): the flag lands in the parameter after desc.dwFlags
        // took its copy.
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

VA(0x00496e60, 0xB8)
DC_ADDRESS(0x08a158, 0x4)
OD_ADDRESS(0x50a100, 0xe5)
DC_LOC(175, 33)  // DC stub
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

VA(0x00496f20, 0x6D)
DC_ADDRESS(0x08a15c, 0x72)
OD_ADDRESS(0x50a220, 0xb8)
DC_LOC(212, 24)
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

VA(0x00496f90, 0x22)
DC_ADDRESS(0x08a1d0, 0x28)
OD_ADDRESS(0x50a310, 0x42)
DC_LOC(239, 7)
bool CDPlay::UpdateSessionDesc(DPSESSIONDESC2* lpSessionDesc)
{
    m_hRes = m_lpDP->SetSessionDesc(lpSessionDesc, 0);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00496fc0, 0x72)
DC_ADDRESS(0x08a1f8, 0x94)
OD_ADDRESS(0x50a370, 0x99)
DC_LOC(251, 20)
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

VA(0x00497040, 0x2B)
DC_ADDRESS(0x08a28c, 0x2e)
OD_ADDRESS(0x50a430, 0x4d)
DC_LOC(276, 8)
bool CDPlay::DestroyPlayer(unsigned long playerId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->DestroyPlayer(playerId);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00497070, 0x66)
DC_ADDRESS(0x08a2bc, 0x5e)
OD_ADDRESS(0x50a490, 0x92)
DC_LOC(289, 20)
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

VA(0x004970e0, 0x62)
DC_ADDRESS(0x08a31c, 0x5c)
OD_ADDRESS(0x50a550, 0x8d)
DC_LOC(314, 17)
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

VA(0x00497150, 0x2F)
DC_ADDRESS(0x08a378, 0x2a)
OD_ADDRESS(0x50a600, 0x4c)
DC_LOC(336, 7)
bool CDPlay::DestroyGroup(unsigned long groupId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->DestroyGroup(groupId);
    return m_hRes >= 0;
}

VA(0x00497180, 0x27)
DC_ADDRESS(0x08a3a4, 0x28)
OD_ADDRESS(0x50a660, 0x47)
DC_LOC(346, 7)
bool CDPlay::DeleteGroupFromGroup(unsigned long dpidParent, unsigned long dpidGroup)
{
    m_hRes = m_lpDP->DeleteGroupFromGroup(dpidParent, dpidGroup);
    if (m_hRes < 0)
        return false;
    return true;
}

// SoD 3.1 /Od 0x50a6c0 form: the array is cleared through the member just set.
VA(0x004971b0, 0x94)
DC_ADDRESS(0x08a3cc, 0x46)
OD_ADDRESS(0x50a6c0, 0x6f)
DC_LOC(359, 13)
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

VA(0x00497250, 0x34)
DC_ADDRESS(0x08a414, 0x42)
OD_ADDRESS(0x50a750, 0x51)
DC_LOC(377, 7)
bool CDPlay::StartSession(unsigned long groupId)
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->StartSession(0, groupId);
    return m_hRes >= 0;
}

VA(0x00497290, 0x22)
DC_ADDRESS(0x08a458, 0x2a)
OD_ADDRESS(0x50a7c0, 0x44)
DC_LOC(387, 7)
bool CDPlay::CloseSession()
{
    if (!m_lpDP)
        return false;
    m_hRes = m_lpDP->Close();
    return m_hRes >= 0;
}

// SoD 3.1 /Od 0x50a820 form: the array is cleared through the member just set.
VA(0x004972c0, 0x71)
DC_ADDRESS(0x08a484, 0x44)
OD_ADDRESS(0x50a820, 0x63)
DC_LOC(397, 11)
bool CDPlay::EnumGroups(CAutoArray<CDPlayGroup>* pGroupArray, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pGroupArray = pGroupArray;
    m_pGroupArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroups(lpGuidInstance, EnumGroupsCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

// SoD 3.1 /Od 0x50a8a0 form: the array is cleared through the member just set.
VA(0x00497340, 0x71)
DC_ADDRESS(0x08a4c8, 0x44)
OD_ADDRESS(0x50a8a0, 0x63)
DC_LOC(413, 11)
bool CDPlay::EnumPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    m_hRes = m_lpDP->EnumPlayers(lpGuidInstance, EnumPlayersCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

// SoD 3.1 /Od 0x50a920 form: the array is cleared through the member just set.
VA(0x004973c0, 0x75)
DC_ADDRESS(0x08a50c, 0x4c)
OD_ADDRESS(0x50a920, 0x67)
DC_LOC(429, 11)
bool CDPlay::EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, _GUID* lpGuidInstance, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, lpGuidInstance, EnumPlayersCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00497440, 0xB5)
DC_ADDRESS(0x08a558, 0x84)
OD_ADDRESS(0x50a9a0, 0xae)
DC_LOC(446, 20)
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

VA(0x00497500, 0x53)
DC_ADDRESS(0x08a5dc, 0x46)
OD_ADDRESS(0x50aa80, 0x6e)
DC_LOC(490, 14)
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

VA(0x00497560, 0x48)
DC_ADDRESS(0x08a624, 0x54)
OD_ADDRESS(0x50ab10, 0x78)
DC_LOC(515, 13)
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

VA(0x004975b0, 0xF3)
DC_ADDRESS(0x08a678, 0xcc)
OD_ADDRESS(0x50abb0, 0xe1)
DC_LOC(544, 25)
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
    if (!*pFromID)
        return ReceiveSystemMsg(*pToID, pMsg);
    return ReceiveMsg(*pFromID, *pToID, pMsg);
}

VA(0x004976b0, 0xDC)
DC_ADDRESS(0x08a744, 0x9c)
OD_ADDRESS(0x50ad50, 0x117)
DC_LOC(574, 24)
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

VA(0x004977c0, 0x144)
DC_ADDRESS(0x08a7e0, 0x48)
OD_ADDRESS(0x50af80, 0xa1)
DC_LOC(605, 9)
bool CDPlay::AddSessionEnum(const DPSESSIONDESC2* lpDPSessionDesc, unsigned long dwFlags)
{
    if (dwFlags & DPESC_TIMEDOUT)
        return false;
    CDPlaySession* session = new CDPlaySession(lpDPSessionDesc);
    m_pSessionArray->Add(session);
    return true;
}

VA(0x00497910, 0x180)
DC_ADDRESS(0x08a828, 0x1a2)
OD_ADDRESS(0x50b1a0, 0x24e)
DC_LOC(617, 34)
bool CDPlay::ReceiveSystemMsg(unsigned long toID, CDPlayMsg* pMsg)
{
    switch (pMsg->GetId()) {
    case DPLAY_SYSMSG_ADDGROUPTOGROUP:
        return SysMsgAddGroupToGroup(reinterpret_cast<DPMSG_ADDGROUPTOGROUP*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_ADDPLAYERTOGROUP:
        return SysMsgAddPlayerToGroup(reinterpret_cast<DPMSG_ADDPLAYERTOGROUP*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_CHAT:
        return SysMsgChat(reinterpret_cast<DPMSG_CHAT*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_CREATEPLAYERORGROUP:
        return SysMsgCreatePlayerOrGroup(reinterpret_cast<DPMSG_CREATEPLAYERORGROUP*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_DELETEGROUPFROMGROUP:
        return SysMsgDeleteGroupFromGroup(reinterpret_cast<DPMSG_ADDGROUPTOGROUP*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_DELETEPLAYERFROMGROUP:
        return SysMsgDeletePlayerFromGroup(reinterpret_cast<DPMSG_ADDPLAYERTOGROUP*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_DESTROYPLAYERORGROUP:
        return SysMsgDestroyPlayerOrGroup(reinterpret_cast<DPMSG_DESTROYPLAYERORGROUP*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_HOST:
        return SysMsgHost(reinterpret_cast<DPMSG_GENERIC*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_SECUREMESSAGE:
        return SysMsgSecureMessage(reinterpret_cast<DPMSG_SECUREMESSAGE*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_SESSIONLOST:
        return SysMsgSessionLost(reinterpret_cast<DPMSG_GENERIC*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_SETPLAYERORGROUPDATA:
        return SysMsgSetPlayerOrGroupData(reinterpret_cast<DPMSG_SETPLAYERORGROUPDATA*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_SETPLAYERORGROUPNAME:
        return SysMsgSetPlayerOrGroupName(reinterpret_cast<DPMSG_SETPLAYERORGROUPNAME*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_SETSESSIONDESC:
        return SysMsgSetSessionDesc(reinterpret_cast<DPMSG_SETSESSIONDESC*>(pMsg->pData), toID);
    case DPLAY_SYSMSG_STARTSESSION:
        return SysMsgStartSession(reinterpret_cast<DPMSG_STARTSESSION*>(pMsg->pData), toID);
    }
    return true;
}

VA(0x00497a90, 0x6B)
DC_ADDRESS(0x08a9cc, 0x46)
OD_ADDRESS(0x50b4d0, 0x9a)
DC_LOC(654, 6)
bool CDPlay::AddGroupEnum(unsigned long dpid, const DPNAME* lpName, unsigned long dwFlags)
{
    CDPlayGroup* group = new CDPlayGroup(lpName->lpszShortNameA, dpid);
    m_pGroupArray->Add(group);
    return true;
}

VA(0x00497b00, 0x6B)
DC_ADDRESS(0x08aa14, 0x46)
OD_ADDRESS(0x50b620, 0x9a)
DC_LOC(663, 6)
bool CDPlay::AddPlayerEnum(unsigned long dpid, const DPNAME* lpName, unsigned long dwFlags)
{
    CDPlayPlayer* player = new CDPlayPlayer(lpName->lpszShortNameA, dpid);
    m_pPlayerArray->Add(player);
    return true;
}

VA(0x00497b70, 0xDF)
DC_ADDRESS(0x08aa5c, 0x78)
OD_ADDRESS(0x50b6e0, 0xa2)
DC_LOC(678, 6)
bool CDPlay::AddConnectionEnum(const GUID* lpguidSP, void* lpConnection, unsigned long dwConnectionSize, const DPNAME* lpName, unsigned long dwFlags)
{
    CDPlayConnection* conn = new CDPlayConnection(lpguidSP, dwConnectionSize,
        lpConnection, lpName->lpszShortNameA);
    m_pConnectionArray->Add(conn);
    return true;
}

VA(0x00497c50, 0x57B)
DC_ADDRESS(0x08aad4, 0x468)
OD_ADDRESS(0x50b870, 0x6dc)
DC_LOC(687, 188)
void CDPlay::GetErrorDesc(long error, char* sDesc)
{
    const char* description =
        DATA_COMPGEN(0x006776a0, dplayUnknownErrorText, "Unknown error?");

    switch (error) {
    case DPERR_ALREADYINITIALIZED:
        description = DATA_COMPGEN(0x00677660, dplayAlreadyInitializedText, "Already initialized");
        break;
    case DPERR_ACCESSDENIED:
        description = DATA_COMPGEN(0x00677628, dplayAccessDeniedText, "Access Denied");
        break;
    case DPERR_ACTIVEPLAYERS:
        description = DATA_COMPGEN(0x00677618, dplayActivePlayersText, "Active Players");
        break;
    case DPERR_BUFFERTOOSMALL:
        description = DATA_COMPGEN(0x00677604, dplayBufferTooSmallText, "Buffer too small");
        break;
    case DPERR_CANTADDPLAYER:
        description = DATA_COMPGEN(0x006775f4, dplayCantAddPlayerText, "Cant add player");
        break;
    case DPERR_CANTCREATEGROUP:
        description = DATA_COMPGEN(0x006775e0, dplayCantCreateGroupText, "Cant create group");
        break;
    case DPERR_CANTCREATEPLAYER:
        description = DATA_COMPGEN(0x006775cc, dplayCantCreatePlayerText, "Cant create player");
        break;
    case DPERR_CANTCREATESESSION:
        description = DATA_COMPGEN(0x006775b8, dplayCantCreateSessionText, "Cant create session");
        break;
    case DPERR_CAPSNOTAVAILABLEYET:
        description = DATA_COMPGEN(0x006775a0, dplayCapsNotAvailableYetText, "Caps not available yet");
        break;
    case DPERR_EXCEPTION:
        description = DATA_COMPGEN(0x00677594, dplayExceptionText, "Exception");
        break;
    case DPERR_GENERIC:
        description = DATA_COMPGEN(0x00677674, dplayGenericText, "Generic");
        break;
    case DPERR_INVALIDFLAGS:
        description = DATA_COMPGEN(0x00677584, dplayInvalidFlagsText, "Invalid flags");
        break;
    case DPERR_INVALIDOBJECT:
        description = DATA_COMPGEN(0x00677574, dplayInvalidObjectText, "Invalid object");
        break;
    case DPERR_INVALIDPARAM:
        description = DATA_COMPGEN(0x00677648, dplayInvalidParametersText, "Invalid parameter(s)");
        break;
    case DPERR_INVALIDPLAYER:
        description = DATA_COMPGEN(0x00677564, dplayInvalidPlayerText, "Invalid player");
        break;
    case DPERR_INVALIDGROUP:
        description = DATA_COMPGEN(0x00677554, dplayInvalidGroupText, "Invalid group");
        break;
    case DPERR_NOCAPS:
        description = DATA_COMPGEN(0x0067754c, dplayNoCapsText, "No caps");
        break;
    case DPERR_NOCONNECTION:
        description = DATA_COMPGEN(0x0067753c, dplayNoConnectionText, "No connection");
        break;
    case DPERR_NOMEMORY:
        description = DATA_COMPGEN(0x00677638, dplayOutOfMemoryText, "Out of memory");
        break;
    case DPERR_NOMESSAGES:
        description = DATA_COMPGEN(0x00677530, dplayNoMessagesText, "No messages");
        break;
    case DPERR_NONAMESERVERFOUND:
        description = DATA_COMPGEN(0x00677518, dplayNoNameServerFoundText, "No name server found");
        break;
    case DPERR_NOPLAYERS:
        description = DATA_COMPGEN(0x0067750c, dplayNoPlayersText, "No players");
        break;
    case DPERR_NOSESSIONS:
        description = DATA_COMPGEN(0x00677500, dplayNoSessionsText, "No sessions");
        break;
    case DPERR_PENDING:
        description = DATA_COMPGEN(0x0067767c, dplayPendingText, "Pending");
        break;
    case DPERR_SENDTOOBIG:
        description = DATA_COMPGEN(0x006774f4, dplaySendToBigText, "Send to big");
        break;
    case DPERR_TIMEOUT:
        description = DATA_COMPGEN(0x006774ec, dplayTimeoutText, "Timeout");
        break;
    case DPERR_UNAVAILABLE:
        description = DATA_COMPGEN(0x006774e0, dplayUnavailableText, "Unavailable");
        break;
    case DPERR_UNSUPPORTED:
        description = DATA_COMPGEN(0x00677684, dplayUnsupportedText, "Unsupported");
        break;
    case DPERR_BUSY:
        description = DATA_COMPGEN(0x006774d8, dplayBusyText, "Busy");
        break;
    case DPERR_USERCANCEL:
        description = DATA_COMPGEN(0x006774cc, dplayUserCancelText, "User cancel");
        break;
    case DPERR_NOINTERFACE:
        description = DATA_COMPGEN(0x00677690, dplayNoInterfaceText, "No interface");
        break;
    case DPERR_CANNOTCREATESERVER:
        description = DATA_COMPGEN(0x006774b4, dplayCannotCreateServerText, "Cannot create server");
        break;
    case DPERR_PLAYERLOST:
        description = DATA_COMPGEN(0x006774a8, dplayPlayerLostText, "Player lost");
        break;
    case DPERR_SESSIONLOST:
        description = DATA_COMPGEN(0x00677498, dplaySessionLostText, "Session lost");
        break;
    case DPERR_UNINITIALIZED:
        description = DATA_COMPGEN(0x00677488, dplayUninitializedText, "Uninitialized");
        break;
    case DPERR_NONEWPLAYERS:
        description = DATA_COMPGEN(0x00677478, dplayNoNewPlayersText, "No new players");
        break;
    case DPERR_INVALIDPASSWORD:
        description = DATA_COMPGEN(0x00677464, dplayInvalidPasswordText, "Invalid password");
        break;
    case DPERR_CONNECTING:
        description = DATA_COMPGEN(0x00677430, dplayConnectingText, "Connecting");
        break;
    case DPERR_BUFFERTOOLARGE:
        description = DATA_COMPGEN(0x0067743c, dplayBufferTooLargeText, "Buffer too large");
        break;
    case DPERR_CANTCREATEPROCESS:
        description = DATA_COMPGEN(0x00677450, dplayCantCreateProcessText, "Cant create process");
        break;
    case DPERR_APPNOTSTARTED:
        description = DATA_COMPGEN(0x00677420, dplayAppNotStartedText, "App not started");
        break;
    case DPERR_INVALIDINTERFACE:
        description = DATA_COMPGEN(0x006773f8, dplayInvalidInterfaceText, "Invalid interface");
        break;
    case DPERR_NOSERVICEPROVIDER:
        description = DATA_COMPGEN(0x0067740c, dplayNoServiceProviderText, "No service provider");
        break;
    case DPERR_UNKNOWNAPPLICATION:
        description = DATA_COMPGEN(0x006773e4, dplayUnknownApplicationText, "Unknown application");
        break;
    case DPERR_NOTLOBBIED:
        description = DATA_COMPGEN(0x006773ac, dplayNotLobbiedText, "Not lobbied");
        break;
    case DPERR_SERVICEPROVIDERLOADED:
        description = DATA_COMPGEN(0x006773b8, dplayServiceProviderLoadedText, "Service provider loaded");
        break;
    case DPERR_ALREADYREGISTERED:
        description = DATA_COMPGEN(0x006773d0, dplayAlreadyRegisteredText, "Already registered");
        break;
    case DPERR_NOTREGISTERED:
        description = DATA_COMPGEN(0x0067739c, dplayNotRegisteredText, "Not registered");
        break;
    case DPERR_AUTHENTICATIONFAILED:
        description = DATA_COMPGEN(0x00677374, dplayAuthenticationFailedText, "Authentication failed");
        break;
    case DPERR_CANTLOADSSPI:
        description = DATA_COMPGEN(0x0067738c, dplayCantLoadSspiText, "Cant load sspi");
        break;
    case DPERR_ENCRYPTIONFAILED:
        description = DATA_COMPGEN(0x00677360, dplayEncryptionFailedText, "Encryption failed");
        break;
    case DPERR_SIGNFAILED:
        description = DATA_COMPGEN(0x00677354, dplaySignFailedText, "Sign failed");
        break;
    case DPERR_CANTLOADSECURITYPACKAGE:
        description = DATA_COMPGEN(0x00677338, dplayCantLoadSecurityPackageText, "Cant load security package");
        break;
    case DPERR_ENCRYPTIONNOTSUPPORTED:
        description = DATA_COMPGEN(0x0067731c, dplayEncryptionNotSupportedText, "Encryption not supported");
        break;
    case DPERR_CANTLOADCAPI:
        description = DATA_COMPGEN(0x0067730c, dplayCantLoadCapiText, "Cant load capi");
        break;
    case DPERR_NOTLOGGEDIN:
        description = DATA_COMPGEN(0x006772fc, dplayNotLoggedInText, "Not logged in");
        break;
    case DPERR_LOGONDENIED:
        description = DATA_COMPGEN(0x006772ec, dplayLogonDeniedText, "Logon denied");
        break;
    }

    strcpy(sDesc, description);
}

VA(0x004981d0, 0x8)
DC_ADDRESS(0x08af3c, 0xa)
OD_ADDRESS(0x50c110, 0x1e)
DC_LOC(878, 4)
bool CDPlay::SysMsgHost(DPMSG_GENERIC* pSysMsg, unsigned long toID)
{
    m_isHost = true;
    return true;
}

VA(0x004981e0, 0x5)
DC_ADDRESS(0x08af48, 0x4)
OD_ADDRESS(0x50c140, 0x17)
DC_LOC(885, 2)  // DC stub
bool CDPlay::SysMsgCreatePlayerOrGroup(DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    return true;
}

// Shares the return-true CreatePlayerOrGroup body.
DC_ADDRESS(0x08af4c, 0x4)
DC_LOC(890, 2)  // DC stub
bool CDPlay::SysMsgDestroyPlayerOrGroup(
    DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    return true;
}

VA(0x004981f0, 0x24)
DC_ADDRESS(0x08af50, 0x26)
OD_ADDRESS(0x50c180, 0x44)
DC_LOC(896, 7)
bool CDPlay::AddPlayerToGroup(unsigned long groupId, unsigned long playerId)
{
    m_hRes = m_lpDP->AddPlayerToGroup(groupId, playerId);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498220, 0x24)
DC_ADDRESS(0x08af78, 0x120)
OD_ADDRESS(0x50c1e0, 0x44)
DC_LOC(908, 7)
bool CDPlay::DeletePlayerFromGroup(unsigned long groupId, unsigned long playerId)
{
    m_hRes = m_lpDP->DeletePlayerFromGroup(groupId, playerId);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498250, 0x4D)
DC_ADDRESS(0x08b098, 0x40)
OD_ADDRESS(0x50c240, 0x6e)
DC_LOC(920, 14)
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

VA(0x004982a0, 0x115)
DC_ADDRESS(0x08b0d8, 0xd8)
OD_ADDRESS(0x50c2d0, 0x15f)
DC_LOC(939, 35)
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
    DPNAME* dpName = static_cast<DPNAME*>(static_cast<void*>(name.pData));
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

VA(0x004983c0, 0x2C)
DC_ADDRESS(0x08b1b0, 0x30)
OD_ADDRESS(0x50c490, 0x4c)
DC_LOC(977, 5)
bool CDPlay::SetGroupData(unsigned long groupId, void* pData, unsigned long dwDataSize, unsigned long dwFlags)
{
    m_hRes = m_lpDP->SetGroupData(groupId, pData, dwDataSize, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x004983f0, 0xB1)
DC_ADDRESS(0x08b1e0, 0xa4)
OD_ADDRESS(0x50c4f0, 0xfa)
DC_LOC(987, 34)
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

VA(0x004984b0, 0x4D)
DC_ADDRESS(0x08b284, 0x40)
OD_ADDRESS(0x50c630, 0x6e)
DC_LOC(1024, 14)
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

VA(0x00498500, 0x115)
DC_ADDRESS(0x08b2c4, 0xf6)
OD_ADDRESS(0x50c6c0, 0x15f)
DC_LOC(1043, 35)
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
    DPNAME* dpName = static_cast<DPNAME*>(static_cast<void*>(name.pData));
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

VA(0x00498620, 0x2C)
DC_ADDRESS(0x08b3bc, 0x30)
OD_ADDRESS(0x50c880, 0x4c)
DC_LOC(1081, 5)
bool CDPlay::SetPlayerData(unsigned long playerId, void* pData, unsigned long dwDataSize, unsigned long dwFlags)
{
    m_hRes = m_lpDP->SetPlayerData(playerId, pData, dwDataSize, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498650, 0xB1)
DC_ADDRESS(0x08b3ec, 0xa8)
OD_ADDRESS(0x50c8e0, 0xfa)
DC_LOC(1091, 34)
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

// Dead in retail (never read; SoD 3.1 /Od 0x50ca20, unconfirmed in Complete):
// buf's NULL before its allocation.
VA(0x00498710, 0x8C)
DC_ADDRESS(0x08b494, 0x88)
OD_ADDRESS(0x50ca20, 0xc8)
DC_LOC(1129, 23)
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

VA(0x004987a0, 0x42)
DC_ADDRESS(0x08b51c, 0x48)
OD_ADDRESS(0x50cb20, 0x78)
DC_LOC(1158, 13)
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

VA(0x004987f0, 0x31)
DC_ADDRESS(0x08b564, 0x4)
OD_ADDRESS(0x50cbc0, 0x51)
DC_LOC(1176, 9)  // DC stub
bool CDPlay::GetSendQueueSize(unsigned long from, unsigned long to, unsigned long& numMsgs, unsigned long& numBytes)
{
    m_hRes = m_lpDP->GetMessageQueue(from, to, DPMESSAGEQUEUE_SEND, &numMsgs, &numBytes);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498830, 0x31)
DC_ADDRESS(0x08b568, 0x4)
OD_ADDRESS(0x50cc30, 0x51)
DC_LOC(1189, 9)  // DC stub
bool CDPlay::GetReceiveQueueSize(unsigned long from, unsigned long to, unsigned long& numMsgs, unsigned long& numBytes)
{
    m_hRes = m_lpDP->GetMessageQueue(from, to, DPMESSAGEQUEUE_RECEIVE, &numMsgs,
                                     &numBytes);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498870, 0x82)
DC_ADDRESS(0x08b56c, 0x5c)
OD_ADDRESS(0x50cca0, 0x3b)
DC_LOC(1211, 5)
CDPlayLobby::CDPlayLobby()
{
    m_lpLobby = NULL;
    m_pAddressArray = NULL;
}

VA_COMPGEN(0x00498900, 0x21, SCALAR_DELETING_DTOR, CDPlayLobby)

VA(0x00498930, 0x62)
DC_ADDRESS(0x08b5c8, 0x42)
OD_ADDRESS(0x50cd40, 0x6c)
DC_LOC(1218, 4)
CDPlayLobby::~CDPlayLobby()
{
    if (m_lpLobby)
        m_lpLobby->Release();
}

// DC's older RegisterApp takes four arguments. Complete's caller supplies
// executableName as a fifth argument for DPAPPLICATIONDESC2's app launcher.
// Dead in retail (never read; SoD 3.1 /Od 0x50cdd0, unconfirmed in Complete):
// an unread 64 stored first; its meaning is unknown (not the descriptor's
// size). Declaring the descriptor before the directory is /Od's order.
VA(0x004989a0, 0xB7)
DC_ADDRESS(0x08b60c, 0x4)
OD_ADDRESS(0x50cdd0, 0xd4)
DC_LOC(1224, 41)  // DC stub
bool CDPlayLobby::RegisterApp(char* szAppName, char* szFile, char* szCmd,
                              GUID appGuid, char* executableName)
{
    unsigned long unusedLength = 0x40;
    DPAPPLICATIONDESC2 desc;
    char curDir[0x105];
    if (!m_lpLobby)
        return false;
    desc.dwSize = sizeof(desc);
    desc.dwFlags = 0;
    desc.lpszApplicationNameA = szAppName;
    desc.lpszDescriptionA = NULL;
    desc.lpszDescriptionW = NULL;
    if (!GetCurrentDirectoryA(0x105, curDir))
        return false;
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

VA(0x00498a60, 0x72)
DC_ADDRESS(0x08b610, 0x4)
OD_ADDRESS(0x50cee0, 0x7d)
DC_LOC(1268, 31)  // DC stub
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

VA(0x00498ae0, 0x8C)
DC_ADDRESS(0x08b614, 0x88)
OD_ADDRESS(0x50cf80, 0xc1)
DC_LOC(1318, 25)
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

// DirectX SDK lobby-launch sequence (the samples' ConnectUsingLobby): size
// probe, GlobalAllocPtr's GHND GlobalLock(GlobalAlloc()) buffer, then the
// settings themselves, whose DPLCONNECTION flags say whether the lobby wants
// this launch to create or join its session. Each mode returns its own flag;
// the bool return keeps only "lobbied". Retail keeps those two success exits
// (jge to separate return-0/return-1 epilogues after the second call, the
// flag load dead once both collapse to true); every single-exit spelling of
// the final test folds into `setge al` instead (88.42%: ternary, bool/int/
// byte results, FAILED/SUCCEEDED, goto, nested guards, trailing returns; a
// `?:` between the two flags scores 66.58%). The buffer is never freed, as
// retail shows. Dreamcast (no lobby) compiles 1352..1379 out to `return 1`.
VA(0x00498b70, 0x6E)  // anchor-callee IDirectPlayLobby::GetConnectionSettings probe + GlobalAlloc/GlobalLock; ret 0, src-order
DC_ADDRESS(0x08b69c, 0x4)
OD_ADDRESS(0x50d080, 0xa4)
DC_LOC(1351, 30)  // DC stub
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
    if (m_hRes < 0) {
        if (m_hRes == DPERR_NOTLOBBIED)
            return false;
        return false;
    }
    return true;
}

VA(0x00498be0, 0x31)
DC_ADDRESS(0x08b6a0, 0x3a)
OD_ADDRESS(0x50d150, 0x53)
DC_LOC(1385, 9)
bool CDPlayLobby::SetConnectionSettings(unsigned long dwAppId, DPLCONNECTION* pConnection)
{
    if (!m_lpLobby)
        return false;
    m_hRes = m_lpLobby->SetConnectionSettings(0, dwAppId, pConnection);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498c20, 0x29)
DC_ADDRESS(0x08b6dc, 0x2c)
OD_ADDRESS(0x50d1c0, 0x49)
DC_LOC(1399, 8)
bool CDPlayLobby::SetGroupConnectionSettings(unsigned long dpidGroup, DPLCONNECTION* pConnection)
{
    m_hRes = m_lpDP->SetGroupConnectionSettings(0, dpidGroup, pConnection);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00498c50, 0x80)
DC_ADDRESS(0x08b708, 0x76)
OD_ADDRESS(0x50d220, 0xad)
DC_LOC(1412, 22)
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

VA(0x00498cd0, 0xAB)
DC_ADDRESS(0x08b780, 0x88)
OD_ADDRESS(0x50d300, 0xad)
DC_LOC(1441, 31)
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

// The ordinary lobby-message APIs use the same interface and HRESULT state
// as Complete's connection-setting wrappers. DC1478/1479 proves the
// null-lobby guard and SendLobbyMessage flags2; no separate retail entries
// are claimed.
DC_ADDRESS(0x08b808, 0x5c)
DC_LOC(1476, 9)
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

DC_ADDRESS(0x08b864, 0x42)
DC_LOC(1490, 8)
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

// DC1511..1521 retries after growing CDPlayMsg's buffer. DC1525/1526
// dispatches SYSTEM/STANDARD messages and negates the handler result.
DC_ADDRESS(0x08b8a8, 0xa6)
DC_LOC(1503, 24)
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

// The four Create*Connection builders follow the DirectX SDK's
// CreateServiceProviderAddress sample: an untyped address buffer, the
// element count declared bare and zeroed below, and one element filled and
// counted at a time.
//
// Evidence: SoD 3.1 /Od 0x50d5b0 keeps address, addressSize, count, the
// address array, the loop counter, element and the connection at
// -0x104..-0x12c and zeroes count after the array's constructor. Complete's
// inline budget (homm3 vc6 states --knob inline) needs this body at cb <=
// 513 to leave the first return's Destroy a call: an unsigned char* buffer
// with a for-scope counter is 517 (94.33%), the void* buffer with the
// counter declared ahead is 511.
VA(0x00498d80, 0x3C9)
DC_ADDRESS(0x08b950, 0x4)
OD_ADDRESS(0x50d5b0, 0x416)
DC_LOC(1540, 74)  // DC stub
CDPlayConnection* CDPlayLobby::CreateTCPIPConnection(
    char* sIPAddress, char* sName, CDPlayConnection* pConnAppend)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    void* address = NULL;
    unsigned long addressSize = 0;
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
    m_hRes = m_lpLobby->CreateCompoundAddress(
        elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(
        elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete address;
        return NULL;
    }
    CDPlayConnection* connection = new CDPlayConnection(
        &DPSPGUID_TCPIP, addressSize, address, sName);
    delete address;
    return connection;
}

VA(0x00499150, 0x356)
DC_ADDRESS(0x08b954, 0x4)
OD_ADDRESS(0x50dad0, 0x39e)
DC_LOC(1617, 65)  // DC stub
CDPlayConnection* CDPlayLobby::CreateIPXConnection(char* sName, CDPlayConnection* pConnAppend)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    void* address = NULL;
    unsigned long addressSize = 0;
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
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete address;
        return NULL;
    }
    CDPlayConnection* conn = new CDPlayConnection(&DPSPGUID_IPX, addressSize, address, sName);
    delete address;
    return conn;
}

VA(0x004994b0, 0x24E)
DC_ADDRESS(0x08b958, 0x4)
OD_ADDRESS(0x50df60, 0x308)
DC_LOC(1686, 59)  // DC stub
CDPlayConnection* CDPlayLobby::CreateModemConnection(char* sName, char* sPhoneNbr, char* sModemString)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    void* address = NULL;
    unsigned long addressSize = 0;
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
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete address;
        return NULL;
    }
    CDPlayConnection* conn = new CDPlayConnection(&DPSPGUID_MODEM, addressSize, address, sName);
    delete address;
    return conn;
}

VA(0x00499700, 0x1F4)
DC_ADDRESS(0x08b95c, 0x4)
OD_ADDRESS(0x50e330, 0x283)
DC_LOC(1751, 48)  // DC stub
CDPlayConnection* CDPlayLobby::CreateSerialConnection(char* sName, _DPCOMPORTADDRESS* comPortInfo)
{
    DPCOMPOUNDADDRESSELEMENT elements[10];
    void* address = NULL;
    unsigned long addressSize = 0;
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
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, NULL, &addressSize);
    if (m_hRes != DPERR_BUFFERTOOSMALL)
        return NULL;
    address = new unsigned char[addressSize];
    m_hRes = m_lpLobby->CreateCompoundAddress(elements, count, address, &addressSize);
    if (m_hRes < 0) {
        delete address;
        return NULL;
    }
    CDPlayConnection* conn = new CDPlayConnection(&DPSPGUID_SERIAL, addressSize, address, sName);
    delete address;
    return conn;
}

// Shares the return-true body.
DC_ADDRESS(0x08b960, 0x4)
DC_LOC(1802, 2)  // DC stub
bool CDPlayLobby::HandleSystemLobbyMsg(unsigned long dwAppId, CDPlayMsg* pMsg)
{
    return true;
}

// Clearing the array through the member is /Od's form.
VA(0x00499900, 0x97)
DC_ADDRESS(0x08b964, 0x4)
DC_LOC(1807, 21)  // DC stub
bool CDPlayLobby::EnumLobbyConnections(CAutoArray<CDPlayConnection>* pConnectionArray)
{
    if (!m_lpDP)
        return false;
    m_pConnectionArray = pConnectionArray;
    m_pConnectionArray->Destroy(true);
    // Dead in retail (never used; SoD 3.1 /Od 0x50e6af, unconfirmed in
    // Complete): the application GUID is chosen, NULL for GUID_NULL, but
    // the call passes &m_guid.
    //
    // Evidence: the /Od body compares m_guid with GUID_NULL through the GUID
    // operator (0x50e6c2) and stores the choice, then pushes this + 0x30
    // (0x50e6e5); Complete (0x499900) and English SoD 3.0, 3.1 and 3.2
    // (0x4994a0, 0x4999e0, 0x499500) fold the unused choice away.
    const GUID* application = NULL;
    if (m_guid != GUID_NULL)
        application = &m_guid;
    m_hRes = m_lpDP->EnumConnections(&m_guid, EnumConnectionsCallback, this,
                                     DPCONNECTION_DIRECTPLAYLOBBY);
    if (m_hRes < 0)
        return false;
    return true;
}

// SoD 3.1 /Od 0x50e750 form: the array is cleared through the member just set.
VA(0x004999a0, 0x75)
DC_ADDRESS(0x08b968, 0x48)
OD_ADDRESS(0x50e750, 0x68)
DC_LOC(1831, 11)
bool CDPlayLobby::EnumGroupsInGroup(CAutoArray<CDPlayGroup>* pGroupArray, unsigned long dpidParent, unsigned long dwFlags)
{
    m_pGroupArray = pGroupArray;
    m_pGroupArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroupsInGroup(dpidParent, NULL, EnumGroupsCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

// SoD 3.1 /Od 0x50e7e0 form: the array is cleared through the member just set.
VA(0x00499a20, 0x72)
DC_ADDRESS(0x08b9b0, 0x46)
OD_ADDRESS(0x50e7e0, 0x65)
DC_LOC(1847, 11)
bool CDPlayLobby::EnumGroupPlayers(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, unsigned long dwFlags)
{
    m_pPlayerArray = pPlayerArray;
    m_pPlayerArray->Destroy(true);
    m_hRes = m_lpDP->EnumGroupPlayers(dpidGroup, NULL, EnumPlayersCallback, this, dwFlags);
    if (m_hRes < 0)
        return false;
    return true;
}

// SoD 3.1 /Od 0x50e860 form: the array is cleared through the member just set.
VA(0x00499aa0, 0x78)
DC_ADDRESS(0x08b9f8, 0x70)
OD_ADDRESS(0x50e860, 0x6f)
DC_LOC(1863, 13)
bool CDPlayLobby::EnumGroupPlayersRemote(CAutoArray<CDPlayPlayer>* pPlayerArray, unsigned long dpidGroup, _GUID* lpGuidInstance, unsigned long dwFlags)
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

// SoD 3.1 /Od 0x50e8f0 form: the array is cleared through the member just set.
VA(0x00499b20, 0x89)
DC_ADDRESS(0x08ba68, 0x46)
OD_ADDRESS(0x50e8f0, 0x63)
DC_LOC(1881, 8)
bool CDPlayLobby::EnumAddress(void* pConn, unsigned long size, CAutoArray<CDPlayAddressElement>* pArray)
{
    m_pAddressArray = pArray;
    m_pAddressArray->Destroy(true);
    m_hRes = m_lpLobby->EnumAddress(EnumAddressCallback, pConn, size, this);
    if (m_hRes < 0)
        return false;
    return true;
}

VA(0x00499bb0, 0xAA)
DC_ADDRESS(0x08bab0, 0x4c)
OD_ADDRESS(0x50e970, 0x92)
DC_LOC(1894, 4)
bool CDPlayLobby::AddAddressEnum(const GUID* guid, unsigned long dataSize, const void* pData)
{
    m_pAddressArray->Add(new CDPlayAddressElement(guid, pData, dataSize));
    return true;
}

VA(0x00499c60, 0x1B8)
DC_ADDRESS(0x08bafc, 0xa6)
OD_ADDRESS(0x50eac0, 0x12d)
DC_LOC(1901, 32)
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

VA(0x00499e20, 0x23)
DC_ADDRESS(0x08bba4, 0x20)
OD_ADDRESS(0x50ec40, 0x37)
DC_LOC(1941, 4)
int __stdcall EnumAddressCallback(const GUID& guidDataType, unsigned long dwDataSize, const void* lpData, void* lpContext)
{
    CDPlayLobby* lobby = static_cast<CDPlayLobby*>(lpContext);
    return lobby->AddAddressEnum(&guidDataType, dwDataSize, lpData);
}

VA(0x00499e50, 0x1F)
DC_ADDRESS(0x08bbc4, 0x18)
OD_ADDRESS(0x50ec90, 0x33)
DC_LOC(1948, 6)
int __stdcall EnumSession(const DPSESSIONDESC2* lpDPSessionDesc, unsigned long* lpdwTimeOut, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddSessionEnum(lpDPSessionDesc, dwFlags);
}

VA(0x00499e70, 0x2B)
DC_ADDRESS(0x08bbdc, 0x30)
OD_ADDRESS(0x50ecd0, 0x3f)
DC_LOC(1963, 6)
int __stdcall EnumConnectionsCallback(const GUID* lpguidSP, void* lpConnection, unsigned long dwConnectionSize, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddConnectionEnum(lpguidSP, lpConnection, dwConnectionSize, lpName, dwFlags);
}

VA(0x00499ea0, 0x23)
DC_ADDRESS(0x08bc0c, 0x1c)
OD_ADDRESS(0x50ed20, 0x37)
DC_LOC(1976, 8)
int __stdcall EnumGroupsCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddGroupEnum(dpid, lpName, dwFlags);
}

VA(0x00499ed0, 0x23)
DC_ADDRESS(0x08bc28, 0x5c)
OD_ADDRESS(0x50ed70, 0x37)
DC_LOC(1991, 8)
int __stdcall EnumPlayersCallback(unsigned long dpid, unsigned long dwPlayerType, const DPNAME* lpName, unsigned long dwFlags, void* lpContext)
{
    CDPlay* dplay = static_cast<CDPlay*>(lpContext);
    return dplay->AddPlayerEnum(dpid, lpName, dwFlags);
}
// Ordinary destructor from array.h: the vtable store precedes Destroy.
VA_COMPGEN(0x00499f00, 0x5B, CLASS_DTOR, CDPlayAddressElement_CAutoArray)

template
VA(0x00499f60, 0x60)  // anchor-body: ret 4 (deleteData param at [ebp+8]) + Destroy loop, no vtable store; called from CreateTCPIPConnection
void CAutoArray<CDPlayAddressElement>::Destroy(bool deleteData);

template
VA(0x00499fc0, 0x1D)  // anchor-vtable CAutoArray<CDPlayAddressElement> slot2 (Get)
CDPlayAddressElement* CAutoArray<CDPlayAddressElement>::Get(unsigned long elementNbr);

template
VA(0x00499fe0, 0x22)  // anchor-vtable CAutoArray<CDPlayAddressElement> slot3 (Put)
bool CAutoArray<CDPlayAddressElement>::Put(unsigned long elementNbr, CDPlayAddressElement* element);

template
VA(0x0049a010, 0x4)  // anchor-vtable CAutoArray<CDPlayAddressElement> slot6 (GetCount)
unsigned long CAutoArray<CDPlayAddressElement>::GetCount();

// CAutoArray<CDPlayAddressElement> scalar deleting destructor (vtable slot 0).
VA_COMPGEN(0x0049a020, 0x73, SCALAR_DELETING_DTOR, CAutoArray)
