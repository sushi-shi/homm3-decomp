// The resource property sheet, the artifact property sheet's twin: the
// general and guardians pages over the resource itself, which DoModal
// updates from the pages that changed.
#ifndef HOMM3_EDITOR_RESOURCEPROPSSHEET_H
#define HOMM3_EDITOR_RESOURCEPROPSSHEET_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Editor/ResourcePropsGeneralPage.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TGameResource;

class TResourcePropsSheet : public CPropertySheet {
public:
    TResourcePropsSheet(CWnd* pParentWnd, TGameResource* pResource, EGameVersion mapVersion);
    virtual ~TResourcePropsSheet();

    virtual i32 DoModal();
    bool wasModified() const;

protected:
    DECLARE_MESSAGE_MAP()

private:
    TGameResource* _m_pResource;
    std::auto_ptr<TResourcePropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<TTreasurePropsGuardiansPage> _m_pGuardiansPage;
};

#endif
