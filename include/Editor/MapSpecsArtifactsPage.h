// The artifacts page of the map specifications sheet: a check list of the
// artifacts the map allows, of those its version has; at least one stays
// allowed.
#ifndef HOMM3_EDITOR_MAPSPECSARTIFACTSPAGE_H
#define HOMM3_EDITOR_MAPSPECSARTIFACTSPAGE_H

#include <bitset>

#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TMapSpecsArtifactsPage : public dialogs::Page {
public:
    TMapSpecsArtifactsPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_ARTIFACTS };

    void onInit() override;
    void onOK() override;

protected:
    void OnCheckChangeArtifactsList();

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    std::bitset<kNumArtifacts> _m_disabledArtifacts;

public:
    dialogs::CheckList& _m_artifactsList = get<dialogs::CheckList>(IDC_ENABLED_ARTIFACTS_LIST);
};

#endif
