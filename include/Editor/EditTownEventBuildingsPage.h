// The buildings page of the town event sheet: a tree of the town type's
// buildings with a "build" check for the selected one. Each tree item's
// data packs the building (low word) and its build flag (high word); the
// buildings to build are bold.
#ifndef HOMM3_EDITOR_EDITTOWNEVENTBUILDINGSPAGE_H
#define HOMM3_EDITOR_EDITTOWNEVENTBUILDINGSPAGE_H

#include <bitset>

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"
#include "Editor/Town.h"

class TEditTownEventBuildingsPage : public dialogs::Page {
public:
    TEditTownEventBuildingsPage(const TTown::TTimedEvent& event, TTownType townType);

    const std::bitset<kNumBuildings>& getBuildMask() const { return _m_buildMask; }
    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_EDIT_TOWN_EVENT_BUILDINGS };
    dialogs::Button& _m_buildCheck = get<dialogs::Button>(IDC_BUILD_CHECK);
    dialogs::Tree& _m_buildingTree = get<dialogs::Tree>(IDC_BUILDING_TREE);

    void onInit() override;
    void onOK() override;

protected:
    void OnBuildCheck();
    void OnSelChangedBuildingTree();

private:
    void _createTree(TBuilding parentBuilding = eBuildingNone, dialogs::Tree::Item* pParent = nullptr);
    void _retrieveBuildMask(const dialogs::Tree::Item* pParent = nullptr);
    void _buildItem(dialogs::Tree::Item* pItem);
    void _demolishItem(dialogs::Tree::Item* pItem);

    const TTown::TTimedEvent& _m_event;
    TTownType _m_townType;
    bool _m_bModified;
    std::bitset<kNumBuildings> _m_buildMask;
};

#endif
