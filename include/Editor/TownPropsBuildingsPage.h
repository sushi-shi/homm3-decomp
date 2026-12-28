// The buildings page of the town property sheet. An uncustomized town only
// chooses whether it has a fort; a customized one shows the town type's
// building tree, whose items carry each building's built, disabled and
// grayed (under a disabled building) flags in the high word of their data.
#ifndef HOMM3_EDITOR_TOWNPROPSBUILDINGSPAGE_H
#define HOMM3_EDITOR_TOWNPROPSBUILDINGSPAGE_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/Array.h"
#include "Editor/resource.h"
#include "Editor/Town.h"

class TGameMap;

class TTownPropsBuildingsPage : public dialogs::Page {
public:
    TTownPropsBuildingsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_BUILDINGS };
    dialogs::Button& _m_demolishAllButton = get<dialogs::Button>(IDC_DEMOLISH_ALL_BUTTON);
    dialogs::Button& _m_buildAllButton = get<dialogs::Button>(IDC_BUILD_ALL_BUTTON);
    dialogs::Control& _m_descriptionStatic = control(IDC_BUILDING_DESCRIPTION_STATIC);
    dialogs::Control& _m_treeStatic = control(IDC_BUILDING_TREE_STATIC);
    dialogs::Button& _m_hasFortCheck = get<dialogs::Button>(IDC_HAS_FORT_CHECK);
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOMIZE_CHECK);
    dialogs::Button& _m_enabledCheck = get<dialogs::Button>(IDC_ENABLED_CHECK);
    dialogs::Button& _m_builtCheck = get<dialogs::Button>(IDC_BUILT_CHECK);
    dialogs::Tree& _m_buildingTree = get<dialogs::Tree>(IDC_BUILDING_TREE);

    void onInit() override;
    void onOK() override;

protected:
    void OnBuiltCheck();
    void OnEnabledCheck();
    void OnSelChangedBuildingTree();
    void OnCustomizeCheck();
    void OnHasFortCheck();
    void OnBuildAllButton();
    void OnDemolishAllButton();

private:
    void _createTree(TBuilding parentBuilding = eBuildingNone, dialogs::Tree::Item* pParent = nullptr);
    void _resetTree();
    void _resetTree(dialogs::Tree::Item* pParent);
    void _showBuildingStates(dialogs::Tree::Item* pParent);
    void _retrieveBuildingStates(dialogs::Tree::Item* pParent);
    void _disableTree(dialogs::Tree::Item* pItem);
    void _enableTree(dialogs::Tree::Item* pItem);
    void _buildItem(dialogs::Tree::Item* pItem);
    void _buildAll(dialogs::Tree::Item* pParent);
    void _demolishItem(dialogs::Tree::Item* pItem);
    void _demolishAll(dialogs::Tree::Item* pParent);
    void _setCheckStates(u32 stateFlags);
    const TTown* _getOldTown() const;
    TTown* _getNewTown();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TTown* _m_pOldTown;
    bool _m_bModified;
    bool _m_bCustomBuildings;
    TArray<TTown::TBuildingState, kNumBuildings> _m_buildingStates;
};

#endif
