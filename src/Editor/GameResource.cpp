// The resource type traits table, filled from restypes.txt.
#include "Editor/common.h"

#include <string.h>

#include "Editor/TraitNames.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/GameResource.h"

namespace {
TGameResourceTypeTraits aGameResourceTypeTraitsImp[kNumGameResourceTypes];
}

const TGameResourceTypeTraits* akGameResourceTypeTraits = aGameResourceTypeTraitsImp;

void InitializeGameResourceTypeTraitsTable()
{
    loadTraitNames("restypes.txt", aGameResourceTypeTraitsImp);
}
