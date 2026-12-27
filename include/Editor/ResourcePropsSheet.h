// The resource property sheet, the artifact property sheet's twin: the
// general and guardians pages over the resource itself, which run()
// updates from the pages that changed.
#ifndef HOMM3_EDITOR_RESOURCEPROPSSHEET_H
#define HOMM3_EDITOR_RESOURCEPROPSSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/ResourcePropsGeneralPage.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TGameResource;

class TResourcePropsSheet : public dialogs::Sheet {
public:
    TResourcePropsSheet(TGameResource* pResource, EGameVersion mapVersion);

    i32 run() override;
    bool wasModified() const;

private:
    TGameResource* _m_pResource;
    TResourcePropsGeneralPage _m_generalPage;
    TTreasurePropsGuardiansPage _m_guardiansPage;
};

#endif
