// ArtifactsDlg.cpp - the artifacts list of the hero and hero prototype
// artifacts pages. Each item's data packs the artifact into the low word
// and its location into the high word: a slot, or the backpack. Placing a
// combination artifact counts, per slot class, the slots its other
// components need; the artifact editor keeps them free.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <algorithm>
#include <functional>

#include "artifact.h"
#include "Editor/BitsetIterator.h"
#include "exceptions.h"
#include "Editor/ArtifactsDlg.h"
#include "Editor/EditArtifactDlg.h"
#include "Editor/MapEditorText.h"

namespace {
// Lends a CString buffer to the list and releases it when the operation
// finishes.
class TStringBuffer {
public:
    TStringBuffer(CString& string, i32 minLength) : _m_string(string), _m_pBuffer(string.GetBuffer(minLength)) {}
    ~TStringBuffer() { _m_string.ReleaseBuffer(); }

    operator LPTSTR() const { return _m_pBuffer; }

private:
    CString& _m_string;
    LPTSTR _m_pBuffer;
};

// The slots the list shows: the worn ones but the catapult and the
// spellbook, which the check stands for.
const TArtifactSlot akListedSlots[] = {
    eArtifactSlotHead,      eArtifactSlotShoulders,  eArtifactSlotNeck,        eArtifactSlotRightHand,
    eArtifactSlotLeftHand,  eArtifactSlotTorso,      eArtifactSlotRightRing,   eArtifactSlotLeftRing,
    eArtifactSlotFeet,      eArtifactSlotMisc1,      eArtifactSlotMisc2,       eArtifactSlotMisc3,
    eArtifactSlotMisc4,     eArtifactSlotMisc5,     eArtifactSlotWarMachine1, eArtifactSlotWarMachine2,
    eArtifactSlotWarMachine3
};

class TListedSlots : public TArtifactsDlg::TSlots {
public:
    TListedSlots();
    ~TListedSlots() {}
};

TListedSlots::TListedSlots()
{
    for (const TArtifactSlot* pSlot = akListedSlots; pSlot < akListedSlots + sizeof(akListedSlots) / sizeof(akListedSlots[0]); ++pSlot)
        set(*pSlot);
}

const char* getLocationName(TArtifactSlot slot)
{
    return slot < TArtifactsDlg::s_kBackpackSlot ? akArtifactSlotTraits[slot].m_name : kBackpackStr;
}

// Sorts by the clicked column, then by the other one.
int CALLBACK compareItems(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort)
{
    TArtifact artifact1 = TArtifact(LOWORD(lParam1));
    TArtifactSlot slot1 = TArtifactSlot(HIWORD(lParam1));
    TArtifact artifact2 = TArtifact(LOWORD(lParam2));
    TArtifactSlot slot2 = TArtifactSlot(HIWORD(lParam2));
    const char* name1 = akArtifactTraits[artifact1].m_name;
    const char* name2 = akArtifactTraits[artifact2].m_name;
    const char* location1 = getLocationName(slot1);
    const char* location2 = getLocationName(slot2);
    i32 result;
    if (lParamSort == 0) {
        result = lstrcmpi(name1, name2);
        if (result == 0)
            result = lstrcmpi(location1, location2);
    } else {
        result = lstrcmpi(location1, location2);
        if (result == 0)
            result = lstrcmpi(name1, name2);
    }
    return result;
}

inline const TArtifactsDlg::TSlots& getListedSlots();
}

TArtifactsDlg::TArtifactsDlg(CWnd* pParent, EGameVersion mapVersion)
    : CDialog(TArtifactsDlg::IDD, pParent),
      _m_mapVersion(mapVersion),
      _m_slotClassCounts(0)
{
    if (!Create(TArtifactsDlg::IDD, pParent))
        throw TRuntimeError();
}

