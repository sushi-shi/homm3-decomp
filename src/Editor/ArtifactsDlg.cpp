// The artifacts list of the hero and hero prototype
// artifacts pages. Each item's data packs the artifact into the low word
// and its location into the high word: a slot, or the backpack. Placing a
// combination artifact counts, per slot class, the slots its other
// components need; the artifact editor keeps them free.
#include "Editor/common.h"

#include <algorithm>

#include "artifact.h"
#include "Dialogs/Desktop.h"
#include "Dialogs/Layout.h"
#include "Editor/ArtifactsDlg.h"
#include "Editor/EditArtifactDlg.h"
#include "Editor/MapEditorText.h"

namespace {
// The slots the list shows: the worn ones but the catapult and the
// spellbook, which the check stands for.
const TArtifactSlot akListedSlots[] = {
    eArtifactSlotHead,      eArtifactSlotShoulders,  eArtifactSlotNeck,        eArtifactSlotRightHand,
    eArtifactSlotLeftHand,  eArtifactSlotTorso,      eArtifactSlotRightRing,   eArtifactSlotLeftRing,
    eArtifactSlotFeet,      eArtifactSlotMisc1,      eArtifactSlotMisc2,       eArtifactSlotMisc3,
    eArtifactSlotMisc4,     eArtifactSlotMisc5,     eArtifactSlotWarMachine1, eArtifactSlotWarMachine2,
    eArtifactSlotWarMachine3
};

const TArtifactsDlg::TSlots& getListedSlots()
{
    static const TArtifactsDlg::TSlots listedSlots = [] {
        TArtifactsDlg::TSlots slots;
        for (TArtifactSlot slot : akListedSlots)
            slots.set(slot);
        return slots;
    }();
    return listedSlots;
}

const char* getLocationName(TArtifactSlot slot)
{
    return slot < TArtifactsDlg::s_kBackpackSlot ? akArtifactSlotTraits[slot].m_name : kBackpackStr;
}

// Whether a text comes before another without regard to case, or after it
// (1), or neither (0).
i32 compareTexts(const char* left, const char* right)
{
    const i32 codePage = dialogs::Desktop::current().codePage();
    return dialogs::comesBefore(left, right, codePage) ? -1 : dialogs::comesBefore(right, left, codePage) ? 1 : 0;
}
}

TArtifactsDlg::TItem TArtifactsDlg::_unpackItem(intptr_t data)
{
    TItem item;
    item.m_artifact = TArtifact(data & 0xffff);
    item.m_slot = TArtifactSlot(data >> 16);
    return item;
}

// Sorts by the clicked column, then by the other one.
bool TArtifactsDlg::_compareItems(intptr_t data1, intptr_t data2, i32 column)
{
    TItem item1 = _unpackItem(data1);
    TItem item2 = _unpackItem(data2);
    const char* name1 = akArtifactTraits[item1.m_artifact].m_name;
    const char* name2 = akArtifactTraits[item2.m_artifact].m_name;
    const char* location1 = getLocationName(item1.m_slot);
    const char* location2 = getLocationName(item2.m_slot);
    i32 result;
    if (column == 0) {
        result = compareTexts(name1, name2);
        if (result == 0)
            result = compareTexts(location1, location2);
    } else {
        result = compareTexts(location1, location2);
        if (result == 0)
            result = compareTexts(name1, name2);
    }
    return result < 0;
}

TArtifactsDlg::TArtifactsDlg(dialogs::Dialog& parent, EGameVersion mapVersion)
    : Dialog(TArtifactsDlg::IDD),
      _m_mapVersion(mapVersion),
      _m_slotClassCounts(0)
{
    onClick(IDC_ARTIFACTS_ADD_BUTTON, &TArtifactsDlg::OnAddButton);
    onClick(IDC_ARTIFACTS_EDIT_BUTTON, &TArtifactsDlg::OnEditButton);
    onClick(IDC_ARTIFACTS_REMOVE_BUTTON, &TArtifactsDlg::OnRemoveButton);
    onClick(IDC_ARTIFACTS_REMOVE_ALL_BUTTON, &TArtifactsDlg::OnRemoveAllButton);
    onSelect(IDC_ARTIFACTS_LIST, &TArtifactsDlg::OnItemChangedList);
    onColumnClick(IDC_ARTIFACTS_LIST, &TArtifactsDlg::OnColumnClickList);
    onDoubleClick(IDC_ARTIFACTS_LIST, &TArtifactsDlg::OnDblclkList);
    onKey(IDC_ARTIFACTS_LIST, &TArtifactsDlg::OnKeydownList);
    onClick(IDC_HAS_SPELLBOOK_CHECK, &TArtifactsDlg::OnHasSpellbookCheck);
    create(parent);
}

