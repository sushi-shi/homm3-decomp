// The spell scroll property sheet, the artifact property sheet's twin: the
// general and guardians pages over the scroll itself, which DoModal updates
// from the pages that changed.
#ifndef HOMM3_EDITOR_SPELLSCROLLPROPSSHEET_H
#define HOMM3_EDITOR_SPELLSCROLLPROPSSHEET_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "Editor/SpellScrollPropsGeneralPage.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TSpellScroll;

class TSpellScrollPropsSheet : public CPropertySheet {
public:
    TSpellScrollPropsSheet(CWnd* pParentWnd, TSpellScroll* pSpellScroll, EGameVersion mapVersion);
    virtual ~TSpellScrollPropsSheet();

    virtual i32 DoModal();
    bool wasModified() const;

protected:
    DECLARE_MESSAGE_MAP()

private:
    TSpellScroll* _m_pSpellScroll;
    std::auto_ptr<TSpellScrollPropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<TTreasurePropsGuardiansPage> _m_pGuardiansPage;
};

#endif
