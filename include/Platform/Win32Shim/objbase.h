// Temporary: the COM names that dxplay.cpp and the DirectPlay headers
// use. No class is registered, so CoCreateInstance always fails.
#ifndef HOMM3_PLATFORM_WIN32SHIM_OBJBASE_H
#define HOMM3_PLATFORM_WIN32SHIM_OBJBASE_H

#include <windows.h>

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
