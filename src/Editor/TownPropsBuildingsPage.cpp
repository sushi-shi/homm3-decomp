// The buildings page of the town property sheet. Each building hangs in the
// tree under the building it needs. Building an item builds what it hangs
// under and demolishing one demolishes what hangs under it; disabling one
// grays its subtree. Built buildings are bold.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/BuildingTreeItem.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/TownPropsBuildingsPage.h"

using dialogs::Tree;

// The state flags of a tree item's data. A grayed item hangs under a
// disabled one; a disabled item is grayed too.
enum : u32 {
    kBuiltFlag = 1,
    kDisabledFlag = 2,
    kGrayedFlag = 4
};

namespace {
// Demolish every built building that needs baseBuilding, and what needs
// those, in the building states.
void demolishDependentBuildings(const TTown::TBuildingTraits (&akBuildingTraits)[kNumBuildings],
                                TBuilding baseBuilding,
                                TArray<TTown::TBuildingState, kNumBuildings>* pBuildingStates)
{
    assert(baseBuilding >= 0 && baseBuilding < kNumBuildings);
    assert(pBuildingStates != NULL);
    for (u32 building = 0; building < kNumBuildings; building++) {
        if (akBuildingTraits[building].m_building == baseBuilding && (*pBuildingStates)[building].getBBuilt()) {
            demolishDependentBuildings(akBuildingTraits, TBuilding(building), pBuildingStates);
            (*pBuildingStates)[building].setBBuilt(false);
        }
    }
}

void setStateFlags(Tree::Item* pItem, u32 stateFlags)
{
    pItem->data = buildingItemData(buildingOf(pItem), stateFlags);
}
}

