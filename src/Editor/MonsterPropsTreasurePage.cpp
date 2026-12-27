// The treasure page of the monster property sheet. The artifact combo offers
// none and the non-special artifacts of the map's version, disabled ones
// included.
#include "Editor/common.h"

#include <stdio.h>

#include "artifact.h"
#include "Editor/Digits.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsTreasurePage.h"

// The quantity edit and spin of each resource type.
static const i32 g_treasureResourceControlIds[kNumGameResourceTypes][2] = {
    { IDC_RESOURCE1_EDIT, IDC_RESOURCE1_SPIN },
    { IDC_RESOURCE2_EDIT, IDC_RESOURCE2_SPIN },
    { IDC_RESOURCE3_EDIT, IDC_RESOURCE3_SPIN },
    { IDC_RESOURCE4_EDIT, IDC_RESOURCE4_SPIN },
    { IDC_RESOURCE5_EDIT, IDC_RESOURCE5_SPIN },
    { IDC_RESOURCE6_EDIT, IDC_RESOURCE6_SPIN },
    { IDC_RESOURCE7_EDIT, IDC_RESOURCE7_SPIN }
};

// The highest number that the arrows reach; a higher one can be typed.
static const i32 kMaxSpinQuantity = 0x7fff;

TMonsterPropsTreasurePage::TMonsterPropsTreasurePage(TMonster* pMonster, EGameVersion mapVersion)
    : Page(TMonsterPropsTreasurePage::IDD),
      _m_pMonster(pMonster),
      _m_mapVersion(mapVersion),
      _m_artifact(eArtifactNone),
      _m_bModified(false)
{
    setText(kTreasurePageCaptionStr);
    for (u32 type = 0; type < kNumGameResourceTypes; type++) {
        _m_aResourceControls[type].m_quantity = 0;
        _m_aResourceControls[type].m_pQuantityEdit = &get<dialogs::Edit>(g_treasureResourceControlIds[type][0]);
        _m_aResourceControls[type].m_pQuantitySpin = &get<dialogs::Spin>(g_treasureResourceControlIds[type][1]);
    }
}

bool TMonsterPropsTreasurePage::_areResourceQuantitiesModified() const
{
    for (u32 type = 0; type < kNumGameResourceTypes; type++) {
        if (_m_aResourceControls[type].m_quantity != _m_pMonster->getResourceQuantity(TGameResourceType(type)))
            return true;
    }
    return false;
}

// Show each quantity (the spin runs from 0), list the artifacts and select
// the monster's.
void TMonsterPropsTreasurePage::onInit()
{
    control(IDC_RESOURCES_STATIC).setText(SMonsterPropsTreasurePageText::kResourcesStaticStr);
    control(IDC_RESOURCE1_STATIC).setText(SMonsterPropsTreasurePageText::kRes1StaticStr);
    control(IDC_RESOURCE2_STATIC).setText(SMonsterPropsTreasurePageText::kRes2StaticStr);
    control(IDC_RESOURCE3_STATIC).setText(SMonsterPropsTreasurePageText::kRes3StaticStr);
    control(IDC_RESOURCE4_STATIC).setText(SMonsterPropsTreasurePageText::kRes4StaticStr);
    control(IDC_RESOURCE5_STATIC).setText(SMonsterPropsTreasurePageText::kRes5StaticStr);
    control(IDC_RESOURCE6_STATIC).setText(SMonsterPropsTreasurePageText::kRes6StaticStr);
    control(IDC_RESOURCE7_STATIC).setText(SMonsterPropsTreasurePageText::kRes7StaticStr);
    control(IDC_ARTIFACT_STATIC).setText(SMonsterPropsTreasurePageText::kArtifactStaticStr);
    _m_bModified = false;
    u32 type;
    for (type = 0; type < kNumGameResourceTypes; type++)
        _m_aResourceControls[type].m_quantity = _m_pMonster->getResourceQuantity(TGameResourceType(type));
    _m_artifact = _m_pMonster->getArtifact();
    Page::onInit();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        _TResourceControls& controls = _m_aResourceControls[type];
        controls.m_pQuantityEdit->setLimit(TDigits<TMonster::s_kMaxResourceQuantity>::getDigits());
        controls.m_pQuantityEdit->setText(to_string(controls.m_quantity));
        controls.m_pQuantitySpin->setRange(0, kMaxSpinQuantity);
    }
    _m_artifactCombo.setItemData(_m_artifactCombo.add(kSelNoneStr), eArtifactNone);
    i32 numArtifacts = _m_mapVersion >= GAME_VERSION_SOD ? kNumArtifacts
                       : (_m_mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts);
    for (i32 artifact = 0; artifact < numArtifacts; artifact++) {
        if (!(akArtifactTraits[artifact].m_class & ArtifactClassSpecial))
            _m_artifactCombo.setItemData(_m_artifactCombo.add(akArtifactTraits[artifact].m_name), artifact);
    }
    _m_artifactCombo.select(_m_artifactCombo.itemWith(_m_artifact));
}

// Take the typed quantities as they are and the chosen artifact. One that is
// not on the list, which only another program gives a monster, stays.
void TMonsterPropsTreasurePage::onOK()
{
    Page::onOK();
    for (u32 type = 0; type < kNumGameResourceTypes; type++) {
        i32 value = 0;
        sscanf(_m_aResourceControls[type].m_pQuantityEdit->text().c_str(), "%d", &value);
        _m_aResourceControls[type].m_quantity = value;
    }
    if (_m_artifactCombo.selected() != -1)
        _m_artifact = TArtifact(_m_artifactCombo.itemData(_m_artifactCombo.selected()));
    _m_bModified = _m_bModified || _areResourceQuantitiesModified() || _m_artifact != _m_pMonster->getArtifact();
}
