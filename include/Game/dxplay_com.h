#ifndef HOMM3_DXPLAY_COM_H
#define HOMM3_DXPLAY_COM_H

#include "dxplay.h"

// HostSession and JoinSession compare the application ID to GUID_NULL
// before copying it into the session description.
//
// Windows links GUID_NULL from UUID.LIB and these DirectPlay identifiers
// from DXGUID.LIB.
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
