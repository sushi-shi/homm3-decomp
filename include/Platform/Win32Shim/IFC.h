// Temporary: the Immersion Foundation Classes 2.0 of forcefeedback.cpp.
// The port has no force-feedback mouse. Every object fails to initialize,
// as on a Windows machine without one, so force_feedback::initialize
// returns false and enclosures report their creation failure.
#ifndef HOMM3_PLATFORM_WIN32SHIM_IFC_H
#define HOMM3_PLATFORM_WIN32SHIM_IFC_H

#include <windows.h>

#define IMM_COOPLEVEL_FOREGROUND 0x00000001
#define FEELIT_FSTIFF_INNERANYWALL 0x0000000F
#define FEELIT_FSTIFF_OUTERANYWALL 0x000000F0
#define FEELIT_FCLIP_NONE 0x00000000
#define IFC_OUTPUT_ERR_TO_DEBUG 0x0001
#define IFC_SET_ERROR_HANDLING(flags) ((void)(flags))

class CImmDevice {
public:
    virtual ~CImmDevice() {}
};

class CImmMouse : public CImmDevice {
public:
    BOOL Initialize(HINSTANCE, HWND, DWORD) { return FALSE; }
};

class CImmCompoundEffect {
public:
    BOOL Start(DWORD, DWORD) { return FALSE; }
};

class CImmProject {
public:
    BOOL LoadProjectFromMemory(void*, CImmDevice*) { return FALSE; }
    void Close() {}
    CImmCompoundEffect* CreateEffect(const char*, CImmDevice*, DWORD) { return NULL; }
    void DestroyEffect(CImmCompoundEffect*) {}
};

class CImmEnclosure {
public:
    BOOL Initialize(CImmDevice*, LPCRECT, LONG, LONG, DWORD, DWORD, DWORD, DWORD, DWORD,
                    DWORD, void*, DWORD, DWORD)
    {
        return FALSE;
    }
    BOOL SetRect(LPCRECT) { return FALSE; }
    BOOL ChangeParameters(LPCRECT, LONG, LONG, DWORD, DWORD, DWORD, DWORD, DWORD)
    {
        return FALSE;
    }
    BOOL Start(DWORD) { return FALSE; }
    BOOL Stop() { return FALSE; }
};

#endif
