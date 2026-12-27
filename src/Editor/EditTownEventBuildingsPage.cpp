// The buildings page of the town event sheet. Building a building builds
// the buildings it hangs under; demolishing one demolishes those under it.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/BuildingTreeItem.h"
#include "Editor/EditTownEventBuildingsPage.h"
#include "Editor/MapEditorText.h"

using dialogs::Tree;

TEditTownEventBuildingsPage::TEditTownEventBuildingsPage(const TTown::TTimedEvent& event, TTownType townType)
    : Page(TEditTownEventBuildingsPage::IDD),
      _m_event(event),
      _m_townType(townType),
      _m_bModified(false)
{
    assert(townType >= 0 && townType <= kNumTownTypes);
    setText(kBuildingsPageCaptionStr);
    onClick(IDC_BUILD_CHECK, &TEditTownEventBuildingsPage::OnBuildCheck);
    onSelect(IDC_BUILDING_TREE, &TEditTownEventBuildingsPage::OnSelChangedBuildingTree);
}

// Add the town type's allowed buildings that hang under parentBuilding,
// each followed by those under it; a building to build is bold. A
// building hangs under the one it needs, for example:
//
//     Town Hall
//     +-- City Hall
//         +-- Capitol
//     Fort
//     +-- Citadel
//         +-- Castle
void TEditTownEventBuildingsPage::_createTree(TBuilding parentBuilding, Tree::Item* pParent)
{
    assert(parentBuilding >= eBuildingNone && parentBuilding < kNumBuildings);
    const TTown::TBuildingTraits (&akBuildingTraits)[kNumBuildings] =
        TTown::s_akTypeTraits[_m_townType].m_akBuildingTraits;
    for (i32 building = 0; building < kNumBuildings; building++) {
        if (!akBuildingTraits[building].isDisallowed() && akBuildingTraits[building].m_building == parentBuilding) {
            assert(parentBuilding != building);
            Tree::Item* pItem = _m_buildingTree.add(pParent, akBuildingTraits[building].m_pName);
            _createTree(TBuilding(building), pItem);
            pItem->bold = _m_buildMask[building];
            pItem->data = buildingItemData(building, _m_buildMask[building]);
        }
    }
}

// Read the build flags of the items under pParent, all levels down, into
// the build mask.
void TEditTownEventBuildingsPage::_retrieveBuildMask(const Tree::Item* pParent)
{
    for (const Tree::Item* pItem = _m_buildingTree.firstChild(pParent); pItem != nullptr;
         pItem = _m_buildingTree.nextSibling(pItem)) {
        _m_buildMask[buildingOf(pItem)] = stateFlagsOf(pItem) != 0;
        _retrieveBuildMask(pItem);
    }
}

// Build an item, and first the items above it that are not built.
void TEditTownEventBuildingsPage::_buildItem(Tree::Item* pItem)
{
    if (pItem->parent != nullptr && stateFlagsOf(pItem->parent) == 0)
        _buildItem(pItem->parent);
    pItem->data = buildingItemData(buildingOf(pItem), 1);
    pItem->bold = true;
}

// Demolish an item, and first the built items under it.
void TEditTownEventBuildingsPage::_demolishItem(Tree::Item* pItem)
{
    for (Tree::Item* pChild = _m_buildingTree.firstChild(pItem); pChild != nullptr;
         pChild = _m_buildingTree.nextSibling(pChild)) {
        if (stateFlagsOf(pChild) != 0)
            _demolishItem(pChild);
    }
    pItem->data = buildingItemData(buildingOf(pItem), 0);
    pItem->bold = false;
}

void TEditTownEventBuildingsPage::onInit()
{
    control(IDC_BUILDING_TREE_STATIC).setText(SEditTownEventBuildingsPageText::kBuildingTreeStaticStr);
    control(IDC_BUILD_CHECK).setText(SEditTownEventBuildingsPageText::kBuildCheckStr);
    _m_bModified = false;
    _m_buildMask = _m_event.getBuildMask();
    Page::onInit();
    _createTree();
    // Select the first top-level building.
    _m_buildingTree.select(_m_buildingTree.firstChild(nullptr));
}

void TEditTownEventBuildingsPage::onOK()
{
    Page::onOK();
    _retrieveBuildMask();
    _m_bModified = _m_bModified || _m_buildMask != _m_event.getBuildMask();
}

void TEditTownEventBuildingsPage::OnBuildCheck()
{
    Tree::Item* pItem = _m_buildingTree.selected();
    if (_m_buildCheck.check())
        _buildItem(pItem);
    else
        _demolishItem(pItem);
}

// The check shows the selected building's build flag.
void TEditTownEventBuildingsPage::OnSelChangedBuildingTree()
{
    _m_buildCheck.setCheck(stateFlagsOf(_m_buildingTree.selected()) != 0);
}
