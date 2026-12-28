// The part of DirectPlay 6.1 that the game uses, written for this project.
// Microsoft's SDK no longer has these headers. See ../README.md.
#ifndef HOMM3_VENDOR_DPLAY_H
#define HOMM3_VENDOR_DPLAY_H

#include <objbase.h>

typedef DWORD DPID;

const DPID DPID_SYSMSG = 0;
const DPID DPID_ALLPLAYERS = 0;

struct DPCAPS {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwMaxBufferSize;
    DWORD dwMaxQueueSize;
    DWORD dwMaxPlayers;
    DWORD dwHundredBaud;
    DWORD dwLatency;
    DWORD dwMaxLocalPlayers;
    DWORD dwHeaderLength;
    DWORD dwTimeout;
};

struct DPNAME {
    DWORD dwSize;
    DWORD dwFlags;
    union {
        LPWSTR lpszShortName;
        LPSTR lpszShortNameA;
    };
    union {
        LPWSTR lpszLongName;
        LPSTR lpszLongNameA;
    };
};

struct DPSESSIONDESC2 {
    DWORD dwSize;
    DWORD dwFlags;
    GUID guidInstance;
    GUID guidApplication;
    DWORD dwMaxPlayers;
    DWORD dwCurrentPlayers;
    union {
        LPWSTR lpszSessionName;
        LPSTR lpszSessionNameA;
    };
    union {
        LPWSTR lpszPassword;
        LPSTR lpszPasswordA;
    };
    DWORD_PTR dwReserved1;
    DWORD_PTR dwReserved2;
    DWORD_PTR dwUser1;
    DWORD_PTR dwUser2;
    DWORD_PTR dwUser3;
    DWORD_PTR dwUser4;
};

struct DPCHAT {
    DWORD dwSize;
    DWORD dwFlags;
    union {
        LPWSTR lpszMessage;
        LPSTR lpszMessageA;
    };
};

struct DPSECURITYDESC;
struct DPCREDENTIALS;
struct DPLCONNECTION;

typedef BOOL(FAR PASCAL* LPDPENUMSESSIONSCALLBACK2)(
    const DPSESSIONDESC2* session, DWORD* timeout, DWORD flags, void* context);
typedef BOOL(FAR PASCAL* LPDPENUMPLAYERSCALLBACK2)(
    DPID id, DWORD playerType, const DPNAME* name, DWORD flags, void* context);
typedef BOOL(FAR PASCAL* LPDPENUMCONNECTIONSCALLBACK)(
    const GUID* serviceProvider, void* connection, DWORD connectionSize,
    const DPNAME* name, DWORD flags, void* context);

enum {
    DPENUMPLAYERS_SESSION = 0x80,

    DPENUMSESSIONS_ALL = 0x02,
    DPENUMSESSIONS_ASYNC = 0x10,
    DPENUMSESSIONS_PASSWORDREQUIRED = 0x40,

    DPCONNECTION_DIRECTPLAY = 0x01,
    DPCONNECTION_DIRECTPLAYLOBBY = 0x02,

    DPESC_TIMEDOUT = 0x01,
    DPGETCAPS_GUARANTEED = 0x01,
    DPGROUP_STAGINGAREA = 0x800,
    DPMESSAGEQUEUE_SEND = 0x01,
    DPMESSAGEQUEUE_RECEIVE = 0x02,
    DPOPEN_JOIN = 0x01,
    DPOPEN_CREATE = 0x02,
    DPPLAYER_SERVERPLAYER = 0x100,
    DPPLAYERTYPE_PLAYER = 1,
    DPRECEIVE_ALL = 0x01,
    DPSEND_GUARANTEED = 0x01,

    DPSESSION_NEWPLAYERSDISABLED = 0x0001,
    DPSESSION_MIGRATEHOST = 0x0004,
    DPSESSION_JOINDISABLED = 0x0020,
    DPSESSION_KEEPALIVE = 0x0040,
    DPSESSION_PASSWORDREQUIRED = 0x0400,
    DPSESSION_DIRECTPLAYPROTOCOL = 0x2000
};

