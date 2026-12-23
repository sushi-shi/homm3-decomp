// The garrison page of the town property sheet: a customize check over a
// TArmyDlg child and the garrison's formation (radio 0 spread, 1 grouped).
// The page edits the town in the sheet's copy of the map and compares it
// with the original.
#ifndef HOMM3_EDITOR_TOWNPROPSGARRISONPAGE_H
#define HOMM3_EDITOR_TOWNPROPSGARRISONPAGE_H

#include "fixed_ints.h"
#include "Editor/MapObjectRef.h"
#include "Editor/resource.h"

class TArmyDlg;
class TGameMap;
class TTown;

class TTownPropsGarrisonPage : public CPropertyPage {
public:
    TTownPropsGarrisonPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);
    virtual ~TTownPropsGarrisonPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_GARRISON };
    CButton _m_customizeCheck;
    i32 _m_formation;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDestroy();
    afx_msg void OnCustomizeCheck();
    DECLARE_MESSAGE_MAP()

private:
    const TTown* _getOldTown() const;
    TTown* _getNewTown();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TTown* _m_pOldTown;
    bool _m_bModified;
    bool _m_bCustomGarrison;
    TArmyDlg* _m_pArmyDlg;
    bool _m_bGroupedFormation;
};

#endif
