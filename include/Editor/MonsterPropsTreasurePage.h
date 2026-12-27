// The treasure page of the monster property sheet: the resources and the
// artifact the monster guards.
#ifndef HOMM3_EDITOR_MONSTERPROPSTREASUREPAGE_H
#define HOMM3_EDITOR_MONSTERPROPSTREASUREPAGE_H

#include "fixed_ints.h"
#include "artifact_type.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameResource.h"
#include "Editor/resource.h"

class TMonster;

class TMonsterPropsTreasurePage : public dialogs::Page {
public:
    TMonsterPropsTreasurePage(TMonster* pMonster, EGameVersion mapVersion);

    bool wasModified() const { return _m_bModified; }
    u32 getResourceQuantity(TGameResourceType type) const
    {
        return _m_aResourceControls[type].m_quantity;
    }
    TArtifact getArtifact() const { return _m_artifact; }

    enum { IDD = IDD_MONSTER_PROPS_TREASURE };
    dialogs::Combo& _m_artifactCombo = get<dialogs::Combo>(IDC_ARTIFACT_COMBO);

    void onInit() override;
    void onOK() override;

private:
    // One resource: its quantity, edit and spin.
    struct _TResourceControls {
        u32 m_quantity;
        dialogs::Edit* m_pQuantityEdit;
        dialogs::Spin* m_pQuantitySpin;
    };

    bool _areResourceQuantitiesModified() const;

    TMonster* _m_pMonster;
    EGameVersion _m_mapVersion;
    _TResourceControls _m_aResourceControls[kNumGameResourceTypes];
    TArtifact _m_artifact;
    bool _m_bModified;
};

#endif
