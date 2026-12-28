// The garrison's properties dialog: the owner radios of
// TFlaggablePropsDlg (the radio index is the owner plus one), the army
// dialog in place of a frame control, and whether the units are removable
// (Armageddon's Blade maps and later).
#ifndef HOMM3_EDITOR_GARRISONPROPSDLG_H
#define HOMM3_EDITOR_GARRISONPROPSDLG_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TArmyDlg;
class TGarrison;

class TGarrisonPropsDlg : public dialogs::Dialog {
public:
    TGarrisonPropsDlg(TGarrison* pGarrison, EGameVersion version);
    ~TGarrisonPropsDlg() override;

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_GARRISON_PROPS };
    dialogs::Button& _m_removableCheck = get<dialogs::Button>(IDC_REMOVABLE_CHECK);
    i32 _m_owner;

protected:
    void onInit() override;
    void onOK() override;

private:
    TGarrison* _m_pGarrison;
    EGameVersion _m_version;
    std::unique_ptr<TArmyDlg> _m_pArmyDlg;
    bool _m_bModified;
    bool _m_bRemovableUnits;
};

#endif