void TArtifactsDlg::setArtifacts(const THeroPrototype::TArtifactContainer& artifacts)
{
    OnRemoveAllButton();
    i32 numSlots = _m_mapVersion >= GAME_VERSION_SOD ? kNumArtifactSlots : kNumRoEArtifactSlots;
    for (i32 slot = 0; slot < numSlots; slot++) {
        if (getListedSlots()[slot]) {
            TArtifact artifact = artifacts.getSlot(TArtifactSlot(slot));
            if (artifact != eArtifactNone)
                _insertItem(_m_list.GetItemCount(), artifact, TArtifactSlot(slot));
        }
    }
    for (std::multiset<TArtifact>::const_iterator pArtifact = artifacts.getBackpack().begin();
         pArtifact != artifacts.getBackpack().end(); ++pArtifact) {
        TArtifact artifact = *pArtifact;
        _insertItem(_m_list.GetItemCount(), artifact, TArtifactSlot(s_kBackpackSlot));
    }
    if (IsWindowEnabled() && _m_unusedSlots.none() && _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize)
        _m_addButton.EnableWindow(FALSE);
    if (_m_list.GetItemCount() > 0) {
        _m_list.SortItems(compareItems, 0);
        if (IsWindowEnabled())
            _m_removeAllButton.EnableWindow(TRUE);
    }
    _m_artifacts.setSlot(eArtifactSlotSpellbook, artifacts.getSlot(eArtifactSlotSpellbook));
    _m_hasSpellbookCheck.SetCheck(_m_artifacts.getSlot(eArtifactSlotSpellbook) == eArtifactSpellbook);
}

namespace {
inline const TArtifactsDlg::TSlots& getListedSlots()
{
    // The atexit argument is the shared bare-ret body.
    static const TListedSlots slots;
    return slots;
}
}

void TArtifactsDlg::_enableControls()
{
    _m_hasSpellbookCheck.EnableWindow(TRUE);
    if (_m_unusedSlots.any() || _m_artifacts.getBackpack().size() < s_kMaxBackpackSize)
        _m_addButton.EnableWindow(TRUE);
    if (_m_list.GetItemCount() > 0)
        _m_removeAllButton.EnableWindow(TRUE);
    _m_list.EnableWindow(TRUE);
}

void TArtifactsDlg::_disableControls()
{
    _m_list.EnableWindow(FALSE);
    _m_hasSpellbookCheck.EnableWindow(FALSE);
    _m_addButton.EnableWindow(FALSE);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(FALSE);
    i32 index = _m_list.GetNextItem(-1, LVNI_SELECTED);
    if (index != -1)
        _m_list.SetItemState(index, 0, LVIS_SELECTED);
}

// Keep the requested list position separate from InsertItem's result.
i32 TArtifactsDlg::_insertItem(i32 index, TArtifact artifact, TArtifactSlot slot)
{
    CString text;
    LVITEM item;
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = index;
    item.iSubItem = 0;
    item.lParam = MAKELONG(artifact, slot);
    text = akArtifactTraits[artifact].m_name;
    i32 insertedIndex;
    {
        TStringBuffer buffer(text, 0);
        item.pszText = buffer;
        insertedIndex = _m_list.InsertItem(&item);
        if (insertedIndex == -1)
            return -1;
    }
    try {
        item.mask = LVIF_TEXT;
        item.iItem = insertedIndex;
        item.iSubItem = 1;
        text = getLocationName(slot);
        {
            TStringBuffer buffer(text, 0);
            item.pszText = buffer;
            if (!_m_list.SetItem(&item)) {
                _m_list.DeleteItem(insertedIndex);
                return -1;
            }
        }
        if (slot >= s_kBackpackSlot)
            _m_artifacts.getPBackpack()->insert(artifact);
        else {
            _m_artifacts.setSlot(slot, artifact);
            try {
                i32 combination = artifactCombination(artifact);
                if (combination != NO_ARTIFACT_COMBINATION) {
                    const std::bitset<kNumArtifacts>& components = combinationComponents(combination);
                    TConstBitsetIterator<kNumArtifacts> current(components, 0);
                    for (;;) {
                        current = std::find_if(
                            current, TConstBitsetIterator<kNumArtifacts>(components, kNumArtifacts),
                            std::bind2nd(std::not_equal_to<bool>(), false));
                        if (!(current != TConstBitsetIterator<kNumArtifacts>(components, kNumArtifacts)))
                            break;
                        ++_m_slotClassCounts[akArtifactTraits[current.position()].m_allowableSlotMask];
                        ++current;
                    }
                    --_m_slotClassCounts[akArtifactTraits[artifact].m_allowableSlotMask];
                }
                _updateUnusedSlots();
            } catch (...) {
                _m_artifacts.setSlot(slot, eArtifactNone);
                throw;
            }
        }
    } catch (...) {
        _m_list.DeleteItem(insertedIndex);
        throw;
    }
    return insertedIndex;
}

