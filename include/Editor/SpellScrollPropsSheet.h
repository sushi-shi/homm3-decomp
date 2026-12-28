// The spell scroll property sheet, the artifact property sheet's twin: the
// general and guardians pages over the scroll itself, which run() updates
// from the pages that changed.
#ifndef HOMM3_EDITOR_SPELLSCROLLPROPSSHEET_H
#define HOMM3_EDITOR_SPELLSCROLLPROPSSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/SpellScrollPropsGeneralPage.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TSpellScroll;

class TSpellScrollPropsSheet : public dialogs::Sheet {
public:
    TSpellScrollPropsSheet(TSpellScroll* pSpellScroll, EGameVersion mapVersion);

    i32 run() override;
    bool wasModified() const;

private:
    TSpellScroll* _m_pSpellScroll;
    TSpellScrollPropsGeneralPage _m_generalPage;
    TTreasurePropsGuardiansPage _m_guardiansPage;
};

#endif
