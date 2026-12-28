// The artifact property sheet: the general and guardians pages over the
// artifact itself, which run() updates from the pages that changed.
#ifndef HOMM3_EDITOR_ARTIFACTPROPSSHEET_H
#define HOMM3_EDITOR_ARTIFACTPROPSSHEET_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/ArtifactPropsGeneralPage.h"
#include "Editor/TreasurePropsGuardiansPage.h"

class TGameArtifact;

class TArtifactPropsSheet : public dialogs::Sheet {
public:
    TArtifactPropsSheet(TGameArtifact* pArtifact, EGameVersion mapVersion);

    i32 run() override;
    bool wasModified() const;

private:
    TGameArtifact* _m_pArtifact;
    TArtifactPropsGeneralPage _m_generalPage;
    TTreasurePropsGuardiansPage _m_guardiansPage;
};

#endif