// The row comes back as one item (_getItem); the artifact has its own
// addressable home for find().
void TArtifactsDlg::_removeItem(i32 index)
{
    TItem item = _getItem(index);
    TArtifact artifact = item.m_artifact;
    TArtifactSlot slot = item.m_slot;
    _m_list.DeleteItem(index);
    if (slot >= s_kBackpackSlot)
        _m_artifacts.getPBackpack()->erase(_m_artifacts.getPBackpack()->find(artifact));
    else {
        i32 combination = artifactCombination(artifact);
        if (combination != NO_ARTIFACT_COMBINATION) {
            ++_m_slotClassCounts[akArtifactTraits[artifact].m_allowableSlotMask];
            const std::bitset<kNumArtifacts>& components = combinationComponents(combination);
            TConstBitsetIterator<kNumArtifacts> current(components, 0);
            for (;;) {
                current = std::find_if(
                    current, TConstBitsetIterator<kNumArtifacts>(components, kNumArtifacts),
                    std::bind2nd(std::not_equal_to<bool>(), false));
                if (!(current != TConstBitsetIterator<kNumArtifacts>(components, kNumArtifacts)))
                    break;
                --_m_slotClassCounts[akArtifactTraits[current.position()].m_allowableSlotMask];
                ++current;
            }
        }
        _m_artifacts.setSlot(slot, eArtifactNone);
        _updateUnusedSlots();
    }
}

// A slot is unused when no artifact takes it and the worn combination
// artifacts' other components do not need every remaining slot of its
// class.
void TArtifactsDlg::_updateUnusedSlots()
{
    _m_unusedSlots = getListedSlots();
    i32 i;
    for (i = 0; i < kNumArtifactSlots; i++) {
        if (_m_artifacts.getSlot(TArtifactSlot(i)) != eArtifactNone)
            _m_unusedSlots.set(i, false);
    }
    for (i = 0; i < s_kNumSlotClasses; i++) {
        if (_m_slotClassCounts[i] != 0) {
            TSlots classSlots = aArtifactSlotMasks[i];
            u32 numClassSlots = classSlots.count();
            u32 numNeeded = _m_slotClassCounts[i];
            TSlots usedSlots = ~_m_unusedSlots & classSlots;
            if (usedSlots.count() + numNeeded == numClassSlots)
                _m_unusedSlots &= ~classSlots;
        }
    }
}

void TArtifactsDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_HAS_SPELLBOOK_CHECK, _m_hasSpellbookCheck);
    DDX_Control(pDX, IDC_ARTIFACTS_LIST, _m_list);
    DDX_Control(pDX, IDC_ARTIFACTS_REMOVE_ALL_BUTTON, _m_removeAllButton);
    DDX_Control(pDX, IDC_ARTIFACTS_REMOVE_BUTTON, _m_removeButton);
    DDX_Control(pDX, IDC_ARTIFACTS_EDIT_BUTTON, _m_editButton);
    DDX_Control(pDX, IDC_ARTIFACTS_ADD_BUTTON, _m_addButton);
}