TTownPropsBuildingsPage::TTownPropsBuildingsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID)
    : Page(TTownPropsBuildingsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bModified(false),
      _m_bCustomBuildings(false)
{
    setText(kBuildingsPageCaptionStr);
    onClick(IDC_BUILT_CHECK, &TTownPropsBuildingsPage::OnBuiltCheck);
    onClick(IDC_ENABLED_CHECK, &TTownPropsBuildingsPage::OnEnabledCheck);
    onSelect(IDC_BUILDING_TREE, &TTownPropsBuildingsPage::OnSelChangedBuildingTree);
    onClick(IDC_CUSTOMIZE_CHECK, &TTownPropsBuildingsPage::OnCustomizeCheck);
    onClick(IDC_HAS_FORT_CHECK, &TTownPropsBuildingsPage::OnHasFortCheck);
    onClick(IDC_BUILD_ALL_BUTTON, &TTownPropsBuildingsPage::OnBuildAllButton);
    onClick(IDC_DEMOLISH_ALL_BUTTON, &TTownPropsBuildingsPage::OnDemolishAllButton);
}

// Add the town type's allowed buildings that need parentBuilding under
// pParent, each with its own subtree; an item's data is its building with
// no flags.
void TTownPropsBuildingsPage::_createTree(TBuilding parentBuilding, Tree::Item* pParent)
{
    assert(parentBuilding >= eBuildingNone && parentBuilding < kNumBuildings);
    const TTown::TBuildingTraits (&akBuildingTraits)[kNumBuildings] =
        _getNewTown()->getTownTypeTraits().m_akBuildingTraits;
    for (i32 building = 0; building < kNumBuildings; building++) {
        if (!akBuildingTraits[building].isDisallowed() && akBuildingTraits[building].m_building == parentBuilding) {
            assert(parentBuilding != building);
            Tree::Item* pItem = _m_buildingTree.add(pParent, akBuildingTraits[building].m_pName,
                                                    buildingItemData(building, 0));
            _createTree(TBuilding(building), pItem);
        }
    }
}

// Collapse the tree, clear every item's flags and bold, and scroll to the
// top.
void TTownPropsBuildingsPage::_resetTree()
{
    _resetTree(nullptr);
    _m_buildingTree.scrollTo(_m_buildingTree.firstChild(nullptr));
}

void TTownPropsBuildingsPage::_resetTree(Tree::Item* pParent)
{
    for (Tree::Item* pItem = _m_buildingTree.firstChild(pParent); pItem != nullptr;
         pItem = _m_buildingTree.nextSibling(pItem)) {
        _resetTree(pItem);
        _m_buildingTree.expand(pItem, false);
        pItem->bold = false;
        setStateFlags(pItem, 0);
    }
}

// Mark each item from the building states: built in bold, disabled with its
// subtree grayed.
void TTownPropsBuildingsPage::_showBuildingStates(Tree::Item* pParent)
{
    for (Tree::Item* pItem = _m_buildingTree.firstChild(pParent); pItem != nullptr;
         pItem = _m_buildingTree.nextSibling(pItem)) {
        _showBuildingStates(pItem);
        u32 building = buildingOf(pItem);
        u32 stateFlags = 0;
        if (_m_buildingStates[building].getBBuilt()) {
            pItem->bold = true;
            stateFlags |= kBuiltFlag;
        } else if (_m_buildingStates[building].getBDisabled()) {
            _disableTree(pItem);
            stateFlags |= kDisabledFlag | kGrayedFlag;
        }
        setStateFlags(pItem, stateFlags);
    }
}

void TTownPropsBuildingsPage::_retrieveBuildingStates(Tree::Item* pParent)
{
    for (Tree::Item* pItem = _m_buildingTree.firstChild(pParent); pItem != nullptr;
         pItem = _m_buildingTree.nextSibling(pItem)) {
        u32 building = buildingOf(pItem);
        u32 stateFlags = stateFlagsOf(pItem);
        _m_buildingStates[building].setBBuilt((stateFlags & kBuiltFlag) != 0);
        _m_buildingStates[building].setBDisabled((stateFlags & kDisabledFlag) != 0);
        _retrieveBuildingStates(pItem);
    }
}

// Gray an item and its subtree, stopping at items that are disabled
// themselves; _enableTree takes the gray off the same way.
void TTownPropsBuildingsPage::_disableTree(Tree::Item* pItem)
{
    u32 stateFlags = stateFlagsOf(pItem);
    if (stateFlags & kDisabledFlag)
        return;
    setStateFlags(pItem, stateFlags | kGrayedFlag);
    for (Tree::Item* pChild = _m_buildingTree.firstChild(pItem); pChild != nullptr;
         pChild = _m_buildingTree.nextSibling(pChild))
        _disableTree(pChild);
}

void TTownPropsBuildingsPage::_enableTree(Tree::Item* pItem)
{
    u32 stateFlags = stateFlagsOf(pItem);
    if (stateFlags & kDisabledFlag)
        return;
    setStateFlags(pItem, stateFlags & ~kGrayedFlag);
    for (Tree::Item* pChild = _m_buildingTree.firstChild(pItem); pChild != nullptr;
         pChild = _m_buildingTree.nextSibling(pChild))
        _enableTree(pChild);
}

// Build an item and every unbuilt item above it.
void TTownPropsBuildingsPage::_buildItem(Tree::Item* pItem)
{
    if (pItem->parent != nullptr && !(stateFlagsOf(pItem->parent) & kBuiltFlag))
        _buildItem(pItem->parent);
    setStateFlags(pItem, stateFlagsOf(pItem) | kBuiltFlag);
    pItem->bold = true;
}

// Enable and build every item under pParent.
void TTownPropsBuildingsPage::_buildAll(Tree::Item* pParent)
{
    for (Tree::Item* pItem = _m_buildingTree.firstChild(pParent); pItem != nullptr;
         pItem = _m_buildingTree.nextSibling(pItem)) {
        u32 stateFlags = stateFlagsOf(pItem);
        if (stateFlags & kDisabledFlag) {
            setStateFlags(pItem, stateFlags & ~kDisabledFlag);
            _enableTree(pItem);
        }
        if (!(stateFlags & kBuiltFlag))
            _buildItem(pItem);
        _buildAll(pItem);
    }
}

// Demolish an item and every built item under it.
void TTownPropsBuildingsPage::_demolishItem(Tree::Item* pItem)
{
    for (Tree::Item* pChild = _m_buildingTree.firstChild(pItem); pChild != nullptr;
         pChild = _m_buildingTree.nextSibling(pChild)) {
        if (stateFlagsOf(pChild) & kBuiltFlag)
            _demolishItem(pChild);
    }
    setStateFlags(pItem, stateFlagsOf(pItem) & ~kBuiltFlag);
    pItem->bold = false;
}

void TTownPropsBuildingsPage::_demolishAll(Tree::Item* pParent)
{
    for (Tree::Item* pItem = _m_buildingTree.firstChild(pParent); pItem != nullptr;
         pItem = _m_buildingTree.nextSibling(pItem)) {
        if (stateFlagsOf(pItem) & kBuiltFlag)
            _demolishItem(pItem);
    }
}

// Show the selected building's flags in the built and enabled checks; only
// a building that is neither disabled nor grayed can be built.
void TTownPropsBuildingsPage::_setCheckStates(u32 stateFlags)
{
    bool bBuilt = (stateFlags & kBuiltFlag) != 0;
    bool bDisabled = (stateFlags & kDisabledFlag) != 0;
    bool bGrayed = (stateFlags & kGrayedFlag) != 0;
    assert(!bBuilt || (!bDisabled && !bGrayed));
    _m_builtCheck.setCheck(bBuilt);
    _m_builtCheck.enable(!bDisabled && !bGrayed);
    _m_enabledCheck.setCheck(!bDisabled);
}

const TTown* TTownPropsBuildingsPage::_getOldTown() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TTown*>(layer.getPObject(_m_objectID));
}

