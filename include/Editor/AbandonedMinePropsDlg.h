// The abandoned mine's resources dialog: one check per resource the mine
// may yield, wood excepted, with at least one of them checked.
#ifndef HOMM3_EDITOR_ABANDONEDMINEPROPSDLG_H
#define HOMM3_EDITOR_ABANDONEDMINEPROPSDLG_H

#include <bitset>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameResource.h"
#include "Editor/resource.h"

class TAbandonedMine;

class TAbandonedMinePropsDlg : public dialogs::Dialog {
public:
    explicit TAbandonedMinePropsDlg(TAbandonedMine* pMine);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_ABANDONED_MINE_PROPS };

protected:
    void onInit() override;
    void onOK() override;
    void OnRes2Check();
    void OnRes3Check();
    void OnRes4Check();
    void OnRes5Check();
    void OnRes6Check();
    void OnRes7Check();

private:
    // The check of each resource type; wood has none.
    dialogs::Button& _resourceCheck(u32 type);
    void _onResourceCheck(u32 type);

    TAbandonedMine* _m_pMine;
    bool _m_bModified;
    u32 _m_numPotentialResources;
    std::bitset<kNumGameResourceTypes> _m_abPotentialResource;
};

#endif
