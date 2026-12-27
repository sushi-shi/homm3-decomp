// Temporary: the COM names that dxplay.cpp and the DirectPlay headers
// use. No class is registered, so CoCreateInstance always fails.
#ifndef HOMM3_PLATFORM_WIN32SHIM_OBJBASE_H
#define HOMM3_PLATFORM_WIN32SHIM_OBJBASE_H

#include <string.h>

#include "fixed_ints.h"
#include "Platform/Window.h"

// The Windows types of the DirectPlay headers.
typedef i32 BOOL;
typedef u8 BYTE;
typedef u16 WORD;
typedef u16 WCHAR;
typedef WCHAR* LPWSTR;
typedef const WCHAR* LPCWSTR;
typedef u32 DWORD;
typedef DWORD* LPDWORD;
typedef u32 DWORD_PTR;
typedef u32 ULONG;
typedef i32 LONG;
typedef u32 UINT;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef void* HANDLE;
typedef platform::WindowHandle HWND;
typedef i32 HRESULT;
#define TRUE 1
#define FALSE 0

struct GUID {
    u32 Data1;
    u16 Data2;
    u16 Data3;
    u8 Data4[8];
};
typedef GUID IID;
typedef GUID* LPGUID;
typedef const GUID* LPCGUID;
typedef const GUID& REFGUID;
typedef const GUID& REFIID;
typedef const GUID& REFCLSID;

inline bool operator==(const GUID& left, const GUID& right)
{
    return memcmp(&left, &right, sizeof(GUID)) == 0;
}

inline bool operator!=(const GUID& left, const GUID& right)
{
    return !(left == right);
}

#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define S_OK ((HRESULT)0)
#define S_FALSE ((HRESULT)1)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define E_PENDING ((HRESULT)0x8000000AL)
#define MAKE_HRESULT(sev, fac, code) \
    ((HRESULT)(((unsigned long)(sev) << 31) | ((unsigned long)(fac) << 16) | ((unsigned long)(code))))
#define CBR_9600 9600
#define CBR_14400 14400
#define CBR_19200 19200
#define CBR_38400 38400
#define CBR_57600 57600
#define CBR_115200 115200

#define STDMETHODCALLTYPE
#define STDMETHOD(method) virtual HRESULT method
#define STDMETHOD_(type, method) virtual type method
#define PURE = 0
#define THIS_
#define THIS void
#define DECLARE_INTERFACE(iface) struct iface
#define DECLARE_INTERFACE_(iface, base) struct iface : public base

struct IUnknown {
    virtual HRESULT QueryInterface(REFIID riid, void** object) = 0;
    virtual ULONG AddRef() = 0;
    virtual ULONG Release() = 0;

protected:
    ~IUnknown() {}
};
typedef IUnknown* LPUNKNOWN;

#ifdef _WIN32
// Windows over SDL3 links the system's own, for SDL.
#define CoInitialize homm3_CoInitialize
#define CoUninitialize homm3_CoUninitialize
#define CoCreateInstance homm3_CoCreateInstance
#endif

#define CLSCTX_INPROC_SERVER 0x1
#define REGDB_E_CLASSNOTREG ((HRESULT)0x80040154L)
#define CO_E_NOTINITIALIZED ((HRESULT)0x800401F0L)

#ifdef __cplusplus
extern "C" {
#endif
HRESULT CoInitialize(LPVOID reserved);
void CoUninitialize(void);
HRESULT CoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid,
                         LPVOID* object);
#ifdef __cplusplus
}
#endif

#endif
