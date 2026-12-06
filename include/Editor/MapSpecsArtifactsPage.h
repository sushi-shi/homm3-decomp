// MapSpecsArtifactsPage.h - the artifacts page of the map specifications
// sheet: a check list of the artifacts the map allows, of those its
// version has; at least one stays allowed.
#ifndef HOMM3_EDITOR_MAPSPECSARTIFACTSPAGE_H
#define HOMM3_EDITOR_MAPSPECSARTIFACTSPAGE_H

#include <bitset>

#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TMapSpecsArtifactsPage : public CPropertyPage {
public:
    TMapSpecsArtifactsPage(const TGameMap& oldMap, TGameMap& newMap);
    virtual ~TMapSpecsArtifactsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_ARTIFACTS };

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnCheckChangeArtifactsList();
    DECLARE_MESSAGE_MAP()

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    std::bitset<kNumArtifacts> _m_disabledArtifacts;

public:
    CCheckListBox _m_artifactsList;
};

#endif
