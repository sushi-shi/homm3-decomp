// The creatures page of the hero property sheets: a customize check over a
// TArmyDlg child, whose client the page is, and the army's formation. A
// customized army needs a creature: the page holds the sheet's OK off
// while it has none.
#ifndef HOMM3_EDITOR_HEROPROPSCREATURESPAGE_H
#define HOMM3_EDITOR_HEROPROPSCREATURESPAGE_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/ArmyDlg.h"
#include "Editor/resource.h"

class THero;

// The sheet, told when its OK button may be pressed.
class THeroPropsCreaturesPageParentSheet {
public:
    virtual void onEnableOK() = 0;
    virtual void onDisableOK() = 0;
};

class THeroPropsCreaturesPage : public dialogs::Page, private TArmyDlgClient {
public:
    THeroPropsCreaturesPage(THeroPropsCreaturesPageParentSheet* pParentSheet, const THero* pOldHero, THero* pNewHero,
                            EGameVersion mapVersion, bool bRandomCreatures);
    virtual ~THeroPropsCreaturesPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROPS_CREATURES };
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOMIZE_CHECK);
    i32 _m_formation;

    void onInit() override;
    void onOK() override;

protected:
    void OnCustomizeCheck();

private:
    void onNumOccupiedStacksChanged(u32 newNum, u32 oldNum) override;

    THeroPropsCreaturesPageParentSheet* _m_pParentSheet;
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    bool _m_bModified;
    std::unique_ptr<TArmyDlg> _m_pArmyDlg;
};

#endif
