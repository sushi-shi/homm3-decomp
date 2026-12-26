// Temporary: the DirectPlay lobby interface of dxplay.cpp. See dplay.h.
#ifndef HOMM3_PLATFORM_WIN32SHIM_DPLOBBY_H
#define HOMM3_PLATFORM_WIN32SHIM_DPLOBBY_H

#include <dplay.h>

#define DPCPA_DTRFLOW 3
#define DPLCONNECTION_CREATESESSION DPOPEN_CREATE
#define DPLMSG_SYSTEM 0x00000001
#define DPLMSG_STANDARD 0x00000002
typedef struct DPLAPPINFO {
    DWORD       dwSize;
    GUID        guidApplication;
    union
    {
        LPSTR   lpszAppNameA;
        LPWSTR  lpszAppName;
    };
} DPLAPPINFO, *LPDPLAPPINFO;
typedef const DPLAPPINFO *LPCDPLAPPINFO;
typedef struct DPCOMPOUNDADDRESSELEMENT {
    GUID                guidDataType;
    DWORD               dwDataSize;
	LPVOID				lpData;
} DPCOMPOUNDADDRESSELEMENT, *LPDPCOMPOUNDADDRESSELEMENT;
typedef struct DPAPPLICATIONDESC {
    DWORD       dwSize;
    DWORD       dwFlags;
    union
    {
        LPSTR       lpszApplicationNameA;
        LPWSTR      lpszApplicationName;
    };
    GUID        guidApplication;
    union
    {
        LPSTR       lpszFilenameA;
        LPWSTR      lpszFilename;
    };
    union
    {
        LPSTR       lpszCommandLineA;
        LPWSTR      lpszCommandLine;
    };
    union
    {
        LPSTR       lpszPathA;
        LPWSTR      lpszPath;
    };
    union
    {
        LPSTR       lpszCurrentDirectoryA;
        LPWSTR      lpszCurrentDirectory;
    };
    LPSTR       lpszDescriptionA;
    LPWSTR      lpszDescriptionW;
} DPAPPLICATIONDESC, *LPDPAPPLICATIONDESC;
typedef struct DPAPPLICATIONDESC2 {
    DWORD       dwSize;
    DWORD       dwFlags;
    union
    {
        LPSTR       lpszApplicationNameA;
        LPWSTR      lpszApplicationName;
    };
    GUID        guidApplication;
    union
    {
        LPSTR       lpszFilenameA;
        LPWSTR      lpszFilename;
    };
    union
    {
        LPSTR       lpszCommandLineA;
        LPWSTR      lpszCommandLine;
    };
    union
    {
        LPSTR       lpszPathA;
        LPWSTR      lpszPath;
    };
    union
    {
        LPSTR       lpszCurrentDirectoryA;
        LPWSTR      lpszCurrentDirectory;
    };
    LPSTR       lpszDescriptionA;
    LPWSTR      lpszDescriptionW;
    union
    {
        LPSTR        lpszAppLauncherNameA;
        LPWSTR      lpszAppLauncherName;
    };
} DPAPPLICATIONDESC2, *LPDPAPPLICATIONDESC2;
typedef BOOL ( *LPDPENUMADDRESSCALLBACK)(
    REFGUID         guidDataType,
    DWORD           dwDataSize,
    LPCVOID         lpData,
    LPVOID          lpContext);
typedef BOOL ( *LPDPLENUMADDRESSTYPESCALLBACK)(
    REFGUID         guidDataType,
    LPVOID          lpContext,
    DWORD           dwFlags);
typedef BOOL ( * LPDPLENUMLOCALAPPLICATIONSCALLBACK)(
    LPCDPLAPPINFO   lpAppInfo,
    LPVOID          lpContext,
    DWORD           dwFlags);
typedef struct _DPLMSG_GENERIC {
    DWORD       dwType;
} DPLMSG_GENERIC, *LPDPLMSG_GENERIC;
typedef struct _DPLMSG_SYSTEMMESSAGE {
    DWORD       dwType;
    GUID        guidInstance;
} DPLMSG_SYSTEMMESSAGE, *LPDPLMSG_SYSTEMMESSAGE;
typedef struct _DPCOMPORTADDRESS {
    DWORD   dwComPort;
    DWORD   dwBaudRate;
    DWORD   dwStopBits;
    DWORD   dwParity;
    DWORD   dwFlowControl;
} DPCOMPORTADDRESS;
typedef DPCOMPORTADDRESS *LPDPCOMPORTADDRESS;
typedef const DPCOMPOUNDADDRESSELEMENT* LPCDPCOMPOUNDADDRESSELEMENT;

extern "C" {
extern const GUID IID_IDirectPlayLobby3A;
extern const GUID CLSID_DirectPlayLobby;
extern const GUID DPAID_ServiceProvider;
extern const GUID DPAID_Phone;
extern const GUID DPAID_Modem;
extern const GUID DPAID_INet;
extern const GUID DPAID_ComPort;
}

#undef INTERFACE
#define INTERFACE IDirectPlayLobby3
DECLARE_INTERFACE_(IDirectPlayLobby3, IUnknown)
{
    STDMETHOD(Connect) (THIS_ DWORD, LPDIRECTPLAY2 *, IUnknown *) PURE;
    STDMETHOD(CreateAddress) (THIS_ REFGUID, REFGUID, LPCVOID, DWORD, LPVOID, LPDWORD) PURE;
    STDMETHOD(EnumAddress) (THIS_ LPDPENUMADDRESSCALLBACK, LPCVOID, DWORD, LPVOID) PURE;
    STDMETHOD(EnumAddressTypes) (THIS_ LPDPLENUMADDRESSTYPESCALLBACK, REFGUID, LPVOID, DWORD) PURE;
    STDMETHOD(EnumLocalApplications)(THIS_ LPDPLENUMLOCALAPPLICATIONSCALLBACK, LPVOID, DWORD) PURE;
    STDMETHOD(GetConnectionSettings)(THIS_ DWORD, LPVOID, LPDWORD) PURE;
    STDMETHOD(ReceiveLobbyMessage) (THIS_ DWORD, DWORD, LPDWORD, LPVOID, LPDWORD) PURE;
    STDMETHOD(RunApplication) (THIS_ DWORD, LPDWORD, LPDPLCONNECTION, HANDLE) PURE;
    STDMETHOD(SendLobbyMessage) (THIS_ DWORD, DWORD, LPVOID, DWORD) PURE;
    STDMETHOD(SetConnectionSettings)(THIS_ DWORD, DWORD, LPDPLCONNECTION) PURE;
    STDMETHOD(SetLobbyMessageEvent) (THIS_ DWORD, DWORD, HANDLE) PURE;
    STDMETHOD(CreateCompoundAddress)(THIS_ LPCDPCOMPOUNDADDRESSELEMENT,DWORD,LPVOID,LPDWORD) PURE;
    STDMETHOD(ConnectEx) (THIS_ DWORD, REFIID, LPVOID *, IUnknown *) PURE;
    STDMETHOD(RegisterApplication) (THIS_ DWORD, LPVOID) PURE;
    STDMETHOD(UnregisterApplication)(THIS_ DWORD, REFGUID) PURE;
    STDMETHOD(WaitForConnectionSettings)(THIS_ DWORD) PURE;
};
typedef IDirectPlayLobby3 IDirectPlayLobby3A;
typedef IDirectPlayLobby3* LPDIRECTPLAYLOBBY3A;
typedef IDirectPlayLobby3* LPDIRECTPLAYLOBBY3;

#endif