BEGIN_MESSAGE_MAP(TArtifactsDlg, CDialog)
    ON_BN_CLICKED(IDC_ARTIFACTS_ADD_BUTTON, OnAddButton)
    ON_BN_CLICKED(IDC_ARTIFACTS_EDIT_BUTTON, OnEditButton)
    ON_BN_CLICKED(IDC_ARTIFACTS_REMOVE_BUTTON, OnRemoveButton)
    ON_BN_CLICKED(IDC_ARTIFACTS_REMOVE_ALL_BUTTON, OnRemoveAllButton)
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_ARTIFACTS_LIST, OnItemChangedList)
    ON_NOTIFY(LVN_COLUMNCLICK, IDC_ARTIFACTS_LIST, OnColumnClickList)
    ON_NOTIFY(NM_DBLCLK, IDC_ARTIFACTS_LIST, OnDblclkList)
    ON_NOTIFY(LVN_KEYDOWN, IDC_ARTIFACTS_LIST, OnKeydownList)
    ON_BN_CLICKED(IDC_HAS_SPELLBOOK_CHECK, OnHasSpellbookCheck)
    ON_WM_ENABLE()
END_MESSAGE_MAP()

BOOL TArtifactsDlg::OnInitDialog()
{
    GetDlgItem(IDC_HAS_SPELLBOOK_CHECK)->SetWindowText(SHeroPropsArtifactsPageText::kHasSpellbookCheckStr);
    GetDlgItem(IDC_ARTIFACTS_STATIC)->SetWindowText(SHeroPropsArtifactsPageText::kArtifactsStaticStr);
    GetDlgItem(IDC_ARTIFACTS_ADD_BUTTON)->SetWindowText(SHeroPropsArtifactsPageText::kAddButtonStr);
    GetDlgItem(IDC_ARTIFACTS_EDIT_BUTTON)->SetWindowText(SHeroPropsArtifactsPageText::kEditButtonStr);
    GetDlgItem(IDC_ARTIFACTS_REMOVE_BUTTON)->SetWindowText(SHeroPropsArtifactsPageText::kRemoveButtonStr);
    GetDlgItem(IDC_ARTIFACTS_REMOVE_ALL_BUTTON)->SetWindowText(SHeroPropsArtifactsPageText::kRemoveAllButtonStr);
    _m_artifacts = THeroPrototype::TArtifactContainer();
    _m_unusedSlots = getListedSlots();
    std::fill(_m_slotClassCounts.begin(), _m_slotClassCounts.end(), 0);
    CDialog::OnInitDialog();
    _m_list.ModifyStyle(0, LVS_SINGLESEL);
    CRect rect;
    _m_list.GetClientRect(&rect);
    i32 width = rect.Width() - GetSystemMetrics(SM_CXVSCROLL);
    i32 nameWidth = 2 * width / 3;
    _m_list.InsertColumn(0, SHeroPropsArtifactsPageText::kNameColumnStr, LVCFMT_LEFT, nameWidth, 0);
    _m_list.InsertColumn(1, SHeroPropsArtifactsPageText::kLocationColumnStr, LVCFMT_LEFT, width - nameWidth, 1);
    _m_editButton.EnableWindow(FALSE);
    _m_removeButton.EnableWindow(FALSE);
    _m_removeAllButton.EnableWindow(FALSE);
    return TRUE;
}

void TArtifactsDlg::OnEnable(BOOL bEnable)
{
    if (bEnable)
        _enableControls();
    else
        _disableControls();
}

void TArtifactsDlg::OnAddButton()
{
    TEditArtifactDlg dlg(this, _m_unusedSlots, _m_slotClassCounts,
                         _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize, _m_mapVersion);
    if (dlg.DoModal() == IDOK) {
        TArtifact artifact = dlg.getArtifact();
        TArtifactSlot slot = dlg.getSlot();
        if (_insertItem(_m_list.GetItemCount(), artifact, slot) != -1) {
            if (_m_unusedSlots.none() && _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize)
                _m_addButton.EnableWindow(FALSE);
            _m_removeAllButton.EnableWindow(TRUE);
        }
    }
}