void TArtifactsDlg::setArtifacts(const THeroPrototype::TArtifactContainer& artifacts)
{
    OnRemoveAllButton();
    i32 numSlots = _m_mapVersion >= GAME_VERSION_SOD ? kNumArtifactSlots : kNumRoEArtifactSlots;
    for (i32 slot = 0; slot < numSlots; slot++) {
        if (getListedSlots()[slot]) {
            TArtifact artifact = artifacts.getSlot(TArtifactSlot(slot));
            if (artifact != eArtifactNone)
                _insertItem(_m_list.count(), artifact, TArtifactSlot(slot));
        }
    }
    for (std::multiset<TArtifact>::const_iterator pArtifact = artifacts.getBackpack().begin();
         pArtifact != artifacts.getBackpack().end(); ++pArtifact) {
        TArtifact artifact = *pArtifact;
        _insertItem(_m_list.count(), artifact, TArtifactSlot(s_kBackpackSlot));
    }
    if (isEnabled() && _m_unusedSlots.none() && _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize)
        _m_addButton.enable(false);
    if (_m_list.count() > 0) {
        OnColumnClickList(0);
        if (isEnabled())
            _m_removeAllButton.enable();
    }
    _m_artifacts.setSlot(eArtifactSlotSpellbook, artifacts.getSlot(eArtifactSlotSpellbook));
    _m_hasSpellbookCheck.setCheck(_m_artifacts.getSlot(eArtifactSlotSpellbook) == eArtifactSpellbook);
}

void TArtifactsDlg::_enableControls()
{
    _m_hasSpellbookCheck.enable();
    if (_m_unusedSlots.any() || _m_artifacts.getBackpack().size() < s_kMaxBackpackSize)
        _m_addButton.enable();
    if (_m_list.count() > 0)
        _m_removeAllButton.enable();
    _m_list.enable();
}

void TArtifactsDlg::_disableControls()
{
    _m_list.enable(false);
    _m_hasSpellbookCheck.enable(false);
    _m_addButton.enable(false);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(false);
    _m_list.select(-1);
}

// Puts an artifact into the list and into its place.
void TArtifactsDlg::_insertItem(i32 index, TArtifact artifact, TArtifactSlot slot)
{
    _m_list.insert(index, akArtifactTraits[artifact].m_name, artifact | slot << 16);
    _m_list.setCell(index, 1, getLocationName(slot));
    if (slot >= s_kBackpackSlot)
        _m_artifacts.getPBackpack()->insert(artifact);
    else {
        _m_artifacts.setSlot(slot, artifact);
        i32 combination = artifactCombination(artifact);
        if (combination != NO_ARTIFACT_COMBINATION) {
            const std::bitset<kNumArtifacts>& components = combinationComponents(combination);
            for (u32 component = 0; component < kNumArtifacts; component++) {
                if (components[component])
                    ++_m_slotClassCounts[akArtifactTraits[component].m_allowableSlotMask];
            }
            --_m_slotClassCounts[akArtifactTraits[artifact].m_allowableSlotMask];
        }
        _updateUnusedSlots();
    }
}

