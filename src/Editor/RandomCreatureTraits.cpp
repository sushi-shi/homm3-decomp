// The map editor's random-creature names: fourteen {name, creatureType}
// rows from crgenerc.txt, for the random creature ids -2 through -15 in
// that order.
#include "Editor/common.h"

#include <string.h>

#include "Editor/TraitNames.h"
#include "resourcemanager.h"
#include "resourceptr.h"
#include "textresource.h"
#include "Editor/Army.h"
#include "Editor/MapEditorText.h"

namespace {
TRandomCreatureTraits g_randomCreatureTraits[kNumRandomCreatureTypes] = {
    {NULL, randomBaseCreatureLevel1},
    {NULL, randomUpgradedCreatureLevel1},
    {NULL, randomBaseCreatureLevel2},
    {NULL, randomUpgradedCreatureLevel2},
    {NULL, randomBaseCreatureLevel3},
    {NULL, randomUpgradedCreatureLevel3},
    {NULL, randomBaseCreatureLevel4},
    {NULL, randomUpgradedCreatureLevel4},
    {NULL, randomBaseCreatureLevel5},
    {NULL, randomUpgradedCreatureLevel5},
    {NULL, randomBaseCreatureLevel6},
    {NULL, randomUpgradedCreatureLevel6},
    {NULL, randomBaseCreatureLevel7},
    {NULL, randomUpgradedCreatureLevel7}
};
}

const TRandomCreatureTraits* akRandomCreatureTraits = g_randomCreatureTraits;

void InitializeRandomCreatureTraitsTable()
{
    loadTraitNames("crgenerc.txt", g_randomCreatureTraits);
}
