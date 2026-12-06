#ifndef HOMM3_DXPLAY_COM_H
#define HOMM3_DXPLAY_COM_H

#include "dxplay.h"

// Game-facing system-message domain. SDK owns the wire records and constants.
enum EDPlaySysMsgType {
    DPLAY_SYSMSG_CREATEPLAYERORGROUP = DPSYS_CREATEPLAYERORGROUP,
    DPLAY_SYSMSG_DESTROYPLAYERORGROUP = DPSYS_DESTROYPLAYERORGROUP,
    DPLAY_SYSMSG_ADDPLAYERTOGROUP = DPSYS_ADDPLAYERTOGROUP,
    DPLAY_SYSMSG_DELETEPLAYERFROMGROUP = DPSYS_DELETEPLAYERFROMGROUP,
    DPLAY_SYSMSG_SESSIONLOST = DPSYS_SESSIONLOST,
    DPLAY_SYSMSG_HOST = DPSYS_HOST,
    DPLAY_SYSMSG_SETPLAYERORGROUPDATA = DPSYS_SETPLAYERORGROUPDATA,
    DPLAY_SYSMSG_SETPLAYERORGROUPNAME = DPSYS_SETPLAYERORGROUPNAME,
    DPLAY_SYSMSG_SETSESSIONDESC = DPSYS_SETSESSIONDESC,
    DPLAY_SYSMSG_ADDGROUPTOGROUP = DPSYS_ADDGROUPTOGROUP,
    DPLAY_SYSMSG_DELETEGROUPFROMGROUP = DPSYS_DELETEGROUPFROMGROUP,
    DPLAY_SYSMSG_SECUREMESSAGE = DPSYS_SECUREMESSAGE,
    DPLAY_SYSMSG_STARTSESSION = DPSYS_STARTSESSION,
    DPLAY_SYSMSG_CHAT = DPSYS_CHAT
};

// The DirectPlay COM identifiers the object factory, lobby-connect and
// compound-address paths reference by address. They are Platform SDK data,
// not this TU's. The null GUID doubles as the unset-application-guid sentinel
// HostSession and the base ctor compare against.
extern "C" {
extern const GUID GUID_NULL;
extern const GUID DPAID_ComPort;
extern const GUID DPAID_INet;
extern const GUID DPAID_Modem;
extern const GUID DPAID_Phone;
extern const GUID DPAID_ServiceProvider;
extern const GUID CLSID_DirectPlayLobby;
extern const GUID IID_IDirectPlayLobby3A;
extern const GUID DPSPGUID_MODEM;
extern const GUID DPSPGUID_SERIAL;
extern const GUID DPSPGUID_TCPIP;
extern const GUID DPSPGUID_IPX;
extern const GUID CLSID_DirectPlay;
extern const GUID IID_IDirectPlay4A;
}

#endif
