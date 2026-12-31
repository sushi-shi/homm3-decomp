// The artifact editor of the hero artifacts page: picks where the artifact
// goes, the backpack (unless full) or an unused slot of the map version, and
// an artifact allowed there. A combination artifact needs a free slot of
// each of its components' slot classes beyond those its other worn components
// already take. The list passes the unused slots as a slot mask and the slot
// classes' counts of the hero's worn combination parts.
#ifndef HOMM3_EDITOR_EDITARTIFACTDLG_H
#define HOMM3_EDITOR_EDITARTIFACTDLG_H

#include <bitset>

#include "fixed_ints.h"
#include "artifact.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/Array.h"
#include "Editor/resource.h"

// The combination an artifact assembles, or -1, and a combination's
// component artifacts.
inline i32 artifactCombination(TArtifact artifact)
{
    return akArtifactTraits[artifact].m_comboType;
}

// Use the full equipment table for the mask. Only the first kNumArtifacts
// entries can be selected in a Complete scenario.
inline const std::bitset<kNumArtifactTypes>& combinationComponents(i32 combination)
{
    return g_combinationArtifacts[combination].m_components;
}

class TEditArtifactDlg : public dialogs::Dialog {
public:
    // The slot "where" names the backpack with.
    enum { s_kBackpackSlot = kNumArtifactSlots, s_kNumSlotClasses = kNumArtifactSlotClasses };

    typedef std::bitset<kNumArtifactSlots> TSlots;
    typedef TArray<i32, s_kNumSlotClasses> TSlotClassCounts;

    // A new artifact, first for the backpack or, if that is full, for the
    // first unused slot.
    TEditArtifactDlg(const TSlots& unusedSlots, const TSlotClassCounts& slotClassCounts, bool bBackpackFull,
                     EGameVersion mapVersion);
    // An artifact of the list and its slot, which must be an unused one.
    TEditArtifactDlg(const TSlots& unusedSlots, const TSlotClassCounts& slotClassCounts, bool bBackpackFull,
                     EGameVersion mapVersion, TArtifact artifact, TArtifactSlot slot);

    TArtifact getArtifact() const { return _m_artifact; }
    TArtifactSlot getSlot() const { return _m_slot; }

    enum { IDD = IDD_EDIT_ARTIFACT };

protected:
    void onInit() override;
    void OnSelChangeWhereCombo();
    void OnSelChangeArtifactCombo();

private:
    // What both constructors do.
    void _initialize();
    void _setArtifacts();
    bool _isAllowed(TArtifact artifact, TArtifactSlot slot) const;

    dialogs::Button& _m_okButton = get<dialogs::Button>(IDOK);
    dialogs::Combo& _m_artifactCombo = get<dialogs::Combo>(IDC_ARTIFACT_COMBO);
    dialogs::Combo& _m_whereCombo = get<dialogs::Combo>(IDC_WHERE_COMBO);
    TArtifact _m_artifact;
    TArtifactSlot _m_slot;
    const TSlots& _m_unusedSlots;
    const TSlotClassCounts& _m_slotClassCounts;
    bool _m_bBackpackFull;
    EGameVersion _m_mapVersion;
};

#endif
