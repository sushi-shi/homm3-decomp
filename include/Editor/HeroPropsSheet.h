// The hero property sheets: the creatures, primary skills, secondary
// skills, artifacts and spells pages edit a hero in a copy of the map,
// found by its reference: a hero object or the visiting hero of a town.
// The random hero, specific hero and prison sheets add their general page,
// own the copy and store it in the map when OK is pressed on a changed
// hero; a specific hero's sheet adds the biography page and gives the pages
// a newly picked hero's defaults. Pages that find their entries invalid
// hold OK off until each lets it go.
#ifndef HOMM3_EDITOR_HEROPROPSSHEET_H
#define HOMM3_EDITOR_HEROPROPSSHEET_H

#include <memory>

#include "Editor/GameMap.h"
#include "Editor/HeroPropsCreaturesPage.h"
#include "Editor/HeroPropsGeneralPage.h"

class THeroPropsArtifactsPage;
class THeroPropsBiographyPage;
class THeroPropsPriSkillsPage;
class THeroPropsSecSkillsPage;
class THeroPropsSpellsPage;

class THeroPropsSheet : public CPropertySheet, private THeroPropsCreaturesPageParentSheet {
public:
    THeroPropsSheet(LPCTSTR pszCaption, CWnd* pParentWnd, const TGameMap& oldMap, bool bSecondLayer, unsigned int objID);
    virtual ~THeroPropsSheet();

    bool wasModified() const;

    virtual void onEnableOK();
    virtual void onDisableOK();

    virtual BOOL OnInitDialog();

protected:
    // Points the pages at the hero in the map's copy.
    void _setNewMap(TGameMap* pNewMap);
    // Adds the common pages after the general ones.
    void _addPages(bool bRandomHero);

    // Never called: the creatures page has no default army to take from a
    // new identity.
    THeroPropsCreaturesPage* getPCreaturesPage() { return _m_pCreaturesPage.get(); }
    THeroPropsPriSkillsPage* getPPriSkillsPage() { return _m_pPriSkillsPage.get(); }
    THeroPropsSecSkillsPage* getPSecSkillsPage() { return _m_pSecSkillsPage.get(); }
    THeroPropsArtifactsPage* getPArtifactsPage() { return _m_pArtifactsPage.get(); }
    THeroPropsSpellsPage* getPSpellsPage() { return _m_pSpellsPage.get(); }

    DECLARE_MESSAGE_MAP()

private:
    const THero* _getOldHero() const;

    const TGameMap& _m_map;
    bool _m_bSecondLayer;
    TMapLayerObjectID _m_objectID;
    const THero* _m_pOldHero;
    TGameMap* _m_pNewMap;
    THero* _m_pNewHero;
    std::auto_ptr<THeroPropsCreaturesPage> _m_pCreaturesPage;
    std::auto_ptr<THeroPropsPriSkillsPage> _m_pPriSkillsPage;
    std::auto_ptr<THeroPropsSecSkillsPage> _m_pSecSkillsPage;
    std::auto_ptr<THeroPropsArtifactsPage> _m_pArtifactsPage;
    std::auto_ptr<THeroPropsSpellsPage> _m_pSpellsPage;
    bool _m_bPagesAdded;
    // The number of pages holding OK off.
    int _m_disableOKCtr;
};

class TRandomHeroPropsSheet : public THeroPropsSheet {
public:
    TRandomHeroPropsSheet(CWnd* pParentWnd, TGameMap* pMap, bool bSecondLayer, unsigned int objID, bool bAnyAvailableOwner);
    virtual ~TRandomHeroPropsSheet();

    virtual int DoModal();
    bool wasModified() const;

    virtual BOOL OnInitDialog();

private:
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    unsigned int _m_objectID;
    std::auto_ptr<TGameMap> _m_pNewMap;
    std::auto_ptr<TRandomHeroPropsGeneralPage> _m_pGeneralPage;
};

class TNonRandomHeroPropsSheet : public THeroPropsSheet, private TIdentifiedHeroPropsGeneralPageParentSheet {
public:
    TNonRandomHeroPropsSheet(CWnd* pParentWnd, TGameMap* pMap, bool bSecondLayer, unsigned int objID, bool bAnyAvailableOwner);
    virtual ~TNonRandomHeroPropsSheet();

    virtual int DoModal();
    bool wasModified() const;

    virtual void onEnableOK();
    virtual void onDisableOK();
    virtual void onSetHeroID(THeroID heroID);

    virtual BOOL OnInitDialog();

private:
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    unsigned int _m_objectID;
    std::auto_ptr<TGameMap> _m_pNewMap;
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    std::auto_ptr<TNonRandomHeroPropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<THeroPropsBiographyPage> _m_pBiographyPage;
};

class TPrisonPropsSheet : public THeroPropsSheet, private TIdentifiedHeroPropsGeneralPageParentSheet {
public:
    TPrisonPropsSheet(CWnd* pParentWnd, TGameMap* pMap, bool bSecondLayer, unsigned int objID);
    virtual ~TPrisonPropsSheet();

    virtual int DoModal();
    bool wasModified() const;

    virtual void onEnableOK();
    virtual void onDisableOK();
    virtual void onSetHeroID(THeroID heroID);

    virtual BOOL OnInitDialog();

private:
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    unsigned int _m_objectID;
    std::auto_ptr<TGameMap> _m_pNewMap;
    const TPrison* _m_pOldPrison;
    TPrison* _m_pNewPrison;
    std::auto_ptr<TPrisonPropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<THeroPropsBiographyPage> _m_pBiographyPage;
};

#endif
