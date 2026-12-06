// HeroPlaceholderPropsDlg.h - the hero placeholder's properties dialog:
// the owner, and either any hero of a power rating or a specific hero
// picked by class. The dialog edits a copy of the map, which DoModal
// assigns back when OK changed something.
#ifndef HOMM3_EDITOR_HEROPLACEHOLDERPROPSDLG_H
#define HOMM3_EDITOR_HEROPLACEHOLDERPROPSDLG_H

#include <memory>
#include <set>

#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/MapObjectRef.h"
#include "Editor/resource.h"

class THeroPlaceholderPropsDlg : public CDialog {
public:
    THeroPlaceholderPropsDlg(CWnd* pParent, TGameMap* pMap, bool bSecondLayer, unsigned int objID);

    virtual int DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PLACEHOLDER_PROPS };
    CStatic _m_powerRatingStatic;
    CStatic _m_heroStatic;
    CStatic _m_classStatic;
    CComboBox _m_ownerCombo;
    CSpinButtonCtrl _m_powerRatingSpin;
    CEdit _m_powerRatingEdit;
    CComboBox _m_heroCombo;
    CComboBox _m_classCombo;
    int _m_heroChoice;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnHeroRadio();
    afx_msg void OnKillFocusPowerRatingEdit();
    afx_msg void OnSelChangeClassCombo();
    DECLARE_MESSAGE_MAP()

private:
    const THeroPlaceholder* _getOldPlaceholder() const;

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    TMapLayerObjectID _m_objectID;
    const THeroPlaceholder* _m_pOldPlaceholder;
    std::auto_ptr<TGameMap> _m_pNewMap;
    THeroPlaceholder* _m_pNewPlaceholder;
    bool _m_bModified;
    CButton _m_specificHeroRadio;
    std::set<THeroID> _m_aHeroesInClass[kNumHeroClasses];
};

#endif