enum {
    DPSYS_CREATEPLAYERORGROUP = 0x0003,
    DPSYS_DESTROYPLAYERORGROUP = 0x0005,
    DPSYS_ADDPLAYERTOGROUP = 0x0007,
    DPSYS_DELETEPLAYERFROMGROUP = 0x0021,
    DPSYS_SESSIONLOST = 0x0031,
    DPSYS_HOST = 0x0101,
    DPSYS_SETPLAYERORGROUPDATA = 0x0102,
    DPSYS_SETPLAYERORGROUPNAME = 0x0103,
    DPSYS_SETSESSIONDESC = 0x0104,
    DPSYS_ADDGROUPTOGROUP = 0x0105,
    DPSYS_DELETEGROUPFROMGROUP = 0x0106,
    DPSYS_SECUREMESSAGE = 0x0107,
    DPSYS_STARTSESSION = 0x0108,
    DPSYS_CHAT = 0x0109
};

struct DPMSG_GENERIC {
    DWORD dwType;
};

struct DPMSG_CREATEPLAYERORGROUP {
    DWORD dwType;
    DWORD dwPlayerType;
    DPID dpId;
    DWORD dwCurrentPlayers;
    LPVOID lpData;
    DWORD dwDataSize;
    DPNAME dpnName;
    DPID dpIdParent;
    DWORD dwFlags;
};

struct DPMSG_DESTROYPLAYERORGROUP {
    DWORD dwType;
    DWORD dwPlayerType;
    DPID dpId;
    LPVOID lpLocalData;
    DWORD dwLocalDataSize;
    LPVOID lpRemoteData;
    DWORD dwRemoteDataSize;
    DPNAME dpnName;
    DPID dpIdParent;
    DWORD dwFlags;
};

struct DPMSG_ADDPLAYERTOGROUP {
    DWORD dwType;
    DPID dpIdGroup;
    DPID dpIdPlayer;
};
typedef DPMSG_ADDPLAYERTOGROUP DPMSG_DELETEPLAYERFROMGROUP;

struct DPMSG_ADDGROUPTOGROUP {
    DWORD dwType;
    DPID dpIdParentGroup;
    DPID dpIdGroup;
};
typedef DPMSG_ADDGROUPTOGROUP DPMSG_DELETEGROUPFROMGROUP;

struct DPMSG_SETPLAYERORGROUPDATA {
    DWORD dwType;
    DWORD dwPlayerType;
    DPID dpId;
    LPVOID lpData;
    DWORD dwDataSize;
};

struct DPMSG_SETPLAYERORGROUPNAME {
    DWORD dwType;
    DWORD dwPlayerType;
    DPID dpId;
    DPNAME dpnName;
};

struct DPMSG_SETSESSIONDESC {
    DWORD dwType;
    DPSESSIONDESC2 dpDesc;
};

typedef DPMSG_GENERIC DPMSG_HOST;
typedef DPMSG_GENERIC DPMSG_SESSIONLOST;

struct DPMSG_SECUREMESSAGE {
    DWORD dwType;
    DWORD dwFlags;
    DPID dpIdFrom;
    LPVOID lpData;
    DWORD dwDataSize;
};

struct DPMSG_STARTSESSION {
    DWORD dwType;
    DPLCONNECTION* lpConn;
};

struct DPMSG_CHAT {
    DWORD dwType;
    DWORD dwFlags;
    DPID idFromPlayer;
    DPID idToPlayer;
    DPID idToGroup;
    DPCHAT* lpChat;
};

