// The hero placeholder's properties dialog: the owner, and either any hero
// of a power rating or a specific hero picked by class. The dialog edits a
// copy of the map, which run assigns back when OK changed something.
#ifndef HOMM3_EDITOR_HEROPLACEHOLDERPROPSDLG_H
#define HOMM3_EDITOR_HEROPLACEHOLDERPROPSDLG_H

#include <memory>
#include <set>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/MapObjectRef.h"
#include "Editor/resource.h"

class THeroPlaceholderPropsDlg : public dialogs::Dialog {
public:
    THeroPlaceholderPropsDlg(TGameMap* pMap, bool bSecondLayer, u32 objID);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PLACEHOLDER_PROPS };
    dialogs::Text& _m_powerRatingStatic = get<dialogs::Text>(IDC_POWER_RATING_STATIC);
    dialogs::Text& _m_heroStatic = get<dialogs::Text>(IDC_HERO_IDENTITY_STATIC);
    dialogs::Text& _m_classStatic = get<dialogs::Text>(IDC_PLACEHOLDER_CLASS_STATIC);
    dialogs::Combo& _m_ownerCombo = get<dialogs::Combo>(IDC_OWNER_COMBO);
    dialogs::Spin& _m_powerRatingSpin = get<dialogs::Spin>(IDC_POWER_RATING_SPIN);
    dialogs::Edit& _m_powerRatingEdit = get<dialogs::Edit>(IDC_POWER_RATING_EDIT);
    dialogs::Combo& _m_heroCombo = get<dialogs::Combo>(IDC_IDENTITY_COMBO);
    dialogs::Combo& _m_classCombo = get<dialogs::Combo>(IDC_CLASS_COMBO);
    i32 _m_heroChoice;

protected:
    void onInit() override;
    void onOK() override;
    void OnHeroRadio();
    void OnKillFocusPowerRatingEdit();
    void OnSelChangeClassCombo();

private:
    const THeroPlaceholder* _getOldPlaceholder() const;

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    TMapLayerObjectID _m_objectID;
    const THeroPlaceholder* _m_pOldPlaceholder;
    std::unique_ptr<TGameMap> _m_pNewMap;
    THeroPlaceholder* _m_pNewPlaceholder;
    bool _m_bModified;
    dialogs::Button& _m_specificHeroRadio = get<dialogs::Button>(IDC_SPECIFIC_HERO_RADIO);
    std::set<THeroID> _m_aHeroesInClass[kNumHeroClasses];
};

#endif