TTown* TTownPropsBuildingsPage::_getNewTown()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TTown*>(pLayer->getPObject(_m_objectID));
}

// Build the tree; a customized town shows its building states in it, an
// uncustomized one only its fort check, with the tree and its controls
// disabled.
void TTownPropsBuildingsPage::onInit()
{
    control(IDC_CUSTOMIZE_CHECK).setText(kCustomizeCheckStr);
    control(IDC_HAS_FORT_CHECK).setText(STownPropsBuildingsPageText::kHasFortCheckStr);
    control(IDC_BUILDING_TREE_STATIC).setText(STownPropsBuildingsPageText::kBuildingTreeStaticStr);
    control(IDC_ENABLED_CHECK).setText(STownPropsBuildingsPageText::kEnabledCheckStr);
    control(IDC_BUILT_CHECK).setText(STownPropsBuildingsPageText::kBuiltCheckStr);
    control(IDC_BUILD_ALL_BUTTON).setText(STownPropsBuildingsPageText::kBuildAllButtonStr);
    control(IDC_DEMOLISH_ALL_BUTTON).setText(STownPropsBuildingsPageText::kDemolishAllButtonStr);
    _m_bModified = false;
    const TTown* pNewTown = _getNewTown();
    _m_bCustomBuildings = pNewTown->getBCustomBuildings();
    _m_buildingStates = pNewTown->getBuildingStates();
    Page::onInit();
    _createTree();
    if (_m_bCustomBuildings) {
        _m_customizeCheck.setCheck(1);
        _m_hasFortCheck.enable(false);
        _showBuildingStates(nullptr);
        _m_buildingTree.select(_m_buildingTree.firstChild(nullptr));
    } else {
        _m_customizeCheck.setCheck(0);
        _m_hasFortCheck.setCheck(_m_buildingStates[eBuildingFort].getBBuilt());
        _m_treeStatic.enable(false);
        _m_buildingTree.enable(false);
        _m_builtCheck.enable(false);
        _m_enabledCheck.enable(false);
        _m_buildAllButton.enable(false);
        _m_demolishAllButton.enable(false);
    }
}

// Store whether the buildings are customized and the building states, read
// back from the tree for a customized town.
void TTownPropsBuildingsPage::onOK()
{
    Page::onOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setBCustomBuildings(_m_customizeCheck.check() != 0);
    if (pNewTown->getBCustomBuildings()) {
        _m_buildingStates = TArray<TTown::TBuildingState, kNumBuildings>();
        _retrieveBuildingStates(nullptr);
    }
    pNewTown->setBuildingStates(_m_buildingStates);
    _m_bModified = _m_bModified || _m_pOldTown->getBCustomBuildings() != pNewTown->getBCustomBuildings()
                   || !(pNewTown->getBuildingStates() == _m_pOldTown->getBuildingStates());
}

