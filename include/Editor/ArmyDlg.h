// The seven creature stack editor, a child dialog of the property pages
// that edit an army. Each slot is a creature type combo (none, then the map
// version's creatures and, where allowed, the random ones) and a quantity
// edit with its spin. The editor works on a copy of the caller's army and
// tells its client when the number of occupied stacks changes; a dialog
// made without a client is its own and ignores it.
//
// Evidence: Loki h3maped object 88. The client interface is at 0x5c, then
// the client, the caller's army, the map's version, whether random
// creatures are offered, the modified flag and the number of occupied
// stacks; the seven slots are at 0x74 (0xbc bytes each) and the edited army
// at 0x598 (0x5d0 bytes).
#ifndef HOMM3_EDITOR_ARMYDLG_H
#define HOMM3_EDITOR_ARMYDLG_H

#include "gameversion.h"
#include "Editor/Army.h"
#include "Editor/resource.h"

class TArmyDlgClient {
public:
    virtual void onNumOccupiedStacksChanged(unsigned int newNum, unsigned int oldNum) = 0;
};

class TArmyDlg : public CDialog, private TArmyDlgClient {
public:
    TArmyDlg(const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures);
    TArmyDlg(TArmyDlgClient* pClient, const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures);

    unsigned int getNumOccupiedStacks() const { return _m_numOccupiedStacks; }
    const TArmy& getArmy() const { return _m_army; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_ARMY };

    virtual void OnOK();
    virtual BOOL OnInitDialog();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnSelChangeTypeCombo1();
    afx_msg void OnSelChangeTypeCombo2();
    afx_msg void OnSelChangeTypeCombo3();
    afx_msg void OnSelChangeTypeCombo4();
    afx_msg void OnSelChangeTypeCombo5();
    afx_msg void OnSelChangeTypeCombo6();
    afx_msg void OnSelChangeTypeCombo7();
    afx_msg void OnKillFocusQtyEdit1();
    afx_msg void OnKillFocusQtyEdit2();
    afx_msg void OnKillFocusQtyEdit3();
    afx_msg void OnKillFocusQtyEdit4();
    afx_msg void OnKillFocusQtyEdit5();
    afx_msg void OnKillFocusQtyEdit6();
    afx_msg void OnKillFocusQtyEdit7();
    afx_msg void OnEnable(BOOL bEnable);
    DECLARE_MESSAGE_MAP()

private:
    enum { _s_kNumCreatureStacks = kNumArmyStacks };

    // One slot: the stack shown and its controls.
    struct _TStackData {
        TCreatureType m_creatureType;
        unsigned int m_quantity;
        CComboBox m_typeCombo;
        CEdit m_quantityEdit;
        CSpinButtonCtrl m_quantitySpin;
    };

    virtual void onNumOccupiedStacksChanged(unsigned int newNum, unsigned int oldNum) {}

    void _retrieveStackQuantities();
    void _onSelChangeTypeCombo(unsigned int stackNum);
    void _onKillFocusQtyEdit(unsigned int stackNum);

    TArmyDlgClient* _m_pClient;
    const TArmy& _m_originalArmy;
    EGameVersion _m_mapVersion;
    bool _m_bRandomCreatures;
    bool _m_bModified;
    unsigned int _m_numOccupiedStacks;
    _TStackData _m_aStackData[_s_kNumCreatureStacks];
    TArmy _m_army;
};

#endif  /* HOMM3_EDITOR_ARMYDLG_H */
