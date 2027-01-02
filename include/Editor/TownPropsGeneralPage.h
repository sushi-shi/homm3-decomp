// The general page of the town property sheet: the town's type, owner and
// name, its visiting hero and, for a random town, its alignment. The sheet
// implements its parent interface, which the page tells when the custom name
// turns blank or not.
#ifndef HOMM3_EDITOR_TOWNPROPSGENERALPAGE_H
#define HOMM3_EDITOR_TOWNPROPSGENERALPAGE_H

#include <memory>
#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameMap;
class THero;
class TTown;

// The sheet, told when its OK button may be pressed.
class TTownPropsGeneralPageParentSheet {
public:
    virtual void onEnableOK() = 0;
    virtual void onDisableOK() = 0;

protected:
    ~TTownPropsGeneralPageParentSheet() = default;
};

class TTownPropsGeneralPage : public dialogs::Page {
public:
    TTownPropsGeneralPage(TTownPropsGeneralPageParentSheet* pParentSheet, const TGameMap& oldMap, TGameMap& newMap,
                          bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_GENERAL };
    dialogs::Control& _m_alignmentStatic = control(IDC_ALIGNMENT_STATIC);
    dialogs::Combo& _m_alignmentCombo = get<dialogs::Combo>(IDC_ALIGNMENT_COMBO);
    dialogs::Combo& _m_playerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
    dialogs::Edit& _m_nameEdit = get<dialogs::Edit>(IDC_NAME_EDIT);
    dialogs::Button& _m_removeHeroButton = get<dialogs::Button>(IDC_REMOVE_HERO_BUTTON);
    dialogs::Button& _m_editHeroButton = get<dialogs::Button>(IDC_EDIT_HERO_BUTTON);
    dialogs::Button& _m_addHeroButton = get<dialogs::Button>(IDC_ADD_HERO_BUTTON);
    utf8::Text _m_townType;
    utf8::Text _m_visitingHeroClass;
    utf8::Text _m_visitingHeroName;
    i32 _m_bCustomName;
    utf8::Text _m_name;

    void onInit() override;
    void onOK() override;

protected:
    void OnVisitingAddButton();
    void OnVisitingEditButton();
    void OnVisitingRemoveButton();
    void OnChangeNameEdit();
    void OnCustomizeCheck();
    void OnSelChangePlayerCombo();

private:
    // Creates a hero of a class the user picks, or none.
    std::unique_ptr<THero> _createHero();
    const TTown* _getOldTown() const;
    TTown* _getNewTown();

    TTownPropsGeneralPageParentSheet* _m_pParentSheet;
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TTown* _m_pOldTown;
    // The owner's main town, where the owner generates a hero: it takes no
    // visiting hero from this page.
    bool _m_bIsMainTown;
    bool _m_bNameIsSpace;
    utf8::Text _m_customName;
    bool _m_bModified;
    bool _m_bVisitingHeroModified;
};

#endif
