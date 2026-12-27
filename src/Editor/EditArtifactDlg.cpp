// The artifact editor of the hero artifacts page.
// The where combo lists the backpack (unless full) and the unused slots;
// the artifact combo lists the version's artifacts but the spellbook, the
// spell scroll and the disabled ones that fit the chosen slot (all of
// them for the backpack). OK needs an artifact.
#include "Editor/common.h"

#include "artifact.h"
#include "Editor/EditArtifactDlg.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"

TEditArtifactDlg::TEditArtifactDlg(const TSlots& unusedSlots, const TSlotClassCounts& slotClassCounts,
                                   bool bBackpackFull, EGameVersion mapVersion)
    : Dialog(TEditArtifactDlg::IDD),
      _m_artifact(eArtifactNone),
      _m_slot(TArtifactSlot(s_kBackpackSlot)),
      _m_unusedSlots(unusedSlots),
      _m_slotClassCounts(slotClassCounts),
      _m_bBackpackFull(bBackpackFull),
      _m_mapVersion(mapVersion)
{
    if (_m_bBackpackFull) {
        i32 slot = 0;
        while (slot < s_kBackpackSlot && !_m_unusedSlots[slot])
            slot++;
        _m_slot = TArtifactSlot(slot);
    }
    _initialize();
}

TEditArtifactDlg::TEditArtifactDlg(const TSlots& unusedSlots, const TSlotClassCounts& slotClassCounts,
                                   bool bBackpackFull, EGameVersion mapVersion, TArtifact artifact, TArtifactSlot slot)
    : Dialog(TEditArtifactDlg::IDD),
      _m_artifact(artifact),
      _m_slot(slot),
      _m_unusedSlots(unusedSlots),
      _m_slotClassCounts(slotClassCounts),
      _m_bBackpackFull(bBackpackFull),
      _m_mapVersion(mapVersion)
{
    _initialize();
}

void TEditArtifactDlg::_initialize()
{
    onSelect(IDC_WHERE_COMBO, &TEditArtifactDlg::OnSelChangeWhereCombo);
    onSelect(IDC_ARTIFACT_COMBO, &TEditArtifactDlg::OnSelChangeArtifactCombo);
}

void TEditArtifactDlg::_setArtifacts()
{
    for (i32 count = _m_artifactCombo.count(); count-- > 0;)
        _m_artifactCombo.removeItem(0);
    i32 numArtifacts;
    if (_m_mapVersion >= GAME_VERSION_SOD)
        numArtifacts = kNumArtifacts;
    else
        numArtifacts = _m_mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts;
    for (i32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (artifact == eArtifactSpellScroll || artifact == eArtifactSpellbook)
            continue;
        if (akArtifactTraits[artifact].m_disabled)
            continue;
        if (_m_slot >= s_kBackpackSlot || _isAllowed(TArtifact(artifact), _m_slot))
            _m_artifactCombo.setItemData(_m_artifactCombo.add(akArtifactTraits[artifact].m_name), artifact);
    }
    if (_m_artifact != eArtifactNone) {
        i32 count = _m_artifactCombo.count();
        i32 index;
        for (index = 0; index < count; index++) {
            if (_m_artifactCombo.itemData(index) == _m_artifact)
                break;
        }
        if (index < count)
            _m_artifactCombo.select(index);
        else {
            _m_artifact = eArtifactNone;
            _m_okButton.enable(false);
        }
    }
}

// Whether the artifact may go in the slot: the slot is of its class and, for a
// combination artifact, each component's class keeps an unused slot beyond
// those the worn combination parts take.
bool TEditArtifactDlg::_isAllowed(TArtifact artifact, TArtifactSlot slot) const
{
    if (artifactAllowedInSlot(artifact, slot)) {
        i32 combination = artifactCombination(artifact);
        if (combination == NO_ARTIFACT_COMBINATION)
            return true;
        TSlotClassCounts slotClassCounts(_m_slotClassCounts);
        const std::bitset<kNumArtifacts>& components = combinationComponents(combination);
        for (u32 component = 0; component < kNumArtifacts; component++) {
            if (!components[component])
                continue;
            const TArtifactTraits& componentTraits = akArtifactTraits[component];
            u32 count = ++slotClassCounts[componentTraits.m_allowableSlotMask];
            if (count > (_m_unusedSlots & aArtifactSlotMasks[componentTraits.m_allowableSlotMask]).count())
                return false;
        }
        return true;
    }
    return false;
}

void TEditArtifactDlg::onInit()
{
    setText(kEditArtifactCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_EQUIP_WHERE_STATIC).setText(SEditArtifactDlgText::kEquipWhereStaticStr);
    control(IDC_ARTIFACT_STATIC).setText(SEditArtifactDlgText::kArtifactStaticStr);
    Dialog::onInit();
    if (!_m_bBackpackFull)
        _m_whereCombo.setItemData(_m_whereCombo.add(kBackpackStr), s_kBackpackSlot);
    i32 numSlots = _m_mapVersion >= GAME_VERSION_SOD ? kNumArtifactSlots : kNumRoEArtifactSlots;
    for (i32 slot = 0; slot < numSlots; slot++) {
        if (_m_unusedSlots.test(slot))
            _m_whereCombo.setItemData(_m_whereCombo.add(akArtifactSlotTraits[slot].m_name), slot);
    }
    i32 index;
    for (index = 0; _m_whereCombo.itemData(index) != _m_slot; index++)
        ;
    _m_whereCombo.select(index);
    _m_okButton.enable(_m_artifact != eArtifactNone);
    _setArtifacts();
}

void TEditArtifactDlg::OnSelChangeWhereCombo()
{
    _m_slot = TArtifactSlot(_m_whereCombo.itemData(_m_whereCombo.selected()));
    _setArtifacts();
}

void TEditArtifactDlg::OnSelChangeArtifactCombo()
{
    if (_m_artifactCombo.selected() >= 0) {
        _m_artifact = TArtifact(_m_artifactCombo.itemData(_m_artifactCombo.selected()));
        _m_okButton.enable();
    } else if (_m_artifact != eArtifactNone) {
        _m_artifact = eArtifactNone;
        _m_okButton.enable(false);
    }
}
