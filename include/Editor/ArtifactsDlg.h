// The artifacts list of the hero and hero prototype
// artifacts pages: a panel in the place of the page's frame listing
// the worn and carried artifacts by name and location, with the spellbook
// check and the add, edit, remove and remove-all buttons. It keeps the
// slots no artifact takes and, per slot class, the slots the worn
// combination artifacts' other components need, which the artifact editor
// checks.
#ifndef HOMM3_EDITOR_ARTIFACTSDLG_H
#define HOMM3_EDITOR_ARTIFACTSDLG_H

#include <bitset>

#include "fixed_ints.h"
#include "artifact.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/Array.h"
#include "Editor/Hero.h"
#include "Editor/resource.h"

class TArtifactsDlg : public dialogs::Dialog {
public:
    // The location a backpack artifact lists.
    enum {
        s_kBackpackSlot = kNumArtifactSlots,
        s_kMaxBackpackSize = THeroPrototype::s_kMaxBackpackSize,
        s_kNumSlotClasses = kNumArtifactSlotClasses
    };

    typedef std::bitset<kNumArtifactSlots> TSlots;
    typedef TArray<i32, s_kNumSlotClasses> TSlotClassCounts;

    // Makes itself a panel of the parent.
    TArtifactsDlg(dialogs::Dialog& parent, EGameVersion mapVersion);

    void setArtifacts(const THeroPrototype::TArtifactContainer& artifacts);
    const THeroPrototype::TArtifactContainer& getArtifacts() const { return _m_artifacts; }

    enum { IDD = IDD_ARTIFACTS };

protected:
    void onInit() override;
    void onEnable(bool bEnable) override;
    void OnAddButton();
    void OnEditButton();
    void OnRemoveButton();
    void OnRemoveAllButton();
    void OnItemChangedList();
    void OnColumnClickList(i32 column);
    void OnDblclkList();
    bool OnKeydownList(dialogs::KeyPress press);
    void OnHasSpellbookCheck();

private:
    // One list row, as its item data packs it: the low word the artifact,
    // the high word its slot.
    struct TItem {
        TArtifact m_artifact;
        TArtifactSlot m_slot;
    };

    static TItem _unpackItem(intptr_t data);
    static bool _compareItems(intptr_t data1, intptr_t data2, i32 column);
    TItem _getItem(i32 index) const { return _unpackItem(_m_list.rowData(index)); }
    void _enableControls();
    void _disableControls();
    void _insertItem(i32 index, TArtifact artifact, TArtifactSlot slot);
    void _removeItem(i32 index);
    void _updateUnusedSlots();

    dialogs::Button& _m_hasSpellbookCheck = get<dialogs::Button>(IDC_HAS_SPELLBOOK_CHECK);
    dialogs::Table& _m_list = get<dialogs::Table>(IDC_ARTIFACTS_LIST);
    dialogs::Button& _m_removeAllButton = get<dialogs::Button>(IDC_ARTIFACTS_REMOVE_ALL_BUTTON);
    dialogs::Button& _m_removeButton = get<dialogs::Button>(IDC_ARTIFACTS_REMOVE_BUTTON);
    dialogs::Button& _m_editButton = get<dialogs::Button>(IDC_ARTIFACTS_EDIT_BUTTON);
    dialogs::Button& _m_addButton = get<dialogs::Button>(IDC_ARTIFACTS_ADD_BUTTON);
    EGameVersion _m_mapVersion;
    THeroPrototype::TArtifactContainer _m_artifacts;
    TSlots _m_unusedSlots;
    TSlotClassCounts _m_slotClassCounts;
};

#endif
