// The general page of the map specifications sheet: the name, description,
// difficulty, hero level limit, map version and the underground level.
#ifndef HOMM3_EDITOR_MAPSPECSGENERALPAGE_H
#define HOMM3_EDITOR_MAPSPECSGENERALPAGE_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameMap;

class TMapSpecsGeneralPage : public dialogs::Page {
public:
    enum { s_kMaxNameLen = 30, s_kMaxDescLen = 300, s_kMaxHeroLevel = 99 };

    TMapSpecsGeneralPage(const TGameMap& oldMap, TGameMap& newMap, i32 specialTileFrequency);

    bool wasModified() const { return _m_bModified; }
#if HOMM3_FIX_BUGS
    bool isTwoLevel() const { return _m_bTwoLevel != 0; }
#endif

    enum { IDD = IDD_MAP_SPECS_GENERAL };
    dialogs::Button& _m_roeRadio = get<dialogs::Button>(IDC_VERSION_ROE_RADIO);
    dialogs::Spin& _m_heroLevelSpin = get<dialogs::Spin>(IDC_HERO_LEVEL_SPIN);
    dialogs::Edit& _m_heroLevelEdit = get<dialogs::Edit>(IDC_HERO_LEVEL_EDIT);
    dialogs::Button& _m_limitHeroLevelCheck = get<dialogs::Button>(IDC_LIMIT_HERO_LEVEL_CHECK);
    dialogs::Edit& _m_descriptionEdit = get<dialogs::Edit>(IDC_MAP_DESCRIPTION_EDIT);
    dialogs::Edit& _m_nameEdit = get<dialogs::Edit>(IDC_MAP_NAME_EDIT);
    i32 _m_difficulty;
    utf8::Text _m_description;
    utf8::Text _m_name;
    i32 _m_bTwoLevel;
    i32 _m_version;
    dialogs::Button& _m_abRadio = get<dialogs::Button>(IDC_VERSION_AB_RADIO);

    void onInit() override;
    void onOK() override;
    bool onApply() override;

protected:
    void OnKillFocusHeroLevelEdit();
    void OnLimitHeroLevelCheck();

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    i32 _m_specialTileFrequency;
    bool _m_bModified;
};

#endif
