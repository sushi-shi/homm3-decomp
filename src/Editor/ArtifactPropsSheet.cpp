// The artifact property sheet. Its caption names the object type and it
// has no Apply button; after it closes, DoModal stores what each page's OK
// changed.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "objnames.h"
#include "va.h"
#include "Editor/ArtifactPropsSheet.h"
#include "Editor/FormattedString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

TArtifactPropsSheet::TArtifactPropsSheet(CWnd* pParentWnd, TGameArtifact* pArtifact, EGameVersion mapVersion)
    : CPropertySheet(TFormattedString(kObjectPropertiesCaptionFmtStr, akAdvObjectTypeTraits[ARTIFACT].m_name),
                     pParentWnd),
      _m_pArtifact(pArtifact)
{
    assert(pArtifact != NULL);
    m_psh.dwFlags |= PSH_NOAPPLYNOW;
    _m_pGeneralPage =
        std::auto_ptr<TArtifactPropsGeneralPage>(new TArtifactPropsGeneralPage(_m_pArtifact, mapVersion));
    if (!_m_pGeneralPage.get())
        throw TAllocationFailure();
    _m_pGuardiansPage = std::auto_ptr<TTreasurePropsGuardiansPage>(
        new TTreasurePropsGuardiansPage(_m_pArtifact, mapVersion, IDH_ARTIFACT_GUARDIANS));
    if (!_m_pGuardiansPage.get())
        throw TAllocationFailure();
    AddPage(_m_pGeneralPage.get());
    AddPage(_m_pGuardiansPage.get());
}

TArtifactPropsSheet::~TArtifactPropsSheet()
{
    RemovePage(_m_pGuardiansPage.get());
    RemovePage(_m_pGeneralPage.get());
}

bool TArtifactPropsSheet::wasModified() const
{
    return _m_pGeneralPage->wasModified() || _m_pGuardiansPage->wasModified();
}

BEGIN_MESSAGE_MAP(TArtifactPropsSheet, CPropertySheet)
END_MESSAGE_MAP()

int TArtifactPropsSheet::DoModal()
{
    int result = CPropertySheet::DoModal();
    if (_m_pGeneralPage->wasModified())
        _m_pArtifact->setMessage(_m_pGeneralPage->getMessage());
    if (_m_pGuardiansPage->wasModified()) {
        _m_pArtifact->setBCustomGuardians(_m_pGuardiansPage->getBCustomGuardians());
        _m_pArtifact->setGuardians(_m_pGuardiansPage->getGuardians());
    }
    return result;
}