void TTownPropsBuildingsPage::OnBuiltCheck()
{
    Tree::Item* pItem = _m_buildingTree.selected();
    if (_m_builtCheck.check())
        _buildItem(pItem);
    else
        _demolishItem(pItem);
}

// Disabling a building demolishes it and grays its subtree. Enabling it
// takes the gray off again unless it hangs under a grayed building.
void TTownPropsBuildingsPage::OnEnabledCheck()
{
    Tree::Item* pItem = _m_buildingTree.selected();
    u32 stateFlags = stateFlagsOf(pItem);
    if (!_m_enabledCheck.check()) {
        if (stateFlags & kBuiltFlag) {
            _demolishItem(pItem);
            _m_builtCheck.setCheck(0);
        }
        _m_builtCheck.enable(false);
        _disableTree(pItem);
        setStateFlags(pItem, stateFlagsOf(pItem) | kDisabledFlag);
    } else {
        setStateFlags(pItem, stateFlags & ~kDisabledFlag);
        if (pItem->parent == nullptr || !(stateFlagsOf(pItem->parent) & kGrayedFlag)) {
            _enableTree(pItem);
            _m_builtCheck.enable();
        }
    }
}

void TTownPropsBuildingsPage::OnSelChangedBuildingTree()
{
    const Tree::Item* pItem = _m_buildingTree.selected();
    if (pItem != nullptr) {
        _setCheckStates(stateFlagsOf(pItem));
        _m_descriptionStatic.setText(
            _getNewTown()->getTownTypeTraits().m_akBuildingTraits[buildingOf(pItem)].m_pDescription);
    } else {
        _setCheckStates(0);
        _m_descriptionStatic.setText("");
    }
}

// Customizing shows the building states in the tree and enables it.
// Uncustomizing reads the tree back, demolishes everything that needs the
// fort, resets the tree and shows only the fort check.
void TTownPropsBuildingsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.check()) {
        _m_hasFortCheck.setCheck(0);
        _m_hasFortCheck.enable(false);
        _m_treeStatic.enable();
        _m_buildingTree.enable();
        _m_builtCheck.enable();
        _m_enabledCheck.enable();
        _m_buildAllButton.enable();
        _m_demolishAllButton.enable();
        _showBuildingStates(nullptr);
        _m_buildingTree.select(_m_buildingTree.firstChild(nullptr));
    } else {
        _m_buildingStates = TArray<TTown::TBuildingState, kNumBuildings>();
        _retrieveBuildingStates(nullptr);
        demolishDependentBuildings(_getNewTown()->getTownTypeTraits().m_akBuildingTraits, eBuildingFort,
                                   &_m_buildingStates);
        _m_buildingTree.select(nullptr);
        _resetTree();
        _m_treeStatic.enable(false);
        _m_buildingTree.enable(false);
        _m_builtCheck.setCheck(0);
        _m_builtCheck.enable(false);
        _m_enabledCheck.setCheck(0);
        _m_enabledCheck.enable(false);
        _m_buildAllButton.enable(false);
        _m_demolishAllButton.enable(false);
        _m_hasFortCheck.enable();
        _m_hasFortCheck.setCheck(_m_buildingStates[eBuildingFort].getBBuilt());
    }
}

// A fort that is built is enabled too.
void TTownPropsBuildingsPage::OnHasFortCheck()
{
    _m_buildingStates[eBuildingFort].setBBuilt(_m_hasFortCheck.check() != 0);
    if (_m_buildingStates[eBuildingFort].getBBuilt())
        _m_buildingStates[eBuildingFort].setBDisabled(false);
}

// Build everything, then select the item again to refresh the checks.
void TTownPropsBuildingsPage::OnBuildAllButton()
{
    _buildAll(nullptr);
    Tree::Item* pItem = _m_buildingTree.selected();
    _m_buildingTree.select(nullptr);
    _m_buildingTree.select(pItem);
}

void TTownPropsBuildingsPage::OnDemolishAllButton()
{
    _demolishAll(nullptr);
    Tree::Item* pItem = _m_buildingTree.selected();
    _m_buildingTree.select(nullptr);
    _m_buildingTree.select(pItem);
}
