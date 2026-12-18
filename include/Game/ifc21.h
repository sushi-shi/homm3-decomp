#ifndef HOMM3_GAME_IFC21_H
#define HOMM3_GAME_IFC21_H

// Immersion Foundation Classes 2.1 interfaces used by the Chinese SoD
// executable. The mouse, device, error handling and FEELit structures
// retain their IFC 2.0 declarations. The project and effect layouts
// below are reconstructed from IFC21.dll and the game's imports.
//
// Evidence: the addresses below are RVAs in the French game's IFC21.dll
// (gog-french-28740). IFC 2.0.2 and 2.0.3 agree on the parameter names
// for the retained interfaces, including WallWallWidth. The DLL exports
// confirm the 2.1 signatures. Names unique to the added fields are inferred.
#include <ImmMouse.h>
#include <IFCErrors.h>
#include <ImmIFR.h>

class CImmProject;

// The base vtable at 0x1a1a8 ends with the two project conversion methods.
// The constructor at 0x60f0 clears an embedded envelope at +0x78 before
// resetting the effect. The reset at 0x8b70 points it at its axes and
// directions at +0x68 and +0x70.
class DLLIFC CImmEffect {
public:
    CImmEffect(const GUID& rguidEffect);
    virtual ~CImmEffect();
    virtual BOOL GetIsCompatibleGUID(GUID& guid);
    virtual BOOL Initialize(CImmDevice* pDevice, const IMM_EFFECT& effect, DWORD dwNoDownload);
    virtual BOOL InitializeFromProject(CImmProject& project, LPCSTR lpszEffectName,
                                       CImmDevice* pDevice, DWORD dwNoDownload);
    virtual BOOL Start(DWORD dwIterations, DWORD dwFlags, BOOL bAllowStartDelayEmulation);
    virtual BOOL Stop();

    ECacheState m_CacheState;
    BOOL m_bInCurrentSuite;
    short m_Priority;
    DWORD m_dwLastStarted;
    DWORD m_dwLastStopped;
    DWORD m_dwLastLoaded;

protected:
    virtual int buffer_ifr_data(char* data);
    virtual BOOL get_ffe_data(LPDIEFFECT effect);

    CImmDevice* m_pImmDevice;
    IMM_EFFECT m_Effect;
    DWORD m_dwaAxes[2];
    LONG m_laDirections[2];
    IMM_ENVELOPE m_Envelope;
    GUID m_guidEffect;
    BOOL m_bIsPlaying;
    DWORD m_dwDeviceType;
    LPIIMM_DEVICE m_piImmDevice;
    LPIIMM_EFFECT m_piImmEffect;
    DWORD m_cAxes;
    DWORD m_dwNoDownload;

public:
    CImmEffect** m_ppTimerRef;
};

// The enclosure constructor at 0x9d70 appends the 0x38-byte descriptor
// and the mouse-position flag. In the vtable at 0x1a1c8, Stop overrides
// the base method and Start(DWORD) follows both conversion methods.
class DLLIFC CImmEnclosure : public CImmEffect {
public:
    CImmEnclosure();
    virtual ~CImmEnclosure();
    virtual BOOL GetIsCompatibleGUID(GUID& guid);
    virtual BOOL Initialize(CImmDevice* pDevice, const IMM_EFFECT& effect, DWORD dwNoDownload);
    BOOL Initialize(CImmDevice* pDevice, LPCRECT pRectOutside,
                    LONG lTopAndBottomWallStiffness, LONG lLeftAndRightWallStiffness,
                    DWORD dwTopAndBottomWallWallWidth, DWORD dwLeftAndRightWallWallWidth,
                    DWORD dwTopAndBottomWallSaturation, DWORD dwLeftAndRightWallSaturation,
                    DWORD dwStiffnessMask, DWORD dwClippingMask, CImmEffect* pInsideEffect,
                    LONG lAngle, DWORD dwNoDownload);
    BOOL ChangeParameters(LPCRECT pRectOutside,
                          LONG lTopAndBottomWallStiffness, LONG lLeftAndRightWallStiffness,
                          DWORD dwTopAndBottomWallWallWidth, DWORD dwLeftAndRightWallWallWidth,
                          DWORD dwTopAndBottomWallSaturation, DWORD dwLeftAndRightWallSaturation,
                          DWORD dwStiffnessMask, DWORD dwClippingMask = MINLONG,
                          CImmEffect* pInsideEffect = (CImmEffect*)MINLONG, LONG lAngle = MINLONG);
    BOOL SetRect(LPCRECT pRect);
    virtual BOOL Start(DWORD dwFlags);
    virtual BOOL Stop();

protected:
    virtual int buffer_ifr_data(char* data);

    IMM_ENCLOSURE m_enclosure;
    BOOL m_bUseMousePosAtStart;
};

// The project owns the compound effects created from its effect list.
class DLLIFC CImmCompoundEffect {
public:
    BOOL Start(DWORD dwIterations, DWORD dwFlags);

protected:
    CImmEffect** m_paEffects;
    long m_nEffects;

private:
    char* m_lpszName;
    GUID m_objID;
    GUID* m_pContainedObjIDs;
    CImmCompoundEffect* m_pNext;
};

// 0xeb10 clears the path at +0x18 over 65 dwords. GetNumCreatedEffects
// at 0x83a0 reads the count at +0x11c immediately before the list link.
class DLLIFC CImmProject {
public:
    CImmProject();
    ~CImmProject();
    BOOL LoadProjectFromMemory(LPVOID pProjectDef, CImmDevice* pDevice);
    CImmCompoundEffect* CreateEffect(LPCSTR lpszEffectName, CImmDevice* pDevice, DWORD dwNoDownload);
    void DestroyEffect(CImmCompoundEffect* pCompoundEffect);
    void Close();

protected:
    HIFRPROJECT m_hProj;
    DWORD m_dwProjectFileType;
    CImmCompoundEffect* m_pCreatedEffects;
    CImmDevice* m_pDevice;
    LPDIRECTINPUT m_piDI7;
    LPDIRECTINPUTDEVICE2 m_piDIDevice7;
    TCHAR m_szProjectFileName[MAX_PATH];
    int m_nCreatedEffects;

private:
    CImmProject* m_pNext;
};

#endif
