// The guardians page of the treasure property sheets: a customize check
// over a TArmyDlg child. The sheet reads the edited guardians through the
// getters and passes the help id of its own guardians topic.
#ifndef HOMM3_EDITOR_TREASUREPROPSGUARDIANSPAGE_H
#define HOMM3_EDITOR_TREASUREPROPSGUARDIANSPAGE_H

#include "gameversion.h"
#include "Editor/resource.h"

class TArmy;
class TArmyDlg;
class TTreasure;

class TTreasurePropsGuardiansPage : public CPropertyPage {
public:
    TTreasurePropsGuardiansPage(TTreasure* pTreasure, EGameVersion mapVersion, UINT nIDHelp);
    virtual ~TTreasurePropsGuardiansPage();

    bool wasModified() const { return _m_bModified; }
    bool getBCustomGuardians() const { return _m_bCustomGuardians; }
    const TArmy& getGuardians() const;

    enum { IDD = IDD_TREASURE_PROPS_GUARDIANS };
    BOOL _m_bCustomize;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnCustomizeCheck();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    TTreasure* _m_pTreasure;
    TArmyDlg* _m_pArmyDlg;
    bool _m_bCustomGuardians;
    bool _m_bModified;
};

#endif
