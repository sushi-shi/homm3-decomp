// The part of the DirectPlay 6.1 lobby that the game uses, written for this
// project. Microsoft's SDK no longer has these headers. See ../README.md.
#ifndef HOMM3_VENDOR_DPLOBBY_H
#define HOMM3_VENDOR_DPLOBBY_H

#include "dplay.h"

struct DPLCONNECTION {
    DWORD dwSize;
    DWORD dwFlags;
    DPSESSIONDESC2* lpSessionDesc;
    DPNAME* lpPlayerName;
    GUID guidSP;
    LPVOID lpAddress;
    DWORD dwAddressSize;
};

struct DPAPPLICATIONDESC;

struct DPAPPLICATIONDESC2 {
    DWORD dwSize;
    DWORD dwFlags;
    union {
        LPSTR lpszApplicationNameA;
        LPWSTR lpszApplicationName;
    };
    GUID guidApplication;
    union {
        LPSTR lpszFilenameA;
        LPWSTR lpszFilename;
    };
    union {
        LPSTR lpszCommandLineA;
        LPWSTR lpszCommandLine;
    };
    union {
        LPSTR lpszPathA;
        LPWSTR lpszPath;
    };
    union {
        LPSTR lpszCurrentDirectoryA;
        LPWSTR lpszCurrentDirectory;
    };
    LPSTR lpszDescriptionA;
    LPWSTR lpszDescriptionW;
    union {
        LPSTR lpszAppLauncherNameA;
        LPWSTR lpszAppLauncherName;
    };
};

struct DPCOMPOUNDADDRESSELEMENT {
    GUID guidDataType;
    DWORD dwDataSize;
    LPVOID lpData;
};

struct _DPCOMPORTADDRESS {
    DWORD dwComPort;
    DWORD dwBaudRate;
    DWORD dwStopBits;
    DWORD dwParity;
    DWORD dwFlowControl;
};
typedef _DPCOMPORTADDRESS DPCOMPORTADDRESS;

enum {
    DPCPA_DTRFLOW = 3,
    DPLCONNECTION_CREATESESSION = 0x02,
    DPLMSG_SYSTEM = 0x01,
    DPLMSG_STANDARD = 0x02
};

struct DPLAPPINFO;
typedef BOOL(FAR PASCAL* LPDPENUMADDRESSCALLBACK)(
    REFGUID dataType, DWORD dataSize, const void* data, void* context);
typedef BOOL(FAR PASCAL* LPDPLENUMADDRESSTYPESCALLBACK)(
    REFGUID dataType, void* context, DWORD flags);
typedef BOOL(FAR PASCAL* LPDPLENUMLOCALAPPLICATIONSCALLBACK)(
    const DPLAPPINFO* application, void* context, DWORD flags);

// As in dplay.h, the methods stand in the order of the function table.
struct __declspec(novtable) IDirectPlayLobby3A : public IUnknown {
    virtual HRESULT __stdcall Connect(
        DWORD flags, struct IDirectPlay2** directPlay, IUnknown* outer) = 0;
    virtual HRESULT __stdcall CreateAddress(REFGUID serviceProvider, REFGUID dataType,
        const void* data, DWORD dataSize, void* address, DWORD* addressSize) = 0;
    virtual HRESULT __stdcall EnumAddress(LPDPENUMADDRESSCALLBACK callback,
        const void* address, DWORD addressSize, void* context) = 0;
    virtual HRESULT __stdcall EnumAddressTypes(LPDPLENUMADDRESSTYPESCALLBACK callback,
        REFGUID serviceProvider, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall EnumLocalApplications(
        LPDPLENUMLOCALAPPLICATIONSCALLBACK callback, void* context, DWORD flags) = 0;
    virtual HRESULT __stdcall GetConnectionSettings(
        DWORD application, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall ReceiveLobbyMessage(DWORD flags, DWORD application,
        DWORD* messageFlags, void* data, DWORD* dataSize) = 0;
    virtual HRESULT __stdcall RunApplication(
        DWORD flags, DWORD* application, DPLCONNECTION* connection, HANDLE event) = 0;
    virtual HRESULT __stdcall SendLobbyMessage(
        DWORD flags, DWORD application, void* data, DWORD dataSize) = 0;
    virtual HRESULT __stdcall SetConnectionSettings(
        DWORD flags, DWORD application, DPLCONNECTION* connection) = 0;
    virtual HRESULT __stdcall SetLobbyMessageEvent(
        DWORD flags, DWORD application, HANDLE event) = 0;

    // Added by IDirectPlayLobby2
    virtual HRESULT __stdcall CreateCompoundAddress(const DPCOMPOUNDADDRESSELEMENT* elements,
        DWORD count, void* address, DWORD* addressSize) = 0;

    // Added by IDirectPlayLobby3
    virtual HRESULT __stdcall ConnectEx(
        DWORD flags, REFIID directPlayType, void** directPlay, IUnknown* outer) = 0;
    virtual HRESULT __stdcall RegisterApplication(DWORD flags, void* description) = 0;
    virtual HRESULT __stdcall UnregisterApplication(DWORD flags, REFGUID application) = 0;
    virtual HRESULT __stdcall WaitForConnectionSettings(DWORD flags) = 0;
};

#endif
