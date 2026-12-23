// ArtifactsDlg.h - the artifacts list of the hero and hero prototype
// artifacts pages: a modeless child dialog over the page's frame listing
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
#include "Editor/Array.h"
#include "Editor/Hero.h"
#include "Editor/resource.h"

class TArtifactsDlg : public CDialog {
public:
    // The location a backpack artifact lists.
    enum {
        s_kBackpackSlot = kNumArtifactSlots,
        s_kMaxBackpackSize = THeroPrototype::s_kMaxBackpackSize,
        s_kNumSlotClasses = kNumArtifactSlotClasses
    };

    typedef std::bitset<kNumArtifactSlots> TSlots;
    typedef TArray<i32, s_kNumSlotClasses> TSlotClassCounts;

    TArtifactsDlg(CWnd* pParent, EGameVersion mapVersion);

    void setArtifacts(const THeroPrototype::TArtifactContainer& artifacts);
    const THeroPrototype::TArtifactContainer& getArtifacts() const { return _m_artifacts; }

    enum { IDD = IDD_ARTIFACTS };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnAddButton();
    afx_msg void OnEditButton();
    afx_msg void OnRemoveButton();
    afx_msg void OnRemoveAllButton();
    afx_msg void OnItemChangedList(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnColumnClickList(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnDblclkList(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnKeydownList(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnHasSpellbookCheck();
    afx_msg void OnEnable(BOOL bEnable);
    DECLARE_MESSAGE_MAP()

private:
    // One list row, as its item data packs it (low word the artifact, high
    // word its slot). The sort callback decodes its two LPARAMs in place.
    struct TItem {
        TArtifact m_artifact;
        TArtifactSlot m_slot;
    };

    TItem _getItem(i32 index) const
    {
        DWORD data = _m_list.GetItemData(index);
        TItem item;
        item.m_artifact = TArtifact(LOWORD(data));
        item.m_slot = TArtifactSlot(HIWORD(data));
        return item;
    }
    void _enableControls();
    void _disableControls();
    i32 _insertItem(i32 index, TArtifact artifact, TArtifactSlot slot);
    void _removeItem(i32 index);
    void _updateUnusedSlots();

    CButton _m_hasSpellbookCheck;
    CListCtrl _m_list;
    CButton _m_removeAllButton;
    CButton _m_removeButton;
    CButton _m_editButton;
    CButton _m_addButton;
    EGameVersion _m_mapVersion;
    THeroPrototype::TArtifactContainer _m_artifacts;
    TSlots _m_unusedSlots;
    TSlotClassCounts _m_slotClassCounts;
};

#endif
