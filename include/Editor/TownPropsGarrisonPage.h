// The garrison page of the town property sheet: a customize check over a
// TArmyDlg panel and the garrison's formation (radio 0 spread, 1 grouped).
// The page edits the town in the sheet's copy of the map and compares it
// with the original.
#ifndef HOMM3_EDITOR_TOWNPROPSGARRISONPAGE_H
#define HOMM3_EDITOR_TOWNPROPSGARRISONPAGE_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/ArmyDlg.h"
#include "Editor/resource.h"

class TGameMap;
class TTown;

class TTownPropsGarrisonPage : public dialogs::Page {
public:
    TTownPropsGarrisonPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_GARRISON };
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOMIZE_CHECK);
    i32 _m_formation;

    void onInit() override;
    void onOK() override;

protected:
    void OnCustomizeCheck();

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
    TArmyDlg _m_armyDlg;
    bool _m_bGroupedFormation;
};

#endif
