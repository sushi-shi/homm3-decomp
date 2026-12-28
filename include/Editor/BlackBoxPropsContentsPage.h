// The contents page of the black box and event property sheets: a
// category combo over one panel per kind of content - experience, mana,
// morale, luck, resources, primary skills, secondary skills, artifacts,
// spells and creatures.
#ifndef HOMM3_EDITOR_BLACKBOXPROPSCONTENTSPAGE_H
#define HOMM3_EDITOR_BLACKBOXPROPSCONTENTSPAGE_H

#include <memory>
#include <vector>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/BlackBox.h"
#include "Editor/resource.h"

class TBlackBoxPropsContentsPage : public dialogs::Page {
public:
    enum { s_kNumCategories = 10 };

    TBlackBoxPropsContentsPage(const TBlackBox* pBlackBox, EGameVersion mapVersion);
    ~TBlackBoxPropsContentsPage() override;

    i32 getExperienceBonus() const;
    i32 getManaBonus() const;
    i32 getMoraleBonus() const;
    i32 getLuckBonus() const;
    const TResourceQuantities& getResourceQuantities() const;
    const TPrimarySkillBonuses& getPrimarySkillBonuses() const;
    const std::vector<TSecondarySkillRecord>& getSecondarySkills() const;
    const std::vector<TArtifact>& getArtifacts() const;
    const std::vector<SpellID>& getSpells() const;
    const std::vector<TCreatureStack>& getCreatureStacks() const;
    bool wasModified() const;

    enum { IDD = IDD_BLACK_BOX_PROPS_CONTENTS };
    dialogs::Combo& _m_categoryCombo = get<dialogs::Combo>(IDC_CATEGORY_COMBO);

    void onInit() override;
    void onOK() override;

protected:
    void OnSelChangeCategoryCombo();

private:
    struct _TDialogs;

    u32 _m_category;
    std::unique_ptr<_TDialogs> _m_pDialogs;
    dialogs::Dialog* _m_apCategoryDlg[s_kNumCategories];
};

#endif