void TArtifactsDlg::_removeItem(i32 index)
{
    TItem item = _getItem(index);
    TArtifact artifact = item.m_artifact;
    TArtifactSlot slot = item.m_slot;
    _m_list.removeRow(index);
    if (slot >= s_kBackpackSlot)
        _m_artifacts.getPBackpack()->erase(_m_artifacts.getPBackpack()->find(artifact));
    else {
        i32 combination = artifactCombination(artifact);
        if (combination != NO_ARTIFACT_COMBINATION) {
            ++_m_slotClassCounts[akArtifactTraits[artifact].m_allowableSlotMask];
            const std::bitset<kNumArtifacts>& components = combinationComponents(combination);
            for (u32 component = 0; component < kNumArtifacts; component++) {
                if (components[component])
                    --_m_slotClassCounts[akArtifactTraits[component].m_allowableSlotMask];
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

void TArtifactsDlg::onInit()
{
    control(IDC_HAS_SPELLBOOK_CHECK).setText(SHeroPropsArtifactsPageText::kHasSpellbookCheckStr);
    control(IDC_ARTIFACTS_STATIC).setText(SHeroPropsArtifactsPageText::kArtifactsStaticStr);
    control(IDC_ARTIFACTS_ADD_BUTTON).setText(SHeroPropsArtifactsPageText::kAddButtonStr);
    control(IDC_ARTIFACTS_EDIT_BUTTON).setText(SHeroPropsArtifactsPageText::kEditButtonStr);
    control(IDC_ARTIFACTS_REMOVE_BUTTON).setText(SHeroPropsArtifactsPageText::kRemoveButtonStr);
    control(IDC_ARTIFACTS_REMOVE_ALL_BUTTON).setText(SHeroPropsArtifactsPageText::kRemoveAllButtonStr);
    _m_artifacts = THeroPrototype::TArtifactContainer();
    _m_unusedSlots = getListedSlots();
    std::fill(_m_slotClassCounts.begin(), _m_slotClassCounts.end(), 0);
    Dialog::onInit();
    i32 width = _m_list.innerWidth();
    i32 nameWidth = 2 * width / 3;
    _m_list.addColumn(SHeroPropsArtifactsPageText::kNameColumnStr, nameWidth);
    _m_list.addColumn(SHeroPropsArtifactsPageText::kLocationColumnStr, width - nameWidth);
    _m_editButton.enable(false);
    _m_removeButton.enable(false);
    _m_removeAllButton.enable(false);
}

void TArtifactsDlg::onEnable(bool bEnable)
{
    if (bEnable)
        _enableControls();
    else
        _disableControls();
}

void TArtifactsDlg::OnAddButton()
{
    TEditArtifactDlg dlg(_m_unusedSlots, _m_slotClassCounts, _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize,
                         _m_mapVersion);
    if (dlg.run() == IDOK) {
        _insertItem(_m_list.count(), dlg.getArtifact(), dlg.getSlot());
        if (_m_unusedSlots.none() && _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize)
            _m_addButton.enable(false);
        _m_removeAllButton.enable();
    }
}

// The artifact is out of the list while its editor is open, so that its own
// slot is free there.
void TArtifactsDlg::OnEditButton()
{
    i32 index = _m_list.selected();
    TItem item = _getItem(index);
    TArtifact artifact = item.m_artifact;
    TArtifactSlot slot = item.m_slot;
    TArtifact newArtifact = artifact;
    TArtifactSlot newSlot = slot;
    _removeItem(index);
    TEditArtifactDlg dlg(_m_unusedSlots, _m_slotClassCounts, _m_artifacts.getBackpack().size() >= s_kMaxBackpackSize,
                         _m_mapVersion, artifact, slot);
    if (dlg.run() == IDOK) {
        newArtifact = dlg.getArtifact();
        newSlot = dlg.getSlot();
    }
    _insertItem(index, newArtifact, newSlot);
    _m_list.select(index);
}

void TArtifactsDlg::OnRemoveButton()
{
    i32 index = _m_list.selected();
    _removeItem(index);
    if (_m_unusedSlots.any() || _m_artifacts.getBackpack().size() < s_kMaxBackpackSize)
        _m_addButton.enable();
    i32 count = _m_list.count();
    if (count > 0) {
        if (index >= count - 1)
            index = count - 1;
        _m_list.select(index);
    } else
        _m_removeAllButton.enable(false);
}

void TArtifactsDlg::OnRemoveAllButton()
{
    for (i32 count = _m_list.count(); count > 0; count--)
        _removeItem(0);
    if (isEnabled()) {
        _m_addButton.enable();
        _m_removeAllButton.enable(false);
    }
}

// A disabled list lets nothing be selected.
void TArtifactsDlg::OnItemChangedList()
{
    if (_m_list.selected() != -1) {
        if (isEnabled()) {
            _m_editButton.enable();
            _m_removeButton.enable();
        } else
            _m_list.select(-1);
    } else {
        _m_editButton.enable(false);
        _m_removeButton.enable(false);
    }
}

void TArtifactsDlg::OnColumnClickList(i32 column)
{
    _m_list.sort([column](intptr_t left, intptr_t right) { return _compareItems(left, right, column); });
}

void TArtifactsDlg::OnDblclkList()
{
    if (isEnabled() && _m_list.selected() != -1)
        OnEditButton();
}

bool TArtifactsDlg::OnKeydownList(dialogs::KeyPress press)
{
    if (isEnabled() && press.key == dialogs::Key::Delete && _m_list.selected() != -1) {
        OnRemoveButton();
        return true;
    }
    return false;
}

void TArtifactsDlg::OnHasSpellbookCheck()
{
    _m_artifacts.setSlot(eArtifactSlotSpellbook, _m_hasSpellbookCheck.check() ? eArtifactSpellbook : eArtifactNone);
}
