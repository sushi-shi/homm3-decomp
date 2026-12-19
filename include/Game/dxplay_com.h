#ifndef HOMM3_DXPLAY_COM_H
#define HOMM3_DXPLAY_COM_H

#include "dxplay.h"

// HostSession and JoinSession compare the application ID to GUID_NULL
// before copying it into the session description.
//
// Windows links GUID_NULL from UUID.LIB and these DirectPlay identifiers
// from DXGUID.LIB. Dreamcast also uses DPAID_INet and DPSPGUID_TCPIP.
extern "C" {
DATA(0x00643d58) extern const GUID GUID_NULL;
DATA(0x00643d68) extern const GUID DPAID_ComPort;
DATA(0x00643d78) extern const GUID DPAID_INet;
DATA(0x00643d88) extern const GUID DPAID_Modem;
DATA(0x00643d98) extern const GUID DPAID_Phone;
DATA(0x00643da8) extern const GUID DPAID_ServiceProvider;
DATA(0x00643db8) extern const GUID CLSID_DirectPlayLobby;
DATA(0x00643dc8) extern const GUID IID_IDirectPlayLobby3A;
DATA(0x00643dd8) extern const GUID DPSPGUID_MODEM;
DATA(0x00643de8) extern const GUID DPSPGUID_SERIAL;
DATA(0x00643df8) extern const GUID DPSPGUID_TCPIP;
DATA(0x00643e08) extern const GUID DPSPGUID_IPX;
DATA(0x00643e18) extern const GUID CLSID_DirectPlay;
DATA(0x00643e28) extern const GUID IID_IDirectPlay4A;
}

#endif  /* HOMM3_DXPLAY_COM_H */
