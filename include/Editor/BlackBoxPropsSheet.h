// The black box property sheet: the general, guardians and contents pages
// over the box itself, which run() updates from the pages that changed.
#ifndef HOMM3_EDITOR_BLACKBOXPROPSSHEET_H
#define HOMM3_EDITOR_BLACKBOXPROPSSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/BlackBoxPropsContentsPage.h"
#include "Editor/BlackBoxPropsGeneralPage.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TBlackBox;

class TBlackBoxPropsSheet : public dialogs::Sheet {
public:
    TBlackBoxPropsSheet(TBlackBox* pBlackBox, EGameVersion mapVersion);

    i32 run() override;
    bool wasModified() const;

private:
    TBlackBox* _m_pBlackBox;
    TBlackBoxPropsGeneralPage _m_generalPage;
    TTreasurePropsGuardiansPage _m_guardiansPage;
    TBlackBoxPropsContentsPage _m_contentsPage;
};

#endif
