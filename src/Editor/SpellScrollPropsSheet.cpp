// The spell scroll property sheet. Its caption names the artifact object
// type, and the guardians page keeps the artifact's help.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "objnames.h"
#include "va.h"
#include "Editor/FormattedString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/SpellScrollPropsSheet.h"

TSpellScrollPropsSheet::TSpellScrollPropsSheet(CWnd* pParentWnd, TSpellScroll* pSpellScroll, EGameVersion mapVersion)
    : CPropertySheet(TFormattedString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[ARTIFACT].m_name),
                     pParentWnd),
      _m_pSpellScroll(pSpellScroll)
{
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    _m_pGeneralPage =
        std::auto_ptr<TSpellScrollPropsGeneralPage>(new TSpellScrollPropsGeneralPage(_m_pSpellScroll, mapVersion));
    if (!_m_pGeneralPage.get())
        throw TAllocationFailure();
    _m_pGuardiansPage = std::auto_ptr<TTreasurePropsGuardiansPage>(
        new TTreasurePropsGuardiansPage(_m_pSpellScroll, mapVersion, IDH_ARTIFACT_GUARDIANS));
    if (!_m_pGuardiansPage.get())
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pGuardiansPage.get());
}

TSpellScrollPropsSheet::~TSpellScrollPropsSheet()
{
    RemovePage(_m_pGuardiansPage.get());
    RemovePage(_m_pGeneralPage.get());
}

bool TSpellScrollPropsSheet::wasModified() const
{
    return _m_pGeneralPage->wasModified() || _m_pGuardiansPage->wasModified();
}

BEGIN_MESSAGE_MAP(TSpellScrollPropsSheet, CPropertySheet)
END_MESSAGE_MAP()

// Copy each page that OK changed into the scroll.
int TSpellScrollPropsSheet::DoModal()
{
    int result = CPropertySheet::DoModal();
    if (_m_pGeneralPage->wasModified()) {
        _m_pSpellScroll->setMessage(_m_pGeneralPage->getMessage());
        _m_pSpellScroll->setSpell(_m_pGeneralPage->getSpell());
    }
    if (_m_pGuardiansPage->wasModified()) {
        _m_pSpellScroll->setBCustomGuardians(_m_pGuardiansPage->getBCustomGuardians());
        _m_pSpellScroll->setGuardians(_m_pGuardiansPage->getGuardians());
    }
    return result;
}