// The edited row is the same item: its slot is read from the aggregate
// beside the unwritten artifact word, below the two replacement values.
void TArtifactsDlg::OnEditButton()
{
    i32 index = _m_list.GetNextItem(-1, LVNI_SELECTED);
    TItem item = _getItem(index);
    TArtifact artifact = item.m_artifact;
    TArtifactSlot slot = item.m_slot;
    TArtifact newArtifact = artifact;
    TArtifactSlot newSlot = slot;
    _removeItem(index);
    TEditArtifactDlg dlg(this, _m_unusedSlots, _m_slotClassCounts,
                         _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize, _m_mapVersion, artifact, slot);
    if (dlg.DoModal() == IDOK) {
        newArtifact = dlg.getArtifact();
        newSlot = dlg.getSlot();
    }
    if (_insertItem(index, newArtifact, newSlot) != -1)
        _m_list.SetItemState(index, LVIS_SELECTED, LVIS_SELECTED);
}

void TArtifactsDlg::OnRemoveButton()
{
    i32 index = _m_list.GetNextItem(-1, LVNI_SELECTED);
    _removeItem(index);
    if (_m_unusedSlots.any() || _m_artifacts.getBackpack().size() < s_kMaxBackpackSize)
        _m_addButton.EnableWindow(TRUE);
    i32 count = _m_list.GetItemCount();
    if (count > 0) {
        if (index >= count - 1)
            index = count - 1;
        _m_list.SetItemState(index, LVIS_SELECTED, LVIS_SELECTED);
    } else
        _m_removeAllButton.EnableWindow(FALSE);
}

void TArtifactsDlg::OnRemoveAllButton()
{
    for (i32 count = _m_list.GetItemCount(); count > 0; count--)
        _removeItem(0);
    if (IsWindowEnabled()) {
        _m_addButton.EnableWindow(TRUE);
        _m_removeAllButton.EnableWindow(FALSE);
    }
}

void TArtifactsDlg::OnItemChangedList(NMHDR* pNMHDR, LRESULT* pResult)
{
    NM_LISTVIEW* pNMListView = (NM_LISTVIEW*)pNMHDR;
    if (pNMListView->iItem != -1 && pNMListView->iSubItem == 0 && (pNMListView->uChanged & LVIF_STATE)) {
        bool bWasSelected = (pNMListView->uOldState & LVIS_SELECTED) != 0;
        bool bSelected = (pNMListView->uNewState & LVIS_SELECTED) != 0;
        if (bSelected && !bWasSelected) {
            if (IsWindowEnabled()) {
                _m_editButton.EnableWindow(TRUE);
                _m_removeButton.EnableWindow(TRUE);
            } else
                _m_list.SetItemState(pNMListView->iItem, 0, LVIS_SELECTED);
        } else if (!bSelected && bWasSelected) {
            _m_editButton.EnableWindow(FALSE);
            _m_removeButton.EnableWindow(FALSE);
        }
    }
    *pResult = 0;
}

void TArtifactsDlg::OnColumnClickList(NMHDR* pNMHDR, LRESULT* pResult)
{
    NM_LISTVIEW* pNMListView = (NM_LISTVIEW*)pNMHDR;
    _m_list.SortItems(compareItems, pNMListView->iSubItem);
    *pResult = 0;
}

void TArtifactsDlg::OnDblclkList(NMHDR* pNMHDR, LRESULT* pResult)
{
    if (IsWindowEnabled()) {
        i32 index = _m_list.GetNextItem(-1, LVNI_SELECTED);
        if (index != -1) {
            CRect rect;
            if (_m_list.GetItemRect(index, &rect, LVIR_BOUNDS)) {
                CPoint point;
                GetCursorPos(&point);
                _m_list.ScreenToClient(&point);
                if (rect.PtInRect(point))
                    OnEditButton();
            }
        }
    }
    *pResult = 0;
}

void TArtifactsDlg::OnKeydownList(NMHDR* pNMHDR, LRESULT* pResult)
{
    LV_KEYDOWN* pLVKeyDow = (LV_KEYDOWN*)pNMHDR;
    if (IsWindowEnabled() && pLVKeyDow->wVKey == VK_DELETE && _m_list.GetNextItem(-1, LVNI_SELECTED) != -1)
        OnRemoveButton();
    *pResult = 0;
}

void TArtifactsDlg::OnHasSpellbookCheck()
{
    _m_artifacts.setSlot(eArtifactSlotSpellbook, _m_hasSpellbookCheck.GetCheck() ? eArtifactSpellbook : eArtifactNone);
}
