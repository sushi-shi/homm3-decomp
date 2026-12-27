// The seven creature stack editor, a panel of the property pages
// that edit an army. Each slot is a creature type combo (none, then the map
// version's creatures and, where allowed, the random ones) and a quantity
// edit with its spin. The editor works on a copy of the caller's army and
// tells its client when the number of occupied stacks changes; a dialog
// made without a client is its own and ignores it.
#ifndef HOMM3_EDITOR_ARMYDLG_H
#define HOMM3_EDITOR_ARMYDLG_H

#include <vector>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/Army.h"
#include "Editor/resource.h"

class TArmyDlgClient {
public:
    virtual void onNumOccupiedStacksChanged(u32 newNum, u32 oldNum) = 0;
};

class TArmyDlg : public dialogs::Dialog, private TArmyDlgClient {
public:
    TArmyDlg(const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures);
    TArmyDlg(TArmyDlgClient* pClient, const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures);

    u32 getNumOccupiedStacks() const { return _m_numOccupiedStacks; }
    const TArmy& getArmy() const { return _m_army; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_ARMY };

    // The page that the panel is in calls it.
    void onOK() override;
    void onInit() override;

protected:
    void OnSelChangeTypeCombo1();
    void OnSelChangeTypeCombo2();
    void OnSelChangeTypeCombo3();
    void OnSelChangeTypeCombo4();
    void OnSelChangeTypeCombo5();
    void OnSelChangeTypeCombo6();
    void OnSelChangeTypeCombo7();
    void OnKillFocusQtyEdit1();
    void OnKillFocusQtyEdit2();
    void OnKillFocusQtyEdit3();
    void OnKillFocusQtyEdit4();
    void OnKillFocusQtyEdit5();
    void OnKillFocusQtyEdit6();
    void OnKillFocusQtyEdit7();
    void onEnable(bool bEnable) override;

private:
    enum { _s_kNumCreatureStacks = kNumArmyStacks };

    // One slot: the stack shown and its controls.
    struct _TStackData {
        _TStackData(const TArmyDlg& dlg, u32 stackNum);

        TCreatureType m_creatureType;
        u32 m_quantity;
        dialogs::Combo& m_typeCombo;
        dialogs::Edit& m_quantityEdit;
        dialogs::Spin& m_quantitySpin;
    };

    void onNumOccupiedStacksChanged(u32, u32) override {}

    // What both constructors do.
    void _initialize();
    void _retrieveStackQuantities();
    void _onSelChangeTypeCombo(u32 stackNum);
    void _onKillFocusQtyEdit(u32 stackNum);

    TArmyDlgClient* _m_pClient;
    const TArmy& _m_originalArmy;
    EGameVersion _m_mapVersion;
    bool _m_bRandomCreatures;
    bool _m_bModified;
    u32 _m_numOccupiedStacks = 0;
    std::vector<_TStackData> _m_aStackData;
    TArmy _m_army;
};

#endif
