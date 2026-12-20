// The treasure page of the monster property sheet. The artifact combo offers
// none and the non-special artifacts of the map's version, disabled ones
// included.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>

#include "artifact.h"
#include "va.h"
#include "Editor/Digits.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsTreasurePage.h"

// The quantity edit and spin of each resource type.
static const int g_treasureResourceControlIds[kNumGameResourceTypes][2] = {
    { IDC_RESOURCE1_EDIT, IDC_RESOURCE1_SPIN },
    { IDC_RESOURCE2_EDIT, IDC_RESOURCE2_SPIN },
    { IDC_RESOURCE3_EDIT, IDC_RESOURCE3_SPIN },
    { IDC_RESOURCE4_EDIT, IDC_RESOURCE4_SPIN },
    { IDC_RESOURCE5_EDIT, IDC_RESOURCE5_SPIN },
    { IDC_RESOURCE6_EDIT, IDC_RESOURCE6_SPIN },
    { IDC_RESOURCE7_EDIT, IDC_RESOURCE7_SPIN }
};

TMonsterPropsTreasurePage::TMonsterPropsTreasurePage(TMonster* pMonster, EGameVersion mapVersion)
    : CPropertyPage(TMonsterPropsTreasurePage::IDD),
      _m_pMonster(pMonster),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = kTreasurePageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TMonsterPropsTreasurePage::~TMonsterPropsTreasurePage()
{
}

void TMonsterPropsTreasurePage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_ARTIFACT_COMBO, _m_artifactCombo);
    for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
        DDX_Control(pDX, g_treasureResourceControlIds[type][0], _m_aResourceControls[type].m_quantityEdit);
        DDX_Control(pDX, g_treasureResourceControlIds[type][1], _m_aResourceControls[type].m_quantitySpin);
    }
}

bool TMonsterPropsTreasurePage::_areResourceQuantitiesModified() const
{
    for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
        if (_m_aResourceControls[type].m_quantity != _m_pMonster->getResourceQuantity(TGameResourceType(type)))
            return true;
    }
    return false;
}

BEGIN_MESSAGE_MAP(TMonsterPropsTreasurePage, CPropertyPage)
END_MESSAGE_MAP()

// Show each quantity (the spin runs from 0), list the artifacts and select
// the monster's.
BOOL TMonsterPropsTreasurePage::OnInitDialog()
{
    GetDlgItem(IDC_RESOURCES_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kResourcesStaticStr);
    GetDlgItem(IDC_RESOURCE1_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes1StaticStr);
    GetDlgItem(IDC_RESOURCE2_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes2StaticStr);
    GetDlgItem(IDC_RESOURCE3_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes3StaticStr);
    GetDlgItem(IDC_RESOURCE4_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes4StaticStr);
    GetDlgItem(IDC_RESOURCE5_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes5StaticStr);
    GetDlgItem(IDC_RESOURCE6_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes6StaticStr);
    GetDlgItem(IDC_RESOURCE7_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kRes7StaticStr);
    GetDlgItem(IDC_ARTIFACT_STATIC)->SetWindowText(SMonsterPropsTreasurePageText::kArtifactStaticStr);
    _m_bModified = false;
    unsigned int type;
    for (type = 0; type < kNumGameResourceTypes; type++)
        _m_aResourceControls[type].m_quantity = _m_pMonster->getResourceQuantity(TGameResourceType(type));
    _m_artifact = _m_pMonster->getArtifact();
    CPropertyPage::OnInitDialog();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        _TResourceControls& controls = _m_aResourceControls[type];
        controls.m_quantityEdit.LimitText(TDigits<TMonster::s_kMaxResourceQuantity>::getDigits());
        int displayQuantity = controls.m_quantity;
        CString text;
        text.Format("%d", displayQuantity);
        controls.m_quantityEdit.SetWindowText(text);
        controls.m_quantitySpin.SetRange(0, UD_MAXVAL);
    }
    _m_artifactCombo.SetItemData(_m_artifactCombo.AddString(kSelNoneStr), eArtifactNone);
    int numArtifacts = _m_mapVersion >= GAME_VERSION_SOD ? kNumArtifacts
                       : (_m_mapVersion >= GAME_VERSION_AB ? kNumABArtifacts : kNumRoEArtifacts);
    for (int artifact = 0; artifact < numArtifacts; artifact++) {
        if (!(akArtifactTraits[artifact].m_class & ArtifactClassSpecial))
            _m_artifactCombo.SetItemData(_m_artifactCombo.AddString(akArtifactTraits[artifact].m_name), artifact);
    }
    int index = 0;
    while (_m_artifactCombo.GetItemData(index) != _m_artifact)
        index++;
    _m_artifactCombo.SetCurSel(index);
    return TRUE;
}

// Take the typed quantities as they are and the chosen artifact.
void TMonsterPropsTreasurePage::OnOK()
{
    CPropertyPage::OnOK();
    for (unsigned int type = 0; type < kNumGameResourceTypes; type++) {
        int value = 0;
        CString text;
        _m_aResourceControls[type].m_quantityEdit.GetWindowText(text);
        sscanf(text, "%d", &value);
        _m_aResourceControls[type].m_quantity = value;
    }
    _m_artifact = TArtifact(_m_artifactCombo.GetItemData(_m_artifactCombo.GetCurSel()));
    _m_bModified = _m_bModified || _areResourceQuantitiesModified() || _m_artifact != _m_pMonster->getArtifact();
}
