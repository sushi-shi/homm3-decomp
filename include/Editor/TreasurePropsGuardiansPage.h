// The guardians page of the treasure property sheets: a customize check
// over a TArmyDlg panel. The sheet reads the edited guardians through the
// getters.
#ifndef HOMM3_EDITOR_TREASUREPROPSGUARDIANSPAGE_H
#define HOMM3_EDITOR_TREASUREPROPSGUARDIANSPAGE_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/ArmyDlg.h"
#include "Editor/resource.h"

class TTreasure;

class TTreasurePropsGuardiansPage : public dialogs::Page {
public:
    TTreasurePropsGuardiansPage(TTreasure* pTreasure, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    bool getBCustomGuardians() const { return _m_bCustomGuardians; }
    const TArmy& getGuardians() const { return _m_armyDlg.getArmy(); }

    enum { IDD = IDD_TREASURE_PROPS_GUARDIANS };
    i32 _m_bCustomize;

    void onInit() override;
    void onOK() override;

protected:
    void OnCustomizeCheck();

private:
    TTreasure* _m_pTreasure;
    TArmyDlg _m_armyDlg;
    bool _m_bCustomGuardians;
    bool _m_bModified;
};

#endif
