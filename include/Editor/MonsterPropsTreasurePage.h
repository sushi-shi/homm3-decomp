// MonsterPropsTreasurePage.h - the treasure page of the monster property
// sheet: the resources and the artifact the monster guards.
#ifndef HOMM3_EDITOR_MONSTERPROPSTREASUREPAGE_H
#define HOMM3_EDITOR_MONSTERPROPSTREASUREPAGE_H

#include "artifact_type.h"
#include "gameversion.h"
#include "Editor/GameResource.h"
#include "Editor/resource.h"

class TMonster;

class TMonsterPropsTreasurePage : public CPropertyPage {
public:
    TMonsterPropsTreasurePage(TMonster* pMonster, EGameVersion mapVersion);
    virtual ~TMonsterPropsTreasurePage();

    bool wasModified() const { return _m_bModified; }
    unsigned int getResourceQuantity(TGameResourceType type) const
    {
        return _m_aResourceControls[type].m_quantity;
    }
    TArtifact getArtifact() const { return _m_artifact; }

    enum { IDD = IDD_MONSTER_PROPS_TREASURE };
    CComboBox _m_artifactCombo;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    // One resource: its quantity, edit and spin.
    struct _TResourceControls {
        unsigned int m_quantity;
        CEdit m_quantityEdit;
        CSpinButtonCtrl m_quantitySpin;
    };

    bool _areResourceQuantitiesModified() const;

    TMonster* _m_pMonster;
    EGameVersion _m_mapVersion;
    _TResourceControls _m_aResourceControls[kNumGameResourceTypes];
    TArtifact _m_artifact;
    bool _m_bModified;
};

#endif
