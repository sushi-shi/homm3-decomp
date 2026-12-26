// The properties sheet of one hero's map definition. The pages edit a copy
// of the map's prototype; the players on the map may hire the hero. The
// sheet has no Apply button.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/HeroPrototypePropsArtifactsPage.h"
#include "Editor/HeroPrototypePropsBiographyPage.h"
#include "Editor/HeroPrototypePropsPriSkillsPage.h"
#include "Editor/HeroPrototypePropsSecSkillsPage.h"
#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/HeroPrototypePropsSpellsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsSheet::THeroPrototypePropsSheet(CWnd* pParentWnd, TGameMap& gameMap, THeroID heroID)
    : CPropertySheet(SHeroPrototypePropsSheetText::kCaptionStr, pParentWnd),
      _m_map(gameMap),
      _m_heroID(heroID),
      _m_prototype(gameMap.getHeroPrototype(heroID)),
      _m_disableOKCtr(0)
{
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    const THeroPrototype& oldPrototype = _m_map.getHeroPrototype(_m_heroID);
    TPlayerMask playersPresent;
    for (int player = 0; player < kNumPlayers; player++)
        playersPresent[player] = _m_map.isPlayerPresent(TPlayer(player));
    _m_pGeneralPage = std::auto_ptr<THeroPrototypePropsGeneralPage>(
        new THeroPrototypePropsGeneralPage(this, _m_heroID, oldPrototype, &_m_prototype, playersPresent));
    if (!_m_pGeneralPage.get())
        throw TAllocationFailure();
    _m_pBiographyPage = std::auto_ptr<THeroPrototypePropsBiographyPage>(
        new THeroPrototypePropsBiographyPage(oldPrototype, &_m_prototype));
    if (!_m_pBiographyPage.get())
        throw TAllocationFailure();
    _m_pPriSkillsPage = std::auto_ptr<THeroPrototypePropsPriSkillsPage>(
        new THeroPrototypePropsPriSkillsPage(oldPrototype, &_m_prototype));
    if (!_m_pPriSkillsPage.get())
        throw TAllocationFailure();
    _m_pSecSkillsPage = std::auto_ptr<THeroPrototypePropsSecSkillsPage>(
        new THeroPrototypePropsSecSkillsPage(oldPrototype, &_m_prototype));
    if (!_m_pSecSkillsPage.get())
        throw TAllocationFailure();
    _m_pArtifactsPage = std::auto_ptr<THeroPrototypePropsArtifactsPage>(
        new THeroPrototypePropsArtifactsPage(oldPrototype, &_m_prototype, _m_map.getVersion()));
    if (!_m_pArtifactsPage.get())
        throw TAllocationFailure();
    _m_pSpellsPage = std::auto_ptr<THeroPrototypePropsSpellsPage>(
        new THeroPrototypePropsSpellsPage(oldPrototype, &_m_prototype, _m_map.getVersion()));
    // This tests the artifacts page again, not the spells page. It makes no
    // difference: a failed allocation throws and never gets this far.
    if (!_m_pArtifactsPage.get())
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pBiographyPage.get());
    AddPage(_m_pPriSkillsPage.get());
    AddPage(_m_pSecSkillsPage.get());
    AddPage(_m_pArtifactsPage.get());
    AddPage(_m_pSpellsPage.get());
}

THeroPrototypePropsSheet::~THeroPrototypePropsSheet()
{
    RemovePage(_m_pSpellsPage.get());
    RemovePage(_m_pArtifactsPage.get());
    RemovePage(_m_pSecSkillsPage.get());
    RemovePage(_m_pPriSkillsPage.get());
    RemovePage(_m_pBiographyPage.get());
    RemovePage(_m_pGeneralPage.get());
}

bool THeroPrototypePropsSheet::wasModified() const
{
    return _m_pGeneralPage->wasModified() || _m_pBiographyPage->wasModified() || _m_pPriSkillsPage->wasModified()
           || _m_pSecSkillsPage->wasModified() || _m_pArtifactsPage->wasModified() || _m_pSpellsPage->wasModified();
}

// A reason to hold OK off went away; when none is left, OK is enabled.
void THeroPrototypePropsSheet::onEnableOK()
{
    if (--_m_disableOKCtr == 0) {
        CWnd* pOKButton = GetDlgItem(IDOK);
        pOKButton->EnableWindow(TRUE);
    }
}

// A reason to hold OK off; the first one disables it.
void THeroPrototypePropsSheet::onDisableOK()
{
    if (_m_disableOKCtr++ == 0) {
        CWnd* pOKButton = GetDlgItem(IDOK);
        pOKButton->EnableWindow(FALSE);
    }
}

BEGIN_MESSAGE_MAP(THeroPrototypePropsSheet, CPropertySheet)
END_MESSAGE_MAP()

int THeroPrototypePropsSheet::DoModal()
{
    int result = CPropertySheet::DoModal();
    if (result == IDOK && wasModified())
        _m_map.setHeroPrototype(_m_heroID, _m_prototype);
    return result;
}