// The methods stand in the order of the interface's function table, so the
// unused ones have to stay.
struct __declspec(novtable) IDirectPlay4A : public IUnknown {
    virtual HRESULT __stdcall AddPlayerToGroup(DPID group, DPID player) = 0;
    virtual HRESULT __stdcall Close() = 0;
    virtual HRESULT __stdcall CreateGroup(
        DPID* group, DPNAME* name, void* data, DWORD dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall CreatePlayer(DPID* player, DPNAME* name,
        HANDLE event, void* data, DWORD dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall DeletePlayerFromGroup(DPID group, DPID player) = 0;
    virtual HRESULT __stdcall DestroyGroup(DPID group) = 0;
    virtual HRESULT __stdcall DestroyPlayer(DPID player) = 0;
    virtual HRESULT __stdcall EnumGroupPlayers(DPID group, GUID* instance,
        LPDPENUMPLAYERSCALLBACK2 callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall EnumGroups(GUID* instance,
        LPDPENUMPLAYERSCALLBACK2 callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall EnumPlayers(GUID* instance,
        LPDPENUMPLAYERSCALLBACK2 callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall EnumSessions(DPSESSIONDESC2* session, DWORD timeout,
        LPDPENUMSESSIONSCALLBACK2 callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall GetCaps(DPCAPS* caps, DWORD flags) = 0;
    virtual HRESULT __stdcall GetGroupData(
        DPID group, void* data, DWORD* dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall GetGroupName(DPID group, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall GetMessageCount(DPID player, DWORD* count) = 0;
    virtual HRESULT __stdcall GetPlayerAddress(DPID player, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall GetPlayerCaps(DPID player, DPCAPS* caps, DWORD flags) = 0;
    virtual HRESULT __stdcall GetPlayerData(
        DPID player, void* data, DWORD* dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall GetPlayerName(DPID player, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall GetSessionDesc(void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall Initialize(GUID* serviceProvider) = 0;
    virtual HRESULT __stdcall Open(DPSESSIONDESC2* session, DWORD flags) = 0;
    virtual HRESULT __stdcall Receive(
        DPID* from, DPID* to, DWORD flags, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall Send(
        DPID from, DPID to, DWORD flags, void* data, DWORD dataSize) = 0;
    virtual HRESULT __stdcall SetGroupData(
        DPID group, void* data, DWORD dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall SetGroupName(DPID group, DPNAME* name, DWORD flags) = 0;
    virtual HRESULT __stdcall SetPlayerData(
        DPID player, void* data, DWORD dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall SetPlayerName(DPID player, DPNAME* name, DWORD flags) = 0;
    virtual HRESULT __stdcall SetSessionDesc(DPSESSIONDESC2* session, DWORD flags) = 0;

    // Added by IDirectPlay3
    virtual HRESULT __stdcall AddGroupToGroup(DPID parent, DPID group) = 0;
    virtual HRESULT __stdcall CreateGroupInGroup(DPID parent, DPID* group,
        DPNAME* name, void* data, DWORD dataSize, DWORD flags) = 0;
    virtual HRESULT __stdcall DeleteGroupFromGroup(DPID parent, DPID group) = 0;
    virtual HRESULT __stdcall EnumConnections(const GUID* application,
        LPDPENUMCONNECTIONSCALLBACK callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall EnumGroupsInGroup(DPID group, GUID* instance,
        LPDPENUMPLAYERSCALLBACK2 callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall GetGroupConnectionSettings(
        DWORD flags, DPID group, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall InitializeConnection(void* connection, DWORD flags) = 0;
    virtual HRESULT __stdcall SecureOpen(const DPSESSIONDESC2* session, DWORD flags,
        const DPSECURITYDESC* security, const DPCREDENTIALS* credentials) = 0;
    virtual HRESULT __stdcall SendChatMessage(
        DPID from, DPID to, DWORD flags, DPCHAT* message) = 0;
    virtual HRESULT __stdcall SetGroupConnectionSettings(
        DWORD flags, DPID group, DPLCONNECTION* connection) = 0;
    virtual HRESULT __stdcall StartSession(DWORD flags, DPID group) = 0;
    virtual HRESULT __stdcall GetGroupFlags(DPID group, DWORD* flags) = 0;
    virtual HRESULT __stdcall GetGroupParent(DPID group, DPID* parent) = 0;
    virtual HRESULT __stdcall GetPlayerAccount(
        DPID player, DWORD flags, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall GetPlayerFlags(DPID player, DWORD* flags) = 0;

    // Added by IDirectPlay4
    virtual HRESULT __stdcall GetGroupOwner(DPID group, DPID* owner) = 0;
    virtual HRESULT __stdcall SetGroupOwner(DPID group, DPID owner) = 0;
    virtual HRESULT __stdcall SendEx(DPID from, DPID to, DWORD flags, void* data,
        DWORD dataSize, DWORD priority, DWORD timeout, void* context, DWORD_PTR* id) = 0;
    virtual HRESULT __stdcall GetMessageQueue(
        DPID from, DPID to, DWORD flags, DWORD* count, DWORD* bytes) = 0;
    virtual HRESULT __stdcall CancelMessage(DWORD id, DWORD flags) = 0;
    virtual HRESULT __stdcall CancelPriority(
        DWORD minPriority, DWORD maxPriority, DWORD flags) = 0;
};

#define HOMM3_DPERR(code) MAKE_HRESULT(SEVERITY_ERROR, 0x877, code)

#define DPERR_GENERIC E_FAIL
#define DPERR_INVALIDPARAM E_INVALIDARG
#define DPERR_INVALIDPARAMS DPERR_INVALIDPARAM
#define DPERR_NOINTERFACE E_NOINTERFACE
#define DPERR_NOMEMORY E_OUTOFMEMORY
#define DPERR_PENDING E_PENDING
#define DPERR_UNSUPPORTED E_NOTIMPL

#define DPERR_ALREADYINITIALIZED HOMM3_DPERR(5)
#define DPERR_ACCESSDENIED HOMM3_DPERR(10)
#define DPERR_ACTIVEPLAYERS HOMM3_DPERR(20)
#define DPERR_BUFFERTOOSMALL HOMM3_DPERR(30)
#define DPERR_CANTADDPLAYER HOMM3_DPERR(40)
#define DPERR_CANTCREATEGROUP HOMM3_DPERR(50)
#define DPERR_CANTCREATEPLAYER HOMM3_DPERR(60)
#define DPERR_CANTCREATESESSION HOMM3_DPERR(70)
#define DPERR_CAPSNOTAVAILABLEYET HOMM3_DPERR(80)
#define DPERR_EXCEPTION HOMM3_DPERR(90)
#define DPERR_INVALIDFLAGS HOMM3_DPERR(120)
#define DPERR_INVALIDOBJECT HOMM3_DPERR(130)
#define DPERR_INVALIDPLAYER HOMM3_DPERR(150)
#define DPERR_INVALIDGROUP HOMM3_DPERR(155)
#define DPERR_NOCAPS HOMM3_DPERR(160)
#define DPERR_NOCONNECTION HOMM3_DPERR(170)
#define DPERR_NOMESSAGES HOMM3_DPERR(190)
#define DPERR_NONAMESERVERFOUND HOMM3_DPERR(200)
#define DPERR_NOPLAYERS HOMM3_DPERR(210)
#define DPERR_NOSESSIONS HOMM3_DPERR(220)
#define DPERR_SENDTOOBIG HOMM3_DPERR(230)
#define DPERR_TIMEOUT HOMM3_DPERR(240)
#define DPERR_UNAVAILABLE HOMM3_DPERR(250)
#define DPERR_BUSY HOMM3_DPERR(270)
#define DPERR_USERCANCEL HOMM3_DPERR(280)
#define DPERR_CANNOTCREATESERVER HOMM3_DPERR(290)
#define DPERR_PLAYERLOST HOMM3_DPERR(300)
#define DPERR_SESSIONLOST HOMM3_DPERR(310)
#define DPERR_UNINITIALIZED HOMM3_DPERR(320)
#define DPERR_NONEWPLAYERS HOMM3_DPERR(330)
#define DPERR_INVALIDPASSWORD HOMM3_DPERR(340)
#define DPERR_CONNECTING HOMM3_DPERR(350)
#define DPERR_BUFFERTOOLARGE HOMM3_DPERR(1000)
#define DPERR_CANTCREATEPROCESS HOMM3_DPERR(1010)
#define DPERR_APPNOTSTARTED HOMM3_DPERR(1020)
#define DPERR_INVALIDINTERFACE HOMM3_DPERR(1030)
#define DPERR_NOSERVICEPROVIDER HOMM3_DPERR(1040)
#define DPERR_UNKNOWNAPPLICATION HOMM3_DPERR(1050)
#define DPERR_NOTLOBBIED HOMM3_DPERR(1070)
#define DPERR_SERVICEPROVIDERLOADED HOMM3_DPERR(1080)
#define DPERR_ALREADYREGISTERED HOMM3_DPERR(1090)
#define DPERR_NOTREGISTERED HOMM3_DPERR(1100)
#define DPERR_AUTHENTICATIONFAILED HOMM3_DPERR(2000)
#define DPERR_CANTLOADSSPI HOMM3_DPERR(2010)
#define DPERR_ENCRYPTIONFAILED HOMM3_DPERR(2020)
#define DPERR_SIGNFAILED HOMM3_DPERR(2030)
#define DPERR_CANTLOADSECURITYPACKAGE HOMM3_DPERR(2040)
#define DPERR_ENCRYPTIONNOTSUPPORTED HOMM3_DPERR(2050)
#define DPERR_CANTLOADCAPI HOMM3_DPERR(2060)
#define DPERR_NOTLOGGEDIN HOMM3_DPERR(2070)
#define DPERR_LOGONDENIED HOMM3_DPERR(2080)

#endif
